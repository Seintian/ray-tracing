#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-dijkstra"
RESULTS_DIR="${ROOT_DIR}/results/dijkstra"

mkdir -p "${RESULTS_DIR}"

# Build on a compute node so -march=native targets the compute node's CPU (Intel i9-14900)
srun -N 1 -n 1 -c 24 --exclusive bash -c '
    set -euo pipefail
    ROOT_DIR="$1"
    BUILD_DIR="$2"
    RESULTS_DIR="$3"
    hostname
    lscpu | grep -E "Model name|CPU\(s\):|Core|Thread|L1|L2|L3"
    cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=20
    cmake --build "${BUILD_DIR}" -j 24
    ctest --test-dir "${BUILD_DIR}" --output-on-failure
    "${BUILD_DIR}/bin/ray_tracer" \
        --mode benchmark \
        --width 3840 --height 2400 \
        --spp 4 --bounces 3 \
        --thread-list 2,4,8,16 \
        --tile-list 16,32,64,128 \
        --repeats 3 \
        --csv "${RESULTS_DIR}/summary.csv" \
        --thread-csv "${RESULTS_DIR}/threads.csv" \
        | tee "${RESULTS_DIR}/benchmark.txt"
' _ "${ROOT_DIR}" "${BUILD_DIR}" "${RESULTS_DIR}"
