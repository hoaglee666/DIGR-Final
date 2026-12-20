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

// Shared logical toolbar and layout rectangles (1280x720 coordinate space).
namespace ui_layout {
constexpr Rectangle CANVAS = {20.0f, 120.0f, 900.0f, 542.0f};
constexpr Rectangle PANEL = {940.0f, 120.0f, 320.0f, 542.0f};
constexpr Rectangle HELP_BUTTON = {1230.0f, 12.0f, 32.0f, 32.0f};

// Left toolbar group: graph editing & file operations
constexpr Rectangle MODE_BUTTON = {20.0f, 58.0f, 155.0f, 42.0f};
constexpr Rectangle SAMPLE_BUTTON = {185.0f, 58.0f, 140.0f, 42.0f};
constexpr Rectangle CLEAR_BUTTON = {335.0f, 58.0f, 130.0f, 42.0f};
constexpr Rectangle SAVE_BUTTON = {475.0f, 58.0f, 86.0f, 42.0f};
constexpr Rectangle LOAD_BUTTON = {571.0f, 58.0f, 86.0f, 42.0f};

// Right toolbar group: algorithm execution & playback
constexpr Rectangle SPEED_BUTTON = {705.0f, 58.0f, 105.0f, 42.0f};
constexpr Rectangle RUN_BUTTON = {820.0f, 58.0f, 80.0f, 42.0f};
constexpr Rectangle PLAY_BUTTON = {910.0f, 58.0f, 85.0f, 42.0f};
constexpr Rectangle PREVIOUS_BUTTON = {1005.0f, 58.0f, 75.0f, 42.0f};
constexpr Rectangle NEXT_BUTTON = {1090.0f, 58.0f, 75.0f, 42.0f};
constexpr Rectangle RESET_BUTTON = {1175.0f, 58.0f, 85.0f, 42.0f};
} // namespace ui_layout

#endif
