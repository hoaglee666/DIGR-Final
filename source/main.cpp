#include "editor.h"
#include "playback.h"
#include "renderer.h"

int main() {
    constexpr int screenWidth = 1280;
    constexpr int screenHeight = 720;

    InitWindow(screenWidth, screenHeight, "Dijkstra Shortest Path Visualization");
    SetExitKey(KEY_NULL); // Escape is used by the editor to cancel weight entry.
    SetTargetFPS(60);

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
        drawInterface(graph, editor, playback);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
