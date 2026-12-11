#include "graph.h"

int main() {
  const int screenWidth = 1280;
  const int screenHeight = 720;

  InitWindow(screenWidth, screenHeight, "DIJKSTRA SHORTEST PATH VISUALIZATION");

  SetTargetFPS(60);

  GraphApp app;

  // temp to check
  app.addNode({250.0f, 300.0f}); // a
  app.addNode({450.0f, 180.0f}); // b
  app.addNode({450.0f, 420.0f}); // c
  app.addNode({700.0f, 300.0f}); // d

  app.addEdge(0, 1, 2);
  app.addEdge(0, 2, 5);
  app.addEdge(1, 3, 4);
  app.addEdge(2, 3, 1);

  app.startNode = 0;
  app.targetNode = 3;

  while (!WindowShouldClose()) {
    BeginDrawing();

    ClearBackground(RAYWHITE);

    DrawText("DIJKSTRA SHORTEST PATH VISUALIZATION", 30, 25, 28, DARKGRAY);

    DrawText("WEEK 1 - GRAPH DATA MODEL", 30, 65, 18, GRAY);

    app.drawGraph();

    DrawText("GREEN: SOURCE    RED: TARGET", 30, screenHeight - 40, 18,
             DARKGRAY);
    EndDrawing();
  }

  CloseWindow();

  return 0;
}