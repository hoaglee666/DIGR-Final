#include "renderer.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

namespace {
constexpr Rectangle CANVAS = {20.0f, 92.0f, 900.0f, 570.0f};
constexpr Rectangle PANEL = {940.0f, 92.0f, 320.0f, 570.0f};
constexpr Rectangle MODE_BUTTON = {330.0f, 20.0f, 170.0f, 48.0f};
constexpr Rectangle CLEAR_BUTTON = {515.0f, 20.0f, 125.0f, 48.0f};
constexpr Rectangle SAMPLE_BUTTON = {650.0f, 20.0f, 150.0f, 48.0f};
constexpr float NODE_RADIUS = 24.0f;
constexpr long long INF = std::numeric_limits<long long>::max() / 4;

void drawButton(Rectangle rect, const char* label, bool active = false) {
    DrawRectangleRounded(rect, 0.18f, 8,
        active ? Color{55, 110, 170, 255} : Color{225, 230, 237, 255});
    const int width = MeasureText(label, 15);
    DrawText(label, static_cast<int>(rect.x + (rect.width - width) / 2),
             static_cast<int>(rect.y + 17), 15, active ? RAYWHITE : DARKGRAY);
}

std::string distanceText(long long distance) {
    return distance >= INF ? "INF" : std::to_string(distance);
}

void drawHighlightedConnection(Vector2 from, Vector2 to, float thickness, Color color) {
    const float dx = to.x - from.x;
    const float dy = to.y - from.y;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length <= NODE_RADIUS * 2.0f) return;

    const float ux = dx / length;
    const float uy = dy / length;
    const Vector2 start = {from.x + ux * NODE_RADIUS, from.y + uy * NODE_RADIUS};
    const Vector2 end = {to.x - ux * NODE_RADIUS, to.y - uy * NODE_RADIUS};
    DrawLineEx(start, end, thickness, color);
}

bool edgeMatchesPath(const Edge& edge, const std::vector<int>& path,
                     std::size_t index) {
    if (index + 1 >= path.size()) return false;
    const int from = path[index];
    const int to = path[index + 1];
    return edge.u == from && edge.v == to ||
           (!edge.directed && edge.u == to && edge.v == from);
}

void drawAlgorithmOverlay(const GraphApp& graph, const AlgorithmStep* step) {
    if (!step) return;

    // Draw the final route first so it remains visible beneath the active edge.
    if (step->type == StepType::Complete) {
        for (const Edge& edge : graph.edges) {
            for (std::size_t i = 0; i + 1 < step->finalPath.size(); ++i) {
                if (edgeMatchesPath(edge, step->finalPath, i)) {
                    drawHighlightedConnection(graph.nodes[edge.u].pos, graph.nodes[edge.v].pos,
                                              8.0f, Color{35, 155, 90, 255});
                }
            }
        }
    }

    if (step->activeFrom >= 0 && step->activeTo >= 0 &&
        step->activeFrom < static_cast<int>(graph.nodes.size()) &&
        step->activeTo < static_cast<int>(graph.nodes.size())) {
        const Vector2 from = graph.nodes[step->activeFrom].pos;
        const Vector2 to = graph.nodes[step->activeTo].pos;
        drawHighlightedConnection(from, to, 7.0f, ORANGE);
    }

    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        const Vector2 p = graph.nodes[i].pos;
        if (i < step->visited.size() && step->visited[i]) {
            DrawCircleLines(static_cast<int>(p.x), static_cast<int>(p.y),
                            NODE_RADIUS + 4.0f, Color{35, 155, 90, 255});
        }
        if (static_cast<int>(i) == step->currentNode) {
            DrawCircleLines(static_cast<int>(p.x), static_cast<int>(p.y),
                            NODE_RADIUS + 8.0f, ORANGE);
            DrawCircleLines(static_cast<int>(p.x), static_cast<int>(p.y),
                            NODE_RADIUS + 12.0f, ORANGE);
        }

        if (i < step->dist.size()) {
            const std::string label = "d=" + distanceText(step->dist[i]);
            const int width = MeasureText(label.c_str(), 15);
            DrawRectangle(static_cast<int>(p.x) - width / 2 - 4,
                          static_cast<int>(p.y) + 29, width + 8, 20, RAYWHITE);
            DrawText(label.c_str(), static_cast<int>(p.x) - width / 2,
                     static_cast<int>(p.y) + 31, 15, DARKBLUE);
        }
    }
}

void drawSelection(const GraphApp& graph, const EditorState& editor) {
    if (editor.selectedNode >= 0 &&
        editor.selectedNode < static_cast<int>(graph.nodes.size())) {
        const Vector2 p = graph.nodes[editor.selectedNode].pos;
        DrawCircleLines(static_cast<int>(p.x), static_cast<int>(p.y),
                        NODE_RADIUS + 5.0f, BLUE);
    }

    if (editor.selectedEdge >= 0 &&
        editor.selectedEdge < static_cast<int>(graph.edges.size())) {
        const Edge& edge = graph.edges[editor.selectedEdge];
        DrawLineEx(graph.nodes[edge.u].pos, graph.nodes[edge.v].pos, 6.0f, BLUE);
    }

    if (editor.edgeStartNode >= 0 &&
        editor.edgeStartNode < static_cast<int>(graph.nodes.size())) {
        const Vector2 p = graph.nodes[editor.edgeStartNode].pos;
        DrawCircleLines(static_cast<int>(p.x), static_cast<int>(p.y),
                        NODE_RADIUS + 8.0f, ORANGE);
    }
}

void drawDistanceTable(const GraphApp& graph, const AlgorithmStep* step) {
    DrawText("VERTEX", 960, 160, 14, GRAY);
    DrawText("DIST", 1045, 160, 14, GRAY);
    DrawText("PREV", 1140, 160, 14, GRAY);
    DrawLine(960, 182, 1240, 182, LIGHTGRAY);

    if (!step) {
        DrawText("Press RUN to calculate the shortest path.", 960, 205, 14, GRAY);
        DrawText("The live distance table will appear here.", 960, 228, 13, GRAY);
        return;
    }

    const int visibleRows = 12;
    const int count = std::min(static_cast<int>(graph.nodes.size()), visibleRows);
    for (int i = 0; i < count; ++i) {
        const int y = 190 + i * 21;
        const bool finalized = i < static_cast<int>(step->visited.size()) &&
                               step->visited[i];
        const Color rowColor = finalized ? Color{35, 125, 75, 255} : DARKGRAY;
        DrawText(graph.nodes[i].label.c_str(), 970, y, 15, rowColor);

        const std::string dist = i < static_cast<int>(step->dist.size())
            ? distanceText(step->dist[i]) : "INF";
        DrawText(dist.c_str(), 1045, y, 15, rowColor);

        std::string prev = "-";
        if (i < static_cast<int>(step->prev.size()) && step->prev[i] >= 0 &&
            step->prev[i] < static_cast<int>(graph.nodes.size()))
            prev = graph.nodes[step->prev[i]].label;
        DrawText(prev.c_str(), 1150, y, 15, rowColor);
    }

    if (static_cast<int>(graph.nodes.size()) > visibleRows) {
        DrawText(TextFormat("Showing %d of %d vertices", visibleRows,
                            static_cast<int>(graph.nodes.size())),
                 960, 447, 12, GRAY);
    }
}

void drawInformationPanel(const GraphApp& graph, const PlaybackState& playback) {
    DrawRectangleRounded(PANEL, 0.025f, 8, Color{246, 248, 251, 255});
    DrawText("DIJKSTRA STATE", 960, 112, 18, DARKGRAY);
    DrawLine(960, 140, 1240, 140, LIGHTGRAY);

    const AlgorithmStep* step = currentStep(playback);
    drawDistanceTable(graph, step);

    DrawLine(960, 475, 1240, 475, LIGHTGRAY);
    DrawText("CURRENT STEP", 960, 492, 16, DARKGRAY);

    if (step) {
        const int total = static_cast<int>(playback.result.steps.size());
        DrawText(TextFormat("Step %d / %d", playback.stepIndex + 1, total),
                 960, 518, 14, BLUE);

        // Wrap the explanation into short lines suitable for the side panel.
        std::string remaining = step->description;
        int y = 542;
        while (!remaining.empty() && y <= 635) {
            std::size_t split = remaining.find_last_of(' ', 39);
            if (split == std::string::npos || split == 0) split = std::min<std::size_t>(39, remaining.size());
            const std::string line = remaining.substr(0, split);
            DrawText(line.c_str(), 960, y, 12, DARKGRAY);
            remaining.erase(0, split);
            while (!remaining.empty() && remaining.front() == ' ') remaining.erase(0, 1);
            y += 17;
        }
    } else {
        DrawText("No algorithm steps yet.", 960, 520, 13, GRAY);
        DrawText("Choose a source and target,", 960, 544, 13, GRAY);
        DrawText("then press RUN.", 960, 562, 13, GRAY);
    }
}

void drawToolbar(const GraphApp& graph, const PlaybackState& playback) {
    DrawText("DIJKSTRA VISUALIZER", 22, 29, 22, DARKGRAY);
    drawButton(MODE_BUTTON, graph.directedMode ? "DIRECTED: ON" : "UNDIRECTED", graph.directedMode);
    drawButton(CLEAR_BUTTON, "CLEAR GRAPH");
    drawButton(SAMPLE_BUTTON, "LOAD SAMPLE");

    const std::string speed = playback.speedLevel == 0 ? "SPEED 0.5x" :
                              playback.speedLevel == 1 ? "SPEED 1x" : "SPEED 2x";
    drawButton({805, 20, 71, 48}, speed.c_str());
    drawButton({881, 20, 71, 48}, "RUN");
    drawButton({957, 20, 71, 48}, playback.isPlaying ? "PAUSE" : "PLAY",
               playback.isPlaying);
    drawButton({1033, 20, 71, 48}, "PREV");
    drawButton({1109, 20, 71, 48}, "NEXT");
    drawButton({1185, 20, 71, 48}, "RESET");
}
}

void drawInterface(const GraphApp& graph, const EditorState& editor,
                   const PlaybackState& playback) {
    ClearBackground(Color{238, 242, 247, 255});
    drawToolbar(graph, playback);

    DrawRectangleRounded(CANVAS, 0.02f, 8, RAYWHITE);
    DrawRectangleRounded(PANEL, 0.025f, 8, Color{246, 248, 251, 255});

    graph.drawGraph();
    drawAlgorithmOverlay(graph, currentStep(playback));
    drawSelection(graph, editor);
    drawInformationPanel(graph, playback);

    DrawRectangle(20, 674, 1240, 28, Color{225, 230, 237, 255});
    std::string status = editor.statusMessage;
    if (!playback.result.error.empty() && !playback.result.valid)
        status = playback.result.error;
    else if (playback.hasResult && !playback.result.pathFound)
        status = playback.result.error;
    DrawText(status.c_str(), 32, 680, 15, DARKGRAY);

    if (editor.enteringWeight) {
        DrawRectangle(0, 0, 1280, 720, Fade(BLACK, 0.35f));
        DrawRectangleRounded({430, 270, 420, 170}, 0.04f, 8, RAYWHITE);
        DrawText("ENTER EDGE WEIGHT", 470, 295, 22, DARKGRAY);
        DrawRectangleRounded({470, 335, 340, 42}, 0.08f, 8, Color{235, 239, 244, 255});
        const std::string shown = editor.weightInput.empty() ? "_" : editor.weightInput;
        DrawText(shown.c_str(), 485, 344, 22, BLACK);
        DrawText("Enter = confirm     Esc = cancel", 470, 395, 15, GRAY);
    }
}
