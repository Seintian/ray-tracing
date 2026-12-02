# 06 — Cross-Host Comparative Analysis & Conclusions

This document synthesizes the results from both the local laptop (**Intel Core i5-6300U**, 2 cores / 4 HT, Clang 23) and the Dijkstra cluster (**Intel Core i9-14900**, 8 Slurm-pinned P-cores, GCC 11.5) to explain which scheduling strategy performs best and why.

---

## 1. Cross-Host Performance Overview

| Metric | Local Laptop (i5-6300U) | Dijkstra Node (`dijkstra04`, i9-14900) | Ratio (Dijkstra / Laptop) |
| --- | ---: | ---: | ---: |
| Single-threaded baseline (`single`) | 17,611.67 ms | 7,848.22 ms | **2.24× faster** single-core |
| Best parallel wall time (single node) | 6,597.90 ms (`dynamic_tiles 128`, 4T) | **969.04 ms** (`dynamic_tiles 32`, 16T) / **969.65 ms** (`dynamic_tiles 32`, 8T) | **6.80× faster** single-node |
| Best parallel wall time (2 nodes) | N/A | **671.55 ms** (`srun -N 2 -n 2 -c 8`) | **9.82× faster** |
| Peak single-node speedup | 2.67× (on 2 physical cores / 4 HT) | **8.10×** (on 8 physical P-cores) | — |
| Peak efficiency at physical core count | 110.0% (2T on 2 cores) | **101.2%** (8T on 8 P-cores) | — |
| Cross-host image hash (`3840 × 2400`) | `0x631a68d4cd3fe715` | `0x631a68d4cd3fe715` | **Bit-for-bit identical** |

---

## 2. Strategy-by-Strategy Evaluation

### Strategy 1: `static_cyclic_pixels`

- **Mechanism**: Assigns pixel `idx` to thread `idx % P`.
- **Strengths**: Fine-grained interleaving naturally smooths out large-scale spatial scene imbalance (sky vs spheres), keeping static imbalance relatively low (`1.01` at 8T on Dijkstra).
- **Weaknesses**:
  1. **Severe cache-line false sharing**: Each `PixelRGB` occupies 3 bytes, so ~21 adjacent pixels share a single 64-byte cache line. Adjacent pixels are written by different threads, causing constant MESI cache-line invalidation traffic across cores.
  2. **Destroyed spatial ray coherence**: Consecutive rays traced by a thread jump by `P` pixels, reducing L1/L2 locality for sphere intersections and shadow queries.
  3. **No resilience to OS/SMT jitter**: Under 4T SMT on the laptop (`525.7 ms` spread) or 16T oversubscription on Dijkstra (`89.0 ms` spread), slower threads become unrecoverable stragglers.
- **Measured Result**: Consistently slower than tiled dynamic scheduling across every hardware configuration (`1003.18 ms` vs `969.65 ms` at 8T on Dijkstra; `6975.41 ms` vs `6597.90–6703.35 ms` at 4T on laptop).

### Strategy 2: `static_cyclic_tiles`

- **Mechanism**: Divides the image into `T × T` square tiles and assigns tile `k` to thread `k % P`.
- **Strengths**: Restores contiguous scanline writes (`T × 3` bytes per row) and spatial ray coherence within each tile; zero atomic synchronization overhead.
- **Weaknesses**:
  1. **Vulnerable to coarse tile imbalance**: At `128×128` (570 tiles total), cyclic modulo assignment can align heavily reflective sphere tiles onto the same thread—on Dijkstra at 8T, `static_cyclic_tiles (128×128)` degraded to **1115.99 ms** (`7.03×`, `87.9%` efficiency, `88.08 ms` spread), **15.1% slower** than `dynamic_tiles (32×32)`.
  2. **Vulnerable to SMT & oversubscription**: Under 4T Hyper-Threading on the laptop, per-thread spreads reached **297–836 ms** (`imbalance 1.03–1.07`); under 16T oversubscription on Dijkstra, spreads reached **79–186 ms** (`imbalance 1.04–1.08`).

### Strategy 3: `dynamic_tiles` (Best Overall)

- **Mechanism**: Workers atomically claim the next tile index from a cache-line-padded `std::atomic<std::size_t>` (`fetch_add(1, memory_order_relaxed)`).
- **Strengths**:
  1. **Near-perfect load balance (`Imbalance ≈ 1.000`)**: Automatically compensates for **both** scene workload heterogeneity (3× cost difference between sky and reflective sphere regions) **and** runtime execution-rate variance (SMT port contention, Turbo frequency variations, OS preemption). At 8T on Dijkstra (`32×32`), all 8 cores finished within **0.68 ms** (`968.80–969.48 ms`).
  2. **Cache-friendly memory & ray access**: Contiguous tile writes eliminate pixel-level false sharing and maximize L1/L2 hit rates for geometry and material lookups.
  3. **Zero degradation under oversubscription**: At 16T on 8 P-cores, `dynamic_tiles (32×32)` actually achieved **969.04 ms** (virtually identical to 8T's `969.65 ms`) by seamlessly giving more tiles to threads that received more OS CPU quanta.

---

## 3. Tile Size Sensitivity (`16 × 16` vs `32 × 32` vs `64 × 64` vs `128 × 128`)

On a `3840 × 2400` image:

| Tile Size | Total Tiles | Row Write Width | Trade-off Profile |
| ---: | ---: | ---: | --- |
| `16 × 16` | 36,000 | 48 B (< 1 cache line) | Tightest tail balance (`0.11–0.24 ms` spread), but higher atomic counter traffic and sub-cache-line row writes can touch shared cache lines at tile edges. |
| **`32 × 32`** | **9,000** | **96 B (1.5 cache lines)** | **Best overall balance on Dijkstra (969.65 ms @ 8T, 969.04 ms @ 16T) and 2T laptop (8002.32 ms)**: negligible atomic overhead (~0.01%), strong cache locality, sub-millisecond tail spread (`0.68 ms`). |
| **`64 × 64`** | **2,280** | **192 B (3 cache lines)** | Virtually tied with `32×32` (`970.97 ms` @ 8T Dijkstra, `6666.38 ms` @ 4T laptop, `1.3–1.8 ms` spread); ideal when scaling to very high core counts where minimizing atomic contention matters even more. |
| `128 × 128` | 570 | 384 B (6 cache lines) | Best at 4T on laptop (`6597.90 ms`) due to minimal overhead with only 4 threads, but **too coarse** for ≥8 threads (tail spread rises to `14.1 ms` dynamic and `88.1 ms` static on 8T Dijkstra). |

---

## 4. Final Verdict

**`dynamic_tiles` with `32 × 32` (or `64 × 64`) tiles** is the best-performing and most robust scheduling strategy across both tested architectures. It simultaneously achieves:

- **Highest speedup & efficiency**: **8.09× (101.2% efficiency)** on 8 physical P-cores (Dijkstra) and **2.20× / 2.64–2.67×** on the 2-core / 4-thread laptop.
- **Lowest per-thread variance**: `imbalance ≈ 1.000` (sub-millisecond spread across dedicated physical cores).
- **Strongest portability**: Remains optimal regardless of whether the host has homogeneous physical cores, SMT/Hyper-Threading, or OS oversubscription.
