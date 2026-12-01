# Ray Tracing & Parallel Task Scheduling (`ray-tracing`)

A modular, host-agnostic C++20/23 Whitted-style ray tracer that renders a **3840 × 2400** scene of 16 reflective spheres above a reflective checkerboard ground plane using **4 deterministic stratified camera samples per pixel** (2×2 grid) and **up to 3 reflection bounces**, with Blinn-Phong lighting and hard shadows.

The project compares a single-threaded baseline against three parallel scheduling strategies (**static cyclic pixels**, **static cyclic tiles**, and **dynamic tiles**) across both a local laptop (**Intel Core i5-6300U**) and the UniTo **Dijkstra** Slurm cluster (**Intel Core i9-14900**).

---

## Documentation Index (Separation of Concerns)

| # | Document | Scope |
|---|---|---|
| 01 | [Architecture & Design](docs/01-architecture-and-design.md) | Module layout, scene & rendering model, Type-State Pipeline, Strategy/Factory/Farm/Builder patterns, determinism & host-agnostic execution |
| 02 | [Testbed & Environments](docs/02-testbed-and-environments.md) | Exhaustive hardware, OS, kernel, cache hierarchy, memory, compiler toolchain, and Slurm cluster configuration (laptop, generic Dijkstra node, overall `dijkstra` cluster) |
| 03 | [Reproducibility Guide](docs/03-reproducibility-guide.md) | Step-by-step local build/test, Dijkstra deployment (`tar \| ssh` + `srun`), CLI flags, and verification checksum |
| 04 | [Results: Local Laptop](docs/04-results-local-laptop.md) | Complete 3840 × 2400 benchmark table, per-thread execution breakdown, and SMT/Hyper-Threading analysis on Intel Core i5-6300U |
| 05 | [Results: Dijkstra Cluster](docs/05-results-dijkstra-cluster.md) | Complete 3840 × 2400 single-node (1–16T) benchmark table, per-thread timings, oversubscription resilience, and 2-node distributed Slurm run |
| 06 | [Comparative Analysis](docs/06-comparative-analysis.md) | Cross-host comparison, strategy-by-strategy evaluation, tile-size sensitivity (`16–128`), and final verdict |

---

## Executive Summary

- **Bit-for-bit Equivalence**: All 4 strategies across all thread counts, tile sizes, hosts, and compilers (Clang 23.1.5 & GCC 11.5.0) produce identical 3840 × 2400 images (`0` mismatched pixels, FNV-1a 64-bit hash **`0x631a68d4cd3fe715`**).
- **Best Strategy**: **`dynamic_tiles` (`32 × 32` or `64 × 64`)** achieves **8.09× speedup (101.2% efficiency, 0.68 ms spread)** on 8 Slurm-pinned P-cores on Dijkstra (`969.65 ms`) and **2.20× / 2.64–2.67×** on the 2-core / 4-thread laptop (`8002 ms` @ 2T, `6598–6703 ms` @ 4T).
- **Archived Raw Data**: [results/local/](results/local/summary.csv) and [results/dijkstra/](results/dijkstra/summary.csv).
