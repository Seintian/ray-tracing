#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <thread>

namespace rt::scheduling {

struct TileRect {
    std::size_t x0{0};
    std::size_t y0{0};
    std::size_t x1{0};  // exclusive
    std::size_t y1{0};  // exclusive

    [[nodiscard]] constexpr std::size_t pixel_count() const noexcept {
        return (x1 - x0) * (y1 - y0);
    }
};

struct RowSlice {
    std::size_t y_begin{0};
    std::size_t y_end{0};  // exclusive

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
        : width(w),
          y_begin(slice.y_begin),
          y_end(slice.y_end),
          tile_size(std::max<std::size_t>(1, ts)),
          tiles_x((w + tile_size - 1) / tile_size),
          tiles_y((slice.height() + tile_size - 1) / tile_size) {}

    [[nodiscard]] constexpr std::size_t total_tiles() const noexcept {
        return tiles_x * tiles_y;
    }

    [[nodiscard]] constexpr TileRect tile_rect(std::size_t tile_idx) const noexcept {
        const std::size_t tx = tile_idx % tiles_x;
        const std::size_t ty = tile_idx / tiles_x;
        const std::size_t x0 = tx * tile_size;
        const std::size_t y0 = y_begin + ty * tile_size;
        const std::size_t x1 = std::min(x0 + tile_size, width);
        const std::size_t y1 = std::min(y0 + tile_size, y_end);
        return {x0, y0, x1, y1};
    }
};

/// Host-agnostic execution topology supporting single-core, multicore, and distributed (Slurm/MPI) nodes.
struct ExecutionTopology {
    std::size_t num_threads{1};
    std::size_t tile_size{32};
    std::size_t node_rank{0};
    std::size_t node_count{1};

    [[nodiscard]] RowSlice row_slice_for(std::size_t full_height) const noexcept {
        if (node_count <= 1) {
            return {0, full_height};
        }
        const std::size_t base = full_height / node_count;
        const std::size_t rem = full_height % node_count;
        const std::size_t y_begin = node_rank * base + std::min(node_rank, rem);
        const std::size_t rows = base + (node_rank < rem ? 1 : 0);
        return {y_begin, y_begin + rows};
    }

    [[nodiscard]] static ExecutionTopology detect_host(std::size_t default_tile = 32) noexcept {
        ExecutionTopology topo{};
        topo.tile_size = default_tile;

        auto read_env_size = [](const char* name) -> std::size_t {
            if (const char* val = std::getenv(name); val != nullptr && *val != '\0') {
                const long parsed = std::strtol(val, nullptr, 10);
                if (parsed > 0) return static_cast<std::size_t>(parsed);
            }
            return 0;
        };

        const std::size_t slurm_cpus = read_env_size("SLURM_CPUS_PER_TASK");
        const std::size_t hw_threads = std::max<std::size_t>(1, std::thread::hardware_concurrency());
        topo.num_threads = slurm_cpus > 0 ? slurm_cpus : hw_threads;

        if (const char* ntasks = std::getenv("SLURM_NTASKS"); ntasks != nullptr) {
            const long parsed_n = std::strtol(ntasks, nullptr, 10);
            if (parsed_n > 1) {
                topo.node_count = static_cast<std::size_t>(parsed_n);
                if (const char* procid = std::getenv("SLURM_PROCID"); procid != nullptr) {
                    const long parsed_r = std::strtol(procid, nullptr, 10);
                    if (parsed_r >= 0) topo.node_rank = static_cast<std::size_t>(parsed_r);
                }
            }
        }
        return topo;
    }
};

}  // namespace rt::scheduling
