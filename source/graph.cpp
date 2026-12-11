#include "graph.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float NODE_RADIUS = 24.0f;

bool isValidNodeIndex(const GraphApp &graph, int index) {
  return index >= 0 && index < static_cast<int>(graph.nodes.size());
}

bool sameEdge(const Edge &edge, int u, int v, bool directed) {
  if (directed) {
    // a -> b diff b -> a
    return edge.u == u && edge.v == v;
  }

  return (edge.u == u && edge.v == v) || (edge.u == v && edge.v == u);
}
} // namespace

bool GraphApp::addNode(Vector2 position) {
  if (nodes.size() >= MAX_VERTICES)
    return false;

  int newId = static_cast<int>(nodes.size());

  Node newNode;
  newNode.id = newId;
  newNode.label = std::string(1, 'A' + newId);
  newNode.pos = position;

  nodes.push_back(newNode);

  return true;
}

bool GraphApp::addEdge(int u, int v, int weight) {
  // both end refer to exist vertices
  if (!isValidNodeIndex(*this, u) || !isValidNodeIndex(*this, v))
    return false;

  // self loop not allw
  if (u == v)
    return false;

  // nega weight not all, zero okay
  if (weight < 0)
    return false;

  // check if connect exist
  for (Edge &edge : edges) {
    if (sameEdge(edge, u, v, directedMode)) {
      // update instead of dupli
      edge.weight = weight;
      return true;
    }
  }

  if (edges.size() >= MAX_EDGES)
    return false;

  Edge newEdge;
  newEdge.u = u;
  newEdge.v = v;
  newEdge.weight = weight;
  newEdge.directed = directedMode;

  edges.push_back(newEdge);

  return true;
}

bool GraphApp::moveNode(int nodeIndex, Vector2 newPosition) {
  if (!isValidNodeIndex(*this, nodeIndex))
    return false;

  nodes[nodeIndex].pos = newPosition;
  return true;
}

bool GraphApp::deleteNode(int nodeIndex) {
  if (!isValidNodeIndex(*this, nodeIndex))
    return false;

  // remove all edge connected to this vertex
  edges.erase(std::remove_if(edges.begin(), edges.end(),
                             [nodeIndex](const Edge &edge) {
                               return edge.u == nodeIndex ||
                                      edge.v == nodeIndex;
                             }

                             ),
              edges.end());

  // remove vertex
  nodes.erase(nodes.begin() + nodeIndex);

  // reassign ids and labels to match new vec pos
  for (int i = 0; i < static_cast<int>(nodes.size()); ++i) {
    nodes[i].id = i;
    nodes[i].label = std::string(1, 'A' + 1);
  }

  // update edge end after vert pos shift
  for (Edge &edge : edges) {
    if (edge.u > nodeIndex)
      --edge.u;

    if (edge.v > nodeIndex)
      --edge.v;
  }

  // clear or update source and target
  if (startNode == nodeIndex)
    startNode = -1;
  else if (startNode > nodeIndex)
    --startNode;

  if (targetNode == nodeIndex)
    targetNode = -1;
  else if (targetNode > nodeIndex)
    --targetNode;

  return true;
}

bool GraphApp::deleteEdge(int edgeIndex) {
  if (edgeIndex < 0 || edgeIndex >= static_cast<int>(edges.size()))
    return false;

  edges.erase(edges.begin() + edgeIndex);
  return true;
}

void GraphApp::clearGraph() {
  nodes.clear();
  edges.clear();

  startNode = -1;
  targetNode = -1;
}

void GraphApp::drawGraph() const {
  // draw edge 1st so verti appear on top
  for (const Edge &edge : edges) {
    const Node &from = nodes[edge.u];
    const Node &to = nodes[edge.v];

    Vector2 direction = {
        to.pos.x - from.pos.x,
        to.pos.y - from.pos.y,
    };

    float length =
        std::sqrt(direction.x * direction.x + direction.y * direction.y);

    if (length == 0.0f)
      continue;

    Vector2 unitDirection = {direction.x / length, direction.y / length};

    // shorten line so it does not run through vertex
    Vector2 start = {from.pos.x + unitDirection.x * NODE_RADIUS,
                     from.pos.y + unitDirection.y * NODE_RADIUS};

    Vector2 end = {to.pos.x - unitDirection.x * NODE_RADIUS,
                   to.pos.y - unitDirection.y * NODE_RADIUS};

    DrawLineEx(start, end, 3.0f, DARKGRAY);

    // drww arrowed
    if (edge.directed) {
      Vector2 perpendicular = {-unitDirection.y, unitDirection.x};

      Vector2 arrowBase = {end.x - unitDirection.x * 12.0f,
                           end.y - unitDirection.y * 12.0f};

      Vector2 left = {arrowBase.x + perpendicular.x * 6.0f,
                      arrowBase.y + perpendicular.y * 6.0f};

      Vector2 right = {
          arrowBase.x - perpendicular.x * 6.0f,
          arrowBase.y - perpendicular.y * 6.0f,
      };

      DrawTriangle(end, left, right, DARKGRAY);
    }

    // draw the edge weight near middle of conn
    Vector2 midpoint = {(from.pos.x + to.pos.x) / 2.0f,
                        (from.pos.y + to.pos.y) / 2.0f};

    std::string weightText = std::to_string(edge.weight);

    DrawCircle(static_cast<int>(midpoint.x), static_cast<int>(midpoint.y),
               12.0f, RAYWHITE);

    DrawText(weightText.c_str(), static_cast<int>(midpoint.x) - 5,
             static_cast<int>(midpoint.y) - 7, 16, BLACK);
  }

  // draw verti on top edge
  for (const Node &node : nodes) {
    Color fillColor = LIGHTGRAY;

    if (node.id == startNode) {
      fillColor = GREEN;
    } else if (node.id == targetNode)
      fillColor = RED;

    DrawCircleV(node.pos, NODE_RADIUS, fillColor);
    DrawCircleLines(static_cast<int>(node.pos.x), static_cast<int>(node.pos.y),
                    NODE_RADIUS, DARKGRAY);

    int textWidth = MeasureText(node.label.c_str(), 20);

    DrawText(node.label.c_str(), static_cast<int>(node.pos.x) - textWidth / 2,
             static_cast<int>(node.pos.y) - 10, 20, BLACK);
  }
}