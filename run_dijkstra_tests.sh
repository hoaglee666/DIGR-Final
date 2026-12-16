#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"

RAYLIB_FLAGS="$(pkg-config --cflags --libs raylib 2>/dev/null || echo '-lraylib -lGL -lm -lpthread -ldl -lrt -lX11')"

echo "Building Dijkstra tests..."
g++ -std=c++17 -Isource \
    tests/dijkstra_tests.cpp \
    source/graph.cpp \
    source/graph_io.cpp \
    source/dijkstra.cpp \
    -o dijkstra_tests \
    $RAYLIB_FLAGS

echo "Running Dijkstra tests..."
./dijkstra_tests
