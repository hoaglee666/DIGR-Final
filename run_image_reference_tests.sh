#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"

RAYLIB_FLAGS="$(pkg-config --cflags --libs raylib 2>/dev/null || echo '-lraylib -lGL -lm -lpthread -ldl -lrt -lX11')"

echo "Building image reference tests..."
g++ -std=c++17 -Isource \
    tests/image_reference_tests.cpp \
    source/image_reference.cpp \
    -o image_reference_tests \
    $RAYLIB_FLAGS

echo "Running image reference tests..."
./image_reference_tests
