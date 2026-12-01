#pragma once

#include <string_view>
#include <utility>

#include "rt/scheduling/farm.hpp"
#include "rt/scheduling/strategy.hpp"

namespace rt::scheduling {

/// Strategy 2: Static cyclic tiles.
/// Divides the image into square tiles and assigns tile indices to threads
/// in a fixed, round-robin pattern: `tid, tid + P, tid + 2P, ...`
class StaticCyclicTilesStrategy final : public ISchedulingStrategy {
public:
    [[nodiscard]] std::string_view name() const noexcept override { return "static_cyclic_tiles"; }
    [[nodiscard]] bool uses_tiles() const noexcept override { return true; }

    [[nodiscard]] core::RenderMetrics render(
        const renderer::WhittedRayTracer& tracer,
        core::Image& image,
        const ExecutionTopology& topo) const override {
        const std::size_t width = image.width();
        const RowSlice slice = topo.row_slice_for(image.height());
        const TileGrid grid(width, slice, topo.tile_size);
        const std::size_t total_tiles = grid.total_tiles();

        auto [wall_ms, thread_stats] = TaskFarm::run_static(
            topo.num_threads,
            [&](std::size_t tid, std::size_t num_threads) -> std::pair<std::size_t, std::size_t> {
                std::size_t pixels = 0;
                std::size_t tiles = 0;
                for (std::size_t t = tid; t < total_tiles; t += num_threads) {
                    const TileRect rect = grid.tile_rect(t);
                    for (std::size_t y = rect.y0; y < rect.y1; ++y) {
                        for (std::size_t x = rect.x0; x < rect.x1; ++x) {
                            image.set_pixel(x, y, tracer.render_pixel(x, y));
                        }
                    }
                    pixels += rect.pixel_count();
                    ++tiles;
                }
                return {pixels, tiles};
            });

        core::RenderMetrics metrics{};
        metrics.strategy_name = std::string(name());
        metrics.num_threads = std::max<std::size_t>(1, topo.num_threads);
        metrics.tile_size = grid.tile_size;
        metrics.width = width;
        metrics.height = slice.height();
        metrics.wall_time_ms = wall_ms;
        metrics.image_hash = image.fnv1a_hash();
        metrics.thread_stats = std::move(thread_stats);
        return metrics;
    }
};

static_assert(SchedulingConcept<StaticCyclicTilesStrategy>);

}  // namespace rt::scheduling
