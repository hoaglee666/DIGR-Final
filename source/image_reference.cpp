#include "image_reference.h"

#include <algorithm>

bool loadImageReference(ImageReference& reference, const std::string& path,
                        std::string& error) {
    if (path.empty()) {
        error = "Choose an image file first.";
        return false;
    }

    Texture2D texture = LoadTexture(path.c_str());
    if (texture.id == 0 || texture.width <= 0 || texture.height <= 0) {
        error = "Could not load that image. Use a valid PNG or JPG file.";
        return false;
    }

    SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
    if (reference.loaded) UnloadTexture(reference.texture);

    reference.texture = texture;
    reference.loaded = true;
    reference.visible = true;
    reference.path = path;
    error.clear();
    return true;
}

void unloadImageReference(ImageReference& reference) {
    if (reference.loaded) UnloadTexture(reference.texture);
    reference.texture = {};
    reference.loaded = false;
    reference.path.clear();
}

Rectangle imageReferenceBounds(const ImageReference& reference,
                               Rectangle canvas) {
    if (!reference.loaded || reference.texture.width <= 0 ||
        reference.texture.height <= 0)
        return {canvas.x, canvas.y, 0.0f, 0.0f};

    const float scale = std::min(
        canvas.width / static_cast<float>(reference.texture.width),
        canvas.height / static_cast<float>(reference.texture.height));
    const float width = reference.texture.width * scale;
    const float height = reference.texture.height * scale;
    return {canvas.x + (canvas.width - width) * 0.5f,
            canvas.y + (canvas.height - height) * 0.5f, width, height};
}

Vector2 imagePixelToCanvasPosition(const ImageReference& reference,
                                   Rectangle canvas, Vector2 pixel) {
    const Rectangle bounds = imageReferenceBounds(reference, canvas);
    if (!reference.loaded || reference.texture.width <= 0 ||
        reference.texture.height <= 0)
        return {canvas.x, canvas.y};

    return {bounds.x + pixel.x / reference.texture.width * bounds.width,
            bounds.y + pixel.y / reference.texture.height * bounds.height};
}

bool canvasToImagePixelPosition(const ImageReference& reference,
                                Rectangle canvas, Vector2 position,
                                Vector2& pixel) {
    if (!reference.loaded) return false;
    const Rectangle bounds = imageReferenceBounds(reference, canvas);
    if (!CheckCollisionPointRec(position, bounds)) return false;

    pixel = {(position.x - bounds.x) / bounds.width * reference.texture.width,
             (position.y - bounds.y) / bounds.height * reference.texture.height};
    return true;
}

void drawImageReference(const ImageReference& reference, Rectangle canvas) {
    if (!reference.loaded || !reference.visible) return;

    const Rectangle destination = imageReferenceBounds(reference, canvas);
    const Rectangle source = {0.0f, 0.0f,
        static_cast<float>(reference.texture.width),
        static_cast<float>(reference.texture.height)};
    DrawTexturePro(reference.texture, source, destination, {0.0f, 0.0f},
                   0.0f, Fade(WHITE, reference.opacity));
}
