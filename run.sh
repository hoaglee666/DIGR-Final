
#!/bin/bash

g++ -std=c++17 \
    source/main.cpp \
    source/graph.cpp \
    source/editor.cpp \
    source/renderer.cpp \
    -o dijkstra \
    -lraylib -lGL -lm -lpthread -ldl -lrt -lX11

if [ $? -eq 0 ]; then
    echo "Compilation successful!"
    ./dijkstra
else
    echo "Compilation failed!"
fi
