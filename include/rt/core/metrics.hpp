#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

namespace rt::core {

/// Cache-line aligned per-thread telemetry to eliminate false sharing during instrumentation.
struct alignas(64) PerThreadStats {
    std::size_t thread_id{0};
    double elapsed_ms{0.0};
    std::size_t pixels_rendered{0};
    std::size_t tasks_claimed{0};
};

struct RenderMetrics {
    std::string strategy_name;
    std::size_t num_threads{1};
    std::size_t tile_size{0};
    std::size_t width{0};
    std::size_t height{0};
    double wall_time_ms{0.0};
    std::uint64_t image_hash{0};
    std::vector<PerThreadStats> thread_stats;

    [[nodiscard]] double min_thread_ms() const noexcept {
        if (thread_stats.empty()) return 0.0;
        double m = thread_stats.front().elapsed_ms;
        for (const auto& s : thread_stats) m = std::min(m, s.elapsed_ms);
        return m;
    }

    [[nodiscard]] double max_thread_ms() const noexcept {
        if (thread_stats.empty()) return 0.0;
        double m = thread_stats.front().elapsed_ms;
        for (const auto& s : thread_stats) m = std::max(m, s.elapsed_ms);
        return m;
    }

    [[nodiscard]] double avg_thread_ms() const noexcept {
        if (thread_stats.empty()) return 0.0;
        double sum = 0.0;
        for (const auto& s : thread_stats) sum += s.elapsed_ms;
        return sum / static_cast<double>(thread_stats.size());
    }

    /// Load imbalance ratio: max_thread_ms / avg_thread_ms (1.00 = perfect balance)
    [[nodiscard]] double load_imbalance_ratio() const noexcept {
        const double avg = avg_thread_ms();
        return avg > 0.0 ? max_thread_ms() / avg : 1.0;
    }

    [[nodiscard]] double speedup(double baseline_ms) const noexcept {
        return wall_time_ms > 0.0 ? baseline_ms / wall_time_ms : 0.0;
    }

    [[nodiscard]] double efficiency(double baseline_ms) const noexcept {
        return num_threads > 0 ? speedup(baseline_ms) / static_cast<double>(num_threads) : 0.0;
    }
};

}  // namespace rt::core
