#include "graph.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <random>
#include <cstdint>
#include <utility>

namespace {
constexpr float NODE_RADIUS = 24.0f;
constexpr Color EDGE_DEFAULT = {104, 126, 156, 200};
constexpr Color NODE_FILL = {44, 62, 88, 255};
constexpr Color NODE_OUTLINE = {132, 162, 201, 255};
constexpr Color SOURCE_FILL = {35, 176, 125, 255};
constexpr Color SOURCE_OUTLINE = {115, 232, 185, 255};
constexpr Color TARGET_FILL = {224, 92, 112, 255};
constexpr Color TARGET_OUTLINE = {250, 155, 168, 255};
constexpr Color WEIGHT_BG = {21, 31, 46, 255};
constexpr Color TEXT_PRIMARY = {241, 246, 255, 255};

bool isValidNodeIndex(const GraphApp& graph, int index) {
    return index >= 0 && index < static_cast<int>(graph.nodes.size());
}

std::string makeNodeLabel(int index) {
    std::string label;
    int value = index + 1;
    while (value > 0) {
        --value;
        label.insert(label.begin(), static_cast<char>('A' + value % 26));
        value /= 26;
    }
    return label;
}

bool sameEdge(const Edge& edge, int u, int v, bool directed) {
    if (directed) return edge.directed && edge.u == u && edge.v == v;
    return !edge.directed &&
           ((edge.u == u && edge.v == v) || (edge.u == v && edge.v == u));
}
}

bool GraphApp::addNode(Vector2 position) {
    if (nodes.size() >= MAX_VERTICES) return false;

    // Choose the first unused default label, so deleting a vertex never
    // causes a newly created vertex to duplicate an existing custom label.
    std::string label;
    for (int candidate = 0; candidate < MAX_VERTICES; ++candidate) {
        const std::string proposed = makeNodeLabel(candidate);
        const bool used = std::any_of(nodes.begin(), nodes.end(),
            [&](const Node& node) {
                if (node.label.size() != proposed.size()) return false;
                for (std::size_t i = 0; i < proposed.size(); ++i) {
                    if (std::tolower(static_cast<unsigned char>(node.label[i])) !=
                        std::tolower(static_cast<unsigned char>(proposed[i])))
                        return false;
                }
                return true;
            });
        if (!used) {
            label = proposed;
            break;
        }
    }
    if (label.empty()) return false;

    const int newId = static_cast<int>(nodes.size());
    static std::mt19937 colorRng(std::random_device{}());
    static const float hueOffset =
        std::uniform_real_distribution<float>(0.0f, 360.0f)(colorRng);
    const float hue = std::fmod(hueOffset +
        static_cast<float>(newId) * 137.507764f, 360.0f);
    const Color nodeColor = ColorFromHSV(hue, 0.62f, 0.96f);
    nodes.push_back({newId, label, position, nodeColor});
    return true;
}

bool GraphApp::renameNode(int nodeIndex, const std::string& newLabel) {
    if (!isValidNodeIndex(*this, nodeIndex)) return false;

    std::size_t first = 0;
    while (first < newLabel.size() &&
           std::isspace(static_cast<unsigned char>(newLabel[first]))) ++first;
    std::size_t last = newLabel.size();
    while (last > first &&
           std::isspace(static_cast<unsigned char>(newLabel[last - 1]))) --last;

    const std::string label = newLabel.substr(first, last - first);
    if (label.empty() || label.size() > 12) return false;

    const auto equalIgnoreCase = [](const std::string& left,
                                    const std::string& right) {
        if (left.size() != right.size()) return false;
        for (std::size_t i = 0; i < left.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(left[i])) !=
                std::tolower(static_cast<unsigned char>(right[i]))) return false;
        }
        return true;
    };

    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (static_cast<int>(i) != nodeIndex &&
            equalIgnoreCase(nodes[i].label, label)) return false;
    }

    nodes[nodeIndex].label = label;
    return true;
}

bool GraphApp::addEdge(int u, int v, int weight) {
    if (!isValidNodeIndex(*this, u) || !isValidNodeIndex(*this, v)) return false;
    if (u == v || weight < 0) return false;
    for (Edge& edge : edges) {
        if (sameEdge(edge, u, v, directedMode)) {
            edge.weight = weight;
            return true;
        }
    }
    if (edges.size() >= MAX_EDGES) return false;
    edges.push_back({u, v, weight, directedMode});
    return true;
}

bool GraphApp::moveNode(int nodeIndex, Vector2 newPosition) {
    if (!isValidNodeIndex(*this, nodeIndex)) return false;
    nodes[nodeIndex].pos = newPosition;
    return true;
}

bool GraphApp::deleteNode(int nodeIndex) {
    if (!isValidNodeIndex(*this, nodeIndex)) return false;
    edges.erase(std::remove_if(edges.begin(), edges.end(),
        [nodeIndex](const Edge& edge) {
            return edge.u == nodeIndex || edge.v == nodeIndex;
        }), edges.end());
    nodes.erase(nodes.begin() + nodeIndex);
    for (int i = 0; i < static_cast<int>(nodes.size()); ++i) {
        nodes[i].id = i;
    }
    for (Edge& edge : edges) {
        if (edge.u > nodeIndex) --edge.u;
        if (edge.v > nodeIndex) --edge.v;
    }
    if (startNode == nodeIndex) startNode = -1;
    else if (startNode > nodeIndex) --startNode;
    if (targetNode == nodeIndex) targetNode = -1;
    else if (targetNode > nodeIndex) --targetNode;
    return true;
}

bool GraphApp::deleteEdge(int edgeIndex) {
    if (edgeIndex < 0 || edgeIndex >= static_cast<int>(edges.size())) return false;
    edges.erase(edges.begin() + edgeIndex);
    return true;
}

void GraphApp::clearGraph() {
    nodes.clear();
    edges.clear();
    startNode = -1;
    targetNode = -1;
}

void GraphApp::loadWeightedDetourSample() {
    clearGraph();
    directedMode = true;
    addNode({150.0f, 350.0f});
    addNode({350.0f, 220.0f});
    addNode({570.0f, 220.0f});
    addNode({790.0f, 350.0f});
    addEdge(0, 3, 10);
    addEdge(0, 1, 2);
    addEdge(1, 2, 2);
    addEdge(2, 3, 2);
    startNode = 0;
    targetNode = 3;
}

bool GraphApp::loadSampleGraph(int sampleIndex) {
    clearGraph();
    if (sampleIndex == 0) { loadWeightedDetourSample(); return true; }
    if (sampleIndex == 1) {
        directedMode = false;
        const Vector2 p[]={{150,220},{370,170},{610,210},{790,390},{560,540},{260,500}};
        for(Vector2 v:p) addNode(v);
        addEdge(0,1,4); addEdge(0,5,7); addEdge(1,2,3); addEdge(1,5,2);
        addEdge(2,3,6); addEdge(2,4,5); addEdge(3,4,1); addEdge(4,5,4);
        startNode=0; targetNode=3; return true;
    }
    if (sampleIndex == 2) {
        directedMode = true;
        const Vector2 p[]={{140,380},{330,190},{540,190},{760,380},{540,550},{330,550}};
        for(Vector2 v:p) addNode(v);
        addEdge(0,1,3); addEdge(0,5,8); addEdge(1,2,4); addEdge(1,5,6);
        addEdge(2,3,2); addEdge(2,4,5); addEdge(3,4,1); addEdge(5,4,2); addEdge(4,0,9);
        startNode=0; targetNode=4; return true;
    }
    clearGraph(); return false;
}

bool GraphApp::generateRandomGraph(int requestedVertexCount,
                                    int requestedEdgeCount,
                                    std::string* error) {
    std::mt19937 rng(std::random_device{}());

    const bool chooseVertexCount = requestedVertexCount < 0;
    const bool chooseEdgeCount = requestedEdgeCount < 0;
    if (!chooseVertexCount &&
        (requestedVertexCount < 2 || requestedVertexCount > MAX_VERTICES)) {
        if (error) *error = "Vertex count must be between 2 and 50.";
        return false;
    }
    if (!chooseEdgeCount &&
        (requestedEdgeCount < 1 || requestedEdgeCount > MAX_EDGES)) {
        if (error) *error = "Edge count must be between 1 and 150.";
        return false;
    }

    int vertexCount = requestedVertexCount;
    bool directed = false;
    int edgeCount = requestedEdgeCount;

    if (chooseVertexCount && chooseEdgeCount) {
        // Choose a readable random vertex count and a sparse, easy-to-follow
        // edge count (roughly n-1 up to ~1.6*n) instead of dense spiderwebs.
        std::uniform_int_distribution<int> countDistribution(5, MAX_VERTICES);
        vertexCount = countDistribution(rng);
        std::uniform_int_distribution<int> modeDistribution(0, 1);
        directed = modeDistribution(rng) == 1;
        const int maximumEdges = std::min(
            MAX_EDGES, directed ? vertexCount * (vertexCount - 1)
                                : vertexCount * (vertexCount - 1) / 2);
        const int recommendedMaxEdges = std::min(
            maximumEdges,
            std::max(vertexCount + 2, static_cast<int>(vertexCount * 1.6f)));
        std::uniform_int_distribution<int> edgeCountDistribution(
            vertexCount - 1, recommendedMaxEdges);
        edgeCount = edgeCountDistribution(rng);
    } else if (chooseEdgeCount) {
        vertexCount = requestedVertexCount;
        std::uniform_int_distribution<int> modeDistribution(0, 1);
        directed = modeDistribution(rng) == 1;
        const int maximumEdges = std::min(
            MAX_EDGES, directed ? vertexCount * (vertexCount - 1)
                                : vertexCount * (vertexCount - 1) / 2);
        if (maximumEdges < vertexCount - 1) {
            if (error) *error = "This vertex count cannot support a connected graph within the edge limit.";
            return false;
        }
        const int recommendedMaxEdges = std::min(
            maximumEdges,
            std::max(vertexCount + 2, static_cast<int>(vertexCount * 1.6f)));
        std::uniform_int_distribution<int> edgeCountDistribution(
            vertexCount - 1, recommendedMaxEdges);
        edgeCount = edgeCountDistribution(rng);
    } else if (chooseVertexCount) {
        // Keep the existing random vertex range (5-50), but only choose
        // sizes and directions that can contain the requested edge count.
        std::vector<std::pair<int, bool>> candidates;
        for (int count = 5; count <= MAX_VERTICES; ++count) {
            for (bool mode : {false, true}) {
                const int capacity = std::min(
                    MAX_EDGES, mode ? count * (count - 1)
                                    : count * (count - 1) / 2);
                if (edgeCount >= count - 1 && edgeCount <= capacity)
                    candidates.push_back({count, mode});
            }
        }
        if (candidates.empty()) {
            if (error) *error = "That edge count cannot form a guaranteed source-to-target route with 5-50 vertices.";
            return false;
        }
        std::uniform_int_distribution<std::size_t> candidateDistribution(
            0, candidates.size() - 1);
        const auto selected = candidates[candidateDistribution(rng)];
        vertexCount = selected.first;
        directed = selected.second;
    } else {
        // Keep direction random, but choose only a mode that supports the
        // exact requested number of edges.
        std::vector<bool> validModes;
        for (bool mode : {false, true}) {
            const int capacity = std::min(
                MAX_EDGES, mode ? vertexCount * (vertexCount - 1)
                                : vertexCount * (vertexCount - 1) / 2);
            if (edgeCount >= vertexCount - 1 && edgeCount <= capacity)
                validModes.push_back(mode);
        }
        if (validModes.empty()) {
            const int undirectedCapacity = std::min(
                MAX_EDGES, vertexCount * (vertexCount - 1) / 2);
            const int directedCapacity = std::min(
                MAX_EDGES, vertexCount * (vertexCount - 1));
            if (edgeCount < vertexCount - 1) {
                if (error) *error = "At least vertices - 1 edges are required to guarantee a route from source to target.";
            } else {
                if (error) *error = "The requested edge count exceeds the maximum for both graph directions (undirected: " +
                    std::to_string(undirectedCapacity) + ", directed: " +
                    std::to_string(directedCapacity) + ").";
            }
            return false;
        }
        std::uniform_int_distribution<std::size_t> modeChoice(
            0, validModes.size() - 1);
        directed = validModes[modeChoice(rng)];
    }

    const int maximumEdges = std::min(
        MAX_EDGES, directed ? vertexCount * (vertexCount - 1)
                            : vertexCount * (vertexCount - 1) / 2);
    if (edgeCount < vertexCount - 1 || edgeCount > maximumEdges) {
        if (error) *error = "The requested edge count is not valid for the selected graph size and direction.";
        return false;
    }

    clearGraph();
    directedMode = directed;

    // Scatter vertices randomly across the canvas, reducing overlaps where possible.
    std::uniform_real_distribution<float> xDistribution(65.0f, 875.0f);
    std::uniform_real_distribution<float> yDistribution(165.0f, 615.0f);
    constexpr float minimumSpacing = 58.0f;
    for (int i = 0; i < vertexCount; ++i) {
        Vector2 position{};
        bool placed = false;
        for (int attempt = 0; attempt < 2500 && !placed; ++attempt) {
            position = {xDistribution(rng), yDistribution(rng)};
            placed = true;
            for (const Node& existing : nodes) {
                const float dx = position.x - existing.pos.x;
                const float dy = position.y - existing.pos.y;
                if (dx * dx + dy * dy < minimumSpacing * minimumSpacing) {
                    placed = false;
                    break;
                }
            }
        }
        if (!placed) position = {xDistribution(rng), yDistribution(rng)};
        addNode(position);
    }

    std::vector<int> order(vertexCount);
    for (int i = 0; i < vertexCount; ++i) order[i] = i;
    std::shuffle(order.begin(), order.end(), rng);

    // A randomized path guarantees that the random source can reach its target.
    startNode = order.front();
    targetNode = order.back();
    std::uniform_int_distribution<int> weightDistribution(1, 20);
    for (int i = 0; i < vertexCount - 1; ++i)
        addEdge(order[i], order[i + 1], weightDistribution(rng));

    std::uniform_int_distribution<int> vertexDistribution(0, vertexCount - 1);
    int attempts = 0;
    while (static_cast<int>(edges.size()) < edgeCount &&
           attempts++ < edgeCount * 100) {
        const int from = vertexDistribution(rng);
        const int to = vertexDistribution(rng);
        if (from == to) continue;
        addEdge(from, to, weightDistribution(rng));
    }

    if (static_cast<int>(edges.size()) != edgeCount) {
        clearGraph();
        directedMode = directed;
        if (error) *error = "Could not create the exact requested number of unique edges.";
        return false;
    }
    if (error) error->clear();
    return true;
}
void GraphApp::drawGraph(const std::vector<Color>& edgeColors) const {
    for (std::size_t edgeIndex = 0; edgeIndex < edges.size(); ++edgeIndex) {
        const Edge& edge = edges[edgeIndex];
        const bool hasHighlightColor = edgeIndex < edgeColors.size() &&
            edgeColors[edgeIndex].a != 0;
        const Color edgeColor = hasHighlightColor
            ? edgeColors[edgeIndex] : EDGE_DEFAULT;
        const bool isStrongEdge = hasHighlightColor && edgeColor.a >= 200;
        const float lineWidth = isStrongEdge ? 4.5f : 2.5f;
        const Node& from = nodes[edge.u];
        const Node& to = nodes[edge.v];
        Vector2 direction = {to.pos.x - from.pos.x, to.pos.y - from.pos.y};
        const float length = std::sqrt(direction.x * direction.x + direction.y * direction.y);
        if (length == 0.0f) continue;
        const Vector2 unit = {direction.x / length, direction.y / length};
        const Vector2 start = {from.pos.x + unit.x * NODE_RADIUS, from.pos.y + unit.y * NODE_RADIUS};
        const Vector2 end = {to.pos.x - unit.x * NODE_RADIUS, to.pos.y - unit.y * NODE_RADIUS};

        if (edge.directed) {
            const auto drawArrow = [&](Vector2 arrowStart, Vector2 arrowEnd) {
                Vector2 arrowDirection = {arrowEnd.x - arrowStart.x,
                                          arrowEnd.y - arrowStart.y};
                const float arrowLength = std::sqrt(
                    arrowDirection.x * arrowDirection.x +
                    arrowDirection.y * arrowDirection.y);
                if (arrowLength <= 0.0f) return;
                arrowDirection.x /= arrowLength;
                arrowDirection.y /= arrowLength;
                const Vector2 arrowTip = {
                    arrowEnd.x - arrowDirection.x * 1.5f,
                    arrowEnd.y - arrowDirection.y * 1.5f};
                const Vector2 arrowBase = {
                    arrowTip.x - arrowDirection.x * 13.0f,
                    arrowTip.y - arrowDirection.y * 13.0f};
                const Vector2 perpendicular = {-arrowDirection.y,
                                                arrowDirection.x};
                const Vector2 left = {arrowBase.x + perpendicular.x * 6.5f,
                                      arrowBase.y + perpendicular.y * 6.5f};
                const Vector2 right = {arrowBase.x - perpendicular.x * 6.5f,
                                       arrowBase.y - perpendicular.y * 6.5f};
                DrawLineEx(arrowStart, arrowBase, lineWidth, edgeColor);
                DrawLineEx(arrowTip, left, lineWidth, edgeColor);
                DrawLineEx(arrowTip, right, lineWidth, edgeColor);
            };
            const Vector2 reverseStart = {
                to.pos.x - unit.x * NODE_RADIUS,
                to.pos.y - unit.y * NODE_RADIUS};
            const Vector2 reverseEnd = {
                from.pos.x + unit.x * NODE_RADIUS,
                from.pos.y + unit.y * NODE_RADIUS};
            if (edge.reversed) drawArrow(reverseStart, reverseEnd);
            else drawArrow(start, end);
            if (edge.bidirectional) {
                if (edge.reversed) drawArrow(start, end);
                else drawArrow(reverseStart, reverseEnd);
            }
        } else {
            DrawLineEx(start, end, lineWidth, edgeColor);
        }

        const float labelT = (edgeIndex % 2 == 0) ? 0.42f : 0.58f;
        const float side = ((edgeIndex / 2) % 2 == 0) ? 1.0f : -1.0f;
        const Vector2 midpoint = {
            from.pos.x + (to.pos.x - from.pos.x) * labelT - unit.y * 8.0f * side,
            from.pos.y + (to.pos.y - from.pos.y) * labelT + unit.x * 8.0f * side};
        const std::string weightText = std::to_string(edge.weight);
        const Color weightBorder = isStrongEdge ? edgeColor : Color{104, 126, 156, 220};
        const Color weightTextColor = (hasHighlightColor && !isStrongEdge)
            ? Color{180, 195, 214, 175} : TEXT_PRIMARY;
        DrawCircleV(midpoint, 13.5f, WEIGHT_BG);
        DrawRing(midpoint, 12.2f, 13.8f, 0.0f, 360.0f, 32, weightBorder);
        const int weightWidth = MeasureText(weightText.c_str(), 15);
        DrawText(weightText.c_str(), static_cast<int>(midpoint.x) - weightWidth / 2,
                 static_cast<int>(midpoint.y) - 7, 15, weightTextColor);
    }

    for (const Node& node : nodes) {
        Color fill = NODE_FILL;
        Color outline = NODE_OUTLINE;
        if (node.id == startNode) {
            fill = SOURCE_FILL;
            outline = SOURCE_OUTLINE;
        } else if (node.id == targetNode) {
            fill = TARGET_FILL;
            outline = TARGET_OUTLINE;
        }
        DrawCircleV(node.pos, NODE_RADIUS, fill);
        DrawRing(node.pos, NODE_RADIUS - 1.5f, NODE_RADIUS + 0.8f, 0.0f, 360.0f, 40, outline);
        const int textWidth = MeasureText(node.label.c_str(), 19);
        DrawText(node.label.c_str(), static_cast<int>(node.pos.x) - textWidth / 2,
                 static_cast<int>(node.pos.y) - 9, 19, TEXT_PRIMARY);
    }
}
