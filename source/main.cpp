#include "editor.h"
#include "playback.h"
#include "renderer.h"
#include "ui_layout.h"

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(1600, 900, "Dijkstra Shortest Path Visualization");
    // Hide the small OS cursor; draw a high-contrast in-app pointer instead.
    DisableCursor();
    SetWindowMinSize(1100, 700);
    SetExitKey(KEY_NULL); // Escape is used by the editor to cancel weight entry.
    SetTargetFPS(60);
    initializeRenderer();

    GraphApp graph;
    EditorState editor;
    PlaybackState playback;

    while (!WindowShouldClose()) {
        const bool modalWasOpen =
            editor.showHelp || editor.showSampleMenu || editor.editingEdgeWeight || editor.editingNodeLabel ||
            editor.editingGraphFilePath || editor.editingImagePath || editor.enteringWeight;
        updateEditor(graph, editor);

        // Do not let playback keyboard shortcuts consume input intended for
        // a modal editor dialog, including the frame in which it closes.
        const bool modalIsOpen =
            editor.showHelp || editor.showSampleMenu || editor.editingEdgeWeight || editor.editingNodeLabel ||
            editor.editingGraphFilePath || editor.editingImagePath || editor.enteringWeight;
        if (!modalWasOpen && !modalIsOpen)
            updatePlayback(graph, playback);

        BeginDrawing();
        BeginMode2D(getUiCamera());
        drawInterface(graph, editor, playback);
        EndMode2D();
        drawMouseCursorOverlay();
        EndDrawing();
    }

    unloadImageReference(editor.imageReference);
    shutdownRenderer();
    CloseWindow();
    return 0;
}
