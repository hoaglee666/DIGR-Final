#!/bin/bash
set -e

# Run from the repository root, regardless of the caller's current directory.
cd "$(dirname "$0")/.."

TEST_BINARY="$(mktemp /tmp/dijkstra-tests.XXXXXX)"
trap 'rm -f "$TEST_BINARY"' EXIT

g++ -std=c++17 \
    -Isource \
    tests/dijkstra_tests.cpp \
    source/graph.cpp \
    source/graph_io.cpp \
    source/dijkstra.cpp \
    -o "$TEST_BINARY" \
    -lraylib -lGL -lm -lpthread -ldl -lrt -lX11

"$TEST_BINARY"
