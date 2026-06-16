#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="build"
mkdir -p "$BUILD_DIR"

cmake -S . -B "$BUILD_DIR" \
  -G "MinGW Makefiles" \
  -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Debug}" \
  -DCMAKE_CXX_COMPILER=g++ \
  "$@"

cmake --build "$BUILD_DIR" -- -j"$(nproc 2>/dev/null || echo 4)"
