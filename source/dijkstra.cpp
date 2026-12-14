#include "dijkstra.h"

bool buildAdjacencyList(
    const GraphApp& graph,
    AdjacencyList& adjacency,
    std::string& error
) {
    adjacency.clear();
    error.clear();

    const int vertexCount = static_cast<int>(graph.nodes.size());
    adjacency.resize(vertexCount);

    for (const Edge& edge : graph.edges) {
        if (edge.u < 0 || edge.v < 0 ||
            edge.u >= vertexCount || edge.v >= vertexCount) {
            error = "Invalid edge: vertex index is out of range.";
            adjacency.clear();
            return false;
        }

        if (edge.weight < 0) {
            error = "Invalid edge: negative weights are not allowed.";
            adjacency.clear();
            return false;
        }

        adjacency[edge.u].push_back({edge.v, edge.weight});

        if (!edge.directed) {
            adjacency[edge.v].push_back({edge.u, edge.weight});
        }
    }

    return true;
}
