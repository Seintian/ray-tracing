# 04 — Experimental Results: Local Laptop (`CHRIS-LAPTOP`)

- **Host**: Intel Core i5-6300U (2 physical cores / 4 logical threads via Hyper-Threading, 3 MiB L3, 15 GiB RAM)
- **OS & Compiler**: CachyOS Linux (`7.3.6-1-cachyos`), `clang++ 23.1.5` (`-std=c++23 -O3 -march=native`)
- **Workload**: `3840 × 2400` (`9,216,000` pixels), `4 spp`, `3` reflection bounces, median of `3` runs
- **Verification**: All 19 configurations matched baseline bit-for-bit (`FNV-1a = 0x631a68d4cd3fe715`)
- **Raw Data**: [results/local/summary.csv](../results/local/summary.csv) | [results/local/threads.csv](../results/local/threads.csv)

---

## 1. Complete Benchmark Summary Table

| Strategy | Threads | Tile | Wall (ms) | Speedup | Efficiency | Min Thread (ms) | Avg Thread (ms) | Max Thread (ms) | Spread (ms) | Imbalance | Match |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :---: |
| `single` | 1 | - | 17611.67 | 1.00× | 100.0% | 17611.67 | 17611.67 | 17611.67 | 0.00 | 1.000 | OK |
| `static_cyclic_pixels` | 2 | - | 8284.80 | 2.13× | 106.3% | 8186.52 | 8235.52 | 8284.52 | 98.00 | 1.006 | OK |
| `static_cyclic_tiles` | 2 | 16 | 8100.95 | 2.17× | 108.7% | 8019.85 | 8060.31 | 8100.77 | 80.92 | 1.005 | OK |
| `dynamic_tiles` | 2 | 16 | 8145.62 | 2.16× | 108.1% | 8145.40 | 8145.45 | 8145.50 | 0.11 | 1.000 | OK |
| `static_cyclic_tiles` | 2 | 32 | 8106.79 | 2.17× | 108.6% | 8028.06 | 8067.33 | 8106.61 | 78.55 | 1.005 | OK |
| `dynamic_tiles` | 2 | 32 | **8002.32** | **2.20×** | **110.0%** | 8000.99 | 8001.61 | 8002.23 | 1.25 | **1.000** | OK |
| `static_cyclic_tiles` | 2 | 64 | 8136.13 | 2.17× | 108.2% | 8114.60 | 8125.28 | 8135.96 | 21.35 | 1.001 | OK |
| `dynamic_tiles` | 2 | 64 | 8119.94 | 2.17× | 108.4% | 8118.15 | 8118.99 | 8119.83 | 1.68 | **1.000** | OK |
| `static_cyclic_tiles` | 2 | 128 | 8598.52 | 2.05× | 102.4% | 8391.72 | 8495.02 | 8598.32 | 206.60 | 1.012 | OK |
| `dynamic_tiles` | 2 | 128 | 8223.41 | 2.14× | 107.1% | 8209.14 | 8216.22 | 8223.29 | 14.16 | 1.001 | OK |
| `static_cyclic_pixels` | 4 | - | 6975.41 | 2.53× | 63.1% | 6449.62 | 6737.70 | 6975.31 | 525.70 | 1.035 | OK |
| `static_cyclic_tiles` | 4 | 16 | 7662.81 | 2.30× | 57.5% | 6826.48 | 7172.01 | 7662.56 | 836.08 | 1.068 | OK |
| `dynamic_tiles` | 4 | 16 | 7196.34 | 2.45× | 61.2% | 7195.90 | 7196.00 | 7196.19 | 0.29 | **1.000** | OK |
| `static_cyclic_tiles` | 4 | 32 | 6844.15 | 2.57× | 64.3% | 6546.47 | 6671.94 | 6843.56 | 297.08 | 1.026 | OK |
| `dynamic_tiles` | 4 | 32 | 6703.35 | 2.63× | 65.7% | 6700.65 | 6702.46 | 6703.22 | 2.57 | **1.000** | OK |
| `static_cyclic_tiles` | 4 | 64 | 6743.18 | 2.61× | 65.3% | 6297.70 | 6439.86 | 6742.42 | 444.72 | 1.047 | OK |
| `dynamic_tiles` | 4 | 64 | 6666.38 | 2.64× | 66.0% | 6664.85 | 6665.52 | 6666.19 | 1.34 | **1.000** | OK |
| `static_cyclic_tiles` | 4 | 128 | 6826.37 | 2.58× | 64.5% | 6335.84 | 6570.09 | 6825.56 | 489.72 | 1.039 | OK |
| `dynamic_tiles` | 4 | 128 | **6597.90** | **2.67×** | **66.7%** | 6567.83 | 6581.73 | 6597.70 | 29.87 | 1.002 | OK |

---

## 2. Per-Thread Execution Time Breakdown (4 Threads, Representative Tile = 64×64 & Pixels)

Comparing per-thread timings at **4 logical threads** (2 physical cores × 2 SMT threads) highlights how drastically Hyper-Threading asymmetry penalizes static schedules:

| Thread ID | `static_cyclic_pixels` Time (ms) / Pixels | `static_cyclic_tiles (64×64)` Time (ms) / Tiles | `dynamic_tiles (64×64)` Time (ms) / Tiles |
| ---: | ---: | ---: | ---: |
| `tid=0` | 6449.62 ms / 2,304,000 px | 6370.07 ms / 570 tiles | 6665.94 ms / 515 tiles |
| `tid=1` | 6975.31 ms / 2,304,000 px | 6297.70 ms / 570 tiles | 6665.08 ms / 600 tiles |
| `tid=2` | 6672.60 ms / 2,304,000 px | 6349.24 ms / 570 tiles | 6666.19 ms / 580 tiles |
| `tid=3` | 6853.26 ms / 2,304,000 px | 6742.42 ms / 570 tiles | 6664.85 ms / 585 tiles |
| **Spread (Max − Min)** | **525.70 ms** | **444.72 ms** | **1.34 ms** |

Notice how in `dynamic_tiles (64×64)`, `tid=1` dynamically claimed **600 tiles** while `tid=0` claimed **515 tiles** (+16.5% difference in work performed), absorbing SMT execution-port contention and OS scheduling jitter so that all 4 threads finished within **1.34 ms** of each other.

---

## 3. Laptop-Specific Observations

1. **Physical Cores (2T) vs Hyper-Threading (4T)**:
   - Scaling from 1T → 2T achieves **2.20×** (`dynamic_tiles 32×32`, `8002 ms`). The slight >2.0× super-linear factor is attributable to mobile CPU Turbo Boost / `powersave` governor ramp behavior and doubled aggregate L1/L2 cache capacity (`64 KiB` L1d + `512 KiB` L2 across 2 cores).
   - Scaling from 2T → 4T adds **+21% throughput** (`8002 ms → 6598 ms`, overall **2.67×** speedup, **66.7%** efficiency), which is typical for floating-point-heavy ray tracing sharing 2 physical AVX2/FMA pipelines via 2-way SMT.
2. **Severe Static Skew Under SMT**:
   - At 4T, `static_cyclic_tiles (16×16)` exhibits an **836.08 ms** spread (`imbalance = 1.068`, `7662.81 ms`), and `static_cyclic_pixels` exhibits a **525.70 ms** spread (`6975.41 ms`).
   - `dynamic_tiles` eliminates this skew completely (`imbalance = 1.000` at 16×16, 32×32, 64×64).
