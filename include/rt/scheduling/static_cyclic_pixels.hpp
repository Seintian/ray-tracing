#pragma once

#include <string_view>
#include <utility>

#include "rt/scheduling/farm.hpp"
#include "rt/scheduling/strategy.hpp"

namespace rt::scheduling {

/// Strategy 1: Static cyclic pixels.
/// Assigns individual pixels to threads in a fixed, round-robin pattern:
/// thread `tid` processes linear pixel indices `tid, tid + P, tid + 2P, ...`
class StaticCyclicPixelsStrategy final : public ISchedulingStrategy {
public:
    [[nodiscard]] std::string_view name() const noexcept override { return "static_cyclic_pixels"; }
    [[nodiscard]] bool uses_tiles() const noexcept override { return false; }

    [[nodiscard]] core::RenderMetrics render(
        const renderer::WhittedRayTracer& tracer,
        core::Image& image,
        const ExecutionTopology& topo) const override {
        const std::size_t width = image.width();
        const RowSlice slice = topo.row_slice_for(image.height());
        const std::size_t total_pixels = width * slice.height();
        const std::size_t base_offset = slice.y_begin * width;

        auto [wall_ms, thread_stats] = TaskFarm::run_static(
            topo.num_threads,
            [&](std::size_t tid, std::size_t num_threads) -> std::pair<std::size_t, std::size_t> {
                std::size_t count = 0;
                for (std::size_t idx = tid; idx < total_pixels; idx += num_threads) {
                    const std::size_t x = idx % width;
                    const std::size_t y = slice.y_begin + (idx / width);
                    image.set_pixel_linear(base_offset + idx, tracer.render_pixel(x, y));
                    ++count;
                }
                return {count, count};
            });

        core::RenderMetrics metrics{};
        metrics.strategy_name = std::string(name());
        metrics.num_threads = std::max<std::size_t>(1, topo.num_threads);
        metrics.tile_size = 0;
        metrics.width = width;
        metrics.height = slice.height();
        metrics.wall_time_ms = wall_ms;
        metrics.image_hash = image.fnv1a_hash();
        metrics.thread_stats = std::move(thread_stats);
        return metrics;
    }
};

static_assert(SchedulingConcept<StaticCyclicPixelsStrategy>);

}  // namespace rt::scheduling
