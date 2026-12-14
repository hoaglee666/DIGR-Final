#include "graph.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float NODE_RADIUS = 24.0f;

bool isValidNodeIndex(const GraphApp& graph, int index) {
    return index >= 0 && index < static_cast<int>(graph.nodes.size());
}

std::string makeNodeLabel(int index) {
    // Spreadsheet-style labels: A ... Z, AA ... AX (for 50 vertices).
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

    const int newId = static_cast<int>(nodes.size());
    nodes.push_back({newId, makeNodeLabel(newId), position});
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

    edges.erase(
        std::remove_if(edges.begin(), edges.end(),
            [nodeIndex](const Edge& edge) {
                return edge.u == nodeIndex || edge.v == nodeIndex;
            }),
        edges.end()
    );

    nodes.erase(nodes.begin() + nodeIndex);

    for (int i = 0; i < static_cast<int>(nodes.size()); ++i) {
        nodes[i].id = i;
        nodes[i].label = makeNodeLabel(i);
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

    // The direct route A -> D costs 10.
    // The three-edge route A -> B -> C -> D costs only 6.
    addNode({150.0f, 350.0f}); // A
    addNode({350.0f, 220.0f}); // B
    addNode({570.0f, 220.0f}); // C
    addNode({790.0f, 350.0f}); // D

    addEdge(0, 3, 10);
    addEdge(0, 1, 2);
    addEdge(1, 2, 2);
    addEdge(2, 3, 2);

    startNode = 0;
    targetNode = 3;
}

void GraphApp::drawGraph(const std::vector<Color>& edgeColors) const {
    for (std::size_t edgeIndex = 0; edgeIndex < edges.size(); ++edgeIndex) {
        const Edge& edge = edges[edgeIndex];
        const Color edgeColor = edgeIndex < edgeColors.size() ? edgeColors[edgeIndex] : DARKGRAY;
        const Node& from = nodes[edge.u];
        const Node& to = nodes[edge.v];

        Vector2 direction = {to.pos.x - from.pos.x, to.pos.y - from.pos.y};
        const float length = std::sqrt(direction.x * direction.x +
                                       direction.y * direction.y);
        if (length == 0.0f) continue;

        const Vector2 unit = {direction.x / length, direction.y / length};
        const Vector2 start = {from.pos.x + unit.x * NODE_RADIUS,
                               from.pos.y + unit.y * NODE_RADIUS};
        const Vector2 end = {to.pos.x - unit.x * NODE_RADIUS,
                             to.pos.y - unit.y * NODE_RADIUS};

        if (edge.directed) {
            // Stop the line at the arrow base and place the arrow tip just
            // outside the destination vertex so the vertex cannot cover it.
            const Vector2 arrowTip = {
                to.pos.x - unit.x * (NODE_RADIUS + 1.5f),
                to.pos.y - unit.y * (NODE_RADIUS + 1.5f)
            };
            const Vector2 arrowBase = {
                arrowTip.x - unit.x * 12.0f,
                arrowTip.y - unit.y * 12.0f
            };
            const Vector2 perpendicular = {-unit.y, unit.x};
            const Vector2 left = {
                arrowBase.x + perpendicular.x * 6.0f,
                arrowBase.y + perpendicular.y * 6.0f
            };
            const Vector2 right = {
                arrowBase.x - perpendicular.x * 6.0f,
                arrowBase.y - perpendicular.y * 6.0f
            };

            DrawLineEx(start, arrowBase, 3.0f, edgeColor);

            // Draw the arrowhead as two strokes instead of a filled triangle.
            // This keeps it clearly visible against the vertex and background.
            DrawLineEx(arrowTip, left, 3.0f, edgeColor);
            DrawLineEx(arrowTip, right, 3.0f, edgeColor);
        } else {
            DrawLineEx(start, end, 3.0f, edgeColor);
        }

        const Vector2 midpoint = {(from.pos.x + to.pos.x) / 2.0f,
                                  (from.pos.y + to.pos.y) / 2.0f};
        const std::string weightText = std::to_string(edge.weight);
        DrawCircleV(midpoint, 12.0f, RAYWHITE);
        DrawText(weightText.c_str(), static_cast<int>(midpoint.x) - 5,
                 static_cast<int>(midpoint.y) - 7, 16, BLACK);
    }

    for (const Node& node : nodes) {
        Color fill = LIGHTGRAY;
        if (node.id == startNode) fill = GREEN;
        else if (node.id == targetNode) fill = RED;

        DrawCircleV(node.pos, NODE_RADIUS, fill);
        DrawCircleLines(static_cast<int>(node.pos.x),
                        static_cast<int>(node.pos.y), NODE_RADIUS, DARKGRAY);

        const int textWidth = MeasureText(node.label.c_str(), 20);
        DrawText(node.label.c_str(), static_cast<int>(node.pos.x) - textWidth / 2,
                 static_cast<int>(node.pos.y) - 10, 20, BLACK);
    }
}
