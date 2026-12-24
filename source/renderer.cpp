#include "renderer.h"
#include "ui_layout.h"
#include "ui_theme.h"

#include <algorithm>
#include <limits>
#include <string>
#include <vector>

namespace {
constexpr Color BG = {14, 20, 30, 255};
constexpr Color TOOLBAR = {20, 29, 42, 255};
constexpr Color CANVAS_BG = {22, 32, 47, 255};
constexpr Color PANEL_BG = {27, 39, 56, 255};
constexpr Color PANEL_ALT = {33, 47, 66, 255};
constexpr Color BUTTON_BG = {39, 55, 76, 255};
constexpr Color BUTTON_HOVER = {53, 75, 102, 255};
constexpr Color TEXT = {235, 242, 252, 255};
constexpr Color MUTED = {161, 177, 199, 255};
constexpr Color DIVIDER = {62, 80, 103, 255};
constexpr Color ACCENT = {92, 166, 255, 255};
constexpr Color GREEN_ACCENT = {49, 199, 142, 255};
constexpr Color ORANGE_ACCENT = {255, 166, 77, 255};

constexpr Rectangle HELP_PANEL = {330.0f, 110.0f, 620.0f, 510.0f};
constexpr Rectangle EDGE_EDITOR_PANEL = {620.0f, 480.0f, 280.0f, 170.0f};
constexpr float NODE_RADIUS = 24.0f;
constexpr long long INF = std::numeric_limits<long long>::max() / 4;

Font interfaceFont{};
bool customInterfaceFontLoaded = false;

void drawText(const char *text, int x, int y, int fontSize, Color color) {
  DrawTextEx(interfaceFont, text,
             {static_cast<float>(x), static_cast<float>(y)},
             static_cast<float>(fontSize), UI_TEXT_SPACING, color);
}

int measureText(const char *text, int fontSize) {
  return static_cast<int>(MeasureTextEx(interfaceFont, text,
                                        static_cast<float>(fontSize),
                                        UI_TEXT_SPACING)
                              .x);
}

void drawButton(Rectangle rect, const char *label, bool active = false,
                bool primary = false) {
  const Color fill = primary  ? Color{43, 112, 190, 255}
                     : active ? Color{35, 126, 103, 255}
                              : BUTTON_BG;
  DrawRectangleRounded(rect, 0.2f, 8, fill);
  const int fontSize = rect.width < 80.0f ? 14 : 15;
  const int width = measureText(label, fontSize);
  drawText(label, static_cast<int>(rect.x + (rect.width - width) / 2),
           static_cast<int>(rect.y + (rect.height - fontSize) / 2 - 1),
           fontSize, TEXT);
}

std::string distanceText(long long distance) {
  return distance >= INF ? "INF" : std::to_string(distance);
}

std::vector<Color> edgeColorsForStep(const GraphApp &graph,
                                     const AlgorithmStep *step) {
  std::vector<Color> colors(graph.edges.size(), Color{0, 0, 0, 0});
  if (!step)
    return colors;
  if (step->type == StepType::Complete) {
    // Dim non-path edges so the final shortest path stands out unmistakably.
    for (Color &c : colors)
      c = Color{84, 102, 128, 105};
    for (std::size_t edgeIndex = 0; edgeIndex < graph.edges.size();
         ++edgeIndex) {
      const Edge &edge = graph.edges[edgeIndex];
      for (std::size_t pathIndex = 0; pathIndex + 1 < step->finalPath.size();
           ++pathIndex) {
        const int from = step->finalPath[pathIndex];
        const int to = step->finalPath[pathIndex + 1];
        const bool matches =
            (!edge.directed && !edge.bidirectional &&
             ((edge.u == from && edge.v == to) ||
              (edge.u == to && edge.v == from))) ||
            (edge.directed && !edge.bidirectional &&
             (edge.reversed ? (edge.v == from && edge.u == to)
                            : (edge.u == from && edge.v == to))) ||
            (edge.bidirectional &&
             ((edge.u == from && edge.v == to) ||
              (edge.v == from && edge.u == to)));
        if (matches) {
          colors[edgeIndex] = GREEN_ACCENT;
          break;
        }
      }
    }
  }
  if (step->activeFrom >= 0 && step->activeTo >= 0) {
    for (std::size_t edgeIndex = 0; edgeIndex < graph.edges.size();
         ++edgeIndex) {
      const Edge &edge = graph.edges[edgeIndex];
      const bool matches =
          (edge.directed && !edge.bidirectional &&
           (edge.reversed
                ? (edge.v == step->activeFrom && edge.u == step->activeTo)
                : (edge.u == step->activeFrom && edge.v == step->activeTo))) ||
          ((!edge.directed || edge.bidirectional) &&
           ((edge.u == step->activeFrom && edge.v == step->activeTo) ||
            (edge.v == step->activeFrom && edge.u == step->activeTo)));
      if (matches) {
        colors[edgeIndex] = ORANGE_ACCENT;
        break;
      }
    }
  }
  return colors;
}

void drawAlgorithmOverlay(const GraphApp &graph, const AlgorithmStep *step) {
  if (!step)
    return;
  for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
    const Vector2 p = graph.nodes[i].pos;
    if (i < step->visited.size() && step->visited[i])
      DrawRing(p, NODE_RADIUS + 2.5f, NODE_RADIUS + 5.2f, 0.0f, 360.0f, 40,
               GREEN_ACCENT);
    if (static_cast<int>(i) == step->currentNode) {
      DrawRing(p, NODE_RADIUS + 6.5f, NODE_RADIUS + 9.2f, 0.0f, 360.0f, 40,
               ORANGE_ACCENT);
      DrawRing(p, NODE_RADIUS + 11.0f, NODE_RADIUS + 13.0f, 0.0f, 360.0f, 40,
               Fade(ORANGE_ACCENT, 0.55f));
    }
    if (i < step->dist.size()) {
      const bool finalized =
          i < step->visited.size() && step->visited[i];
      const std::string label = "d=" + distanceText(step->dist[i]);
      const int width = measureText(label.c_str(), 14);
      const Rectangle pill = {p.x - width / 2.0f - 7.0f, p.y + 30.0f,
                              static_cast<float>(width + 14), 21.0f};
      DrawRectangleRounded(pill, 0.3f, 6, PANEL_BG);
      DrawRectangleLinesEx(pill, 1.0f,
                           finalized ? Fade(GREEN_ACCENT, 0.7f) : DIVIDER);
      drawText(label.c_str(), static_cast<int>(p.x) - width / 2,
               static_cast<int>(p.y) + 33, 14,
               finalized ? GREEN_ACCENT : TEXT);
    }
  }
}

void drawSelection(const GraphApp &graph, const EditorState &editor) {
  if (editor.selectedNode >= 0 &&
      editor.selectedNode < static_cast<int>(graph.nodes.size())) {
    const Vector2 p = graph.nodes[editor.selectedNode].pos;
    DrawCircleLines(static_cast<int>(p.x), static_cast<int>(p.y),
                    NODE_RADIUS + 5.0f, ACCENT);
  }
  if (editor.edgeStartNode >= 0 &&
      editor.edgeStartNode < static_cast<int>(graph.nodes.size())) {
    const Vector2 p = graph.nodes[editor.edgeStartNode].pos;
    DrawCircleLines(static_cast<int>(p.x), static_cast<int>(p.y),
                    NODE_RADIUS + 8.0f, ORANGE_ACCENT);
  }
}

void drawDistanceTable(const GraphApp &graph, const AlgorithmStep *step) {
  drawText("VERTEX", 955, 184, 14, MUTED);
  drawText("DIST", 1025, 184, 14, MUTED);
  drawText("PREV", 1095, 184, 14, MUTED);
  drawText("STATUS", 1175, 184, 14, MUTED);
  DrawLine(955, 206, 1245, 206, DIVIDER);
  if (!step) {
    drawText("Press RUN to calculate the", 955, 228, 15, TEXT);
    drawText("shortest path. The live distance", 955, 252, 15, TEXT);
    drawText("table will appear here.", 955, 276, 15, TEXT);
    return;
  }
  constexpr int visibleRows = 9;
  const int count = std::min(static_cast<int>(graph.nodes.size()), visibleRows);
  for (int i = 0; i < count; ++i) {
    const int y = 216 + i * 21;
    const bool isActive = (i == step->currentNode);
    const bool finalized =
        i < static_cast<int>(step->visited.size()) && step->visited[i];
    if (isActive)
      DrawRectangleRounded({950.0f, static_cast<float>(y - 2), 300.0f, 19.0f},
                           0.2f, 4, Fade(ORANGE_ACCENT, 0.16f));
    else if (i % 2 == 1)
      DrawRectangleRounded({950.0f, static_cast<float>(y - 2), 300.0f, 19.0f},
                           0.2f, 4, Fade(WHITE, 0.03f));
    const Color rowColor = isActive    ? ORANGE_ACCENT
                           : finalized ? GREEN_ACCENT
                                       : TEXT;
    drawText(graph.nodes[i].label.c_str(), 955, y, 14, rowColor);
    const std::string dist = i < static_cast<int>(step->dist.size())
                                 ? distanceText(step->dist[i])
                                 : "INF";
    drawText(dist.c_str(), 1025, y, 14, rowColor);
    std::string prev = "-";
    if (i < static_cast<int>(step->prev.size()) && step->prev[i] >= 0 &&
        step->prev[i] < static_cast<int>(graph.nodes.size()))
      prev = graph.nodes[step->prev[i]].label;
    drawText(prev.c_str(), 1095, y, 14, rowColor);
    drawText(isActive ? "ACTIVE" : (finalized ? "FINAL" : "TENT."), 1175, y, 13,
             isActive ? ORANGE_ACCENT : (finalized ? GREEN_ACCENT : MUTED));
  }
  if (static_cast<int>(graph.nodes.size()) > visibleRows)
    drawText(TextFormat("Showing %d of %d vertices", visibleRows,
                        static_cast<int>(graph.nodes.size())),
             955, 410, 13, MUTED);
}

void drawWrappedText(const std::string &text, int x, int &y, int maxWidth,
                     int fontSize, int lineHeight, Color color) {
  std::string line;
  std::string word;
  for (std::size_t i = 0; i <= text.size(); ++i) {
    const char ch = i < text.size() ? text[i] : ' ';
    if (ch == ' ') {
      if (!word.empty()) {
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() &&
            measureText(candidate.c_str(), fontSize) > maxWidth) {
          drawText(line.c_str(), x, y, fontSize, color);
          y += lineHeight;
          line = word;
        } else {
          line = candidate;
        }
        word.clear();
      }
    } else {
      word.push_back(ch);
    }
  }
  if (!line.empty()) {
    drawText(line.c_str(), x, y, fontSize, color);
    y += lineHeight;
  }
}

void drawLegend() {
  DrawLine(955, 594, 1245, 594, DIVIDER);
  // Row 1
  DrawCircleV({965.0f, 614.0f}, 6.0f, Color{35, 176, 125, 255});
  drawText("Source", 978, 607, 13, MUTED);
  DrawCircleV({1050.0f, 614.0f}, 6.0f, Color{224, 92, 112, 255});
  drawText("Target", 1063, 607, 13, MUTED);
  DrawCircleLines(1140, 614, 6.5f, GREEN_ACCENT);
  drawText("Finalized", 1153, 607, 13, MUTED);
  // Row 2
  DrawCircleLines(965, 639, 6.0f, ORANGE_ACCENT);
  DrawCircleLines(965, 639, 8.5f, ORANGE_ACCENT);
  drawText("Active node", 980, 632, 13, MUTED);
  DrawLineEx({1095.0f, 639.0f}, {1118.0f, 639.0f}, 3.5f, GREEN_ACCENT);
  drawText("Shortest path", 1125, 632, 13, MUTED);
}

void drawInformationPanel(const GraphApp &graph,
                          const PlaybackState &playback) {
  DrawRectangleRounded(ui_layout::PANEL, 0.025f, 8, PANEL_BG);
  drawText("DIJKSTRA STATE", 955, 140, 21, TEXT);
  DrawLine(955, 170, 1245, 170, DIVIDER);
  const AlgorithmStep *step = currentStep(playback);
  drawDistanceTable(graph, step);
  DrawLine(955, 434, 1245, 434, DIVIDER);
  drawText("CURRENT STEP", 955, 446, 18, TEXT);
  if (step) {
    const int total = static_cast<int>(playback.result.steps.size());
    drawText(TextFormat("STEP %d / %d", playback.stepIndex + 1, total), 955,
             472, 15, ACCENT);

    std::string description = step->description;
    const std::string totalMarker = " Total distance";
    const std::size_t totalPos = description.find(totalMarker);
    int y = 496;
    if (totalPos != std::string::npos) {
      const std::string pathLine = description.substr(0, totalPos);
      const std::string distanceLine = description.substr(totalPos + 1);
      drawWrappedText(pathLine, 955, y, 286, 14, 19, TEXT);
      y += 2;
      drawWrappedText(distanceLine, 955, y, 286, 14, 19, ACCENT);
    } else {
      drawWrappedText(description, 955, y, 286, 14, 19, TEXT);
    }
  } else {
    drawText("No algorithm steps yet.", 955, 476, 15, TEXT);
    drawText("Choose a source and target,", 955, 502, 15, MUTED);
    drawText("then press RUN.", 955, 526, 15, MUTED);
  }
  drawLegend();
}

void drawHelpPopup() {
  DrawRectangle(0, 0, 1280, 720, Fade(BLACK, 0.65f));
  DrawRectangleRounded(HELP_PANEL, 0.035f, 10, PANEL_BG);
  drawText("KEYBOARD & MOUSE HELP", 365, 132, 24, TEXT);
  DrawCircleV({925, 140}, 16.0f, BUTTON_BG);
  drawText("X", 920, 132, 17, TEXT);
  DrawLine(365, 178, 915, 178, DIVIDER);
  const char *controls[] = {
      "LEFT CLICK empty canvas   - Add a vertex",
      "LEFT CLICK + DRAG vertex  - Move a vertex",
      "LEFT CLICK edge           - Edit direction / weight",
      "F2                        - Rename selected vertex",
      "RIGHT CLICK two vertices  - Create an edge",
      "RIGHT CLICK same vertex x2 - Delete that vertex",
      "S + LEFT CLICK vertex     - Set source",
      "T + LEFT CLICK vertex     - Set target",
      "D / DELETE / BACKSPACE    - Delete selected item",
      "G                         - Toggle directed mode",
      "C                         - Clear the graph",
      "SAVE / LOAD               - Save or import .txt graph",
      "SPACE                     - Play / pause steps",
      "LEFT / RIGHT ARROW        - Previous / next step",
      "RUN / PLAY / PREV / NEXT / RESET - Playback",
      "SPEED                     - Cycle 0.5x / 1x / 2x"};
  int y = 198;
  for (const char *line : controls) {
    drawText(line, 365, y, 15, TEXT);
    y += 22;
  }
  drawText("Click outside, press X, or press Esc to close.", 365, 590, 15,
           MUTED);
}

void drawEdgeEditor(const GraphApp &graph, const EditorState &editor) {
  if (!editor.showEdgeEditor || editor.selectedEdge < 0 ||
      editor.selectedEdge >= static_cast<int>(graph.edges.size()))
    return;

  const Edge &edge = graph.edges[editor.selectedEdge];
  DrawRectangleRounded(EDGE_EDITOR_PANEL, 0.035f, 10, PANEL_BG);
  drawText("EDGE PROPERTIES", 640, 495, 19, TEXT);
  DrawCircleV({869, 504}, 12.0f, BUTTON_BG);
  drawText("X", 865, 497, 14, TEXT);

  std::string directionText;
  if (!edge.directed) directionText = "UNDIRECTED";
  else if (edge.bidirectional) directionText = "<->";
  else if (edge.reversed) directionText = graph.nodes[edge.v].label + " -> " +
                                           graph.nodes[edge.u].label;
  else directionText = graph.nodes[edge.u].label + " -> " +
                       graph.nodes[edge.v].label;
  drawText(("EDGE: " + graph.nodes[edge.u].label + " / " +
            graph.nodes[edge.v].label).c_str(), 640, 520, 15, MUTED);
  drawButton({640, 535, 240, 34},
             ("DIRECTION: " + directionText).c_str(), edge.directed);
  drawButton({640, 580, 112, 34}, "EDIT WEIGHT", false, true);
  drawText(TextFormat("WEIGHT: %d", edge.weight), 765, 588, 15, TEXT);
}

void drawSampleMenu(const EditorState& editor) {
  DrawRectangle(0, 0, 1280, 720, Fade(BLACK, 0.68f));
  DrawRectangleRounded({300, 145, 680, 465}, 0.035f, 10, PANEL_BG);
  drawText("LOAD A GRAPH", 380, 165, 24, TEXT);
  drawText("Choose a preset or generate a random graph.", 380, 195, 16, MUTED);
  drawButton({380, 245, 520, 42}, "WEIGHTED DETOUR (DIRECTED)", false, true);
  drawButton({380, 295, 520, 42}, "UNDIRECTED NETWORK");
  drawButton({380, 345, 520, 42}, "DIRECTED NETWORK");

  drawText("RANDOM GRAPH SIZE (leave either field empty for a random count)", 380, 385, 14, MUTED);
  const Rectangle vertexField = {380, 405, 245, 42};
  const Rectangle edgeField = {655, 405, 245, 42};
  DrawRectangleRounded(vertexField, 0.08f, 8,
      editor.randomCountInputFocus == 1 ? PANEL_ALT : BUTTON_BG);
  DrawRectangleRounded(edgeField, 0.08f, 8,
      editor.randomCountInputFocus == 2 ? PANEL_ALT : BUTTON_BG);
  DrawRectangleLinesEx(vertexField, 1.5f,
      editor.randomCountInputFocus == 1 ? ACCENT : DIVIDER);
  DrawRectangleLinesEx(edgeField, 1.5f,
      editor.randomCountInputFocus == 2 ? ACCENT : DIVIDER);
  const std::string vertices = editor.randomVertexCountInput.empty()
      ? "Vertices (2-50)" : editor.randomVertexCountInput;
  const std::string edges = editor.randomEdgeCountInput.empty()
      ? "Edges (1-150)" : editor.randomEdgeCountInput;
  drawText(vertices.c_str(), 395, 417, 17,
      editor.randomVertexCountInput.empty() ? MUTED : TEXT);
  drawText(edges.c_str(), 670, 417, 17,
      editor.randomEdgeCountInput.empty() ? MUTED : TEXT);
  drawButton({380, 465, 520, 42}, "GENERATE RANDOM GRAPH", false, true);
  drawText("Weights: 1-20. Direction, source, target and layout stay random.", 380, 525, 14, MUTED);
  drawText("A route from source to target is guaranteed.", 380, 547, 14, MUTED);
  drawText("Enter = generate     Esc = close", 380, 575, 14, MUTED);
}
void drawEdgeWeightDialog(const EditorState &editor) {
  if (!editor.editingEdgeWeight)
    return;
  DrawRectangle(0, 0, 1280, 720, Fade(BLACK, 0.65f));
  DrawRectangleRounded({430, 270, 420, 170}, 0.04f, 8, PANEL_BG);
  drawText("EDIT EDGE WEIGHT", 470, 295, 23, TEXT);
  DrawRectangleRounded({470, 335, 340, 42}, 0.08f, 8, PANEL_ALT);
  const std::string shown =
      editor.edgeWeightInput.empty() ? "_" : editor.edgeWeightInput;
  drawText(shown.c_str(), 485, 344, 23, TEXT);
  drawButton({650, 405, 90, 30}, "SAVE", false, true);
  drawButton({755, 405, 90, 30}, "CANCEL");
  drawText("Or press Enter / Esc", 470, 385, 14, MUTED);
}

void drawToolbar(const GraphApp &graph, const PlaybackState &playback) {
  DrawRectangle(0, 0, 1280, 108, TOOLBAR);
  drawText("DIJKSTRA VISUALIZER", 22, 17, 23, TEXT);
  drawText("SHORTEST PATH LAB", 24, 39, 11, MUTED);

  // The help control is in its own top-right position, clear of the title.
  DrawCircleV({1246, 28}, 16.0f, BUTTON_BG);
  DrawCircleLines(1246, 28, 16.0f, Color{105, 133, 166, 255});
  drawText("?", 1240, 15, 23, TEXT);

  // Team member names right-aligned beside the help button.
  const char *authors = "Do Minh Khoa (22110043)  |  Le Huy Hoang (22110026)";
  const int authorsWidth = measureText(authors, 13);
  drawText(authors, 1214 - authorsWidth, 21, 13, MUTED);

  // Graph-editing actions are grouped on the left.
  drawButton(ui_layout::MODE_BUTTON, graph.directedMode ? "DIRECTED: ON" : "UNDIRECTED",
             graph.directedMode);
  drawButton(ui_layout::SAMPLE_BUTTON, "LOAD SAMPLE");
  drawButton(ui_layout::CLEAR_BUTTON, "CLEAR GRAPH");
  drawButton(ui_layout::SAVE_BUTTON, "SAVE");
  drawButton(ui_layout::LOAD_BUTTON, "LOAD");

  // Subtle divider separating graph-editing controls from playback controls.
  DrawLine(681, 63, 681, 95, DIVIDER);

  // Algorithm execution and playback controls are grouped on the right.
  const std::string speed = playback.speedLevel == 0   ? "SPEED 0.5x"
                            : playback.speedLevel == 1 ? "SPEED 1x"
                                                       : "SPEED 2x";
  drawButton(ui_layout::SPEED_BUTTON, speed.c_str());
  drawButton(ui_layout::RUN_BUTTON, "RUN", false, true);
  drawButton(ui_layout::PLAY_BUTTON, playback.isPlaying ? "PAUSE" : "PLAY",
             playback.isPlaying);
  drawButton(ui_layout::PREVIOUS_BUTTON, "PREV");
  drawButton(ui_layout::NEXT_BUTTON, "NEXT");
  drawButton(ui_layout::RESET_BUTTON, "RESET");
}
} // namespace

void initializeRenderer() {
  interfaceFont = GetFontDefault();
  customInterfaceFontLoaded = false;
  if (FileExists(UI_FONT_PATH)) {
    interfaceFont = LoadFontEx(UI_FONT_PATH, UI_FONT_BASE_SIZE, nullptr, 0);
    customInterfaceFontLoaded = true;
  }
}

void shutdownRenderer() {
  if (customInterfaceFontLoaded)
    UnloadFont(interfaceFont);
  customInterfaceFontLoaded = false;
}

// Draw in screen coordinates after EndMode2D so the pointer stays a
// consistent size even when the UI camera is scaled for a resized window.
// Uses a crosshair inside the graph canvas and a standard arrow pointer
// everywhere else (top toolbar, side panel, status bar).
void drawMouseCursorOverlay() {
  const Vector2 mouse = GetMousePosition();
  const Vector2 logicalMouse = getLogicalMousePosition();
  const bool inCanvas = CheckCollisionPointRec(logicalMouse, ui_layout::CANVAS);

  if (inCanvas) {
    constexpr float arm = 17.0f;
    constexpr float gap = 5.0f;

    // Dark under-strokes keep the crosshair visible over both bright and dark areas.
    DrawLineEx({mouse.x - arm, mouse.y}, {mouse.x - gap, mouse.y}, 4.5f, BLACK);
    DrawLineEx({mouse.x + gap, mouse.y}, {mouse.x + arm, mouse.y}, 4.5f, BLACK);
    DrawLineEx({mouse.x, mouse.y - arm}, {mouse.x, mouse.y - gap}, 4.5f, BLACK);
    DrawLineEx({mouse.x, mouse.y + gap}, {mouse.x, mouse.y + arm}, 4.5f, BLACK);

    DrawLineEx({mouse.x - arm, mouse.y}, {mouse.x - gap, mouse.y}, 2.0f, RAYWHITE);
    DrawLineEx({mouse.x + gap, mouse.y}, {mouse.x + arm, mouse.y}, 2.0f, RAYWHITE);
    DrawLineEx({mouse.x, mouse.y - arm}, {mouse.x, mouse.y - gap}, 2.0f, RAYWHITE);
    DrawLineEx({mouse.x, mouse.y + gap}, {mouse.x, mouse.y + arm}, 2.0f, RAYWHITE);

    DrawCircleV(mouse, 5.0f, BLACK);
    DrawCircleV(mouse, 3.0f, Color{255, 190, 64, 255});
  } else {
    // Classic crisp arrow pointer outside the canvas (e.g., top toolbar and panels).
    const Vector2 tip = mouse;
    const Vector2 left = {mouse.x, mouse.y + 20.0f};
    const Vector2 notch = {mouse.x + 5.5f, mouse.y + 15.0f};
    const Vector2 right = {mouse.x + 14.0f, mouse.y + 14.0f};

    // Dark outer stroke for contrast on all UI surfaces.
    DrawTriangle(tip, left, notch, RAYWHITE);
    DrawTriangle(tip, notch, right, RAYWHITE);
    DrawLineEx(tip, left, 2.0f, BLACK);
    DrawLineEx(left, notch, 2.0f, BLACK);
    DrawLineEx(notch, right, 2.0f, BLACK);
    DrawLineEx(right, tip, 2.0f, BLACK);
  }
}

void drawInterface(const GraphApp &graph, const EditorState &editor,
                   const PlaybackState &playback) {
  ClearBackground(BG);
  drawToolbar(graph, playback);
  DrawRectangleRounded(ui_layout::CANVAS, 0.02f, 8, CANVAS_BG);
  DrawRectangleRounded(ui_layout::PANEL, 0.025f, 8, PANEL_BG);
  const AlgorithmStep *step = currentStep(playback);
  std::vector<Color> edgeColors = edgeColorsForStep(graph, step);
  if (editor.selectedEdge >= 0 &&
      editor.selectedEdge < static_cast<int>(edgeColors.size())) {
    const Edge &selected = graph.edges[editor.selectedEdge];
    const bool activeAlgorithmEdge =
        step && step->activeFrom >= 0 && step->activeTo >= 0 &&
        ((selected.u == step->activeFrom && selected.v == step->activeTo) ||
         (!selected.directed && selected.u == step->activeTo &&
          selected.v == step->activeFrom));
    if (!activeAlgorithmEdge)
      edgeColors[editor.selectedEdge] = ACCENT;
  }
  graph.drawGraph(edgeColors);
  drawAlgorithmOverlay(graph, step);
  drawSelection(graph, editor);
  drawInformationPanel(graph, playback);

  DrawRectangleRounded({20, 674, 1240, 28}, 0.18f, 8, PANEL_ALT);
  std::string status = editor.statusMessage;
  if (!playback.result.error.empty() && !playback.result.valid)
    status = playback.result.error;
  else if (playback.hasResult && !playback.result.pathFound)
    status = playback.result.error;
  else if (step && step->type == StepType::Complete)
    status = step->description;
  drawText(status.c_str(), 32, 680, 16, TEXT);

  if (editor.showHelp)
    drawHelpPopup();
  if (editor.showSampleMenu)
    drawSampleMenu(editor);
  else
    drawEdgeEditor(graph, editor);
  if (editor.editingEdgeWeight)
    drawEdgeWeightDialog(editor);
  if (editor.editingGraphFilePath) {
    DrawRectangle(0, 0, 1280, 720, Fade(BLACK, 0.65f));
    DrawRectangleRounded({350, 255, 580, 210}, 0.04f, 8, PANEL_BG);
    drawText(editor.graphFileSaveMode ? "SAVE GRAPH" : "LOAD GRAPH", 390, 280, 23, TEXT);
    DrawRectangleRounded({390, 325, 390, 44}, 0.08f, 8, PANEL_ALT);
    const std::string shown = editor.graphFilePath.empty() ? "_" : editor.graphFilePath;
    drawText(shown.c_str(), 405, 335, 17, TEXT);
    if (!editor.graphFileSaveMode)
      drawButton({790, 325, 100, 44}, "BROWSE", false, true);
    drawText("Enter = confirm     Esc = cancel", 390, 390, 16, MUTED);
    drawText(editor.graphFileSaveMode ? "Default: output/my_graph.txt" : "Choose a .txt file or type its path.", 390, 420, 14, MUTED);
    if (editor.statusTime > 0.0f)
      drawText(editor.statusMessage.c_str(), 390, 445, 13, MUTED);
  }
  if (editor.editingNodeLabel) {
    DrawRectangle(0, 0, 1280, 720, Fade(BLACK, 0.65f));
    DrawRectangleRounded({430, 270, 420, 170}, 0.04f, 8, PANEL_BG);
    drawText("RENAME VERTEX", 470, 295, 23, TEXT);
    DrawRectangleRounded({470, 335, 340, 42}, 0.08f, 8, PANEL_ALT);
    const std::string shown =
        editor.nodeLabelInput.empty() ? "_" : editor.nodeLabelInput;
    drawText(shown.c_str(), 485, 344, 23, TEXT);
    drawText("Enter = save     Esc = cancel", 470, 395, 16, MUTED);
    drawText("Unique label, up to 12 characters", 470, 420, 14, MUTED);
  }
  if (editor.enteringWeight) {
    DrawRectangle(0, 0, 1280, 720, Fade(BLACK, 0.65f));
    DrawRectangleRounded({430, 270, 420, 170}, 0.04f, 8, PANEL_BG);
    drawText("ENTER EDGE WEIGHT", 470, 295, 23, TEXT);
    DrawRectangleRounded({470, 335, 340, 42}, 0.08f, 8, PANEL_ALT);
    const std::string shown =
        editor.weightInput.empty() ? "_" : editor.weightInput;
    drawText(shown.c_str(), 485, 344, 23, TEXT);
    drawText("Enter = confirm     Esc = cancel", 470, 395, 16, MUTED);
  }
}
