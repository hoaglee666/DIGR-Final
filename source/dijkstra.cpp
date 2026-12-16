#include "dijkstra.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

namespace {
constexpr long long INF = std::numeric_limits<long long>::max() / 4;

void recordStep(
    DijkstraResult& result,
    StepType type,
    int currentNode,
    int activeFrom,
    int activeTo,
    const std::string& description
) {
    AlgorithmStep step;
    step.type = type;
    step.dist = result.dist;
    step.prev = result.prev;
    step.visited = result.visited;
    step.finalPath = result.path;
    step.currentNode = currentNode;
    step.activeFrom = activeFrom;
    step.activeTo = activeTo;
    step.description = description;

    result.steps.push_back(std::move(step));
}

bool reconstructPath(
    int source,
    int target,
    const std::vector<int>& prev,
    std::vector<int>& path
) {
    path.clear();

    int current = target;
    for (int count = 0; count <= static_cast<int>(prev.size()); ++count) {
        path.push_back(current);

        if (current == source) {
            std::reverse(path.begin(), path.end());
            return true;
        }

        if (current < 0 || current >= static_cast<int>(prev.size())) {
            path.clear();
            return false;
        }

        current = prev[current];
        if (current == -1) {
            path.clear();
            return false;
        }
    }

    // The guard prevents an invalid predecessor cycle from looping forever.
    path.clear();
    return false;
}
}

bool buildAdjacencyList(
    const GraphApp& graph,
    AdjacencyList& adjacency,
    std::string& error
) {
    adjacency.clear();
    error.clear();

    const int vertexCount = static_cast<int>(graph.nodes.size());
    if (vertexCount > MAX_VERTICES) {
        error = "Invalid graph: the vertex limit has been exceeded.";
        return false;
    }
    if (graph.edges.size() > MAX_EDGES) {
        error = "Invalid graph: the edge limit has been exceeded.";
        return false;
    }
    adjacency.resize(vertexCount);

    for (std::size_t i = 0; i < graph.edges.size(); ++i) {
        const Edge& edge = graph.edges[i];
        if (edge.u < 0 || edge.v < 0 ||
            edge.u >= vertexCount || edge.v >= vertexCount) {
            error = "Invalid edge: vertex index is out of range.";
            adjacency.clear();
            return false;
        }

        if (edge.u == edge.v) {
            error = "Invalid edge: self-loops are not allowed.";
            adjacency.clear();
            return false;
        }

        if (edge.weight < 0) {
            error = "Invalid edge: negative weights are not allowed.";
            adjacency.clear();
            return false;
        }

        if (!edge.directed && (edge.bidirectional || edge.reversed)) {
            error = "Invalid edge: an undirected edge cannot have direction flags.";
            adjacency.clear();
            return false;
        }

        for (std::size_t j = 0; j < i; ++j) {
            const Edge& previous = graph.edges[j];
            const bool duplicate = edge.directed
                ? previous.directed && previous.u == edge.u &&
                      previous.v == edge.v
                : !previous.directed &&
                      ((previous.u == edge.u && previous.v == edge.v) ||
                       (previous.u == edge.v && previous.v == edge.u));
            if (duplicate) {
                error = "Invalid graph: duplicate edges are not allowed.";
                adjacency.clear();
                return false;
            }
        }

        if (!edge.directed || edge.bidirectional) {
            adjacency[edge.u].push_back({edge.v, edge.weight});
            adjacency[edge.v].push_back({edge.u, edge.weight});
        } else if (edge.reversed) {
            adjacency[edge.v].push_back({edge.u, edge.weight});
        } else {
            adjacency[edge.u].push_back({edge.v, edge.weight});
        }
    }

    return true;
}

DijkstraResult runDijkstra(const GraphApp& graph) {
    DijkstraResult result;

    const int vertexCount = static_cast<int>(graph.nodes.size());

    if (vertexCount == 0) {
        result.error = "The graph is empty. Add at least one vertex.";
        return result;
    }

    if (graph.startNode < 0 || graph.startNode >= vertexCount ||
        graph.targetNode < 0 || graph.targetNode >= vertexCount) {
        result.error = "Select a valid source and target vertex before running Dijkstra.";
        return result;
    }

    AdjacencyList adjacency;
    if (!buildAdjacencyList(graph, adjacency, result.error)) {
        return result;
    }

    const int source = graph.startNode;
    const int target = graph.targetNode;

    result.valid = true;
    result.dist.assign(vertexCount, INF);
    result.prev.assign(vertexCount, -1);
    result.visited.assign(vertexCount, false);
    result.dist[source] = 0;

    recordStep(
        result,
        StepType::Initialize,
        source,
        -1,
        -1,
        "Initialize all distances to INF, set the source distance to 0, and add it to the min-priority queue."
    );

    // Pair ordering makes the smallest distance come out first.
    // Vertex index breaks ties consistently.
    using QueueEntry = std::pair<long long, int>;
    std::priority_queue<
        QueueEntry,
        std::vector<QueueEntry>,
        std::greater<QueueEntry>
    > minQueue;

    minQueue.push({0, source});

    while (!minQueue.empty()) {
        const auto [storedDistance, current] = minQueue.top();
        minQueue.pop();

        // A better route may have been found after this entry was queued.
        if (storedDistance != result.dist[current]) continue;

        // Do not process a vertex more than once.
        if (result.visited[current]) continue;

        result.visited[current] = true;
        recordStep(
            result,
            StepType::ExtractVertex,
            current,
            -1,
            -1,
            "Extract vertex " + graph.nodes[current].label +
            " with the smallest tentative distance (" +
            std::to_string(result.dist[current]) + ") and finalize it."
        );

        // Once the target is finalized, its shortest distance is confirmed.
        if (current == target) break;

        for (const AdjacentVertex& adjacent : adjacency[current]) {
            const int neighbor = adjacent.vertex;
            const int weight = adjacent.weight;

            if (result.visited[neighbor]) {
                recordStep(
                    result,
                    StepType::InspectEdge,
                    current,
                    current,
                    neighbor,
                    "Inspect edge " + graph.nodes[current].label + " -> " +
                    graph.nodes[neighbor].label +
                    ". The destination is already finalized, so it is skipped."
                );
                continue;
            }

            // Protect the INF sentinel from arithmetic overflow.
            if (result.dist[current] > INF - weight) {
                recordStep(
                    result,
                    StepType::InspectEdge,
                    current,
                    current,
                    neighbor,
                    "Inspect edge " + graph.nodes[current].label + " -> " +
                    graph.nodes[neighbor].label +
                    ". The candidate distance is too large to represent."
                );
                continue;
            }

            const long long candidate = result.dist[current] + weight;

            if (candidate < result.dist[neighbor]) {
                const long long oldDistance = result.dist[neighbor];
                result.dist[neighbor] = candidate;
                result.prev[neighbor] = current;
                minQueue.push({candidate, neighbor});

                std::string oldText = oldDistance == INF
                    ? "INF"
                    : std::to_string(oldDistance);

                recordStep(
                    result,
                    StepType::RelaxEdge,
                    current,
                    current,
                    neighbor,
                    "Relax edge " + graph.nodes[current].label + " -> " +
                    graph.nodes[neighbor].label + ": update distance from " +
                    oldText + " to " + std::to_string(candidate) +
                    " and set predecessor to " + graph.nodes[current].label + "."
                );
            } else {
                const std::string candidateText = std::to_string(candidate);
                const std::string currentText = result.dist[neighbor] == INF
                    ? "INF"
                    : std::to_string(result.dist[neighbor]);

                recordStep(
                    result,
                    StepType::InspectEdge,
                    current,
                    current,
                    neighbor,
                    "Inspect edge " + graph.nodes[current].label + " -> " +
                    graph.nodes[neighbor].label + ": candidate distance " +
                    candidateText + " does not improve the current distance " +
                    currentText + "."
                );
            }
        }
    }

    if (result.dist[target] == INF) {
        result.pathFound = false;
        result.error = "No path exists from " + graph.nodes[source].label +
                       " to " + graph.nodes[target].label + ".";
        recordStep(
            result,
            StepType::NoPath,
            target,
            -1,
            -1,
            result.error
        );
        return result;
    }

    if (!reconstructPath(source, target, result.prev, result.path)) {
        result.valid = false;
        result.error = "The predecessor data could not be used to reconstruct the path.";
        result.steps.clear();
        return result;
    }

    result.pathFound = true;
    result.distance = result.dist[target];

    std::string pathText;
    for (std::size_t i = 0; i < result.path.size(); ++i) {
        if (i > 0) pathText += " -> ";
        pathText += graph.nodes[result.path[i]].label;
    }

    recordStep(
        result,
        StepType::Complete,
        target,
        -1,
        -1,
        "Shortest path found: " + pathText +
        ". Total distance = " + std::to_string(result.distance) + "."
    );

    return result;
}
