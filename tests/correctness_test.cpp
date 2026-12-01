#include <cassert>
#include <iostream>
#include <string_view>

#include "rt/renderer/pipeline.hpp"
#include "rt/scene/camera.hpp"
#include "rt/scene/scene.hpp"

int main() {
    rt::renderer::RenderConfig cfg{};
    cfg.width = 320;
    cfg.height = 200;
    cfg.samples_per_pixel = 4;
    cfg.max_reflection_bounces = 3;

    rt::scene::CameraConfig cam_cfg{};
    cam_cfg.image_width = cfg.width;
    cam_cfg.image_height = cfg.height;

    const auto scene = rt::scene::SceneBuilder::build_default_showcase();
    const rt::scene::Camera camera(cam_cfg);

    rt::scheduling::ExecutionTopology base_topo{};
    base_topo.num_threads = 1;

    auto base_pipe = rt::renderer::RenderPipeline<rt::renderer::UnconfiguredState>::create()
                         .configure(scene, camera, cfg, base_topo,
                                    rt::scheduling::make_strategy("single"))
                         .execute();
    const auto base_hash = base_pipe.metrics().image_hash;
    const auto baseline = std::move(base_pipe).take_image();

    // Test multiple thread counts and non-divisible tile sizes (e.g., 17, 32, 64)
    for (std::size_t threads : {1UL, 2UL, 4UL, 7UL}) {
        for (std::size_t tile : {16UL, 17UL, 32UL, 64UL}) {
            rt::scheduling::ExecutionTopology topo{};
            topo.num_threads = threads;
            topo.tile_size = tile;

            for (std::string_view strat :
                 {"static_cyclic_pixels", "static_cyclic_tiles", "dynamic_tiles"}) {
                auto verified =
                    rt::renderer::RenderPipeline<rt::renderer::UnconfiguredState>::create()
                        .configure(scene, camera, cfg, topo, rt::scheduling::make_strategy(strat))
                        .execute()
                        .verify_against(baseline);

                if (!verified.verification().exact_match ||
                    verified.metrics().image_hash != base_hash) {
                    std::cerr << "FAIL: " << strat << " T=" << threads << " tile=" << tile << '\n';
                    return 1;
                }
            }
        }
    }

    std::cout << "ALL CORRECTNESS TESTS PASSED (hash=0x" << std::hex << base_hash << std::dec << ")\n";
    return 0;
}
