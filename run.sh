#!/bin/bash

g++ -std=c++17 \
    source/main.cpp \
    source/graph.cpp \
    source/graph_io.cpp \
    source/editor.cpp \
    source/renderer.cpp \
    source/image_reference.cpp \
    source/dijkstra.cpp \
    source/playback.cpp \
    source/graph_io.cpp \
    -o dijkstra \
    -lraylib -lGL -lm -lpthread -ldl -lrt -lX11

if [ $? -eq 0 ]; then
    ./dijkstra
else
    echo "Compilation failed!"
fi
