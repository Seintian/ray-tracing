#pragma once

#include <chrono>
#include <string_view>

#include "rt/scheduling/strategy.hpp"

namespace rt::scheduling {

/// Baseline sequential (single-threaded) renderer.
class SingleThreadedStrategy final : public ISchedulingStrategy {
public:
  [[nodiscard]] std::string_view name() const noexcept override {
    return "single";
  }
  [[nodiscard]] bool uses_tiles() const noexcept override { return false; }

  [[nodiscard]] core::RenderMetrics
  render(const renderer::WhittedRayTracer &tracer, core::Image &image,
         const ExecutionTopology &topo) const override {
    using Clock = std::chrono::steady_clock;
    const std::size_t width = image.width();
    const RowSlice slice = topo.row_slice_for(image.height());

    const auto t0 = Clock::now();
    std::size_t rendered = 0;
    for (std::size_t y = slice.y_begin; y < slice.y_end; ++y) {
      for (std::size_t x = 0; x < width; ++x) {
        image.set_pixel(x, y, tracer.render_pixel(x, y));
        ++rendered;
      }
    }
    const auto t1 = Clock::now();
    const double ms =
        std::chrono::duration<double, std::milli>(t1 - t0).count();

    core::RenderMetrics metrics{};
    metrics.strategy_name = std::string(name());
    metrics.num_threads = 1;
    metrics.tile_size = 0;
    metrics.width = width;
    metrics.height = slice.height();
    metrics.wall_time_ms = ms;
    metrics.image_hash = image.fnv1a_hash_rows(slice.y_begin, slice.y_end);
    metrics.thread_stats.push_back(
        core::PerThreadStats{.thread_id = 0,
                             .elapsed_ms = ms,
                             .pixels_rendered = rendered,
                             .tasks_claimed = rendered});
    return metrics;
  }
};

static_assert(SchedulingConcept<SingleThreadedStrategy>);

} // namespace rt::scheduling
