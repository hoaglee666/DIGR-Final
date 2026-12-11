#!/bin/bash

g++ -std=c++17 \
    source/main.cpp \
    source/graph.cpp \
    -o dijkstra \
    -lraylib -lGL -lm -lpthread -ldl -lrt -lX11

if [ $? -eq 0 ]; then
    ./dijkstra
else
    echo "Compilation failed!"
fi