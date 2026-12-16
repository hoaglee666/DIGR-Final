#include "image_reference.h"

#include <cassert>
#include <cmath>
#include <iostream>

namespace {
bool nearlyEqual(float left, float right) {
    return std::fabs(left - right) < 0.01f;
}
}

int main() {
    ImageReference reference;
    reference.loaded = true;
    reference.texture.width = 400;
    reference.texture.height = 200;

    const Rectangle canvas = {20.0f, 120.0f, 900.0f, 542.0f};
    const Rectangle bounds = imageReferenceBounds(reference, canvas);

    // A 2:1 image fits the 900x542 canvas at 900x450, centered vertically.
    assert(nearlyEqual(bounds.x, 20.0f));
    assert(nearlyEqual(bounds.y, 166.0f));
    assert(nearlyEqual(bounds.width, 900.0f));
    assert(nearlyEqual(bounds.height, 450.0f));

    const Vector2 center = imagePixelToCanvasPosition(
        reference, canvas, {200.0f, 100.0f});
    assert(nearlyEqual(center.x, 470.0f));
    assert(nearlyEqual(center.y, 391.0f));

    Vector2 pixel{};
    assert(canvasToImagePixelPosition(reference, canvas, center, pixel));
    assert(nearlyEqual(pixel.x, 200.0f));
    assert(nearlyEqual(pixel.y, 100.0f));

    // The letterboxed area is outside the image and cannot produce a pixel.
    assert(!canvasToImagePixelPosition(reference, canvas, {470.0f, 140.0f}, pixel));

    std::cout << "Image reference coordinate tests passed.\n";
    return 0;
}
