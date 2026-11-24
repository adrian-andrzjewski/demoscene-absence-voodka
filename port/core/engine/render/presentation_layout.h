// Integer, aspect-preserving layout for Engine presentation surfaces.

#pragma once

namespace engine::render {

struct IntegerPresentationLayout {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int scale = 0;

    constexpr bool valid() const {
        return scale > 0 && width > 0 && height > 0;
    }
};

// Center the largest integer-scaled source rectangle that fits the output.
// Callers clear the full output first so any unused area remains black.
constexpr IntegerPresentationLayout computeIntegerPresentationLayout(
    int sourceWidth, int sourceHeight, int outputWidth, int outputHeight) {
    if (sourceWidth <= 0 || sourceHeight <= 0 ||
        outputWidth < sourceWidth || outputHeight < sourceHeight)
        return {};

    const int scaleX = outputWidth / sourceWidth;
    const int scaleY = outputHeight / sourceHeight;
    const int scale = scaleX < scaleY ? scaleX : scaleY;
    const int contentWidth = sourceWidth * scale;
    const int contentHeight = sourceHeight * scale;
    return {
        (outputWidth - contentWidth) / 2,
        (outputHeight - contentHeight) / 2,
        contentWidth,
        contentHeight,
        scale,
    };
}

} // namespace engine::render
