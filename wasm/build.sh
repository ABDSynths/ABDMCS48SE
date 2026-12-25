#!/usr/bin/env bash
# Compila el frontend WASM. Requiere Emscripten activado:
#   source .tools/emsdk/emsdk_env.sh
set -euo pipefail
cd "$(dirname "$0")/.."

emcmake cmake -S . -B build-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DABDMCS48SE_BUILD_WASM=ON \
  -DABDMCS48SE_BUILD_TESTS=OFF \
  -DABDMCS48SE_BUILD_CLI=OFF \
  -DABDMCS48SE_BUILD_BENCHMARKS=OFF
cmake --build build-wasm
