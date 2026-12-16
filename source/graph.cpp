#include "graph.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <random>

namespace {
constexpr float NODE_RADIUS = 24.0f;
constexpr Color EDGE_DEFAULT = {145, 164, 187, 255};
constexpr Color NODE_FILL = {54, 76, 103, 255};
constexpr Color NODE_OUTLINE = {135, 159, 190, 255};
constexpr Color SOURCE_FILL = {35, 176, 125, 255};
constexpr Color TARGET_FILL = {224, 92, 112, 255};
constexpr Color WEIGHT_BG = {31, 43, 59, 255};
constexpr Color TEXT_PRIMARY = {239, 245, 255, 255};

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
    nodes.push_back({newId, label, position});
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

bool GraphApp::generateRandomGraph(int vertexCount, int edgeCount) {
    if(vertexCount<2 || vertexCount>MAX_VERTICES ||
       edgeCount<vertexCount-1 || edgeCount>MAX_EDGES) return false;
    const bool directed=directedMode;
    clearGraph(); directedMode=directed;
    constexpr float cx=470,cy=390,rx=350,ry=205,kPi=3.14159265358979323846f;
    for(int i=0;i<vertexCount;++i) {
        const float angle=-kPi/2+2*kPi*static_cast<float>(i)/vertexCount;
        addNode({cx+rx*std::cos(angle),cy+ry*std::sin(angle)});
    }
    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> weight(1,20),vertex(0,vertexCount-1);
    for(int i=0;i<vertexCount-1;++i) addEdge(i,i+1,weight(rng));
    int created=vertexCount-1,attempts=0;
    while(created<edgeCount && attempts++<edgeCount*30) {
        int from=vertex(rng),to=vertex(rng);
        if(from==to) continue;
        const std::size_t before=edges.size();
        if(addEdge(from,to,weight(rng)) && edges.size()>before) ++created;
    }
    if(created!=edgeCount) { clearGraph(); directedMode=directed; return false; }
    startNode=0; targetNode=vertexCount-1; return true;
}

void GraphApp::drawGraph(const std::vector<Color>& edgeColors) const {
    for (std::size_t edgeIndex = 0; edgeIndex < edges.size(); ++edgeIndex) {
        const Edge& edge = edges[edgeIndex];
        const Color edgeColor = edgeIndex < edgeColors.size() ? edgeColors[edgeIndex] : EDGE_DEFAULT;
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
                    arrowTip.x - arrowDirection.x * 12.0f,
                    arrowTip.y - arrowDirection.y * 12.0f};
                const Vector2 perpendicular = {-arrowDirection.y,
                                                arrowDirection.x};
                const Vector2 left = {arrowBase.x + perpendicular.x * 6.0f,
                                      arrowBase.y + perpendicular.y * 6.0f};
                const Vector2 right = {arrowBase.x - perpendicular.x * 6.0f,
                                       arrowBase.y - perpendicular.y * 6.0f};
                DrawLineEx(arrowStart, arrowBase, 3.0f, edgeColor);
                DrawLineEx(arrowTip, left, 3.0f, edgeColor);
                DrawLineEx(arrowTip, right, 3.0f, edgeColor);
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
            DrawLineEx(start, end, 3.0f, edgeColor);
        }

        const Vector2 midpoint = {(from.pos.x + to.pos.x) / 2.0f,
                                  (from.pos.y + to.pos.y) / 2.0f};
        const std::string weightText = std::to_string(edge.weight);
        DrawCircleV(midpoint, 13.0f, WEIGHT_BG);
        DrawCircleLines(static_cast<int>(midpoint.x), static_cast<int>(midpoint.y),
                        13.0f, Color{90, 112, 140, 255});
        const int weightWidth = MeasureText(weightText.c_str(), 16);
        DrawText(weightText.c_str(), static_cast<int>(midpoint.x) - weightWidth / 2,
                 static_cast<int>(midpoint.y) - 8, 16, TEXT_PRIMARY);
    }

    for (const Node& node : nodes) {
        Color fill = NODE_FILL;
        if (node.id == startNode) fill = SOURCE_FILL;
        else if (node.id == targetNode) fill = TARGET_FILL;
        DrawCircleV(node.pos, NODE_RADIUS, fill);
        DrawCircleLines(static_cast<int>(node.pos.x), static_cast<int>(node.pos.y),
                        NODE_RADIUS, NODE_OUTLINE);
        const int textWidth = MeasureText(node.label.c_str(), 20);
        DrawText(node.label.c_str(), static_cast<int>(node.pos.x) - textWidth / 2,
                 static_cast<int>(node.pos.y) - 10, 20, TEXT_PRIMARY);
    }
}
