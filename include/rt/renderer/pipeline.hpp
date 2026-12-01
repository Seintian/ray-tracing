#pragma once

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "rt/core/image.hpp"
#include "rt/core/metrics.hpp"
#include "rt/renderer/integrator.hpp"
#include "rt/scheduling/dynamic_tiles.hpp"
#include "rt/scheduling/single_threaded.hpp"
#include "rt/scheduling/static_cyclic_pixels.hpp"
#include "rt/scheduling/static_cyclic_tiles.hpp"
#include "rt/scheduling/strategy.hpp"

namespace rt::scheduling {

/// Factory Pattern for creating scheduling strategies by canonical name.
[[nodiscard]] inline std::unique_ptr<ISchedulingStrategy> make_strategy(std::string_view key) {
    if (key == "single") {
        return std::make_unique<SingleThreadedStrategy>();
    }
    if (key == "static_cyclic_pixels" || key == "pixels") {
        return std::make_unique<StaticCyclicPixelsStrategy>();
    }
    if (key == "static_cyclic_tiles" || key == "static_tiles") {
        return std::make_unique<StaticCyclicTilesStrategy>();
    }
    if (key == "dynamic_tiles" || key == "dynamic") {
        return std::make_unique<DynamicTilesStrategy>();
    }
    throw std::invalid_argument("Unknown scheduling strategy: " + std::string(key));
}

}  // namespace rt::scheduling

namespace rt::renderer {

// Type-State tags: invalid pipeline transitions are rejected at compile time.
struct UnconfiguredState {};
struct ConfiguredState {};
struct RenderedState {};
struct VerifiedState {};

struct PipelinePayload {
    const scene::Scene* scene{nullptr};
    const scene::Camera* camera{nullptr};
    RenderConfig config{};
    scheduling::ExecutionTopology topology{};
    std::unique_ptr<scheduling::ISchedulingStrategy> strategy;
    core::Image image;
    core::RenderMetrics metrics{};
    core::ImageDiff diff{};
};

/// Type-State Render Pipeline:
///   UnconfiguredState -> ConfiguredState -> RenderedState -> VerifiedState
/// Move-only transitions (`&&`-qualified) guarantee linear state progression at compile time.
template <typename State>
class RenderPipeline {
public:
    RenderPipeline(const RenderPipeline&) = delete;
    RenderPipeline& operator=(const RenderPipeline&) = delete;
    RenderPipeline(RenderPipeline&&) noexcept = default;
    RenderPipeline& operator=(RenderPipeline&&) noexcept = default;

    template <typename OtherState>
    friend class RenderPipeline;

    static RenderPipeline<UnconfiguredState> create() noexcept
        requires std::same_as<State, UnconfiguredState> {
        return RenderPipeline<UnconfiguredState>(PipelinePayload{});
    }

    [[nodiscard]] RenderPipeline<ConfiguredState> configure(
        const scene::Scene& scene,
        const scene::Camera& camera,
        const RenderConfig& config,
        const scheduling::ExecutionTopology& topology,
        std::unique_ptr<scheduling::ISchedulingStrategy> strategy) &&
        requires std::same_as<State, UnconfiguredState> {
        if (!strategy) {
            throw std::invalid_argument("Scheduling strategy must not be null");
        }
        payload_.scene = &scene;
        payload_.camera = &camera;
        payload_.config = config;
        payload_.topology = topology;
        payload_.strategy = std::move(strategy);
        payload_.image = core::Image(config.width, config.height);
        return RenderPipeline<ConfiguredState>(std::move(payload_));
    }

    [[nodiscard]] RenderPipeline<RenderedState> execute() &&
        requires std::same_as<State, ConfiguredState> {
        WhittedRayTracer tracer(*payload_.scene, *payload_.camera, payload_.config);
        payload_.metrics = payload_.strategy->render(tracer, payload_.image, payload_.topology);
        return RenderPipeline<RenderedState>(std::move(payload_));
    }

    [[nodiscard]] RenderPipeline<VerifiedState> verify_against(const core::Image& baseline) &&
        requires std::same_as<State, RenderedState> {
        payload_.diff = payload_.image.compare(baseline);
        return RenderPipeline<VerifiedState>(std::move(payload_));
    }

    [[nodiscard]] const core::Image& image() const noexcept
        requires(std::same_as<State, RenderedState> || std::same_as<State, VerifiedState>) {
        return payload_.image;
    }

    [[nodiscard]] core::Image take_image() && noexcept
        requires(std::same_as<State, RenderedState> || std::same_as<State, VerifiedState>) {
        return std::move(payload_.image);
    }

    [[nodiscard]] const core::RenderMetrics& metrics() const noexcept
        requires(std::same_as<State, RenderedState> || std::same_as<State, VerifiedState>) {
        return payload_.metrics;
    }

    [[nodiscard]] const core::ImageDiff& verification() const noexcept
        requires std::same_as<State, VerifiedState> {
        return payload_.diff;
    }

private:
    explicit RenderPipeline(PipelinePayload&& payload) noexcept : payload_(std::move(payload)) {}
    PipelinePayload payload_;
};

}  // namespace rt::renderer
