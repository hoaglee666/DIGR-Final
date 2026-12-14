#ifndef DIJKSTRA_H
#define DIJKSTRA_H

#include "graph.h"

#include <string>
#include <vector>

struct AdjacentVertex {
    int vertex;
    int weight;
};

using AdjacencyList = std::vector<std::vector<AdjacentVertex>>;

bool buildAdjacencyList(
    const GraphApp& graph,
    AdjacencyList& adjacency,
    std::string& error
);

#endif
