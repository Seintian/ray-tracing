# 05 — Experimental Results: Dijkstra Cluster (`dijkstra04`)

- **Host**: Generic Dijkstra compute node `dijkstra04` — Intel Core i9-14900 (24 physical cores / 32 threads; **8 physical P-cores** `0,2,4,6,8,10,12,14` allocated by Slurm `task/cgroup,task/affinity`, 36 MiB L3, 62 GiB RAM)
- **OS & Compiler**: Rocky Linux 9.8 userspace on Linux `6.17.0-1032-oem`, `g++ 11.5.0` (`-std=c++20 -O3 -march=native`)
- **Workload**: `3840 × 2400` (`9,216,000` pixels), `4 spp`, `3` reflection bounces, median of `3` runs
- **Verification**: All 37 configurations matched baseline bit-for-bit (`FNV-1a = 0x631a68d4cd3fe715` — identical to local Clang 23 output)
- **Raw Data**: [results/dijkstra/summary.csv](../results/dijkstra/summary.csv) | [results/dijkstra/threads.csv](../results/dijkstra/threads.csv)

---

## 1. Complete Single-Node Benchmark Summary Table

| Strategy | Threads | Tile | Wall (ms) | Speedup | Efficiency | Min Thread (ms) | Avg Thread (ms) | Max Thread (ms) | Spread (ms) | Imbalance | Match |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :---: |
| `single` | 1 | - | 7848.22 | 1.00× | 100.0% | 7848.22 | 7848.22 | 7848.22 | 0.00 | 1.000 | OK |
| `static_cyclic_pixels` | 2 | - | 3934.59 | 1.99× | 99.7% | 3913.93 | 3924.20 | 3934.47 | 20.54 | 1.003 | OK |
| `static_cyclic_tiles` | 2 | 16 | 3898.37 | 2.01× | 100.7% | 3873.04 | 3885.66 | 3898.29 | 25.26 | 1.003 | OK |
| `dynamic_tiles` | 2 | 16 | 3872.12 | 2.03× | 101.3% | 3871.90 | 3871.90 | 3871.91 | 0.01 | **1.000** | OK |
| `static_cyclic_tiles` | 2 | 32 | 3872.18 | 2.03× | 101.3% | 3870.44 | 3871.24 | 3872.04 | 1.60 | 1.000 | OK |
| `dynamic_tiles` | 2 | 32 | 3871.61 | 2.03× | 101.4% | 3870.92 | 3871.21 | 3871.50 | 0.58 | **1.000** | OK |
| `static_cyclic_tiles` | 2 | 64 | 3875.35 | 2.03× | 101.3% | 3867.83 | 3871.51 | 3875.18 | 7.35 | 1.001 | OK |
| `dynamic_tiles` | 2 | 64 | **3868.98** | **2.03×** | **101.4%** | 3868.46 | 3868.66 | 3868.85 | 0.39 | **1.000** | OK |
| `static_cyclic_tiles` | 2 | 128 | 3909.94 | 2.01× | 100.4% | 3878.78 | 3894.25 | 3909.72 | 30.94 | 1.004 | OK |
| `dynamic_tiles` | 2 | 128 | 3909.01 | 2.01× | 100.4% | 3898.92 | 3903.92 | 3908.92 | 10.00 | 1.001 | OK |
| `static_cyclic_pixels` | 4 | - | 2078.54 | 3.78× | 94.4% | 2049.47 | 2058.74 | 2078.36 | 28.90 | 1.010 | OK |
| `static_cyclic_tiles` | 4 | 16 | 1968.42 | 3.99× | 99.7% | 1934.39 | 1945.32 | 1968.26 | 33.88 | 1.012 | OK |
| `dynamic_tiles` | 4 | 16 | 1946.66 | 4.03× | 100.8% | 1946.36 | 1946.43 | 1946.51 | 0.15 | **1.000** | OK |
| `static_cyclic_tiles` | 4 | 32 | 1961.32 | 4.00× | 100.0% | 1934.98 | 1944.22 | 1961.16 | 26.18 | 1.009 | OK |
| `dynamic_tiles` | 4 | 32 | 2007.84 | 3.91× | 97.7% | 2007.03 | 2007.47 | 2007.68 | 0.65 | **1.000** | OK |
| `static_cyclic_tiles` | 4 | 64 | 1978.57 | 3.97× | 99.2% | 1919.45 | 1945.66 | 1978.43 | 58.98 | 1.017 | OK |
| `dynamic_tiles` | 4 | 64 | **1944.83** | **4.04×** | **100.9%** | 1943.30 | 1943.99 | 1944.74 | 1.44 | **1.000** | OK |
| `static_cyclic_tiles` | 4 | 128 | 1966.64 | 3.99× | 99.8% | 1930.41 | 1944.93 | 1966.54 | 36.13 | 1.011 | OK |
| `dynamic_tiles` | 4 | 128 | 2069.86 | 3.79× | 94.8% | 2061.58 | 2065.83 | 2069.79 | 8.21 | 1.002 | OK |
| `static_cyclic_pixels` | 8 | - | 1003.18 | 7.82× | 97.8% | 984.88 | 989.33 | 1002.85 | 17.97 | 1.014 | OK |
| `static_cyclic_tiles` | 8 | 16 | 986.90 | 7.95× | 99.4% | 965.91 | 971.45 | 986.66 | 20.74 | 1.016 | OK |
| `dynamic_tiles` | 8 | 16 | 972.15 | 8.07× | 100.9% | 971.67 | 971.83 | 971.92 | 0.24 | **1.000** | OK |
| `static_cyclic_tiles` | 8 | 32 | 977.05 | 8.03× | 100.4% | 957.59 | 970.96 | 976.58 | 18.99 | 1.006 | OK |
| `dynamic_tiles` | 8 | 32 | **969.65** | **8.09×** | **101.2%** | 968.80 | 969.16 | 969.48 | 0.68 | **1.000** | OK |
| `static_cyclic_tiles` | 8 | 64 | 980.90 | 8.00× | 100.0% | 958.08 | 968.26 | 980.46 | 22.37 | 1.013 | OK |
| `dynamic_tiles` | 8 | 64 | 970.97 | 8.08× | 101.0% | 968.95 | 970.02 | 970.77 | 1.81 | 1.001 | OK |
| `static_cyclic_tiles` | 8 | 128 | 1115.99 | 7.03× | 87.9% | 1027.61 | 1070.78 | 1115.69 | 88.08 | 1.042 | OK |
| `dynamic_tiles` | 8 | 128 | 975.40 | 8.05× | 100.6% | 961.11 | 968.29 | 975.22 | 14.11 | 1.007 | OK |
| `static_cyclic_pixels` | 16 | - | 1012.75 | 7.75× | 48.4% | 911.00 | 964.74 | 1000.01 | 89.01 | 1.037 | OK |
| `static_cyclic_tiles` | 16 | 16 | 990.01 | 7.93× | 49.5% | 907.13 | 946.29 | 986.17 | 79.04 | 1.042 | OK |
| `dynamic_tiles` | 16 | 16 | 969.36 | 8.10× | 50.6% | 953.12 | 964.45 | 968.97 | 15.85 | 1.005 | OK |
| `static_cyclic_tiles` | 16 | 32 | 979.45 | 8.01× | 50.1% | 887.69 | 940.24 | 973.11 | 85.42 | 1.035 | OK |
| `dynamic_tiles` | 16 | 32 | **969.04** | **8.10×** | **50.6%** | 952.63 | 963.18 | 968.72 | 16.08 | 1.006 | OK |
| `static_cyclic_tiles` | 16 | 64 | 1012.41 | 7.75× | 48.5% | 883.53 | 964.70 | 1006.72 | 123.18 | 1.044 | OK |
| `dynamic_tiles` | 16 | 64 | 973.55 | 8.06× | 50.4% | 956.36 | 966.35 | 973.10 | 16.74 | 1.007 | OK |
| `static_cyclic_tiles` | 16 | 128 | 1012.92 | 7.75× | 48.4% | 822.77 | 931.42 | 1008.59 | 185.82 | 1.083 | OK |
| `dynamic_tiles` | 16 | 128 | 974.33 | 8.06× | 50.3% | 949.16 | 960.86 | 972.25 | 23.08 | 1.012 | OK |

---

## 2. Per-Thread Execution Time Breakdown (8 Physical P-Cores)

Comparing the best configuration (`32×32`) against coarse static tiles (`128×128`) and pixel-cyclic scheduling on all 8 Slurm-pinned P-cores:

| Thread ID | `static_cyclic_pixels` (ms) | `static_cyclic_tiles 32×32` (ms) | `static_cyclic_tiles 128×128` (ms) | `dynamic_tiles 32×32` (ms / tiles) |
| ---: | ---: | ---: | ---: | ---: |
| `tid=0` | 987.24 | 957.59 | 1048.04 | 968.91 ms / 1,124 |
| `tid=1` | 984.88 | 961.50 | 1080.49 | 969.10 ms / 1,126 |
| `tid=2` | 985.13 | 969.64 | 1084.88 | 968.80 ms / 1,120 |
| `tid=3` | 986.08 | 975.71 | 1083.05 | 969.42 ms / 1,131 |
| `tid=4` | 1002.85 | 976.58 | 1059.04 | 969.40 ms / 1,120 |
| `tid=5` | 989.88 | 974.59 | 1115.69 | 969.07 ms / 1,117 |
| `tid=6` | 993.23 | 976.56 | 1027.61 | 969.09 ms / 1,130 |
| `tid=7` | 985.36 | 975.50 | 1067.45 | 969.48 ms / 1,132 |
| **Spread (Max − Min)** | **17.97 ms** | **18.99 ms** | **88.08 ms** | **0.68 ms** |

---

## 3. Oversubscription Resilience (16 Threads on 8 P-Cores)

Because Slurm pins the process to 8 P-cores, running **16 threads** intentionally creates 2× OS-level oversubscription:

- **`dynamic_tiles (32×32)`** maintains peak throughput (**969.04 ms**, **8.10×** speedup, `imbalance = 1.006`). Threads receiving larger OS time slices dynamically claim **630–716 tiles** (`tid=0..6`), while threads preempted more frequently claim **457–524 tiles** (`tid=7..15`)—yet all 16 threads finish within **16.08 ms** of one another.
- **`static_cyclic_tiles (128×128)`** forces every thread to render 35–36 fixed tiles regardless of preemption, causing a **185.82 ms** spread (`822.77 ms` to `1008.59 ms`, `imbalance = 1.083`).

---

## 4. Multi-Node Distributed Slurm Experiment (`srun -N 2 -n 2 -c 8`)

Running the same binary unmodified across **2 Dijkstra compute nodes** (`dynamic_tiles`, `8 threads/node`, `32×32` tiles) automatically splits the 3840 × 2400 image into two 3840 × 1200 row slabs via `SLURM_PROCID` / `SLURM_NTASKS`:

| Slurm Rank | Assigned Image Slab | Dominant Scene Content | Wall Time (ms) | Slab Hash (FNV-1a) |
| ---: | --- | --- | ---: | --- |
| Node 0 (`rank=0`) | `3840 × 1200` (rows `0..1199`) | Open sky + upper sphere tips | **225.38 ms** | `0xd8af7579e831fc25` |
| Node 1 (`rank=1`) | `3840 × 1200` (rows `1200..2399`) | Reflective spheres + checkerboard ground | **671.55 ms** | `0x7d0d3c771ef58e15` |

- **Effective 2-Node Wall Time**: `max(225.38, 671.55) = 671.55 ms` (down from `969.65 ms` on 1 node — **11.69×** speedup over single-threaded baseline).
- **Direct Proof of Spatial Skew**: The lower half of the image requires **2.98×** more computation than the upper half, demonstrating why static coarse-slab partitioning across nodes leaves Node 0 idle for 66% of the render and why cyclic/dynamic inter-node work distribution is essential at larger cluster scales.
