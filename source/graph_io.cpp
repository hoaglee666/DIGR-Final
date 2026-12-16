#include "graph_io.h"

#include <cmath>
#include <cctype>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace {
std::string upperToken(std::string value) {
    for (char& character : value)
        character = static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
    return value;
}

bool validIndex(int index, std::size_t count) {
    return index >= 0 && index < static_cast<int>(count);
}

bool validSelection(int index, std::size_t count) {
    return index == -1 || validIndex(index, count);
}

bool validLabel(const std::string& label) {
    if (label.empty() || label.size() > 12) return false;
    for (unsigned char character : label) {
        if (!std::isspace(character)) return true;
    }
    return false;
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

Vector2 importedNodePosition(int index, int count) {
    constexpr float kPi = 3.14159265358979323846f;
    constexpr float CENTER_X = 470.0f;
    constexpr float CENTER_Y = 390.0f;
    constexpr float RADIUS_X = 350.0f;
    constexpr float RADIUS_Y = 205.0f;
    const float angle = -kPi / 2.0f +
        (2.0f * kPi * static_cast<float>(index) / static_cast<float>(count));
    return {CENTER_X + RADIUS_X * std::cos(angle),
            CENTER_Y + RADIUS_Y * std::sin(angle)};
}

bool createImportedVertices(GraphApp& graph, int count, std::string& error) {
    if (count < 1 || count > MAX_VERTICES) {
        error = "Imported vertex count must be between 1 and 50.";
        return false;
    }
    for (int i = 0; i < count; ++i) {
        if (!graph.addNode(importedNodePosition(i, count))) {
            error = "Could not create imported vertices.";
            return false;
        }
        if (!graph.renameNode(i, std::to_string(i + 1))) {
            error = "Could not assign imported vertex labels.";
            return false;
        }
    }
    graph.startNode = -1;
    graph.targetNode = -1;
    return true;
}

bool readDirectionMode(std::istream& input, bool& directed,
                        std::string& error) {
    std::string mode;
    if (!(input >> mode) || (upperToken(mode) != "DIRECTED" && upperToken(mode) != "UNDIRECTED")) {
        error = "Expected DIRECTED or UNDIRECTED after the format header.";
        return false;
    }
    directed = upperToken(mode) == "DIRECTED";
    return true;
}

bool loadNativeGraph(std::istream& input, GraphApp& loaded,
                     std::string& error) {
    std::string token;
    int version = 0;
    int mode = 0;
    int nodeCount = 0;
    int edgeCount = 0;

    if (!(input >> token >> version) || upperToken(token) != "DIGRAPH" || version != 1) {
        error = "Unsupported native graph format or version.";
        return false;
    }
    if (!(input >> token >> mode) || upperToken(token) != "MODE" ||
        (mode != 0 && mode != 1)) {
        error = "Invalid graph mode section.";
        return false;
    }
    loaded.directedMode = mode == 1;

    if (!(input >> token >> nodeCount) || upperToken(token) != "NODES" ||
        nodeCount < 0 || nodeCount > MAX_VERTICES) {
        error = "Invalid vertex count.";
        return false;
    }
    loaded.nodes.reserve(static_cast<std::size_t>(nodeCount));
    for (int i = 0; i < nodeCount; ++i) {
        Node node{};
        if (!(input >> token >> std::quoted(node.label) >>
              node.pos.x >> node.pos.y) || upperToken(token) != "NODE") {
            error = "Invalid vertex data.";
            return false;
        }
        node.id = i;
        loaded.nodes.push_back(node);
    }

    if (!(input >> token >> edgeCount) || upperToken(token) != "EDGES" ||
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
              directed >> bidirectional >> reversed) || upperToken(token) != "EDGE" ||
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
        upperToken(token) != "SELECTION") {
        error = "Invalid source/target selection section.";
        return false;
    }
    return true;
}

bool readOptionalSelection(std::istream& input, GraphApp& graph,
                           std::string& error) {
    std::string token;
    if (!(input >> token)) { input.clear(); return true; }
    int source = -1, target = -1;
    if (upperToken(token) != "SELECTION" || !(input >> source >> target)) {
        error = "Expected SELECTION followed by source and target vertex numbers.";
        return false;
    }
    const int count = static_cast<int>(graph.nodes.size());
    if ((source != -1 && (source < 1 || source > count)) ||
        (target != -1 && (target < 1 || target > count))) {
        error = "Source and target must be -1 or valid 1-based vertex numbers.";
        return false;
    }
    graph.startNode = source == -1 ? -1 : source - 1;
    graph.targetNode = target == -1 ? -1 : target - 1;
    return true;
}

bool loadAdjacencyMatrix(std::istream& input, GraphApp& loaded,
                         std::string& error) {
    int count = 0;
    bool directed = false;
    if (!(input >> count) || !readDirectionMode(input, directed, error))
        return false;
    if (!createImportedVertices(loaded, count, error)) return false;
    loaded.directedMode = directed;

    std::vector<std::vector<int>> matrix(
        static_cast<std::size_t>(count),
        std::vector<int>(static_cast<std::size_t>(count), 0));
    for (int row = 0; row < count; ++row) {
        for (int column = 0; column < count; ++column) {
            int weight = 0;
            if (!(input >> weight) || weight < 0) {
                error = "The adjacency matrix contains missing or negative weights.";
                return false;
            }
            matrix[row][column] = weight;
        }
    }

    for (int i = 0; i < count; ++i) {
        if (matrix[i][i] != 0) {
            error = "Self-loops are not supported; matrix diagonal values must be 0.";
            return false;
        }
        if (!directed) {
            for (int j = i + 1; j < count; ++j) {
                if (matrix[i][j] != matrix[j][i]) {
                    error = "An undirected adjacency matrix must be symmetric.";
                    return false;
                }
            }
        }
    }

    for (int i = 0; i < count; ++i) {
        const int firstColumn = directed ? 0 : i + 1;
        for (int j = firstColumn; j < count; ++j) {
            const int weight = matrix[i][j];
            if (weight > 0 && !loaded.addEdge(i, j, weight)) {
                error = "The adjacency matrix creates too many edges.";
                return false;
            }
        }
    }
    return readOptionalSelection(input, loaded, error);
}

bool loadEdgeList(std::istream& input, GraphApp& loaded,
                  std::string& error) {
    int nodeCount = 0;
    int edgeCount = 0;
    bool directed = false;
    if (!(input >> nodeCount >> edgeCount) ||
        !readDirectionMode(input, directed, error)) return false;
    if (edgeCount < 0 || edgeCount > MAX_EDGES) {
        error = "Imported edge count must be between 0 and 150.";
        return false;
    }
    if (!createImportedVertices(loaded, nodeCount, error)) return false;
    loaded.directedMode = directed;

    for (int i = 0; i < edgeCount; ++i) {
        int from = 0;
        int to = 0;
        int weight = 0;
        if (!(input >> from >> to >> weight)) {
            error = "The edge list contains an incomplete edge.";
            return false;
        }
        --from;
        --to;
        if (weight < 0 || from < 0 || to < 0 ||
            from >= nodeCount || to >= nodeCount || from == to) {
            error = "An edge has an invalid endpoint or negative weight.";
            return false;
        }
        for (const Edge& existing : loaded.edges) {
            const bool duplicate = directed
                ? existing.u == from && existing.v == to
                : ((existing.u == from && existing.v == to) ||
                   (existing.u == to && existing.v == from));
            if (duplicate) {
                error = "The edge list contains a duplicate edge.";
                return false;
            }
        }
        if (!loaded.addEdge(from, to, weight)) {
            error = "The edge list exceeds the edge limit.";
            return false;
        }
    }
    return readOptionalSelection(input, loaded, error);
}

bool hasOnlyTrailingWhitespace(std::istream& input) {
    input >> std::ws;
    return input.eof();
}
}

bool saveGraphToFile(const GraphApp& graph, const std::string& path,
                     std::string& error) {
    if (path.empty()) {
        error = "Enter a file path.";
        return false;
    }
    if (!validateGraph(graph, error)) return false;

    const std::filesystem::path outputPath(path);
    const std::filesystem::path parent = outputPath.parent_path();
    if (!parent.empty()) {
        std::error_code directoryError;
        std::filesystem::create_directories(parent, directoryError);
        if (directoryError) {
            error = "Could not create output directory: " + directoryError.message();
            return false;
        }
    }

    std::ofstream output(outputPath);
    if (!output) {
        error = "Could not open the file for writing. Check that the folder exists.";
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

    std::string format;
    if (!(input >> format)) {
        error = "The graph file is empty.";
        return false;
    }
    input.clear();
    input.seekg(0);

    GraphApp loaded;
    bool success = false;
    if (upperToken(format) == "DIGRAPH") {
        success = loadNativeGraph(input, loaded, error);
    } else if (upperToken(format) == "MATRIX") {
        std::string header;
        input >> header;
        success = loadAdjacencyMatrix(input, loaded, error);
    } else if (upperToken(format) == "EDGE_LIST") {
        std::string header;
        input >> header;
        success = loadEdgeList(input, loaded, error);
    } else {
        error = "Unknown graph format. Use DIGRAPH, MATRIX, or EDGE_LIST.";
        return false;
    }

    if (!success) return false;
    if (!hasOnlyTrailingWhitespace(input)) {
        error = "Unexpected extra data at the end of the file.";
        return false;
    }
    if (!validateGraph(loaded, error)) return false;

    graph = std::move(loaded);
    error.clear();
    return true;
}
