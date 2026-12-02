# 01 — Architecture & Software Engineering Design

This document describes the modular architecture, rendering model, concurrency abstractions, and modern C++20/23 design patterns implemented in `ray-tracing/`.

---

## 1. Module Layout (Separation of Concerns)

```text
ray-tracing/
├── CMakeLists.txt
├── README.md
├── docs/                             # Atomic documentation suite
│   ├── 01-architecture-and-design.md
│   ├── 02-testbed-and-environments.md
│   ├── 03-reproducibility-guide.md
│   ├── 04-results-local-laptop.md
│   ├── 05-results-dijkstra-cluster.md
│   └── 06-comparative-analysis.md
├── include/rt/
│   ├── core/                         # Math, rays, framebuffer, verification, telemetry
│   │   ├── vec3.hpp
│   │   ├── ray.hpp
│   │   ├── image.hpp
│   │   └── metrics.hpp
│   ├── scene/                        # Geometry, materials, lighting, camera, builder
│   │   ├── material.hpp
│   │   ├── hit_record.hpp
│   │   ├── primitives.hpp
│   │   ├── light.hpp
│   │   ├── camera.hpp
│   │   └── scene.hpp
│   ├── renderer/                     # Ray integration & compile-time pipeline
│   │   ├── integrator.hpp
│   │   └── pipeline.hpp
│   └── scheduling/                   # Host topology, farm engine, scheduling strategies
│       ├── execution_policy.hpp
│       ├── farm.hpp
│       ├── strategy.hpp
│       ├── single_threaded.hpp
│       ├── static_cyclic_pixels.hpp
│       ├── static_cyclic_tiles.hpp
│       └── dynamic_tiles.hpp
├── src/main.cpp                      # CLI driver (render, verify, benchmark, CSV export)
├── tests/correctness_test.cpp        # 48-config bit-for-bit equivalence test suite
├── scripts/                          # Reproducible benchmark runners
│   ├── run_local_bench.sh
│   └── run_dijkstra_bench.sh
└── results/                          # Archived raw benchmark outputs (CSV & logs)
    ├── local/
    └── dijkstra/
```

The core library (`rt_core`) is a header-only `INTERFACE` target in CMake so the compiler can inline vector math, ray-sphere intersections, and shading across translation units without LTO configuration overhead.

---

## 2. Scene & Rendering Specification

| Parameter | Value | Implementation |
| --- | --- | --- |
| Resolution | `3840 × 2400` (`9,216,000` pixels) | `RenderConfig` (`integrator.hpp`) |
| Camera Sampling | `4` samples/pixel (deterministic 2×2 stratified grid: `(0.25,0.25)`, `(0.75,0.25)`, `(0.25,0.75)`, `(0.75,0.75)`) | `Camera::kSampleOffsets` (`camera.hpp`) |
| Max Reflection Bounces | `3` (1 primary ray + up to 3 specular reflection bounces; iterative loop, zero recursion) | `WhittedRayTracer::trace_ray` (`integrator.hpp`) |
| Lighting & Shadows | Blinn-Phong diffuse + specular + ambient from 2 point lights (warm key + cool fill), hard shadow rays with `ε = 1e-4` bias | `WhittedRayTracer::trace_ray` |
| Geometry | 16 reflective metallic/colored spheres arranged above a reflective checkerboard ground plane (`y = 0`) | `SceneBuilder::build_default_showcase()` (`scene.hpp`) |
| Tone Mapping & Output | sRGB gamma `1/2.2`, clamped 8-bit RGB (`PixelRGB`), binary PPM (`P6`) | `to_srgb_pixel` (`vec3.hpp`), `Image::write_ppm` (`image.hpp`) |

### Deliberate Spatial Workload Heterogeneity

The showcase scene is composed so that:

- The **upper ~30% of the frame** hits open sky directly (0 shadow rays, 0 reflection bounces).
- The **outer ground plane** traces 2 shadow rays per hit plus 1–2 reflections.
- The **central reflective sphere cluster** triggers full 3-bounce inter-sphere reflections with 2 shadow rays per bounce (up to 8 shadow rays + 4 ray segments per sample × 4 spp = 48 ray queries/pixel).

This realistic cost gradient exposes load-imbalance differences between scheduling strategies that a uniform scene would hide.

### Determinism & Bit-for-Bit Verification

Because subpixel offsets are deterministic and every scheduling strategy invokes the exact same `WhittedRayTracer::render_pixel(x, y)` function writing to disjoint pixel coordinates in `Image`:

- No floating-point reduction order depends on thread count or scheduling order.
- Every run is verified against the single-threaded baseline via full pixel-by-pixel comparison (`Image::compare`) and 64-bit FNV-1a digest (`Image::fnv1a_hash`).

---

## 3. Software Engineering Patterns & Modern C++ Idioms

| Pattern / Paradigm | Where Implemented | Purpose & Guarantee |
| --- | --- | --- |
| **Type-State Pipeline** | `RenderPipeline<State>` (`pipeline.hpp`) | Enforces `UnconfiguredState → ConfiguredState → RenderedState → VerifiedState` at **compile time** using move-only (`&&`-qualified) transitions and C++20 `requires` clauses. Calling `verify_against()` before `execute()` or reading metrics before rendering is a compile error. |
| **Strategy Pattern (Static + Dynamic)** | `SchedulingConcept`, `ISchedulingStrategy` (`strategy.hpp`) | Combines a C++20 `concept` (checked via `static_assert` on every concrete strategy) with a runtime polymorphic interface so strategies can be selected dynamically via CLI without duplicating rendering logic. |
| **Factory Pattern** | `make_strategy(std::string_view)` (`pipeline.hpp`) | Centralizes strategy instantiation by canonical name (`single`, `static_cyclic_pixels`, `static_cyclic_tiles`, `dynamic_tiles`) and short aliases (`pixels`, `static_tiles`, `dynamic`). |
| **Farm Parallelism Pattern** | `TaskFarm` (`farm.hpp`) | Decouples work emission (`run_static` vs lock-free `run_dynamic`), worker pool lifecycle (RAII `std::jthread`), and cache-line-isolated telemetry collection (`alignas(64) PerThreadStats`). |
| **Fluent Builder Pattern** | `SceneBuilder` (`scene.hpp`) | Declarative, self-documenting scene construction (`with_ground`, `add_sphere`, `add_light`, `build`). |
| **Zero-Vtable Geometry Storage** | `Sphere`, `GroundPlane`, `Scene` (`primitives.hpp`, `scene.hpp`) | Eliminates virtual dispatch in geometry primitives; `Scene` stores spheres contiguously in `std::vector<Sphere>` and the ground plane in `std::optional<GroundPlane>` for cache-friendly intersection loops. |
| **Cache-Line Hygiene** | `alignas(64) PerThreadStats`, `alignas(64) AtomicQueueCursor` | Prevents false sharing in both the dynamic work queue counter and per-thread timing instrumentation. |
| **RAII & Rule of Zero** | `std::jthread`, `std::vector`, `std::unique_ptr`, `std::optional` | Zero manual `new`/`delete`, automatic thread joining on scope exit, exception-safe resource handling. |

---

## 4. Scheduling Strategies Implemented

1. **`single` (Baseline)**: Sequential row-major traversal `(y = 0..H-1, x = 0..W-1)` on 1 thread.
2. **`static_cyclic_pixels`**: Thread `tid` processes linear pixel indices `idx = tid, tid + P, tid + 2P, ...` across the image.
3. **`static_cyclic_tiles`**: Divides the image into `tile_size × tile_size` tiles (`TileGrid`, handling non-divisible borders cleanly); thread `tid` processes tile indices `t = tid, tid + P, tid + 2P, ...`.
4. **`dynamic_tiles`**: Divides the image into `tile_size × tile_size` tiles; workers lock-free claim `tile_idx = cursor.next.fetch_add(1, std::memory_order_relaxed)` until all tiles are rendered.

---

## 5. Host-Agnostic Execution Model

`ExecutionTopology` (`execution_policy.hpp`) abstracts host parallelism across:

- **Single-core / Multicore hosts**: Detects `std::thread::hardware_concurrency()` intersected with the Linux CPU affinity mask (`sched_getaffinity`) so cgroup/Slurm core pinning is respected (overridable via `--threads`).
- **Slurm / Multi-node clusters**: Reads `SLURM_CPUS_PER_TASK`, `SLURM_PROCID`, and `SLURM_NTASKS` automatically, validating `0 <= node_rank < node_count` and partitioning the image into disjoint horizontal `RowSlice` slabs (`[y_begin, y_end)`) across nodes with per-slab FNV-1a hashing (`Image::fnv1a_hash_rows`) while running any intra-node scheduling strategy locally. PPM file output (`--output`) is restricted to single-node runs to prevent multi-rank file overwrite races.
