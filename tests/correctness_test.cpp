#include <iostream>
#include <stdexcept>
#include <string_view>

#include "rt/renderer/pipeline.hpp"
#include "rt/scene/camera.hpp"
#include "rt/scene/scene.hpp"

namespace {

bool test_topology_slicing() {
  rt::scheduling::ExecutionTopology topo{};
  topo.node_count = 3;
  std::size_t covered = 0;
  std::size_t prev_end = 0;
  for (std::size_t r = 0; r < topo.node_count; ++r) {
    topo.node_rank = r;
    const auto slice = topo.row_slice_for(200);
    if (slice.y_begin != prev_end || slice.y_end <= slice.y_begin) {
      std::cerr << "FAIL: non-contiguous RowSlice for rank " << r << '\n';
      return false;
    }
    covered += slice.height();
    prev_end = slice.y_end;
  }
  if (covered != 200 || prev_end != 200) {
    std::cerr << "FAIL: RowSlice coverage mismatch (" << covered
              << " != 200)\n";
    return false;
  }

  // Out-of-bounds rank must throw instead of overflowing image memory
  topo.node_rank = 3;
  bool threw = false;
  try {
    (void)topo.row_slice_for(200);
  } catch (const std::out_of_range &) {
    threw = true;
  }
  if (!threw) {
    std::cerr
        << "FAIL: expected std::out_of_range for node_rank >= node_count\n";
    return false;
  }
  return true;
}

bool test_error_paths_and_aliases() {
  // Strategy aliases
  if (rt::scheduling::make_strategy("pixels")->name() !=
          "static_cyclic_pixels" ||
      rt::scheduling::make_strategy("static_tiles")->name() !=
          "static_cyclic_tiles" ||
      rt::scheduling::make_strategy("dynamic")->name() != "dynamic_tiles") {
    std::cerr << "FAIL: strategy alias resolution\n";
    return false;
  }

  bool unknown_threw = false;
  try {
    (void)rt::scheduling::make_strategy("nonexistent");
  } catch (const std::invalid_argument &) {
    unknown_threw = true;
  }
  if (!unknown_threw) {
    std::cerr << "FAIL: expected std::invalid_argument for unknown strategy\n";
    return false;
  }

  bool cam_threw = false;
  try {
    rt::scene::CameraConfig bad_cam{};
    bad_cam.image_width = 0;
    rt::scene::Camera c(bad_cam);
    (void)c;
  } catch (const std::invalid_argument &) {
    cam_threw = true;
  }
  if (!cam_threw) {
    std::cerr << "FAIL: expected std::invalid_argument for zero-width camera\n";
    return false;
  }

  bool mat_threw = false;
  try {
    rt::scene::Scene s;
    s.add_sphere({0.0, 0.0, 0.0}, 1.0, 42);
  } catch (const std::out_of_range &) {
    mat_threw = true;
  }
  if (!mat_threw) {
    std::cerr
        << "FAIL: expected std::out_of_range for invalid material_index\n";
    return false;
  }

  // Image::compare mismatch detection + fnv1a_hash_rows consistency
  rt::core::Image img_a(4, 4);
  rt::core::Image img_b(4, 4);
  img_b.set_pixel(2, 3, rt::core::PixelRGB{.r = 10, .g = 20, .b = 30});
  const auto diff = img_a.compare(img_b);
  if (diff.exact_match || diff.mismatch_count != 1 ||
      diff.max_channel_diff != 30 || diff.first_mismatch_x != 2 ||
      diff.first_mismatch_y != 3) {
    std::cerr << "FAIL: Image::compare mismatch diagnostics\n";
    return false;
  }
  if (img_b.fnv1a_hash() != img_b.fnv1a_hash_rows(0, img_b.height())) {
    std::cerr << "FAIL: fnv1a_hash_rows full-image mismatch\n";
    return false;
  }
  return true;
}

} // namespace

int main() try {
  if (!test_topology_slicing() || !test_error_paths_and_aliases()) {
    return 1;
  }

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

  auto base_pipe =
      rt::renderer::RenderPipeline<rt::renderer::UnconfiguredState>::create()
          .configure(scene, camera, cfg, base_topo,
                     rt::scheduling::make_strategy("single"))
          .execute();
  const auto base_hash = base_pipe.metrics().image_hash;
  const auto baseline = std::move(base_pipe).take_image();

  // Test multiple thread counts and non-divisible tile sizes (e.g., 17, 32, 64)
  for (std::size_t threads :
       {std::size_t{1}, std::size_t{2}, std::size_t{4}, std::size_t{7}}) {
    for (std::size_t tile :
         {std::size_t{16}, std::size_t{17}, std::size_t{32}, std::size_t{64}}) {
      rt::scheduling::ExecutionTopology topo{};
      topo.num_threads = threads;
      topo.tile_size = tile;

      for (std::string_view strat :
           {"static_cyclic_pixels", "static_cyclic_tiles", "dynamic_tiles"}) {
        auto verified = rt::renderer::RenderPipeline<
                            rt::renderer::UnconfiguredState>::create()
                            .configure(scene, camera, cfg, topo,
                                       rt::scheduling::make_strategy(strat))
                            .execute()
                            .verify_against(baseline);

        if (!verified.verification().exact_match ||
            verified.metrics().image_hash != base_hash) {
          std::cerr << "FAIL: " << strat << " T=" << threads << " tile=" << tile
                    << '\n';
          return 1;
        }
      }
    }
  }

  std::cout << "ALL CORRECTNESS TESTS PASSED (hash=0x" << std::hex << base_hash
            << std::dec << ")\n";
  return 0;
} catch (const std::exception &ex) {
  std::cerr << "UNHANDLED EXCEPTION: " << ex.what() << '\n';
  return 1;
}
