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

void testVertexColors() {
    GraphApp graph;
    addVertices(graph, 8);
    bool assigned = true;
    bool distinct = true;
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        const Color c = graph.nodes[i].color;
        assigned = assigned && c.a == 255;
        for (std::size_t j = 0; j < i; ++j) {
            const Color other = graph.nodes[j].color;
            const int dr = static_cast<int>(c.r) - other.r;
            const int dg = static_cast<int>(c.g) - other.g;
            const int db = static_cast<int>(c.b) - other.b;
            distinct = distinct && dr*dr + dg*dg + db*db > 2500;
        }
    }
    expect(assigned, "vertex colors: normal creation assigns a color",
           "Every newly created vertex should have an opaque color.");
    expect(distinct, "vertex colors: nearby vertices have distinct colors",
           "The first eight vertices should have clearly different colors.");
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


void testGraphFileRoundTrip() {
    const std::string path = "dijkstra_graph_io_test.txt";
    GraphApp original;
    original.directedMode = true;
    original.addNode({123.25f, 234.5f});
    original.addNode({456.75f, 345.125f});
    original.renameNode(0, "Start Node");
    original.renameNode(1, "Finish");
    original.addEdge(0, 1, 17);
    original.edges[0].bidirectional = true;
    original.edges[0].reversed = true;
    original.startNode = 0;
    original.targetNode = 1;

    std::string error;
    const bool saved = saveGraphToFile(original, path, error);
    expect(saved, "graph file: saves a valid graph", error);

    GraphApp loaded;
    const bool opened = loadGraphFromFile(loaded, path, error);
    expect(opened, "graph file: loads a saved graph", error);
    if (opened) {
        expect(loaded.directedMode && loaded.nodes.size() == 2 &&
                   loaded.edges.size() == 1,
               "graph file: restores graph mode and counts",
               "Expected a directed graph with two vertices and one edge.");
        expect(loaded.nodes[0].label == "Start Node" &&
                   loaded.nodes[1].label == "Finish",
               "graph file: restores custom vertex labels",
               "Vertex labels were not preserved.");
        expect(loaded.nodes[0].pos.x == 123.25f &&
                   loaded.nodes[1].pos.y == 345.125f,
               "graph file: restores vertex positions",
               "Vertex positions were not preserved.");
        expect(loaded.edges[0].weight == 17 &&
                   loaded.edges[0].directed &&
                   loaded.edges[0].bidirectional &&
                   loaded.edges[0].reversed,
               "graph file: restores edge weight and direction settings",
               "Edge properties were not preserved.");
        expect(loaded.startNode == 0 && loaded.targetNode == 1,
               "graph file: restores source and target",
               "Source/target selection was not preserved.");
    }
    std::remove(path.c_str());
}

void testInvalidGraphFileDoesNotReplaceGraph() {
    const std::string path = "dijkstra_graph_io_invalid_test.txt";
    {
        std::ofstream output(path);
        output << "DIGRAPH 1\n"
               << "MODE 0\n"
               << "NODES 2\n"
               << "NODE \"A\" 100 100\n"
               << "NODE \"a\" 200 100\n"
               << "EDGES 0\n"
               << "SELECTION -1 -1\n";
    }

    GraphApp existing;
    existing.addNode({50.0f, 60.0f});
    existing.renameNode(0, "Keep");
    std::string error;
    const bool loaded = loadGraphFromFile(existing, path, error);

    expect(!loaded && !error.empty(),
           "graph file: rejects duplicate labels ignoring case",
           "Expected the invalid file to be rejected.");
    expect(existing.nodes.size() == 1 && existing.nodes[0].label == "Keep",
           "graph file: failed load leaves current graph unchanged",
           "The original graph must remain intact after a failed load.");
    std::remove(path.c_str());
}


void testAdjacencyMatrixImport() {
    const std::string path = "dijkstra_matrix_import_test.txt";
    {
        std::ofstream output(path);
        output << "mAtRiX 3 uNdIrEcTeD\n"
               << "0 4 0\n"
               << "4 0 2\n"
               << "0 2 0\n"
               << "sElEcTiOn 1 3\n";
    }
    GraphApp graph;
    std::string error;
    const bool loaded = loadGraphFromFile(graph, path, error);
    expect(loaded, "matrix import: loads a valid undirected matrix", error);
    if (loaded) {
        expect(!graph.directedMode && graph.nodes.size() == 3 &&
                   graph.edges.size() == 2,
               "matrix import: creates vertices and nonzero edges",
               "Expected three vertices and two undirected edges.");
        expect(graph.edges[0].weight == 4 && graph.edges[1].weight == 2,
               "matrix import: preserves edge weights",
               "Imported edge weights did not match the matrix.");
        expect(graph.startNode == 0 && graph.targetNode == 2,
               "matrix import: restores optional source and target",
               "Expected source vertex 1 and target vertex 3.");
        expect(graph.nodes[0].label == "1" && graph.nodes[2].label == "3",
               "matrix import: assigns numeric vertex labels",
               "Expected labels 1 through 3.");
    }
    std::remove(path.c_str());
}

void testEdgeListImport() {
    const std::string path = "dijkstra_edge_list_import_test.txt";
    {
        std::ofstream output(path);
        output << "edge_list 4 3 directed\n"
               << "1 2 0\n"
               << "2 3 5\n"
               << "3 4 7\n"
               << "selection 2 4\n";
    }
    GraphApp graph;
    std::string error;
    const bool loaded = loadGraphFromFile(graph, path, error);
    expect(loaded, "edge list import: loads a directed edge list", error);
    if (loaded) {
        expect(graph.directedMode && graph.nodes.size() == 4 &&
                   graph.edges.size() == 3,
               "edge list import: creates expected graph structure",
               "Expected four vertices and three directed edges.");
        expect(graph.edges[0].weight == 0 && graph.edges[1].weight == 5,
               "edge list import: supports zero and positive weights",
               "Expected edge weights 0 and 5.");
        expect(graph.startNode == 1 && graph.targetNode == 3,
               "edge list import: restores optional source and target",
               "Expected source vertex 2 and target vertex 4.");
        expect(graph.edges[0].u == 0 && graph.edges[0].v == 1,
               "edge list import: converts 1-based endpoints",
               "Expected input edge 1 2 to become indices 0 and 1.");
    }
    std::remove(path.c_str());
}

void testInvalidMatrixImportDoesNotReplaceGraph() {
    const std::string path = "dijkstra_invalid_matrix_test.txt";
    {
        std::ofstream output(path);
        output << "MATRIX 2 UNDIRECTED\n"
               << "0 4\n"
               << "2 0\n";
    }
    GraphApp graph;
    graph.addNode({40.0f, 50.0f});
    graph.renameNode(0, "Keep");
    std::string error;
    const bool loaded = loadGraphFromFile(graph, path, error);
    expect(!loaded && !error.empty(),
           "matrix import: rejects asymmetric undirected matrix",
           "Expected the invalid matrix to be rejected.");
    expect(graph.nodes.size() == 1 && graph.nodes[0].label == "Keep",
           "matrix import: invalid file leaves current graph unchanged",
           "The existing graph should not be replaced.");
    std::remove(path.c_str());
}

void testBuiltInSamplesAndRandomGraph() {
    GraphApp graph;
    expect(graph.loadSampleGraph(0) && graph.nodes.size() == 4 &&
               graph.startNode == 0 && graph.targetNode == 3,
           "sample presets: loads weighted detour graph",
           "Expected the existing four-vertex weighted detour sample.");
    expect(graph.loadSampleGraph(1) && !graph.directedMode &&
               graph.nodes.size() == 6 && graph.edges.size() == 8,
           "sample presets: loads undirected network",
           "Expected a six-vertex undirected sample with eight edges.");
    expect(graph.loadSampleGraph(2) && graph.directedMode &&
               graph.nodes.size() == 6 && graph.edges.size() == 9,
           "sample presets: loads directed network",
           "Expected a six-vertex directed sample with nine edges.");

    bool validCounts = true, validEndpoints = true, validWeights = true, pathExists = true;
    for (int run = 0; run < 20; ++run) {
        expect(graph.generateRandomGraph(),
               "random graph: generates without fixed size parameters",
               "Generation unexpectedly failed.");
        const int count = static_cast<int>(graph.nodes.size());
        validCounts = validCounts && count >= 5 && count <= MAX_VERTICES &&
            graph.edges.size() >= static_cast<std::size_t>(count - 1) &&
            graph.edges.size() <= MAX_EDGES;
        validEndpoints = validEndpoints && graph.startNode >= 0 &&
            graph.startNode < count && graph.targetNode >= 0 &&
            graph.targetNode < count && graph.startNode != graph.targetNode;
        for (const Edge& edge : graph.edges)
            validWeights = validWeights && edge.weight >= 1 && edge.weight <= 20 &&
                edge.u >= 0 && edge.u < count && edge.v >= 0 &&
                edge.v < count && edge.u != edge.v &&
                edge.directed == graph.directedMode;
        const DijkstraResult result = runDijkstra(graph);
        pathExists = pathExists && result.valid && result.pathFound;
    }
    expect(validCounts, "random graph: varies counts within program limits",
           "Expected 5-50 vertices and n-1 to 150 edges.");
    expect(validEndpoints, "random graph: chooses distinct source and target",
           "Source and target must be valid and different.");
    expect(validWeights, "random graph: creates valid weighted edges in either mode",
           "Found invalid endpoints, directions, or weights.");
    expect(pathExists, "random graph: guarantees a route from source to target",
           "Dijkstra could not find a path in a generated graph.");
}
void testRandomGraphCustomCounts() {
    GraphApp graph;
    std::string error;

    expect(graph.generateRandomGraph(8, 12, &error),
           "random graph: accepts custom vertex and edge counts", error);
    expect(graph.nodes.size() == 8 && graph.edges.size() == 12,
           "random graph: uses both requested counts",
           "Expected exactly 8 vertices and 12 edges.");
    expect(graph.startNode >= 0 && graph.targetNode >= 0 &&
               graph.startNode != graph.targetNode &&
               runDijkstra(graph).pathFound,
           "random graph: custom graph still has a source-to-target route",
           "Expected valid distinct selections and a reachable target.");

    expect(graph.generateRandomGraph(7, -1, &error) &&
               graph.nodes.size() == 7 &&
               graph.edges.size() >= 6 && graph.edges.size() <= MAX_EDGES,
           "random graph: randomizes edge count when only vertices are specified",
           error);

    expect(graph.generateRandomGraph(-1, 10, &error) &&
               graph.edges.size() == 10 && graph.nodes.size() >= 5 &&
               graph.nodes.size() <= 11,
           "random graph: randomizes vertex count when only edges are specified",
           error);

    expect(graph.generateRandomGraph(-1, -1, &error),
           "random graph: retains default random generation", error);

    expect(!graph.generateRandomGraph(1, 1, &error) && !error.empty(),
           "random graph: rejects too few vertices", error);
    expect(!graph.generateRandomGraph(8, 4, &error) && !error.empty(),
           "random graph: rejects too few edges for a guaranteed route", error);
    expect(!graph.generateRandomGraph(8, 151, &error) && !error.empty(),
           "random graph: rejects edge counts above the limit", error);
}
void testInvalidGraphStructure() {
    GraphApp selfLoop;
    addVertices(selfLoop, 2);
    selfLoop.edges.push_back({0, 0, 3, true});
    selfLoop.startNode = 0;
    selfLoop.targetNode = 1;
    const DijkstraResult selfLoopResult = runDijkstra(selfLoop);
    expect(!selfLoopResult.valid &&
               selfLoopResult.error.find("self-loops") != std::string::npos,
           "validation: rejects self-loop edges",
           "Expected a clear self-loop validation error.");

    GraphApp duplicate;
    addVertices(duplicate, 2);
    duplicate.edges.push_back({0, 1, 3, true});
    duplicate.edges.push_back({0, 1, 5, true});
    duplicate.startNode = 0;
    duplicate.targetNode = 1;
    const DijkstraResult duplicateResult = runDijkstra(duplicate);
    expect(!duplicateResult.valid &&
               duplicateResult.error.find("duplicate") != std::string::npos,
           "validation: rejects duplicate directed edges",
           "Expected a clear duplicate-edge validation error.");

    GraphApp invalidDirectionFlags;
    addVertices(invalidDirectionFlags, 2);
    invalidDirectionFlags.edges.push_back({0, 1, 3, false, false, true});
    invalidDirectionFlags.startNode = 0;
    invalidDirectionFlags.targetNode = 1;
    const DijkstraResult flagsResult = runDijkstra(invalidDirectionFlags);
    expect(!flagsResult.valid &&
               flagsResult.error.find("direction flags") != std::string::npos,
           "validation: rejects direction flags on undirected edges",
           "Expected a clear direction-flag validation error.");
}

void testDuplicateEdgeListImport() {
    const std::string path = "dijkstra_duplicate_edge_list_test.txt";
    {
        std::ofstream output(path);
        output << "EDGE_LIST 3 2 UNDIRECTED\n"
               << "1 2 4\n"
               << "2 1 7\n";
    }

    GraphApp existing;
    addVertices(existing, 1);
    existing.renameNode(0, "Keep");
    std::string error;
    const bool loaded = loadGraphFromFile(existing, path, error);
    expect(!loaded && error.find("duplicate") != std::string::npos,
           "edge list import: rejects reversed duplicate in undirected graph",
           error);
    expect(existing.nodes.size() == 1 && existing.nodes[0].label == "Keep",
           "edge list import: duplicate input does not replace current graph",
           "The existing graph should remain unchanged.");
    std::remove(path.c_str());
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
    testVertexColors();
    testCustomVertexLabels();
    testGraphFileRoundTrip();
    testInvalidGraphFileDoesNotReplaceGraph();
    testAdjacencyMatrixImport();
    testEdgeListImport();
    testInvalidMatrixImportDoesNotReplaceGraph();
    testBuiltInSamplesAndRandomGraph();
    testRandomGraphCustomCounts();
    testInvalidGraphStructure();
    testDuplicateEdgeListImport();
    testInvalidInputs();

    if (failures == 0) {
        std::cout << "\nAll Dijkstra tests passed.\n";
        return 0;
    }

    std::cerr << "\n" << failures << " test assertion(s) failed.\n";
    return 1;
}
