#ifndef EDITOR_H
#define EDITOR_H

#include "graph.h"
#include "image_reference.h"

#include <string>

struct EditorState {
    int selectedNode = -1;
    int selectedEdge = -1;
    int draggingNode = -1;
    int edgeStartNode = -1;

    bool enteringWeight = false;
    bool showHelp = false;
    bool showSampleMenu = false;
    bool showEdgeEditor = false;
    bool editingEdgeWeight = false;
    bool editingNodeLabel = false;
    bool editingGraphFilePath = false;
    bool editingImagePath = false;
    bool graphFileSaveMode = false;
    std::string nodeLabelInput;
    std::string graphFilePath = "output/my_graph.txt";
    std::string imagePath;
    ImageReference imageReference;
    std::string edgeWeightInput;
    std::string weightInput;
    std::string randomVertexCountInput;
    std::string randomEdgeCountInput;
    int randomCountInputFocus = 0;

    std::string statusMessage = "Left-click empty canvas to add a vertex.";
    float statusTime = 0.0f;
};

void updateEditor(GraphApp& graph, EditorState& editor);
void setEditorStatus(EditorState& editor, const std::string& message);

#endif
