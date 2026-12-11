#include "raylib.h"

int main() {
  // init window
  InitWindow(1280, 720, "DIJKSTRA SHORTEST PATH VISUALIZATION");

  // target fps
  SetTargetFPS(60);

  // main loop
  while (!WindowShouldClose()) {
    BeginDrawing();
    ClearBackground(RAYWHITE);

    DrawText("DIJKSTRA SHORTEST PATH VISUALIZATION", 300, 300, 30, DARKBLUE);

    DrawText("week 1 - graph editor development", 400, 350, 20, GRAY);

    EndDrawing();
  }

  CloseWindow();
  return 0;
}