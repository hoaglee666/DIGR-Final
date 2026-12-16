#ifndef IMAGE_REFERENCE_H
#define IMAGE_REFERENCE_H

#include "raylib.h"

#include <string>

struct ImageReference {
    Texture2D texture{};
    bool loaded = false;
    bool visible = true;
    float opacity = 0.58f;
    std::string path;
};

// Replaces the current reference only after the new image loads successfully.
bool loadImageReference(ImageReference& reference, const std::string& path,
                        std::string& error);
void unloadImageReference(ImageReference& reference);

// The image is fitted inside the canvas without changing its aspect ratio.
// These coordinate helpers are intentionally shared with future recognition
// code so detected image pixels can be mapped to graph-editor coordinates.
Rectangle imageReferenceBounds(const ImageReference& reference,
                               Rectangle canvas);
Vector2 imagePixelToCanvasPosition(const ImageReference& reference,
                                   Rectangle canvas, Vector2 pixel);
bool canvasToImagePixelPosition(const ImageReference& reference,
                                Rectangle canvas, Vector2 position,
                                Vector2& pixel);

void drawImageReference(const ImageReference& reference, Rectangle canvas);

#endif
