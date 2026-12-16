#ifndef GRAPH_H
#define GRAPH_H

#include "raylib.h"

#include <string>
#include <vector>

constexpr int MAX_VERTICES = 50;
constexpr int MAX_EDGES = 150;

struct Node {
    int id;
    std::string label;
    Vector2 pos;
    Color color = {0, 0, 0, 0};
};

struct Edge {
    int u;
    int v;
    int weight;
    bool directed;
    bool bidirectional = false;
    bool reversed = false;
};

struct GraphApp {
    std::vector<Node> nodes;
    std::vector<Edge> edges;

    int startNode = -1;
    int targetNode = -1;
    bool directedMode = false;

    bool addNode(Vector2 position);
    bool addEdge(int u, int v, int weight);
    bool renameNode(int nodeIndex, const std::string& newLabel);
    bool moveNode(int nodeIndex, Vector2 newPosition);
    bool deleteNode(int nodeIndex);
    bool deleteEdge(int edgeIndex);
    void clearGraph();
    void loadWeightedDetourSample();
    bool loadSampleGraph(int sampleIndex);
    bool generateRandomGraph(int requestedVertexCount = -1,\n                            int requestedEdgeCount = -1,\n                            std::string* error = nullptr);
    void drawGraph(const std::vector<Color>& edgeColors = {}) const;
};

#endif
