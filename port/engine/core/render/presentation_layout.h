// Integer, aspect-preserving layout for Engine presentation surfaces.

#pragma once

#include <stdint.h>

namespace engine::render {

struct IntegerPresentationLayout {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int scale = 0;

    constexpr bool valid() const {
        return width > 0 && height > 0;
    }
};

enum class PresentationScaleMode : int {
    Integer = 0,
    AspectFit = 1,
    Stretch = 2,
};

enum class PresentationPixelAspect : int {
    Square = 0,
    DosVga = 1,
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

// Compute a centered output viewport for the fixed 320x200 demo surface.
// DOS VGA pixels are physically 5:6, so the original 320x200 image displays
// at 4:3. Integer VGA scaling therefore uses 5x horizontal by 6x vertical
// source-pixel blocks. If that block size cannot fit, the layout falls back
// to aspect-fit rather than cropping or producing a zero-sized viewport.
constexpr IntegerPresentationLayout computePresentationLayout(
    int sourceWidth, int sourceHeight, int outputWidth, int outputHeight,
    PresentationScaleMode mode, PresentationPixelAspect pixelAspect) {
    if (sourceWidth <= 0 || sourceHeight <= 0 ||
        outputWidth <= 0 || outputHeight <= 0)
        return {};

    if (mode == PresentationScaleMode::Stretch)
        return {0, 0, outputWidth, outputHeight, 0};

    const int pixelWidth = pixelAspect == PresentationPixelAspect::DosVga
                               ? 5 : 1;
    const int pixelHeight = pixelAspect == PresentationPixelAspect::DosVga
                                ? 6 : 1;
    const int aspectWidth = sourceWidth * pixelWidth;
    const int aspectHeight = sourceHeight * pixelHeight;

    if (mode == PresentationScaleMode::Integer) {
        const int blockWidth = sourceWidth * pixelWidth;
        const int blockHeight = sourceHeight * pixelHeight;
        const int scaleX = outputWidth / blockWidth;
        const int scaleY = outputHeight / blockHeight;
        const int scale = scaleX < scaleY ? scaleX : scaleY;
        if (scale > 0) {
            const int width = blockWidth * scale;
            const int height = blockHeight * scale;
            return {(outputWidth - width) / 2,
                    (outputHeight - height) / 2,
                    width, height, scale};
        }
    }

    int width = outputWidth;
    int height = outputHeight;
    if (static_cast<int64_t>(outputWidth) * aspectHeight <=
        static_cast<int64_t>(outputHeight) * aspectWidth) {
        height = static_cast<int>(
            static_cast<int64_t>(outputWidth) * aspectHeight / aspectWidth);
    } else {
        width = static_cast<int>(
            static_cast<int64_t>(outputHeight) * aspectWidth / aspectHeight);
    }
    if (width <= 0 || height <= 0) return {};
    return {(outputWidth - width) / 2,
            (outputHeight - height) / 2,
            width, height, 0};
}

} // namespace engine::render
