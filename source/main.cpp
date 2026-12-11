#include "editor.h"
#include "renderer.h"

int main() {
    constexpr int screenWidth = 1280;
    constexpr int screenHeight = 720;

    InitWindow(screenWidth, screenHeight, "Dijkstra Shortest Path Visualization");
    SetExitKey(KEY_NULL); // Escape is used by the editor to cancel weight entry.\n    SetTargetFPS(60);

    GraphApp graph;
    EditorState editor;

    while (!WindowShouldClose()) {
        updateEditor(graph, editor);

        BeginDrawing();
        drawInterface(graph, editor);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
