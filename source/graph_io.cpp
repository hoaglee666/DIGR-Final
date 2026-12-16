#include "graph_io.h"

#include <cmath>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <limits>
#include <string>
#include <vector>

namespace {
bool validIndex(int index, std::size_t count) {
    return index >= 0 && index < static_cast<int>(count);
}

bool validSelection(int index, std::size_t count) {
    return index == -1 || validIndex(index, count);
}

bool validLabel(const std::string& label) {
    if (label.empty() || label.size() > 12) return false;
    for (unsigned char character : label) {
        if (std::isspace(character) && label.size() == 0) return false;
    }
    return true;
}

bool labelsMatchIgnoreCase(const std::string& left,
                           const std::string& right) {
    if (left.size() != right.size()) return false;
    for (std::size_t i = 0; i < left.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(left[i])) !=
            std::tolower(static_cast<unsigned char>(right[i]))) return false;
    }
    return true;
}

bool validateGraph(const GraphApp& graph, std::string& error) {
    if (graph.nodes.size() > MAX_VERTICES) {
        error = "The graph exceeds the vertex limit.";
        return false;
    }
    if (graph.edges.size() > MAX_EDGES) {
        error = "The graph exceeds the edge limit.";
        return false;
    }
    if (!validSelection(graph.startNode, graph.nodes.size()) ||
        !validSelection(graph.targetNode, graph.nodes.size())) {
        error = "The selected source or target is invalid.";
        return false;
    }

    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        const Node& node = graph.nodes[i];
        if (!validLabel(node.label)) {
            error = "A vertex label is empty or longer than 12 characters.";
            return false;
        }
        if (!std::isfinite(node.pos.x) || !std::isfinite(node.pos.y)) {
            error = "A vertex has an invalid position.";
            return false;
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (labelsMatchIgnoreCase(node.label, graph.nodes[j].label)) {
                error = "Vertex labels must be unique (case-insensitive).";
                return false;
            }
        }
    }

    for (std::size_t i = 0; i < graph.edges.size(); ++i) {
        const Edge& edge = graph.edges[i];
        if (!validIndex(edge.u, graph.nodes.size()) ||
            !validIndex(edge.v, graph.nodes.size()) || edge.u == edge.v) {
            error = "An edge has an invalid endpoint.";
            return false;
        }
        if (edge.weight < 0) {
            error = "Edge weights cannot be negative.";
            return false;
        }
        if (!edge.directed && (edge.bidirectional || edge.reversed)) {
            error = "An undirected edge has invalid direction settings.";
            return false;
        }
        for (std::size_t j = 0; j < i; ++j) {
            const Edge& previous = graph.edges[j];
            const bool duplicate = edge.directed
                ? previous.directed && previous.u == edge.u && previous.v == edge.v
                : !previous.directed &&
                    ((previous.u == edge.u && previous.v == edge.v) ||
                     (previous.u == edge.v && previous.v == edge.u));
            if (duplicate) {
                error = "The graph contains a duplicate edge.";
                return false;
            }
        }
    }
    return true;
}
}

bool saveGraphToFile(const GraphApp& graph, const std::string& path,
                     std::string& error) {
    if (path.empty()) {
        error = "Enter a file path.";
        return false;
    }
    if (!validateGraph(graph, error)) return false;

    std::ofstream output(path);
    if (!output) {
        error = "Could not open the file for writing.";
        return false;
    }

    output << "DIGRAPH 1\n";
    output << "MODE " << (graph.directedMode ? 1 : 0) << '\n';
    output << "NODES " << graph.nodes.size() << '\n';
    output << std::setprecision(std::numeric_limits<float>::max_digits10);
    for (const Node& node : graph.nodes) {
        output << "NODE " << std::quoted(node.label) << ' '
               << node.pos.x << ' ' << node.pos.y << '\n';
    }
    output << "EDGES " << graph.edges.size() << '\n';
    for (const Edge& edge : graph.edges) {
        output << "EDGE " << edge.u << ' ' << edge.v << ' ' << edge.weight
               << ' ' << (edge.directed ? 1 : 0)
               << ' ' << (edge.bidirectional ? 1 : 0)
               << ' ' << (edge.reversed ? 1 : 0) << '\n';
    }
    output << "SELECTION " << graph.startNode << ' '
           << graph.targetNode << '\n';

    if (!output) {
        error = "An error occurred while writing the graph file.";
        return false;
    }
    error.clear();
    return true;
}

bool loadGraphFromFile(GraphApp& graph, const std::string& path,
                       std::string& error) {
    if (path.empty()) {
        error = "Enter a file path.";
        return false;
    }

    std::ifstream input(path);
    if (!input) {
        error = "Could not open the file.";
        return false;
    }

    GraphApp loaded;
    std::string token;
    int version = 0;
    int mode = 0;
    int nodeCount = 0;
    int edgeCount = 0;

    if (!(input >> token >> version) || token != "DIGRAPH" || version != 1) {
        error = "Unsupported file format or version.";
        return false;
    }
    if (!(input >> token >> mode) || token != "MODE" ||
        (mode != 0 && mode != 1)) {
        error = "Invalid graph mode section.";
        return false;
    }
    loaded.directedMode = mode == 1;

    if (!(input >> token >> nodeCount) || token != "NODES" ||
        nodeCount < 0 || nodeCount > MAX_VERTICES) {
        error = "Invalid vertex count.";
        return false;
    }
    loaded.nodes.reserve(static_cast<std::size_t>(nodeCount));
    for (int i = 0; i < nodeCount; ++i) {
        Node node{};
        if (!(input >> token >> std::quoted(node.label) >>
              node.pos.x >> node.pos.y) || token != "NODE") {
            error = "Invalid vertex data.";
            return false;
        }
        node.id = i;
        loaded.nodes.push_back(node);
    }

    if (!(input >> token >> edgeCount) || token != "EDGES" ||
        edgeCount < 0 || edgeCount > MAX_EDGES) {
        error = "Invalid edge count.";
        return false;
    }
    loaded.edges.reserve(static_cast<std::size_t>(edgeCount));
    for (int i = 0; i < edgeCount; ++i) {
        Edge edge{};
        int directed = 0;
        int bidirectional = 0;
        int reversed = 0;
        if (!(input >> token >> edge.u >> edge.v >> edge.weight >>
              directed >> bidirectional >> reversed) || token != "EDGE" ||
            (directed != 0 && directed != 1) ||
            (bidirectional != 0 && bidirectional != 1) ||
            (reversed != 0 && reversed != 1)) {
            error = "Invalid edge data.";
            return false;
        }
        edge.directed = directed == 1;
        edge.bidirectional = bidirectional == 1;
        edge.reversed = reversed == 1;
        loaded.edges.push_back(edge);
    }

    if (!(input >> token >> loaded.startNode >> loaded.targetNode) ||
        token != "SELECTION") {
        error = "Invalid source/target selection section.";
        return false;
    }

    input >> std::ws;
    if (!input.eof()) {
        error = "Unexpected extra data at the end of the file.";
        return false;
    }

    if (!validateGraph(loaded, error)) return false;

    graph = std::move(loaded);
    error.clear();
    return true;
}
