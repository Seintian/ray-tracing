#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <thread>
#include <utility>
#include <vector>

#include "rt/core/metrics.hpp"

namespace rt::scheduling {

/// Farm Parallelism Pattern:
/// Decouples work emission (static partitioning or lock-free dynamic queue),
/// a worker pool (RAII std::jthread), and cache-line-isolated telemetry collection.
class TaskFarm {
public:
    using Clock = std::chrono::steady_clock;

    /// Static-assignment farm: each worker receives its `tid` and `num_threads`,
    /// returning `(pixels_rendered, tasks_claimed)`.
    template <typename WorkerFn>
    [[nodiscard]] static std::pair<double, std::vector<core::PerThreadStats>> run_static(
        std::size_t num_threads, WorkerFn&& worker_fn) {
        const std::size_t n = std::max<std::size_t>(1, num_threads);
        std::vector<core::PerThreadStats> stats(n);

        const auto wall_start = Clock::now();
        {
            std::vector<std::jthread> workers;
            workers.reserve(n);
            for (std::size_t tid = 0; tid < n; ++tid) {
                workers.emplace_back([&, tid]() {
                    const auto t0 = Clock::now();
                    const auto [pixels, tasks] = worker_fn(tid, n);
                    const auto t1 = Clock::now();
                    stats[tid].thread_id = tid;
                    stats[tid].elapsed_ms =
                        std::chrono::duration<double, std::milli>(t1 - t0).count();
                    stats[tid].pixels_rendered = pixels;
                    stats[tid].tasks_claimed = tasks;
                });
            }
        }  // std::jthread RAII join barrier
        const auto wall_end = Clock::now();

        const double wall_ms =
            std::chrono::duration<double, std::milli>(wall_end - wall_start).count();
        return {wall_ms, std::move(stats)};
    }

    /// Dynamic-scheduling farm: workers lock-free claim the next available task index
    /// via a cache-line-isolated atomic counter until all `total_tasks` are completed.
    template <typename TaskFn>
    [[nodiscard]] static std::pair<double, std::vector<core::PerThreadStats>> run_dynamic(
        std::size_t num_threads, std::size_t total_tasks, TaskFn&& task_fn) {
        const std::size_t n = std::max<std::size_t>(1, num_threads);
        std::vector<core::PerThreadStats> stats(n);

        struct alignas(64) AtomicQueueCursor {
            std::atomic<std::size_t> next{0};
        } cursor;

        const auto wall_start = Clock::now();
        {
            std::vector<std::jthread> workers;
            workers.reserve(n);
            for (std::size_t tid = 0; tid < n; ++tid) {
                workers.emplace_back([&, tid]() {
                    const auto t0 = Clock::now();
                    std::size_t local_pixels = 0;
                    std::size_t local_tasks = 0;
                    while (true) {
                        const std::size_t task_idx =
                            cursor.next.fetch_add(1, std::memory_order_relaxed);
                        if (task_idx >= total_tasks) {
                            break;
                        }
                        local_pixels += task_fn(task_idx);
                        ++local_tasks;
                    }
                    const auto t1 = Clock::now();
                    stats[tid].thread_id = tid;
                    stats[tid].elapsed_ms =
                        std::chrono::duration<double, std::milli>(t1 - t0).count();
                    stats[tid].pixels_rendered = local_pixels;
                    stats[tid].tasks_claimed = local_tasks;
                });
            }
        }  // std::jthread RAII join barrier
        const auto wall_end = Clock::now();

        const double wall_ms =
            std::chrono::duration<double, std::milli>(wall_end - wall_start).count();
        return {wall_ms, std::move(stats)};
    }
};

}  // namespace rt::scheduling
