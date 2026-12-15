#include "editor.h"
#include "playback.h"
#include "renderer.h"
#include "ui_layout.h"

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(1600, 900, "Dijkstra Shortest Path Visualization");
    SetWindowMinSize(1100, 700);
    SetExitKey(KEY_NULL); // Escape is used by the editor to cancel weight entry.
    SetTargetFPS(60);
    initializeRenderer();

    GraphApp graph;
    EditorState editor;
    PlaybackState playback;

    while (!WindowShouldClose()) {
        const bool helpWasOpen = editor.showHelp;
        updateEditor(graph, editor);

        // Freeze playback while the help popup is open, including the frame it closes.
        if (!editor.showHelp && !helpWasOpen)
            updatePlayback(graph, playback);

        BeginDrawing();
        BeginMode2D(getUiCamera());
        drawInterface(graph, editor, playback);
        EndMode2D();
        EndDrawing();
    }

    shutdownRenderer();
    CloseWindow();
    return 0;
}
