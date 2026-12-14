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

enum class StepType {
    Initialize,
    ExtractVertex,
    InspectEdge,
    RelaxEdge,
    Complete,
    NoPath
};

// A complete copy of the algorithm state at one important event.
// Distances use long long so large path costs do not overflow int.
struct AlgorithmStep {
    StepType type = StepType::Initialize;

    std::vector<long long> dist;
    std::vector<int> prev;
    std::vector<bool> visited;
    std::vector<int> finalPath;

    int currentNode = -1;
    int activeFrom = -1;
    int activeTo = -1;

    std::string description;
};

struct DijkstraResult {
    bool valid = false;
    bool pathFound = false;

    long long distance = 0;
    std::vector<int> path;
    std::vector<long long> dist;
    std::vector<int> prev;
    std::vector<bool> visited;
    std::vector<AlgorithmStep> steps;

    std::string error;
};

bool buildAdjacencyList(
    const GraphApp& graph,
    AdjacencyList& adjacency,
    std::string& error
);

DijkstraResult runDijkstra(const GraphApp& graph);

#endif
