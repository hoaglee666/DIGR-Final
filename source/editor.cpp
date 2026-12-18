#include "editor.h"
#include "graph_io.h"
#include "graph_recognition.h"
#include "ui_layout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#endif

namespace {
constexpr float NODE_RADIUS = 24.0f;
constexpr Rectangle CANVAS = {20.0f, 120.0f, 900.0f, 542.0f};
constexpr Rectangle MODE_BUTTON = {20.0f, 58.0f, 145.0f, 42.0f};
constexpr Rectangle SAMPLE_BUTTON = {175.0f, 58.0f, 135.0f, 42.0f};
constexpr Rectangle CLEAR_BUTTON = {320.0f, 58.0f, 125.0f, 42.0f};
constexpr Rectangle SAVE_BUTTON = {455.0f, 58.0f, 80.0f, 42.0f};
constexpr Rectangle LOAD_BUTTON = {540.0f, 58.0f, 80.0f, 42.0f};
constexpr Rectangle IMAGE_BUTTON = {625.0f, 58.0f, 85.0f, 42.0f};
constexpr Rectangle IMAGE_VISIBILITY_BUTTON = {715.0f, 58.0f, 85.0f, 42.0f};
constexpr Rectangle HELP_BUTTON = {1230.0f, 12.0f, 32.0f, 32.0f};
constexpr Rectangle HELP_CLOSE_BUTTON = {909.0f, 124.0f, 32.0f, 32.0f};
constexpr Rectangle EDGE_DIRECTION_BUTTON = {640.0f, 535.0f, 240.0f, 34.0f};
constexpr Rectangle EDGE_WEIGHT_BUTTON = {640.0f, 580.0f, 112.0f, 34.0f};
constexpr Rectangle EDGE_EDITOR_CLOSE = {855.0f, 490.0f, 28.0f, 28.0f};
constexpr Rectangle WEIGHT_SAVE_BUTTON = {650.0f, 405.0f, 90.0f, 30.0f};
constexpr Rectangle WEIGHT_CANCEL_BUTTON = {755.0f, 405.0f, 90.0f, 30.0f};

bool insideCanvas(Vector2 point) {
  return CheckCollisionPointRec(point, CANVAS);
}

int nodeAtPosition(const GraphApp &graph, Vector2 point) {
  for (int i = static_cast<int>(graph.nodes.size()) - 1; i >= 0; --i) {
    if (CheckCollisionPointCircle(point, graph.nodes[i].pos,
                                  NODE_RADIUS + 3.0f))
      return i;
  }
  return -1;
}

float distanceToSegment(Vector2 p, Vector2 a, Vector2 b) {
  const float dx = b.x - a.x;
  const float dy = b.y - a.y;
  const float lengthSquared = dx * dx + dy * dy;
  if (lengthSquared == 0.0f) {
    const float dx0 = p.x - a.x;
    const float dy0 = p.y - a.y;
    return std::sqrt(dx0 * dx0 + dy0 * dy0);
  }

  float t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / lengthSquared;
  if (t < 0.0f)
    t = 0.0f;
  if (t > 1.0f)
    t = 1.0f;

  const Vector2 closest = {a.x + t * dx, a.y + t * dy};
  const float distanceX = p.x - closest.x;
  const float distanceY = p.y - closest.y;
  return std::sqrt(distanceX * distanceX + distanceY * distanceY);
}

void toggleGraphMode(GraphApp &graph) {
  graph.directedMode = !graph.directedMode;

  // Keep every existing edge consistent with the active graph mode.
  std::vector<Edge> normalized;
  normalized.reserve(graph.edges.size());

  for (Edge edge : graph.edges) {
    edge.directed = graph.directedMode;
    edge.bidirectional = false;
    edge.reversed = false;
    bool duplicate = false;

    for (Edge &existing : normalized) {
      const bool same = graph.directedMode
                            ? (existing.u == edge.u && existing.v == edge.v)
                            : ((existing.u == edge.u && existing.v == edge.v) ||
                               (existing.u == edge.v && existing.v == edge.u));

      if (same) {
        duplicate = true;
        break;
      }
    }

    if (!duplicate)
      normalized.push_back(edge);
  }

  graph.edges = normalized;
}

int edgeAtPosition(const GraphApp &graph, Vector2 point) {
  for (int i = static_cast<int>(graph.edges.size()) - 1; i >= 0; --i) {
    const Edge &edge = graph.edges[i];
    if (distanceToSegment(point, graph.nodes[edge.u].pos,
                          graph.nodes[edge.v].pos) <= 9.0f)
      return i;
  }
  return -1;
}

void finishWeightEntry(GraphApp &graph, EditorState &editor) {
  if (editor.weightInput.empty()) {
    setEditorStatus(editor,
                    "Edge creation cancelled: enter a non-negative weight.");
  } else {
    try {
      const int weight = std::stoi(editor.weightInput);
      if (graph.addEdge(editor.edgeStartNode, editor.selectedNode, weight))
        setEditorStatus(editor,
                        "Edge created or existing edge weight updated.");
      else
        setEditorStatus(editor,
                        "Cannot create edge. Check endpoints and limits.");
    } catch (...) {
      setEditorStatus(editor, "Invalid weight. Please enter a whole number.");
    }
  }

  editor.enteringWeight = false;
  editor.weightInput.clear();
  editor.edgeStartNode = -1;
}

bool browseForImageFile(std::string& selectedPath) {
#if defined(_WIN32)
  char fileName[MAX_PATH] = {};
  OPENFILENAMEA dialog{};
  dialog.lStructSize = sizeof(dialog);
  dialog.hwndOwner = GetActiveWindow();
  dialog.lpstrFilter =
      "Image Files\0*.png;*.jpg;*.jpeg\0PNG Files\0*.png\0JPEG Files\0*.jpg;*.jpeg\0All Files\0*.*\0";
  dialog.lpstrFile = fileName;
  dialog.nMaxFile = MAX_PATH;
  dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  dialog.lpstrTitle = "Select graph reference image";
  if (GetOpenFileNameA(&dialog)) {
    selectedPath = fileName;
    return true;
  }
#elif defined(__linux__)
  const char* commands[] = {
      "zenity --file-selection --title='Select graph reference image' --file-filter='Images | *.png *.jpg *.jpeg' 2>/dev/null",
      "kdialog --getopenfilename . '*.png *.jpg *.jpeg' 2>/dev/null"
  };
  for (const char* command : commands) {
    FILE* pipe = popen(command, "r");
    if (!pipe) continue;
    std::string result;
    char buffer[512];
    while (fgets(buffer, sizeof(buffer), pipe)) result += buffer;
    const int status = pclose(pipe);
    while (!result.empty() && (result.back() == '\n' || result.back() == '\r'))
      result.pop_back();
    if (status == 0 && !result.empty()) {
      selectedPath = result;
      return true;
    }
  }
#endif
  return false;
}

bool browseForTextFile(std::string& selectedPath) {
#if defined(__linux__)
  const char* commands[] = {
      "zenity --file-selection --title='Select graph text file' --file-filter='Text files | *.txt' 2>/dev/null",
      "kdialog --getopenfilename . '*.txt' 2>/dev/null"
  };
  for (const char* command : commands) {
    FILE* pipe = popen(command, "r");
    if (!pipe) continue;
    std::string result;
    char buffer[512];
    while (fgets(buffer, sizeof(buffer), pipe)) result += buffer;
    const int status = pclose(pipe);
    while (!result.empty() && (result.back() == '\n' || result.back() == '\r'))
      result.pop_back();
    if (status == 0 && !result.empty()) { selectedPath = result; return true; }
  }
#endif
  return false;
}

void handleWeightInput(GraphApp &graph, EditorState &editor) {
  if (IsKeyPressed(KEY_ESCAPE)) {
    editor.enteringWeight = false;
    editor.weightInput.clear();
    editor.edgeStartNode = -1;
    setEditorStatus(editor, "Edge creation cancelled.");
    return;
  }

  if (IsKeyPressed(KEY_ENTER)) {
    finishWeightEntry(graph, editor);
    return;
  }

  if (IsKeyPressed(KEY_BACKSPACE) && !editor.weightInput.empty())
    editor.weightInput.pop_back();

  int key = GetCharPressed();
  while (key > 0) {
    if (key >= '0' && key <= '9' && editor.weightInput.size() < 9)
      editor.weightInput.push_back(static_cast<char>(key));
    key = GetCharPressed();
  }
}
} // namespace

void setEditorStatus(EditorState &editor, const std::string &message) {
  editor.statusMessage = message;
  editor.statusTime = 4.0f;
}

void updateEditor(GraphApp &graph, EditorState &editor) {
  const float dt = GetFrameTime();
  if (editor.statusTime > 0.0f)
    editor.statusTime -= dt;
  const Vector2 mouse = getLogicalMousePosition();

  if (editor.reviewingEdgeCandidates) {
    if (IsKeyPressed(KEY_ESCAPE)) {
      editor.reviewingEdgeCandidates = false;
      editor.edgeCandidates.clear();
      setEditorStatus(editor, "Edge detection review cancelled; graph unchanged.");
      return;
    }
    if (IsKeyPressed(KEY_ENTER)) {
      int imported = 0;
      graph.directedMode = std::any_of(
          editor.edgeCandidates.begin(), editor.edgeCandidates.end(),
          [](const EdgeCandidate& candidate) { return candidate.directed; });
      for (const EdgeCandidate& candidate : editor.edgeCandidates) {
        if (!graph.addEdge(candidate.u, candidate.v, candidate.weight)) continue;
        // Apply the image's detected direction to the imported edge. The
        // graph model supports per-edge direction, including reversed and
        // bidirectional arrows.
        for (Edge& edge : graph.edges) {
          if (edge.u == candidate.u && edge.v == candidate.v) {
            edge.directed = candidate.directed;
            edge.reversed = candidate.directed && candidate.reversed;
            edge.bidirectional = candidate.directed && candidate.bidirectional;
            edge.weight = candidate.weight;
            break;
          }
        }
        ++imported;
      }
      editor.reviewingEdgeCandidates = false;
      editor.edgeCandidates.clear();
      setEditorStatus(editor, "Imported " + std::to_string(imported) +
          " edges with detected direction where arrowheads were found.");
      return;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      int nearest = -1;
      float nearestDistance = 10.0f;
      for (int i = 0; i < static_cast<int>(editor.edgeCandidates.size()); ++i) {
        const EdgeCandidate& candidate = editor.edgeCandidates[i];
        const Vector2 a = graph.nodes[candidate.u].pos;
        const Vector2 b = graph.nodes[candidate.v].pos;
        const float distance = distanceToSegment(mouse, a, b);
        if (distance < nearestDistance) {
          nearestDistance = distance;
          nearest = i;
        }
      }
      if (nearest >= 0) {
        editor.edgeCandidates.erase(editor.edgeCandidates.begin() + nearest);
        setEditorStatus(editor, "False edge detection removed.");
      }
    }
    return;
  }

  if (editor.reviewingVertexCandidates) {
    if (IsKeyPressed(KEY_ESCAPE)) {
      editor.reviewingVertexCandidates = false;
      editor.vertexCandidates.clear();
      setEditorStatus(editor, "Vertex detection review cancelled; graph unchanged.");
      return;
    }
    if (IsKeyPressed(KEY_ENTER)) {
      if (editor.vertexCandidates.empty()) {
        setEditorStatus(editor, "No vertex candidates to import.");
        return;
      }
      graph.clearGraph();
      int imported = 0;
      for (const VertexCandidate& candidate : editor.vertexCandidates) {
        const Vector2 position = imagePixelToCanvasPosition(
            editor.imageReference, CANVAS, candidate.center);
        if (graph.addNode(position)) ++imported;
      }
      editor.reviewingVertexCandidates = false;
      editor.vertexCandidates.clear();
      editor.selectedNode = editor.selectedEdge = editor.edgeStartNode = -1;
      editor.draggingNode = -1;
      editor.showEdgeEditor = false;
      setEditorStatus(editor, "Imported " + std::to_string(imported) +
          " detected vertices. Add edges and edit labels as needed.");
      return;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      int nearest = -1;
      float nearestDistance = 22.0f;
      for (int i = 0; i < static_cast<int>(editor.vertexCandidates.size()); ++i) {
        const Vector2 position = imagePixelToCanvasPosition(
            editor.imageReference, CANVAS, editor.vertexCandidates[i].center);
        const float dx = mouse.x - position.x;
        const float dy = mouse.y - position.y;
        const float distance = std::sqrt(dx * dx + dy * dy);
        if (distance < nearestDistance) { nearestDistance = distance; nearest = i; }
      }
      if (nearest >= 0) {
        editor.vertexCandidates.erase(editor.vertexCandidates.begin() + nearest);
        sortVertexCandidatesReadingOrder(editor.vertexCandidates);
        setEditorStatus(editor, "False detection removed.");
      } else {
        Vector2 pixel{};
        if (editor.vertexCandidates.size() < MAX_VERTICES &&
            canvasToImagePixelPosition(editor.imageReference, CANVAS, mouse, pixel)) {
          editor.vertexCandidates.push_back({pixel, 24.0f});
          sortVertexCandidatesReadingOrder(editor.vertexCandidates);
          setEditorStatus(editor, "Manual vertex candidate added.");
        }
      }
    }
    return;
  }

  if (editor.showSampleMenu) {
    const Rectangle menuBounds = {300, 145, 680, 465};
    const Rectangle vertexInputBounds = {380, 405, 245, 42};
    const Rectangle edgeInputBounds = {655, 405, 245, 42};
    const Rectangle randomButtonBounds = {380, 465, 520, 42};

    if (IsKeyPressed(KEY_ESCAPE)) {
      editor.showSampleMenu = false;
      editor.randomCountInputFocus = 0;
      return;
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (!CheckCollisionPointRec(mouse, menuBounds)) {
        editor.showSampleMenu = false;
        editor.randomCountInputFocus = 0;
        return;
      }
      if (CheckCollisionPointRec(mouse, vertexInputBounds)) {
        editor.randomCountInputFocus = 1;
        return;
      }
      if (CheckCollisionPointRec(mouse, edgeInputBounds)) {
        editor.randomCountInputFocus = 2;
        return;
      }
      if (CheckCollisionPointRec(mouse, {380, 245, 520, 42})) {
        graph.loadSampleGraph(0);
        editor.selectedNode = editor.selectedEdge = editor.edgeStartNode = -1;
        editor.draggingNode = -1;
        editor.showEdgeEditor = false;
        setEditorStatus(editor, "Weighted detour sample loaded.");
        editor.showSampleMenu = false;
        return;
      }
      if (CheckCollisionPointRec(mouse, {380, 295, 520, 42})) {
        graph.loadSampleGraph(1);
        editor.selectedNode = editor.selectedEdge = editor.edgeStartNode = -1;
        editor.draggingNode = -1;
        editor.showEdgeEditor = false;
        setEditorStatus(editor, "Undirected network sample loaded.");
        editor.showSampleMenu = false;
        return;
      }
      if (CheckCollisionPointRec(mouse, {380, 345, 520, 42})) {
        graph.loadSampleGraph(2);
        editor.selectedNode = editor.selectedEdge = editor.edgeStartNode = -1;
        editor.draggingNode = -1;
        editor.showEdgeEditor = false;
        setEditorStatus(editor, "Directed network sample loaded.");
        editor.showSampleMenu = false;
        return;
      }
      if (CheckCollisionPointRec(mouse, randomButtonBounds)) {
        editor.randomCountInputFocus = 0;
      } else {
        editor.randomCountInputFocus = 0;
        return;
      }
    }

    const auto generateFromInputs = [&]() {
      int vertexCount = -1;
      int edgeCount = -1;
      try {
        if (!editor.randomVertexCountInput.empty()) {
          std::size_t parsed = 0;
          vertexCount = std::stoi(editor.randomVertexCountInput, &parsed);
          if (parsed != editor.randomVertexCountInput.size())
            throw std::invalid_argument("vertex count");
        }
        if (!editor.randomEdgeCountInput.empty()) {
          std::size_t parsed = 0;
          edgeCount = std::stoi(editor.randomEdgeCountInput, &parsed);
          if (parsed != editor.randomEdgeCountInput.size())
            throw std::invalid_argument("edge count");
        }
      } catch (...) {
        setEditorStatus(editor, "Enter whole numbers for vertex and edge counts.");
        return false;
      }

      std::string error;
      if (!graph.generateRandomGraph(vertexCount, edgeCount, &error)) {
        setEditorStatus(editor, error.empty() ? "Could not generate the random graph." : error);
        return false;
      }

      setEditorStatus(editor,
          "Random graph generated: " + std::to_string(graph.nodes.size()) +
          " vertices, " + std::to_string(graph.edges.size()) + " edges (" +
          (graph.directedMode ? "directed)." : "undirected)."));
      editor.selectedNode = editor.selectedEdge = editor.edgeStartNode = -1;
      editor.draggingNode = -1;
      editor.showEdgeEditor = false;
      editor.randomVertexCountInput.clear();
      editor.randomEdgeCountInput.clear();
      editor.randomCountInputFocus = 0;
      editor.showSampleMenu = false;
      return true;
    };

    if (IsKeyPressed(KEY_ENTER)) {
      generateFromInputs();
      return;
    }

    if (editor.randomCountInputFocus != 0) {
      std::string& activeInput = editor.randomCountInputFocus == 1
          ? editor.randomVertexCountInput : editor.randomEdgeCountInput;
      if (IsKeyPressed(KEY_BACKSPACE) && !activeInput.empty())
        activeInput.pop_back();
      int character = GetCharPressed();
      while (character > 0) {
        if (character >= '0' && character <= '9' && activeInput.size() < 3)
          activeInput.push_back(static_cast<char>(character));
        character = GetCharPressed();
      }
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(mouse, randomButtonBounds)) {
      generateFromInputs();
      return;
    }
    return;
  }
  // Saving and loading use a path-entry dialog. Relative paths are resolved
  // from the directory where the application was launched.
  // Image loading is modal so path typing and the native picker cannot
  // accidentally trigger graph-editing shortcuts.
  if (editor.editingImagePath) {
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(mouse, {790, 325, 100, 44})) {
      std::string selectedPath;
      if (browseForImageFile(selectedPath)) {
        editor.imagePath = selectedPath;
        setEditorStatus(editor, "Selected image: " + selectedPath);
      } else {
        setEditorStatus(editor, "Image picker cancelled or unavailable. You can type the path instead.");
      }
      return;
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
      editor.editingImagePath = false;
      setEditorStatus(editor, "Image import cancelled.");
      return;
    }
    if (IsKeyPressed(KEY_ENTER)) {
      std::string error;
      if (loadImageReference(editor.imageReference, editor.imagePath, error)) {
        editor.editingImagePath = false;
        setEditorStatus(editor, "Reference image loaded. Trace vertices and edges over it.");
      } else {
        setEditorStatus(editor, error);
      }
      return;
    }
    if (IsKeyPressed(KEY_BACKSPACE) && !editor.imagePath.empty())
      editor.imagePath.pop_back();
    int character = GetCharPressed();
    while (character > 0) {
      if (character >= 32 && character <= 126 &&
          editor.imagePath.size() < 240)
        editor.imagePath.push_back(static_cast<char>(character));
      character = GetCharPressed();
    }
    return;
  }

  if (editor.editingGraphFilePath) {
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(mouse, {790, 325, 100, 44}) &&
        !editor.graphFileSaveMode) {
      std::string selectedPath;
      if (browseForTextFile(selectedPath)) {
        editor.graphFilePath = selectedPath;
        setEditorStatus(editor, "Selected file: " + selectedPath);
      } else {
        setEditorStatus(editor, "File picker unavailable or cancelled. You can type the path instead.");
      }
      return;
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
      editor.editingGraphFilePath = false;
      setEditorStatus(editor, "Graph file operation cancelled.");
      return;
    }
    if (IsKeyPressed(KEY_ENTER)) {
      std::string error;
      const bool success = editor.graphFileSaveMode
          ? saveGraphToFile(graph, editor.graphFilePath, error)
          : loadGraphFromFile(graph, editor.graphFilePath, error);
      if (success) {
        if (!editor.graphFileSaveMode) {
          editor.selectedNode = -1;
          editor.selectedEdge = -1;
          editor.edgeStartNode = -1;
          editor.draggingNode = -1;
          editor.showEdgeEditor = false;
        }
        setEditorStatus(editor, editor.graphFileSaveMode
            ? "Graph saved to " + editor.graphFilePath
            : "Graph loaded from " + editor.graphFilePath);
        editor.editingGraphFilePath = false;
      } else {
        setEditorStatus(editor, error);
      }
      return;
    }
    if (IsKeyPressed(KEY_BACKSPACE) && !editor.graphFilePath.empty())
      editor.graphFilePath.pop_back();
    int character = GetCharPressed();
    while (character > 0) {
      if (character >= 32 && character <= 126 &&
          editor.graphFilePath.size() < 240)
        editor.graphFilePath.push_back(static_cast<char>(character));
      character = GetCharPressed();
    }
    return;
  }

  // The vertex-label dialog is modal and accepts a short custom label.
  if (editor.editingNodeLabel) {
    if (IsKeyPressed(KEY_ESCAPE)) {
      editor.editingNodeLabel = false;
      editor.nodeLabelInput.clear();
      setEditorStatus(editor, "Vertex rename cancelled.");
      return;
    }
    if (IsKeyPressed(KEY_ENTER)) {
      if (editor.selectedNode >= 0 &&
          graph.renameNode(editor.selectedNode, editor.nodeLabelInput)) {
        setEditorStatus(editor, "Vertex renamed successfully.");
        editor.editingNodeLabel = false;
        editor.nodeLabelInput.clear();
      } else {
        setEditorStatus(editor, "Label must be unique, non-empty, and at most 12 characters.");
      }
      return;
    }
    if (IsKeyPressed(KEY_BACKSPACE) && !editor.nodeLabelInput.empty())
      editor.nodeLabelInput.pop_back();
    int character = GetCharPressed();
    while (character > 0) {
      if (character >= 32 && character <= 126 &&
          editor.nodeLabelInput.size() < 12)
        editor.nodeLabelInput.push_back(static_cast<char>(character));
      character = GetCharPressed();
    }
    return;
  }

  // The edit-weight dialog is modal: consume all input here so the graph
  // and toolbar cannot receive clicks while it is open.
  if (editor.editingEdgeWeight) {
    const auto cancelEdit = [&]() {
      editor.editingEdgeWeight = false;
      editor.edgeWeightInput.clear();
      setEditorStatus(editor, "Weight edit cancelled.");
    };
    const auto saveEdit = [&]() {
      if (editor.selectedEdge < 0 ||
          editor.selectedEdge >= static_cast<int>(graph.edges.size())) {
        cancelEdit();
        return;
      }
      try {
        if (editor.edgeWeightInput.empty())
          throw std::invalid_argument("empty weight");
        const int newWeight = std::stoi(editor.edgeWeightInput);
        graph.edges[editor.selectedEdge].weight = newWeight;
        editor.editingEdgeWeight = false;
        editor.edgeWeightInput.clear();
        setEditorStatus(editor, "Edge weight updated.");
      } catch (...) {
        setEditorStatus(editor, "Enter a valid non-negative whole number.");
      }
    };

    if (IsKeyPressed(KEY_ESCAPE)) {
      cancelEdit();
      return;
    }
    if (IsKeyPressed(KEY_ENTER)) {
      saveEdit();
      return;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (CheckCollisionPointRec(mouse, WEIGHT_SAVE_BUTTON)) {
        saveEdit();
        return;
      }
      if (CheckCollisionPointRec(mouse, WEIGHT_CANCEL_BUTTON)) {
        cancelEdit();
        return;
      }
    }
    if (IsKeyPressed(KEY_BACKSPACE) && !editor.edgeWeightInput.empty())
      editor.edgeWeightInput.pop_back();
    int character = GetCharPressed();
    while (character > 0) {
      if (character >= '0' && character <= '9' &&
          editor.edgeWeightInput.size() < 9)
        editor.edgeWeightInput.push_back(static_cast<char>(character));
      character = GetCharPressed();
    }
    return;
  }

  if (editor.enteringWeight) {
    handleWeightInput(graph, editor);
    return;
  }

  // Help popup is modal. The visible X closes it, and clicking outside
  // the panel dismisses it as well.
  if (editor.showHelp) {
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (CheckCollisionPointRec(mouse, HELP_CLOSE_BUTTON) ||
          !CheckCollisionPointRec(mouse, {330, 110, 620, 510})) {
        editor.showHelp = false;
      }
    }
    return;
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(mouse, HELP_BUTTON)) {
    editor.showHelp = true;
    return;
  }

  // Edge properties panel is also modal while it is open.
  if (editor.showEdgeEditor && editor.selectedEdge >= 0 &&
      editor.selectedEdge < static_cast<int>(graph.edges.size())) {
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (CheckCollisionPointRec(mouse, EDGE_EDITOR_CLOSE) ||
          !CheckCollisionPointRec(mouse, {620, 480, 280, 170})) {
        editor.showEdgeEditor = false;
        return;
      }
      if (CheckCollisionPointRec(mouse, EDGE_DIRECTION_BUTTON)) {
        Edge &edge = graph.edges[editor.selectedEdge];
        if (!edge.directed) {
          edge.directed = true;
          edge.bidirectional = false;
          edge.reversed = false;
          setEditorStatus(editor, "Edge direction: A -> B.");
        } else if (!edge.reversed && !edge.bidirectional) {
          edge.reversed = true;
          setEditorStatus(editor, "Edge direction: B -> A.");
        } else if (edge.reversed && !edge.bidirectional) {
          edge.bidirectional = true;
          setEditorStatus(editor, "Edge direction: A <-> B.");
        } else {
          edge.directed = false;
          edge.bidirectional = false;
          edge.reversed = false;
          setEditorStatus(editor, "Edge is now undirected: A - B.");
        }
        return;
      }
      if (CheckCollisionPointRec(mouse, EDGE_WEIGHT_BUTTON)) {
        editor.editingEdgeWeight = true;
        editor.edgeWeightInput =
            std::to_string(graph.edges[editor.selectedEdge].weight);
        return;
      }
    }
    return;
  }

  // E detects lines between the vertices already imported into the graph.
  if (IsKeyPressed(KEY_E)) {
    if (!editor.imageReference.loaded || graph.nodes.size() < 2) {
      setEditorStatus(editor, "Load a reference image and import at least two vertices first.");
    } else {
      cv::Mat processed;
      std::string error;
      if (!preprocessGraphImage(editor.imageReference.path, processed, error)) {
        setEditorStatus(editor, error);
      } else {
        std::vector<VertexCandidate> vertices;
        vertices.reserve(graph.nodes.size());
        for (const Node& node : graph.nodes) {
          Vector2 pixel{};
          if (canvasToImagePixelPosition(editor.imageReference, CANVAS,
                                         node.pos, pixel))
            vertices.push_back({pixel, 20.0f});
        }
        if (vertices.size() != graph.nodes.size()) {
          setEditorStatus(editor, "Could not map every graph vertex onto the reference image.");
        } else {
          // Run independent passes: topology first, then arrow direction,
          // then optional numeric OCR. Later stages cannot invent edges.
          editor.edgeCandidates = detectEdgeCandidates(processed, vertices);
          detectEdgeDirections(processed, vertices, editor.edgeCandidates);
          detectEdgeWeights(processed, vertices, editor.edgeCandidates);
          editor.reviewingEdgeCandidates = true;
          setEditorStatus(editor, "Review orange edge suggestions: click a line to remove it, Enter imports, Esc cancels.");
        }
      }
    }
    return;
  }

  // V runs automatic circular-vertex detection on the loaded reference image.
  if (IsKeyPressed(KEY_V)) {
    if (!editor.imageReference.loaded) {
      setEditorStatus(editor, "Import a reference image before detecting vertices.");
    } else {
      cv::Mat processed;
      std::string error;
      if (!preprocessGraphImage(editor.imageReference.path, processed, error)) {
        setEditorStatus(editor, error);
      } else {
        VertexDetectionSettings settings;
        settings.minimumCenterDistance = 60;
        settings.houghAccumulatorThreshold = 32.0;
        settings.minimumRadius = 10;
        settings.maximumRadius = 60;
        editor.vertexCandidates = detectVertexCandidates(processed, settings);
        if (editor.vertexCandidates.size() > MAX_VERTICES)
          editor.vertexCandidates.resize(MAX_VERTICES);
        editor.reviewingVertexCandidates = true;
        setEditorStatus(editor, "Review candidates: click a circle to remove it, or click the image to add one.");
      }
    }
    return;
  }

  // Toolbar controls.
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(mouse, IMAGE_BUTTON)) {
    editor.imagePath = editor.imageReference.path;
    editor.editingImagePath = true;
    setEditorStatus(editor, "Choose a PNG or JPG reference image.");
    return;
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(mouse, IMAGE_VISIBILITY_BUTTON)) {
    if (!editor.imageReference.loaded) {
      setEditorStatus(editor, "Import a reference image first.");
    } else {
      editor.imageReference.visible = !editor.imageReference.visible;
      setEditorStatus(editor, editor.imageReference.visible
          ? "Reference image shown." : "Reference image hidden.");
    }
    return;
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(mouse, SAVE_BUTTON)) {
    editor.graphFileSaveMode = true;
    editor.editingGraphFilePath = true;
    setEditorStatus(editor, "Enter a path, then press Enter to save.");
    return;
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(mouse, LOAD_BUTTON)) {
    editor.graphFileSaveMode = false;
    editor.editingGraphFilePath = true;
    setEditorStatus(editor, "Enter a path, then press Enter to load.");
    return;
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(mouse, MODE_BUTTON)) {
    toggleGraphMode(graph);
    editor.edgeStartNode = -1;
    setEditorStatus(editor, graph.directedMode
                                ? "Directed graph mode enabled."
                                : "Undirected graph mode enabled.");
    return;
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(mouse, CLEAR_BUTTON)) {
    graph.clearGraph();
    editor.selectedNode = -1;
    editor.selectedEdge = -1;
    editor.showEdgeEditor = false;
    editor.edgeStartNode = -1;
    editor.draggingNode = -1;
    setEditorStatus(editor, "Graph cleared.");
    return;
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(mouse, SAMPLE_BUTTON)) {
    editor.showSampleMenu = true;
    return;
  }

  // F2 renames the currently selected vertex.
  if (IsKeyPressed(KEY_F2)) {
    if (editor.selectedNode >= 0 &&
        editor.selectedNode < static_cast<int>(graph.nodes.size())) {
      editor.editingNodeLabel = true;
      editor.nodeLabelInput = graph.nodes[editor.selectedNode].label;
      setEditorStatus(editor, "Enter a unique vertex label (maximum 12 characters).");
    } else {
      setEditorStatus(editor, "Select a vertex before pressing F2.");
    }
    return;
  }

  // Left-hand shortcuts: D = delete, G = graph mode, C = clear.
  // S and T remain the source and target modifiers.
  if (IsKeyPressed(KEY_C)) {
    graph.clearGraph();
    editor.selectedNode = -1;
    editor.selectedEdge = -1;
    editor.edgeStartNode = -1;
    editor.draggingNode = -1;
    setEditorStatus(editor, "Graph cleared.");
    return;
  }

  if (IsKeyPressed(KEY_G)) {
    toggleGraphMode(graph);
    editor.edgeStartNode = -1;
    setEditorStatus(editor, graph.directedMode
                                ? "Directed graph mode enabled."
                                : "Undirected graph mode enabled.");
  }

  if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_DELETE) ||
      IsKeyPressed(KEY_BACKSPACE)) {
    if (editor.selectedNode >= 0) {
      graph.deleteNode(editor.selectedNode);
      editor.selectedNode = -1;
      editor.selectedEdge = -1;
      editor.edgeStartNode = -1;
      setEditorStatus(editor, "Vertex and its connected edges deleted.");
    } else if (editor.selectedEdge >= 0) {
      graph.deleteEdge(editor.selectedEdge);
      editor.selectedEdge = -1;
      setEditorStatus(editor, "Selected edge deleted.");
    }
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && insideCanvas(mouse)) {
    const int nodeIndex = nodeAtPosition(graph, mouse);

    if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_S)) {
      if (nodeIndex >= 0) {
        graph.startNode = nodeIndex;
        editor.selectedNode = nodeIndex;
        editor.selectedEdge = -1;
        setEditorStatus(editor, "Source vertex set to " +
                                    graph.nodes[nodeIndex].label + ".");
      }
      return;
    }

    if (IsKeyDown(KEY_T)) {
      if (nodeIndex >= 0) {
        graph.targetNode = nodeIndex;
        editor.selectedNode = nodeIndex;
        editor.selectedEdge = -1;
        setEditorStatus(editor, "Target vertex set to " +
                                    graph.nodes[nodeIndex].label + ".");
      }
      return;
    }

    if (nodeIndex >= 0) {
      editor.selectedNode = nodeIndex;
      editor.selectedEdge = -1;
      editor.draggingNode = nodeIndex;
    } else {
      const int edgeIndex = edgeAtPosition(graph, mouse);
      if (edgeIndex >= 0) {
        editor.selectedEdge = edgeIndex;
        editor.selectedNode = -1;
        editor.showEdgeEditor = true;
        setEditorStatus(editor, "Edge selected. Edit its direction or weight.");
      } else {
        if (graph.addNode(mouse)) {
          editor.selectedNode = static_cast<int>(graph.nodes.size()) - 1;
          editor.selectedEdge = -1;
          setEditorStatus(editor, "Vertex added.");
        } else {
          setEditorStatus(editor, "Vertex limit reached (50).");
        }
      }
    }
  }

  if (editor.draggingNode >= 0 && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
    if (insideCanvas(mouse))
      graph.moveNode(editor.draggingNode, mouse);
  }

  if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
    editor.draggingNode = -1;

  // Right-click two vertices in sequence to start edge creation.
  if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && insideCanvas(mouse)) {
    const int nodeIndex = nodeAtPosition(graph, mouse);
    if (nodeIndex < 0) {
      setEditorStatus(editor,
                      "Right-click a vertex to choose an edge endpoint.");
      return;
    }

    if (editor.edgeStartNode < 0) {
      editor.edgeStartNode = nodeIndex;
      editor.selectedNode = nodeIndex;
      setEditorStatus(editor,
                      "First endpoint: " + graph.nodes[nodeIndex].label +
                          ". Right-click the second vertex.");
    } else if (editor.edgeStartNode == nodeIndex) {
      setEditorStatus(editor, "A vertex cannot connect to itself.");
      editor.edgeStartNode = -1;
    } else {
      editor.selectedNode = nodeIndex;
      editor.enteringWeight = true;
      editor.weightInput.clear();
      setEditorStatus(editor, "Enter a non-negative edge weight.");
    }
  }
}
