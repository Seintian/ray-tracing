#pragma once

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <thread>

#if defined(__linux__)
#include <sched.h>
#endif

namespace rt::scheduling {

struct TileRect {
  std::size_t x0{0};
  std::size_t y0{0};
  std::size_t x1{0}; // exclusive
  std::size_t y1{0}; // exclusive

  [[nodiscard]] constexpr std::size_t pixel_count() const noexcept {
    return (x1 - x0) * (y1 - y0);
  }
};

struct RowSlice {
  std::size_t y_begin{0};
  std::size_t y_end{0}; // exclusive

  [[nodiscard]] constexpr std::size_t height() const noexcept {
    return y_end - y_begin;
  }
};

struct TileGrid {
  std::size_t width{0};
  std::size_t y_begin{0};
  std::size_t y_end{0};
  std::size_t tile_size{32};
  std::size_t tiles_x{0};
  std::size_t tiles_y{0};

  TileGrid(std::size_t w, RowSlice slice, std::size_t ts) noexcept
      : width(w), y_begin(slice.y_begin), y_end(slice.y_end),
        tile_size(std::max<std::size_t>(1, ts)),
        tiles_x(w == 0 ? 0 : (w - 1) / tile_size + 1),
        tiles_y(slice.height() == 0 ? 0
                                    : (slice.height() - 1) / tile_size + 1) {}

  [[nodiscard]] constexpr std::size_t total_tiles() const noexcept {
    return tiles_x * tiles_y;
  }

  [[nodiscard]] constexpr TileRect
  tile_rect(std::size_t tile_idx) const noexcept {
    if (tiles_x == 0 || tiles_y == 0) {
      return TileRect{.x0 = 0, .y0 = y_begin, .x1 = 0, .y1 = y_begin};
    }
    const std::size_t tx = tile_idx % tiles_x;
    const std::size_t ty = tile_idx / tiles_x;
    const std::size_t x0 = tx * tile_size;
    const std::size_t y0 = y_begin + ty * tile_size;
    const std::size_t x1 = std::min(x0 + tile_size, width);
    const std::size_t y1 = std::min(y0 + tile_size, y_end);
    return TileRect{.x0 = x0, .y0 = y0, .x1 = x1, .y1 = y1};
  }
};

/// Host-agnostic execution topology supporting single-core, multicore, and
/// distributed (Slurm/MPI) nodes.
struct ExecutionTopology {
  std::size_t num_threads{1};
  std::size_t tile_size{32};
  std::size_t node_rank{0};
  std::size_t node_count{1};

  [[nodiscard]] RowSlice row_slice_for(std::size_t full_height) const {
    if (node_count <= 1) {
      return RowSlice{.y_begin = 0, .y_end = full_height};
    }
    if (node_rank >= node_count) {
      throw std::out_of_range(
          "ExecutionTopology node_rank must be < node_count");
    }
    const std::size_t base = full_height / node_count;
    const std::size_t rem = full_height % node_count;
    const std::size_t y_begin = node_rank * base + std::min(node_rank, rem);
    const std::size_t rows = base + (node_rank < rem ? 1 : 0);
    return RowSlice{.y_begin = y_begin, .y_end = y_begin + rows};
  }

  [[nodiscard]] static std::size_t detect_affinity_cpus() noexcept {
#if defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    if (sched_getaffinity(0, sizeof(set), &set) == 0) {
      const int count = CPU_COUNT(&set);
      if (count > 0) {
        return static_cast<std::size_t>(count);
      }
    }
#endif
    return 0;
  }

  [[nodiscard]] static ExecutionTopology
  detect_host(std::size_t default_tile = 32) noexcept {
    ExecutionTopology topo{};
    topo.tile_size = default_tile;

    auto read_env_nonneg = [](const char *name, long &out) noexcept -> bool {
      const char *val = std::getenv(name);
      if (val == nullptr || *val == '\0') {
        return false;
      }
      errno = 0;
      char *end = nullptr;
      const long parsed = std::strtol(val, &end, 10);
      if (errno != 0 || end == val || *end != '\0' || parsed < 0) {
        return false;
      }
      out = parsed;
      return true;
    };

    long slurm_cpus_raw = 0;
    const std::size_t slurm_cpus =
        (read_env_nonneg("SLURM_CPUS_PER_TASK", slurm_cpus_raw) &&
         slurm_cpus_raw > 0)
            ? static_cast<std::size_t>(slurm_cpus_raw)
            : 0;
    const std::size_t hw_threads =
        std::max<std::size_t>(1, std::thread::hardware_concurrency());
    const std::size_t affinity_cpus = detect_affinity_cpus();

    std::size_t detected = slurm_cpus > 0 ? slurm_cpus : hw_threads;
    if (affinity_cpus > 0) {
      detected = std::min(detected, affinity_cpus);
    }
    topo.num_threads = std::max<std::size_t>(1, detected);

    long parsed_n = 0;
    if (read_env_nonneg("SLURM_NTASKS", parsed_n) && parsed_n > 1) {
      long parsed_r = 0;
      if (read_env_nonneg("SLURM_PROCID", parsed_r) && parsed_r < parsed_n) {
        topo.node_count = static_cast<std::size_t>(parsed_n);
        topo.node_rank = static_cast<std::size_t>(parsed_r);
      }
    }
    return topo;
  }
};

} // namespace rt::scheduling
