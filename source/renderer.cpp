#include "renderer.h"

#include <string>

namespace {
constexpr Rectangle CANVAS = {20.0f, 92.0f, 900.0f, 570.0f};
constexpr Rectangle PANEL = {940.0f, 92.0f, 320.0f, 570.0f};
constexpr Rectangle MODE_BUTTON = {330.0f, 20.0f, 170.0f, 48.0f};
constexpr Rectangle CLEAR_BUTTON = {515.0f, 20.0f, 125.0f, 48.0f};
constexpr Rectangle SAMPLE_BUTTON = {650.0f, 20.0f, 150.0f, 48.0f};
constexpr float NODE_RADIUS = 24.0f;

void drawButton(Rectangle rect, const char* label, bool active = false) {
    DrawRectangleRounded(rect, 0.18f, 8, active ? Color{55, 110, 170, 255} : Color{225, 230, 237, 255});
    const int width = MeasureText(label, 18);
    DrawText(label, static_cast<int>(rect.x + (rect.width - width) / 2),
             static_cast<int>(rect.y + 15), 18, active ? RAYWHITE : DARKGRAY);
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

void drawInformationPanel(const GraphApp& graph) {
    DrawRectangleRounded(PANEL, 0.025f, 8, Color{246, 248, 251, 255});
    DrawText("GRAPH INFORMATION", 960, 112, 18, DARKGRAY);
    DrawLine(960, 140, 1240, 140, LIGHTGRAY);

    DrawText("Vertices", 960, 160, 16, GRAY);
    DrawText(TextFormat("%d / %d", static_cast<int>(graph.nodes.size()), MAX_VERTICES),
             1150, 160, 16, DARKGRAY);

    DrawText("Edges", 960, 190, 16, GRAY);
    DrawText(TextFormat("%d / %d", static_cast<int>(graph.edges.size()), MAX_EDGES),
             1150, 190, 16, DARKGRAY);

    DrawText("Graph type", 960, 235, 16, GRAY);
    DrawText(graph.directedMode ? "Directed" : "Undirected", 1090, 235, 16, DARKGRAY);

    DrawText("Source", 960, 280, 16, GRAY);
    const std::string source = graph.startNode >= 0 ?
        graph.nodes[graph.startNode].label : "Not set";
    DrawText(source.c_str(), 1090, 280, 16, GREEN);

    DrawText("Target", 960, 310, 16, GRAY);
    const std::string target = graph.targetNode >= 0 ?
        graph.nodes[graph.targetNode].label : "Not set";
    DrawText(target.c_str(), 1090, 310, 16, RED);

    DrawLine(960, 350, 1240, 350, LIGHTGRAY);
    DrawText("CONTROLS", 960, 370, 18, DARKGRAY);
    DrawText("Left-click empty: add vertex", 960, 405, 14, GRAY);
    DrawText("Left-drag vertex: move", 960, 430, 14, GRAY);
    DrawText("Right-click 2 vertices: add edge", 960, 455, 14, GRAY);
    DrawText("S + click: set source", 960, 480, 14, GRAY);
    DrawText("T + click: set target", 960, 505, 14, GRAY);
    DrawText("G: toggle graph direction", 960, 530, 14, GRAY);
    DrawText("D: delete selection", 960, 555, 14, GRAY);
    DrawText("C: clear graph", 960, 580, 14, GRAY);
    DrawText("Load Sample: weighted detour", 960, 630, 14, GRAY);
    DrawText("Esc: cancel edge weight", 960, 605, 14, GRAY);
}

void drawWeightDialog(const EditorState& editor) {
    DrawRectangle(0, 0, 1280, 720, Fade(BLACK, 0.35f));
    DrawRectangleRounded({430, 270, 420, 170}, 0.04f, 8, RAYWHITE);
    DrawText("ENTER EDGE WEIGHT", 470, 295, 22, DARKGRAY);
    DrawRectangleRounded({470, 335, 340, 42}, 0.08f, 8, Color{235, 239, 244, 255});
    const std::string shown = editor.weightInput.empty() ? "_" : editor.weightInput;
    DrawText(shown.c_str(), 485, 344, 22, BLACK);
    DrawText("Enter = confirm     Esc = cancel", 470, 395, 15, GRAY);
}
}

void drawInterface(const GraphApp& graph, const EditorState& editor) {
    ClearBackground(Color{238, 242, 247, 255});

    DrawText("DIJKSTRA VISUALIZER", 22, 29, 22, DARKGRAY);
    drawButton(MODE_BUTTON, graph.directedMode ? "DIRECTED: ON" : "UNDIRECTED", graph.directedMode);
    drawButton(CLEAR_BUTTON, "CLEAR GRAPH");
    drawButton(SAMPLE_BUTTON, "LOAD SAMPLE");

    DrawRectangleRounded(CANVAS, 0.02f, 8, RAYWHITE);
    DrawRectangleRounded(PANEL, 0.025f, 8, Color{246, 248, 251, 255});

    graph.drawGraph();
    drawSelection(graph, editor);
    drawInformationPanel(graph);

    DrawRectangle(20, 674, 1240, 28, Color{225, 230, 237, 255});
    const std::string status = editor.statusMessage;
    DrawText(status.c_str(), 32, 680, 15, DARKGRAY);

    if (editor.enteringWeight) drawWeightDialog(editor);
}
