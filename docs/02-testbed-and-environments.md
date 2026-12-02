# 02 — Testbed & Execution Environments

This document records the complete hardware, operating system, memory, cache hierarchy, compiler toolchain, and Slurm cluster configuration for every host used in the experiment. All measurements were collected directly from the live systems.

---

## 1. Side-by-Side Host Comparison

| Attribute | Local Laptop (`CHRIS-LAPTOP`) | Generic Dijkstra Compute Node (`dijkstra04` / `dijkstra36`) | Dijkstra Login Node (`slurm.labinfo.educ.di.unito.it`) |
| --- | --- | --- | --- |
| **Role** | Local development & multicore baseline | Slurm compute node (benchmark execution) | Job submission & Slurm controller (`SlurmctldHost[0]`) |
| **OS** | CachyOS Linux (rolling, Arch-based) | Rocky Linux 9.8 (Blue Onyx) userspace | Rocky Linux 9.8 (Blue Onyx) |
| **Kernel** | `Linux 7.3.6-1-cachyos #1 SMP PREEMPT_DYNAMIC x86_64` | `Linux 6.17.0-1032-oem #32-Ubuntu SMP PREEMPT_DYNAMIC x86_64` | `Linux 5.14.0-687.36.1.el9_8.0.1.x86_64` |
| **CPU Model** | Intel Core i5-6300U @ 2.40 GHz (Skylake, Family 6 Model 78 Step 3) | Intel Core i9-14900 (Raptor Lake Refresh, Family 6 Model 183 Step 1) | N/A (login/controller only; no benchmarks run here) |
| **Physical Cores / HW Threads** | 2 physical cores / 4 logical threads (2-way SMT) | 24 physical cores (8 P-cores w/ HT + 16 E-cores) / 32 hardware threads | — |
| **Effective CPUs Available to Job** | 4 logical threads (`0-3`) | **8 physical P-cores** (`0,2,4,6,8,10,12,14` via Slurm cgroup/affinity) | — |
| **Clock Range (Min / Max)** | 400 MHz / 2.40 GHz base (3.00 GHz turbo), governor: `powersave` | 800 MHz / 5.80 GHz max turbo | — |
| **ISA Extensions** | SSE4.2, AVX, AVX2, FMA, BMI1/2 | SSE4.2, AVX, AVX2, FMA, AVX-VNNI, BMI1/2, GFNI, VAES | — |
| **NUMA Topology** | 1 socket, 1 NUMA node (`0-3`) | 1 socket, 1 NUMA node (`0-31`) | — |
| **Physical Memory** | 15 GiB RAM (+ 15 GiB Swap) | 62 GiB RAM (60,000 MiB Slurm-allocatable) + 8.0 GiB Swap | — |
| **C++ Compiler Used** | `clang++ 23.1.5` (`-std=c++23 -O3 -march=native`) | `g++ 11.5.0 20240719 (Red Hat 11.5.0-14)` (`-std=c++20 -O3 -march=native`) | `g++ 11.5.0` |
| **CMake Version** | `4.5.1` | `3.31.8` | `3.31.8` |

---

## 2. Cache Hierarchy Comparison

All cache coherency line sizes are **64 bytes** on both hosts (critical for analyzing false sharing in `static_cyclic_pixels`, where each `PixelRGB` is 3 bytes → ~21.3 pixels per cache line).

### Local Laptop — Intel Core i5-6300U

| Level | Type | Per-Instance Size | Total Size | Associativity | Sets | Coherency Line |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| L1d | Data | 32 KiB | 64 KiB (2 instances) | 8-way | 64 | 64 B |
| L1i | Instruction | 32 KiB | 64 KiB (2 instances) | 8-way | 64 | 64 B |
| L2 | Unified | 256 KiB | 512 KiB (2 instances) | 4-way | 1,024 | 64 B |
| L3 | Unified (shared) | 3 MiB | 3 MiB (1 instance) | 12-way | 4,096 | 64 B |

### Generic Dijkstra Compute Node — Intel Core i9-14900

| Level | Type | Per-Instance Size | Total Size | Associativity | Sets | Coherency Line |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| L1d | Data | 48 KiB (P-core) | 896 KiB (24 instances) | 12-way | 64 | 64 B |
| L1i | Instruction | 32 KiB | 1.3 MiB (24 instances) | 8-way | 64 | 64 B |
| L2 | Unified | 2 MiB (P-core) | 32 MiB (12 instances) | 16-way | 2,048 | 64 B |
| L3 | Unified (shared) | 36 MiB | 36 MiB (1 instance) | 12-way | 49,152 | 64 B |

---

## 3. Overall Dijkstra SLURM Cluster Architecture

Collected from `slurm.labinfo.educ.di.unito.it` via `sinfo` and `scontrol`:

| Parameter | Value |
| --- | --- |
| **Cluster Name** | `dijkstra` |
| **Slurm Version** | `slurm 26.05.0` |
| **Controller Host** | `slurm.labinfo.educ.di.unito.it` |
| **Default Partition** | `allnodes` (`State=UP`, `MaxTime=UNLIMITED`, `OverSubscribe=NO`, `PreemptMode=OFF`) |
| **Node Inventory** | 36 homogeneous compute nodes: `dijkstra[01-36]` |
| **Active vs Power-Save Nodes** | `dijkstra[04,31-36]` online (`idle`); `dijkstra[01-03,05-30]` in `idle*` (power-saving) at measurement time |
| **Cluster-Wide TRES** | `cpu=864`, `mem=2160000M` (~2.11 TiB), `node=36` |
| **Per-Node Slurm Geometry** | `CPUs=24`, `Sockets=24`, `CoresPerSocket=1`, `ThreadsPerCore=1`, `RealMemory=60000M` |
| **Scheduler** | `sched/backfill` |
| **Resource Selection** | `select/cons_tres` with `CR_CORE_MEMORY` |
| **Process Tracking & Isolation** | `proctrack/cgroup`, `TaskPlugin = task/cgroup,task/affinity`, `MaxTasksPerNode = 512` |

---

## 4. Important Cluster Discovery: Slurm P-Core Affinity Mask

Although each `dijkstra` node physically contains an Intel Core i9-14900 with 24 cores (8 P-cores + 16 E-cores) and 32 hardware threads, probing `nproc` and `taskset -cp $$` inside `srun -N 1 -n 1 -c 24 --exclusive` (tested on both `dijkstra04` and `dijkstra36`, with and without `--cpu-bind=none` / `--hint=multithread`) revealed:

```text
nproc: 8
pid's current affinity list: 0,2,4,6,8,10,12,14
```

**Implications for Benchmarking:**

1. Every compute job on a single Dijkstra node executes on **8 homogeneous physical Performance cores** (even-numbered logical CPUs `0,2,4,6,8,10,12,14`, excluding SMT siblings and E-cores).
2. Consequently, single-node speedup scales linearly up to **8 threads (~8.1×)**, while **16 threads** acts as a clean **2× oversubscription** stress test (revealing how well each scheduling strategy tolerates OS preemption and uneven CPU time slices).
3. Compiling directly on a compute node via `srun` ensures `-march=native` targets Raptor Lake (`i9-14900`) rather than the login node's CPU.
