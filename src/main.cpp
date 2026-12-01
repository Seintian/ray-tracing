#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "rt/renderer/pipeline.hpp"
#include "rt/scene/camera.hpp"
#include "rt/scene/scene.hpp"

namespace {

struct CliOptions {
  std::string mode{"benchmark"}; // render | verify | benchmark
  std::string strategy{"dynamic_tiles"};
  std::size_t width{3840};
  std::size_t height{2400};
  std::size_t spp{4};
  std::size_t bounces{3};
  std::size_t threads{0}; // 0 = auto-detect
  std::size_t tile_size{32};
  std::size_t repeats{1};
  std::vector<std::size_t> thread_list;
  std::vector<std::size_t> tile_list{16, 32, 64, 128};
  std::string output_ppm;
  std::string csv_path;
  std::string thread_csv_path;
  bool print_threads{false};
};

std::size_t parse_size(std::string_view token, const char *context) {
  if (token.empty() || token.front() == '-' || token.front() == '+') {
    throw std::invalid_argument(
        std::string("Invalid non-negative integer for ") + context + ": '" +
        std::string(token) + "'");
  }
  std::size_t value = 0;
  const auto [ptr, ec] =
      std::from_chars(token.data(), token.data() + token.size(), value);
  if (ec != std::errc{} || ptr != token.data() + token.size()) {
    throw std::invalid_argument(
        std::string("Invalid non-negative integer for ") + context + ": '" +
        std::string(token) + "'");
  }
  return value;
}

std::vector<std::size_t> parse_csv_sizes(std::string_view s,
                                         const char *context) {
  std::vector<std::size_t> result;
  std::size_t start = 0;
  while (start < s.size()) {
    const auto comma = s.find(',', start);
    const auto token = (comma == std::string_view::npos)
                           ? s.substr(start)
                           : s.substr(start, comma - start);
    if (!token.empty()) {
      const std::size_t v = parse_size(token, context);
      if (v == 0) {
        throw std::invalid_argument(std::string(context) +
                                    " entries must be >= 1");
      }
      result.push_back(v);
    }
    if (comma == std::string_view::npos)
      break;
    start = comma + 1;
  }
  if (result.empty()) {
    throw std::invalid_argument(std::string(context) +
                                " must contain at least one value");
  }
  return result;
}

void print_usage(const char *prog) {
  std::cout
      << "Usage: " << prog << " [options]\n"
      << "Options:\n"
      << "  --mode <render|verify|benchmark>   Execution mode (default: "
         "benchmark)\n"
      << "  --strategy <name>                  single | static_cyclic_pixels "
         "(pixels) |\n"
      << "                                     static_cyclic_tiles "
         "(static_tiles) | dynamic_tiles (dynamic)\n"
      << "  --width <N>                        Image width, >= 1 (default: "
         "3840)\n"
      << "  --height <N>                       Image height, >= 1 (default: "
         "2400)\n"
      << "  --spp <N>                          Samples per pixel, 1..4 "
         "(default: 4)\n"
      << "  --bounces <N>                      Max reflection bounces "
         "(default: 3)\n"
      << "  --threads <N>                      Thread count for render/verify "
         "mode (default: auto)\n"
      << "  --tile-size <N>                    Tile edge length, >= 1 "
         "(default: 32)\n"
      << "  --thread-list <a,b,c>              Thread counts for benchmark "
         "mode\n"
      << "  --tile-list <a,b,c>                Tile sizes for benchmark mode "
         "(default: 16,32,64,128)\n"
      << "  --repeats <N>                      Timed repetitions per config, "
         "taking median (default: 1)\n"
      << "  --output <file.ppm>                Save rendered PPM image "
         "(single-node only)\n"
      << "  --csv <file.csv>                   Export benchmark summary to "
         "CSV\n"
      << "  --thread-csv <file.csv>            Export per-thread stats to CSV\n"
      << "  --print-threads                    Print per-thread timings to "
         "stdout\n"
      << "  -h, --help                         Show this help\n";
}

CliOptions parse_args(int argc, char **argv) {
  CliOptions opt{};
  for (int i = 1; i < argc; ++i) {
    const std::string_view arg = argv[i];
    auto next = [&](const char *flag) -> std::string_view {
      if (i + 1 >= argc) {
        throw std::invalid_argument(std::string("Missing value for ") + flag);
      }
      return argv[++i];
    };

    if (arg == "-h" || arg == "--help") {
      print_usage(argv[0]);
      std::exit(0);
    } else if (arg == "--mode") {
      opt.mode = std::string(next("--mode"));
    } else if (arg == "--strategy") {
      opt.strategy = std::string(next("--strategy"));
    } else if (arg == "--width") {
      opt.width = parse_size(next("--width"), "--width");
    } else if (arg == "--height") {
      opt.height = parse_size(next("--height"), "--height");
    } else if (arg == "--spp") {
      opt.spp = parse_size(next("--spp"), "--spp");
    } else if (arg == "--bounces") {
      opt.bounces = parse_size(next("--bounces"), "--bounces");
    } else if (arg == "--threads") {
      opt.threads = parse_size(next("--threads"), "--threads");
    } else if (arg == "--tile-size") {
      opt.tile_size = parse_size(next("--tile-size"), "--tile-size");
    } else if (arg == "--repeats") {
      opt.repeats = parse_size(next("--repeats"), "--repeats");
    } else if (arg == "--thread-list") {
      opt.thread_list = parse_csv_sizes(next("--thread-list"), "--thread-list");
    } else if (arg == "--tile-list") {
      opt.tile_list = parse_csv_sizes(next("--tile-list"), "--tile-list");
    } else if (arg == "--output") {
      opt.output_ppm = std::string(next("--output"));
    } else if (arg == "--csv") {
      opt.csv_path = std::string(next("--csv"));
    } else if (arg == "--thread-csv") {
      opt.thread_csv_path = std::string(next("--thread-csv"));
    } else if (arg == "--print-threads") {
      opt.print_threads = true;
    } else {
      throw std::invalid_argument("Unknown option: " + std::string(arg));
    }
  }

  if (opt.width == 0 || opt.height == 0) {
    throw std::invalid_argument("--width and --height must be >= 1");
  }
  if (opt.spp == 0 || opt.spp > rt::scene::Camera::kSampleOffsets.size()) {
    throw std::invalid_argument(
        "--spp must be in range 1.." +
        std::to_string(rt::scene::Camera::kSampleOffsets.size()));
  }
  if (opt.tile_size == 0) {
    throw std::invalid_argument("--tile-size must be >= 1");
  }
  if (opt.repeats == 0) {
    throw std::invalid_argument("--repeats must be >= 1");
  }
  return opt;
}

std::string hex_hash(std::uint64_t h) {
  std::ostringstream oss;
  oss << "0x" << std::hex << std::setw(16) << std::setfill('0') << h;
  return oss.str();
}

void print_thread_details(const rt::core::RenderMetrics &m) {
  std::cout << "  Per-thread breakdown [" << m.strategy_name
            << ", T=" << m.num_threads
            << (m.tile_size > 0 ? (", tile=" + std::to_string(m.tile_size))
                                : "")
            << "]:\n";
  for (const auto &ts : m.thread_stats) {
    std::cout << "    tid=" << std::setw(2) << ts.thread_id
              << "  time=" << std::fixed << std::setprecision(2) << std::setw(9)
              << ts.elapsed_ms << " ms"
              << "  pixels=" << std::setw(9) << ts.pixels_rendered
              << "  tasks=" << std::setw(8) << ts.tasks_claimed << '\n';
  }
}

rt::core::RenderMetrics
run_median_verified(const rt::scene::Scene &scene,
                    const rt::scene::Camera &camera,
                    const rt::renderer::RenderConfig &cfg,
                    const rt::scheduling::ExecutionTopology &topo,
                    std::string_view strategy_name, std::size_t repeats,
                    const rt::core::Image *baseline, bool &exact_match_out) {
  std::vector<rt::core::RenderMetrics> runs;
  runs.reserve(repeats);
  exact_match_out = true;

  for (std::size_t r = 0; r < repeats; ++r) {
    auto rendered =
        rt::renderer::RenderPipeline<rt::renderer::UnconfiguredState>::create()
            .configure(scene, camera, cfg, topo,
                       rt::scheduling::make_strategy(strategy_name))
            .execute();
    if (baseline != nullptr) {
      auto verified = std::move(rendered).verify_against(*baseline);
      if (!verified.verification().exact_match) {
        exact_match_out = false;
      }
      runs.push_back(verified.metrics());
    } else {
      runs.push_back(rendered.metrics());
    }
  }

  std::ranges::sort(runs, [](const auto &a, const auto &b) {
    return a.wall_time_ms < b.wall_time_ms;
  });
  return runs[runs.size() / 2];
}

} // namespace

int main(int argc, char **argv) {
  try {
    const CliOptions opt = parse_args(argc, argv);

    rt::renderer::RenderConfig render_cfg{};
    render_cfg.width = opt.width;
    render_cfg.height = opt.height;
    render_cfg.samples_per_pixel = opt.spp;
    render_cfg.max_reflection_bounces = opt.bounces;

    rt::scene::CameraConfig cam_cfg{};
    cam_cfg.image_width = opt.width;
    cam_cfg.image_height = opt.height;

    const rt::scene::Scene scene =
        rt::scene::SceneBuilder::build_default_showcase();
    const rt::scene::Camera camera(cam_cfg);
    auto detected_topo =
        rt::scheduling::ExecutionTopology::detect_host(opt.tile_size);

    if (opt.mode == "render") {
      auto topo = detected_topo;
      if (opt.threads > 0)
        topo.num_threads = opt.threads;
      topo.tile_size = opt.tile_size;

      auto rendered =
          rt::renderer::RenderPipeline<
              rt::renderer::UnconfiguredState>::create()
              .configure(scene, camera, render_cfg, topo,
                         rt::scheduling::make_strategy(opt.strategy))
              .execute();

      const auto &m = rendered.metrics();
      std::cout << "Rendered " << m.width << "x" << m.height << " ("
                << render_cfg.samples_per_pixel << " spp, "
                << render_cfg.max_reflection_bounces << " bounces)\n"
                << "Strategy: " << m.strategy_name
                << " | Threads: " << m.num_threads << " | Tile: " << m.tile_size
                << " | Wall: " << std::fixed << std::setprecision(2)
                << m.wall_time_ms << " ms"
                << " | Hash: " << hex_hash(m.image_hash) << '\n';

      if (opt.print_threads) {
        print_thread_details(m);
      }
      if (!opt.output_ppm.empty()) {
        if (topo.node_count > 1) {
          throw std::invalid_argument(
              "--output is only supported in single-node mode (SLURM_NTASKS=1) "
              "to prevent multi-rank file overwrite races");
        }
        rendered.image().write_ppm(opt.output_ppm);
        std::cout << "Saved image to " << opt.output_ppm << '\n';
      }
      return 0;
    }

    if (opt.mode == "verify") {
      auto topo = detected_topo;
      if (opt.threads > 0)
        topo.num_threads = opt.threads;
      topo.tile_size = opt.tile_size;

      auto base_pipe = rt::renderer::RenderPipeline<
                           rt::renderer::UnconfiguredState>::create()
                           .configure(scene, camera, render_cfg, topo,
                                      rt::scheduling::make_strategy("single"))
                           .execute();
      const auto base_metrics = base_pipe.metrics();
      const rt::core::Image baseline = std::move(base_pipe).take_image();

      std::cout << "Baseline [single]: " << std::fixed << std::setprecision(2)
                << base_metrics.wall_time_ms
                << " ms | Hash: " << hex_hash(base_metrics.image_hash) << '\n';

      if (!opt.output_ppm.empty()) {
        if (topo.node_count > 1) {
          throw std::invalid_argument(
              "--output is only supported in single-node mode (SLURM_NTASKS=1) "
              "to prevent multi-rank file overwrite races");
        }
        baseline.write_ppm(opt.output_ppm);
        std::cout << "Saved baseline image to " << opt.output_ppm << '\n';
      }

      bool all_ok = true;
      for (std::string_view strat :
           {"static_cyclic_pixels", "static_cyclic_tiles", "dynamic_tiles"}) {
        auto verified = rt::renderer::RenderPipeline<
                            rt::renderer::UnconfiguredState>::create()
                            .configure(scene, camera, render_cfg, topo,
                                       rt::scheduling::make_strategy(strat))
                            .execute()
                            .verify_against(baseline);

        const auto &m = verified.metrics();
        const auto &diff = verified.verification();
        all_ok = all_ok && diff.exact_match;

        std::cout << "Verify [" << std::left << std::setw(20) << m.strategy_name
                  << std::right << "] T=" << m.num_threads
                  << " tile=" << std::setw(3) << m.tile_size
                  << " | Wall=" << std::setw(8) << std::fixed
                  << std::setprecision(2) << m.wall_time_ms << " ms"
                  << " | Speedup=" << std::setw(5)
                  << m.speedup(base_metrics.wall_time_ms) << "x"
                  << " | Hash=" << hex_hash(m.image_hash)
                  << " | Match=" << (diff.exact_match ? "EXACT" : "MISMATCH")
                  << '\n';
        if (!diff.exact_match) {
          std::cerr << "  ERROR: " << diff.mismatch_count
                    << " mismatched pixels, max diff=" << diff.max_channel_diff
                    << " at (" << diff.first_mismatch_x << ", "
                    << diff.first_mismatch_y << ")\n";
        }
      }
      return all_ok ? 0 : 1;
    }

    if (opt.mode == "benchmark") {
      std::vector<std::size_t> thread_counts = opt.thread_list;
      if (thread_counts.empty()) {
        const std::size_t hw = detected_topo.num_threads;
        for (std::size_t t = 2; t <= hw; t *= 2) {
          thread_counts.push_back(t);
        }
        if (thread_counts.empty() || thread_counts.back() != hw) {
          thread_counts.push_back(hw);
        }
      }

      std::cout << "=== Ray Tracing Scheduling Benchmark ===\n"
                << "Resolution : " << render_cfg.width << "x"
                << render_cfg.height << " ("
                << (render_cfg.width * render_cfg.height) << " pixels)\n"
                << "Sampling   : " << render_cfg.samples_per_pixel
                << " spp (2x2 stratified), "
                << render_cfg.max_reflection_bounces << " reflection bounces\n"
                << "Host HW    : " << detected_topo.num_threads
                << " detected threads"
                << " (node " << detected_topo.node_rank << "/"
                << detected_topo.node_count << ")\n"
                << "Repeats    : " << opt.repeats << " (median)\n\n";

      // 1. Single-threaded baseline
      auto base_topo = detected_topo;
      base_topo.num_threads = 1;
      base_topo.tile_size = 0;

      std::vector<rt::core::RenderMetrics> base_runs;
      base_runs.reserve(opt.repeats);
      rt::core::Image baseline;
      for (std::size_t r = 0; r < opt.repeats; ++r) {
        auto base_pipe = rt::renderer::RenderPipeline<
                             rt::renderer::UnconfiguredState>::create()
                             .configure(scene, camera, render_cfg, base_topo,
                                        rt::scheduling::make_strategy("single"))
                             .execute();
        base_runs.push_back(base_pipe.metrics());
        if (r == 0) {
          baseline = std::move(base_pipe).take_image();
        }
      }
      std::ranges::sort(base_runs, [](const auto &a, const auto &b) {
        return a.wall_time_ms < b.wall_time_ms;
      });
      const rt::core::RenderMetrics base_metrics =
          base_runs[base_runs.size() / 2];

      if (!opt.output_ppm.empty()) {
        if (detected_topo.node_count > 1) {
          throw std::invalid_argument(
              "--output is only supported in single-node mode (SLURM_NTASKS=1) "
              "to prevent multi-rank file overwrite races");
        }
        baseline.write_ppm(opt.output_ppm);
        std::cout << "Saved " << render_cfg.width << "x" << render_cfg.height
                  << " baseline image to " << opt.output_ppm << "\n\n";
      }

      const double baseline_ms = base_metrics.wall_time_ms;

      std::ofstream csv_out;
      if (!opt.csv_path.empty()) {
        if (std::filesystem::path(opt.csv_path).has_parent_path()) {
          std::filesystem::create_directories(
              std::filesystem::path(opt.csv_path).parent_path());
        }
        csv_out.open(opt.csv_path);
        if (!csv_out) {
          throw std::runtime_error("Failed to open CSV output file: " +
                                   opt.csv_path);
        }
        csv_out << "strategy,threads,tile_size,wall_ms,speedup,efficiency,min_"
                   "thread_ms,avg_thread_ms,max_thread_ms,imbalance_ratio,"
                   "exact_match,hash\n";
      }

      std::ofstream tcsv_out;
      if (!opt.thread_csv_path.empty()) {
        if (std::filesystem::path(opt.thread_csv_path).has_parent_path()) {
          std::filesystem::create_directories(
              std::filesystem::path(opt.thread_csv_path).parent_path());
        }
        tcsv_out.open(opt.thread_csv_path);
        if (!tcsv_out) {
          throw std::runtime_error("Failed to open thread CSV output file: " +
                                   opt.thread_csv_path);
        }
        tcsv_out << "strategy,threads,tile_size,thread_id,elapsed_ms,pixels_"
                    "rendered,tasks_claimed\n";
      }

      auto emit_row = [&](const rt::core::RenderMetrics &m, bool exact) {
        const double sp = m.speedup(baseline_ms);
        const double eff = m.efficiency(baseline_ms);
        std::cout << "| " << std::left << std::setw(21) << m.strategy_name
                  << std::right << " | " << std::setw(7) << m.num_threads
                  << " | " << std::setw(4)
                  << (m.tile_size == 0 ? "-" : std::to_string(m.tile_size))
                  << " | " << std::fixed << std::setprecision(2)
                  << std::setw(10) << m.wall_time_ms << " | " << std::setw(7)
                  << sp << "x"
                  << " | " << std::setw(6) << (eff * 100.0) << "%"
                  << " | " << std::setw(9) << m.min_thread_ms() << " | "
                  << std::setw(9) << m.avg_thread_ms() << " | " << std::setw(9)
                  << m.max_thread_ms() << " | " << std::setw(6)
                  << m.load_imbalance_ratio() << " | "
                  << (exact ? "OK   " : "FAIL ") << " |\n";

        if (csv_out) {
          csv_out << m.strategy_name << ',' << m.num_threads << ','
                  << m.tile_size << ',' << std::fixed << std::setprecision(3)
                  << m.wall_time_ms << ',' << sp << ',' << eff << ','
                  << m.min_thread_ms() << ',' << m.avg_thread_ms() << ','
                  << m.max_thread_ms() << ',' << m.load_imbalance_ratio() << ','
                  << (exact ? 1 : 0) << ',' << hex_hash(m.image_hash) << '\n';
        }
        if (tcsv_out) {
          for (const auto &ts : m.thread_stats) {
            tcsv_out << m.strategy_name << ',' << m.num_threads << ','
                     << m.tile_size << ',' << ts.thread_id << ',' << std::fixed
                     << std::setprecision(3) << ts.elapsed_ms << ','
                     << ts.pixels_rendered << ',' << ts.tasks_claimed << '\n';
          }
        }
        if (opt.print_threads) {
          print_thread_details(m);
        }
      };

      std::cout << "| Strategy              | Threads | Tile |    Wall ms |  "
                   "Speedup |    Eff. | MinThr ms | AvgThr ms | MaxThr ms | "
                   "Imbal. | Match |\n"
                << "|-----------------------|---------|------|------------|----"
                   "------|---------|-----------|-----------|-----------|------"
                   "--|-------|\n";

      emit_row(base_metrics, true);

      bool all_matched = true;
      for (const std::size_t tc : thread_counts) {
        auto topo = detected_topo;
        topo.num_threads = tc;

        // Strategy 1: static_cyclic_pixels
        {
          topo.tile_size = 0;
          bool exact = true;
          auto m = run_median_verified(scene, camera, render_cfg, topo,
                                       "static_cyclic_pixels", opt.repeats,
                                       &baseline, exact);
          all_matched = all_matched && exact;
          emit_row(m, exact);
        }

        // Strategy 2 & 3 across all tile sizes
        for (const std::size_t ts : opt.tile_list) {
          topo.tile_size = ts;
          for (std::string_view strat :
               {"static_cyclic_tiles", "dynamic_tiles"}) {
            bool exact = true;
            auto m = run_median_verified(scene, camera, render_cfg, topo, strat,
                                         opt.repeats, &baseline, exact);
            all_matched = all_matched && exact;
            emit_row(m, exact);
          }
        }
      }

      std::cout << "\nImage Equivalence Verification: "
                << (all_matched ? "ALL STRATEGIES MATCH BASELINE BIT-FOR-BIT"
                                : "MISMATCH DETECTED")
                << " (baseline hash " << hex_hash(base_metrics.image_hash)
                << ")\n";
      return all_matched ? 0 : 1;
    }

    throw std::invalid_argument("Unknown mode: " + opt.mode);
  } catch (const std::exception &ex) {
    std::cerr << "Error: " << ex.what() << '\n';
    return 1;
  }
}
