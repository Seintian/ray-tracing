#pragma once

#include <concepts>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "rt/core/image.hpp"
#include "rt/core/metrics.hpp"
#include "rt/renderer/integrator.hpp"
#include "rt/scheduling/execution_policy.hpp"

namespace rt::scheduling {

/// Compile-time C++20 Concept for scheduling strategies.
template <typename S>
concept SchedulingConcept =
    requires(const S& strat,
             const renderer::WhittedRayTracer& tracer,
             core::Image& image,
             const ExecutionTopology& topo) {
        { strat.name() } -> std::convertible_to<std::string_view>;
        { strat.uses_tiles() } -> std::convertible_to<bool>;
        { strat.render(tracer, image, topo) } -> std::same_as<core::RenderMetrics>;
    };

/// Runtime polymorphic Strategy Pattern interface.
class ISchedulingStrategy {
public:
    virtual ~ISchedulingStrategy() = default;

    [[nodiscard]] virtual std::string_view name() const noexcept = 0;
    [[nodiscard]] virtual bool uses_tiles() const noexcept = 0;
    [[nodiscard]] virtual core::RenderMetrics render(
        const renderer::WhittedRayTracer& tracer,
        core::Image& image,
        const ExecutionTopology& topo) const = 0;
};

}  // namespace rt::scheduling
