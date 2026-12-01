#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-local"
RESULTS_DIR="${ROOT_DIR}/results/local"

mkdir -p "${RESULTS_DIR}"

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_STANDARD=23
cmake --build "${BUILD_DIR}" -j "$(nproc)"
ctest --test-dir "${BUILD_DIR}" --output-on-failure

"${BUILD_DIR}/bin/ray_tracer" \
    --mode benchmark \
    --width 3840 --height 2400 \
    --spp 4 --bounces 3 \
    --thread-list 2,4 \
    --tile-list 16,32,64,128 \
    --repeats 3 \
    --output "${RESULTS_DIR}/scene_3840x2400.ppm" \
    --csv "${RESULTS_DIR}/summary.csv" \
    --thread-csv "${RESULTS_DIR}/threads.csv" \
    | tee "${RESULTS_DIR}/benchmark.txt"
