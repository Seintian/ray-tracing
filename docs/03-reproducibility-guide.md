# 03 — Reproducibility Guide

This guide provides the exact commands required to rebuild, verify, and reproduce all local laptop and Dijkstra cluster experiments.

---

## 1. Prerequisites

- **Compiler**: Any C++20-compliant compiler (`g++ >= 11.5` or `clang++ >= 15`; tested with `clang++ 23.1.5` on Linux and `g++ 11.5.0` on Rocky Linux 9.8).
- **Build System**: `cmake >= 3.20` and `make` (or `ninja`).
- **Cluster Access** (for Dijkstra runs): SSH access to `<user>@slurm.labinfo.educ.di.unito.it` with Slurm `srun`.

---

## 2. Building & Verifying Locally

From the `ray-tracing/` directory:

```bash
# Configure and build in Release mode with native CPU optimizations
cmake -S . -B build-local \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER=clang++ \
    -DCMAKE_CXX_STANDARD=23

cmake --build build-local -j "$(nproc)"

# Run the 48-configuration bit-for-bit correctness test suite
ctest --test-dir build-local --output-on-failure
```

Expected test output:

```text
1/1 Test #1: correctness_test .................   Passed
100% tests passed, 0 tests failed out of 1
```

---

## 3. Reproducing the Local Laptop Benchmark

To run the full **3840 × 2400** (4 spp, 3 reflection bounces, median of 3 runs) benchmark and save the rendered image + CSV telemetry:

```bash
./build-local/bin/ray_tracer \
    --mode benchmark \
    --width 3840 --height 2400 \
    --spp 4 --bounces 3 \
    --thread-list 2,4 \
    --tile-list 16,32,64,128 \
    --repeats 3 \
    --output results/local/scene_3840x2400.ppm \
    --csv results/local/summary.csv \
    --thread-csv results/local/threads.csv \
    | tee results/local/benchmark.txt
```

Or simply invoke the bundled script:

```bash
bash scripts/run_local_bench.sh
```

---

## 4. Deploying & Reproducing on the Dijkstra Cluster

Note: `rsync` is not installed on the Dijkstra login node, so deployment uses `tar` over `ssh`.

### Step 1 — Transfer Source Tree

From the `ray-tracing/` directory:

```bash
tar --exclude='build*' --exclude='results' -czf - . \
    | ssh <user>@slurm.labinfo.educ.di.unito.it 'mkdir -p ~/ray-tracing && tar -C ~/ray-tracing -xzf -'
```

### Step 2 — Build & Verify on a Compute Node (`srun`)

Building on a compute node ensures `-march=native` targets the compute node's Intel Core i9-14900:

```bash
ssh <user>@slurm.labinfo.educ.di.unito.it 'srun -N 1 -n 1 -c 24 --exclusive bash -c "
    cmake -S ~/ray-tracing -B ~/ray-tracing/build-dijkstra -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=20
    cmake --build ~/ray-tracing/build-dijkstra -j 24
    ctest --test-dir ~/ray-tracing/build-dijkstra --output-on-failure
"'
```

### Step 3 — Run 3-Repeat Median Benchmark on a Single Compute Node

```bash
ssh <user>@slurm.labinfo.educ.di.unito.it 'srun -N 1 -n 1 -c 24 --exclusive \
    ~/ray-tracing/build-dijkstra/bin/ray_tracer \
        --mode benchmark \
        --width 3840 --height 2400 \
        --spp 4 --bounces 3 \
        --thread-list 2,4,8,16 \
        --tile-list 16,32,64,128 \
        --repeats 3 \
        --csv ~/ray-tracing/results/dijkstra/summary.csv \
        --thread-csv ~/ray-tracing/results/dijkstra/threads.csv \
    | tee ~/ray-tracing/results/dijkstra/benchmark.txt'
```

### Step 4 — Optional Multi-Node Distributed Test (`srun -N 2`)

Demonstrates automatic Slurm `SLURM_PROCID`/`SLURM_NTASKS` row-slab partitioning across 2 compute nodes:

```bash
ssh <user>@slurm.labinfo.educ.di.unito.it 'srun -N 2 -n 2 -c 8 \
    ~/ray-tracing/build-dijkstra/bin/ray_tracer \
        --mode render --strategy dynamic_tiles \
        --threads 8 --tile-size 32 \
        --width 3840 --height 2400 --spp 4 --bounces 3'
```

### Step 5 — Retrieve Results Locally

```bash
mkdir -p results/dijkstra
ssh <user>@slurm.labinfo.educ.di.unito.it 'tar -C ~/ray-tracing/results/dijkstra -czf - .' \
    | tar -C results/dijkstra -xzf -
```

---

## 5. CLI Reference

| Flag | Default | Description |
| --- | --- | --- |
| `--mode <render\|verify\|benchmark>` | `benchmark` | Single render, equivalence verification, or full sweep |
| `--strategy <name>` | `dynamic_tiles` | `single`, `static_cyclic_pixels` (`pixels`), `static_cyclic_tiles` (`static_tiles`), `dynamic_tiles` (`dynamic`) |
| `--width <N>`, `--height <N>` | `3840`, `2400` | Output image dimensions (`>= 1`) |
| `--spp <N>` | `4` | Stratified camera samples per pixel (`1..4`) |
| `--bounces <N>` | `3` | Maximum specular reflection bounces |
| `--threads <N>` | auto-detect | Thread count for `render`/`verify` modes |
| `--tile-size <N>` | `32` | Square tile edge length (`>= 1`) for `render`/`verify` modes |
| `--thread-list <a,b,...>` | auto | Comma-separated thread counts (`>= 1`) for `benchmark` mode |
| `--tile-list <a,b,...>` | `16,32,64,128` | Comma-separated tile sizes (`>= 1`) for `benchmark` mode |
| `--repeats <N>` | `1` | Repetitions per configuration (`>= 1`, reports median wall time) |
| `--output <path.ppm>` | *(none)* | Write binary PPM (`P6`) output image (single-node only) |
| `--csv <path.csv>` | *(none)* | Export summary table to CSV |
| `--thread-csv <path.csv>` | *(none)* | Export per-thread timings & task counts to CSV |
| `--print-threads` | off | Print per-thread breakdown to stdout |

---

## 6. Verification Checksum

Any valid reproduction of the default 3840 × 2400 scene (`4 spp`, `3 bounces`) must yield:

- **Exact match**: `0` mismatched pixels, `max_channel_diff = 0` across all strategies
- **64-bit FNV-1a Hash**: `0x631a68d4cd3fe715`
