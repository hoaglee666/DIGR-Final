#ifndef UI_LAYOUT_H
#define UI_LAYOUT_H

#include "raylib.h"
#include <algorithm>

// The interface is authored in a 1280x720 logical coordinate space.
// This camera scales it uniformly to the actual window size and centers it.
inline Camera2D getUiCamera() {
    const float scaleX = static_cast<float>(GetScreenWidth()) / 1280.0f;
    const float scaleY = static_cast<float>(GetScreenHeight()) / 720.0f;
    const float scale = std::min(scaleX, scaleY);

    Camera2D camera{};
    camera.target = {0.0f, 0.0f};
    camera.offset = {
        (GetScreenWidth() - 1280.0f * scale) * 0.5f,
        (GetScreenHeight() - 720.0f * scale) * 0.5f
    };
    camera.rotation = 0.0f;
    camera.zoom = scale;
    return camera;
}

inline Vector2 getLogicalMousePosition() {
    return GetScreenToWorld2D(GetMousePosition(), getUiCamera());
}

#endif
