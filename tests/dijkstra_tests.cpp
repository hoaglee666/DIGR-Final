#include "dijkstra.h"
#include "graph_io.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {
int failures = 0;

void expect(bool condition, const std::string& testName, const std::string& detail) {
    if (condition) {
        std::cout << "[PASS] " << testName << '\n';
    } else {
        std::cerr << "[FAIL] " << testName << ": " << detail << '\n';
        ++failures;
    }
}

void addVertices(GraphApp& graph, int count) {
    for (int i = 0; i < count; ++i) {
        graph.addNode({static_cast<float>(i * 50), 100.0f});
    }
}

void testWeightedDetourSample() {
    GraphApp graph;
    graph.loadWeightedDetourSample();

    const DijkstraResult result = runDijkstra(graph);
    const std::vector<int> expectedPath = {0, 1, 2, 3};

    expect(result.valid && result.pathFound,
           "weighted detour: result is valid and a path exists",
           result.error);
    expect(result.distance == 6,
           "weighted detour: shortest distance is 6",
           "Expected distance 6.");
    expect(result.path == expectedPath,
           "weighted detour: chooses A -> B -> C -> D",
           "Expected vertex indices {0, 1, 2, 3}.");
    expect(!result.steps.empty() && result.steps.back().type == StepType::Complete,
           "weighted detour: records a completion step",
           "The final recorded step should be Complete.");
}

void testUnreachableTarget() {
    GraphApp graph;
    graph.directedMode = true;
    addVertices(graph, 3);
    graph.addEdge(0, 1, 4);
    graph.startNode = 0;
    graph.targetNode = 2;

    const DijkstraResult result = runDijkstra(graph);

    expect(result.valid && !result.pathFound,
           "unreachable target: reports no path",
           "Expected a valid run with pathFound=false.");
    expect(!result.steps.empty() && result.steps.back().type == StepType::NoPath,
           "unreachable target: records a NoPath step",
           "The final recorded step should be NoPath.");
}

void testUndirectedTraversal() {
    GraphApp graph;
    graph.directedMode = false;
    addVertices(graph, 2);
    graph.addEdge(0, 1, 7);
    graph.startNode = 1;
    graph.targetNode = 0;

    const DijkstraResult result = runDijkstra(graph);

    expect(result.valid && result.pathFound && result.distance == 7,
           "undirected graph: can travel against the stored edge order",
           "Expected a path from vertex 1 to vertex 0 with distance 7.");
    expect(result.path == std::vector<int>({1, 0}),
           "undirected graph: reconstructs reverse traversal",
           "Expected vertex indices {1, 0}.");
}

void testZeroWeightEdge() {
    GraphApp graph;
    graph.directedMode = true;
    addVertices(graph, 3);
    graph.addEdge(0, 1, 0);
    graph.addEdge(1, 2, 4);
    graph.addEdge(0, 2, 5);
    graph.startNode = 0;
    graph.targetNode = 2;

    const DijkstraResult result = runDijkstra(graph);

    expect(result.valid && result.pathFound && result.distance == 4,
           "zero-weight edge: accepts weight 0 and finds the cheaper route",
           "Expected shortest distance 4.");
    expect(result.path == std::vector<int>({0, 1, 2}),
           "zero-weight edge: uses the zero-cost first edge",
           "Expected vertex indices {0, 1, 2}.");
}

void testSourceEqualsTarget() {
    GraphApp graph;
    addVertices(graph, 1);
    graph.startNode = 0;
    graph.targetNode = 0;

    const DijkstraResult result = runDijkstra(graph);

    expect(result.valid && result.pathFound && result.distance == 0,
           "source equals target: returns distance 0",
           "Expected a valid path with distance 0.");
    expect(result.path == std::vector<int>({0}),
           "source equals target: path contains only the source",
           "Expected vertex index {0}.");
}

void testDirectedTraversal() {
    GraphApp graph;
    graph.directedMode = true;
    addVertices(graph, 2);
    graph.addEdge(0, 1, 3);
    graph.startNode = 1;
    graph.targetNode = 0;

    const DijkstraResult result = runDijkstra(graph);

    expect(result.valid && !result.pathFound,
           "directed graph: cannot travel against an edge",
           "Expected no path from vertex 1 to vertex 0.");
}

void testCustomVertexLabels() {
    GraphApp graph;
    addVertices(graph, 3);

    expect(graph.renameNode(0, " Start "),
           "custom labels: trims surrounding whitespace",
           "Expected the label to be trimmed and accepted.");
    expect(graph.nodes[0].label == "Start",
           "custom labels: stores the trimmed label",
           "Expected label 'Start'.");

    expect(!graph.renameNode(1, "start"),
           "custom labels: rejects duplicate labels regardless of case",
           "Expected duplicate 'start' to be rejected.");
    expect(!graph.renameNode(1, "   "),
           "custom labels: rejects empty labels",
           "Expected whitespace-only label to be rejected.");
    expect(!graph.renameNode(1, "This label is too long"),
           "custom labels: enforces the 12-character limit",
           "Expected an overlong label to be rejected.");

    expect(graph.renameNode(1, "Finish"),
           "custom labels: accepts a distinct label",
           "Expected label 'Finish' to be accepted.");
    graph.deleteNode(0);
    expect(graph.nodes.size() == 2 && graph.nodes[0].label == "Finish",
           "custom labels: preserves labels when another vertex is deleted",
           "Deleting a different vertex must not reset custom labels.");

    graph.addNode({200.0f, 100.0f});
    expect(graph.nodes.back().label != "Finish",
           "custom labels: new vertices receive an unused default label",
           "A newly created vertex must not duplicate an existing label.");

    GraphApp caseInsensitive;
    addVertices(caseInsensitive, 1);
    caseInsensitive.renameNode(0, "a");
    caseInsensitive.addNode({100.0f, 100.0f});
    expect(caseInsensitive.nodes[1].label != "A",
           "custom labels: default labels avoid case-insensitive collisions",
           "A custom lowercase 'a' must prevent the default uppercase 'A'.");
}

void testInvalidInputs() {
    GraphApp emptyGraph;
    const DijkstraResult emptyResult = runDijkstra(emptyGraph);
    expect(!emptyResult.valid && !emptyResult.error.empty(),
           "validation: rejects an empty graph",
           "Expected an invalid result with an explanatory error.");

    GraphApp missingSelection;
    addVertices(missingSelection, 1);
    const DijkstraResult selectionResult = runDijkstra(missingSelection);
    expect(!selectionResult.valid && !selectionResult.error.empty(),
           "validation: rejects missing source/target",
           "Expected an invalid result with an explanatory error.");

    GraphApp negativeWeight;
    addVertices(negativeWeight, 2);
    negativeWeight.edges.push_back({0, 1, -1, true});
    negativeWeight.startNode = 0;
    negativeWeight.targetNode = 1;
    const DijkstraResult negativeResult = runDijkstra(negativeWeight);
    expect(!negativeResult.valid && !negativeResult.error.empty(),
           "validation: rejects a negative edge weight",
           "Expected an invalid result with an explanatory error.");

    GraphApp invalidEndpoint;
    addVertices(invalidEndpoint, 2);
    invalidEndpoint.edges.push_back({0, 5, 1, true});
    invalidEndpoint.startNode = 0;
    invalidEndpoint.targetNode = 1;
    const DijkstraResult endpointResult = runDijkstra(invalidEndpoint);
    expect(!endpointResult.valid && !endpointResult.error.empty(),
           "validation: rejects an out-of-range edge endpoint",
           "Expected an invalid result with an explanatory error.");
}
}

int main() {
    testWeightedDetourSample();
    testUnreachableTarget();
    testUndirectedTraversal();
    testZeroWeightEdge();
    testSourceEqualsTarget();
    testDirectedTraversal();
    testCustomVertexLabels();
    testInvalidInputs();

    if (failures == 0) {
        std::cout << "\nAll Dijkstra tests passed.\n";
        return 0;
    }

    std::cerr << "\n" << failures << " test assertion(s) failed.\n";
    return 1;
}
