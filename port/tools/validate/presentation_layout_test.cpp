// presentation_layout_test.cpp - deterministic scaling/pixel-aspect geometry gate.

#include "presentation_layout.h"

#include <cstdio>

namespace {

bool check(const engine::render::IntegerPresentationLayout& actual,
           int x, int y, int width, int height, int scale, const char* name) {
    if (actual.x == x && actual.y == y && actual.width == width &&
        actual.height == height && actual.scale == scale)
        return true;
    std::fprintf(stderr,
                 "%s: got {%d,%d %dx%d scale=%d}, expected {%d,%d %dx%d "
                 "scale=%d}\n",
                 name, actual.x, actual.y, actual.width, actual.height,
                 actual.scale, x, y, width, height, scale);
    return false;
}

} // namespace

int main() {
    bool ok = true;
    ok &= check(engine::render::computeIntegerPresentationLayout(
                    320, 200, 1280, 800),
                0, 0, 1280, 800, 4, "windowed");
    ok &= check(engine::render::computeIntegerPresentationLayout(
                    320, 200, 1920, 1080),
                160, 40, 1600, 1000, 5, "1080p");
    ok &= check(engine::render::computeIntegerPresentationLayout(
                    320, 200, 2560, 1440),
                160, 20, 2240, 1400, 7, "larger-16-9");
    ok &= check(engine::render::computeIntegerPresentationLayout(
                    320, 200, 1920, 1200),
                0, 0, 1920, 1200, 6, "five-four-output");
    ok &= check(engine::render::computeIntegerPresentationLayout(
                    640, 360, 1920, 1080),
                0, 0, 1920, 1080, 3, "non-voodka-source");
    ok &= !engine::render::computeIntegerPresentationLayout(
               320, 200, 319, 200).valid();
    ok &= !engine::render::computeIntegerPresentationLayout(
               320, 200, 320, 199).valid();
    ok &= !engine::render::computeIntegerPresentationLayout(
               0, 200, 320, 200).valid();

    using engine::render::PresentationPixelAspect;
    using engine::render::PresentationScaleMode;
    ok &= check(engine::render::computePresentationLayout(
                    320, 200, 1280, 800, PresentationScaleMode::Integer,
                    PresentationPixelAspect::Square),
                0, 0, 1280, 800, 4, "configured-square-integer");
    ok &= check(engine::render::computePresentationLayout(
                    320, 200, 1920, 1080, PresentationScaleMode::AspectFit,
                    PresentationPixelAspect::Square),
                96, 0, 1728, 1080, 0, "configured-square-fit");
    ok &= check(engine::render::computePresentationLayout(
                    320, 200, 1920, 1080, PresentationScaleMode::AspectFit,
                    PresentationPixelAspect::DosVga),
                240, 0, 1440, 1080, 0, "configured-dos-vga-fit");
    ok &= check(engine::render::computePresentationLayout(
                    320, 200, 2560, 1440, PresentationScaleMode::Integer,
                    PresentationPixelAspect::DosVga),
                480, 120, 1600, 1200, 1, "configured-dos-vga-integer");
    ok &= check(engine::render::computePresentationLayout(
                    320, 200, 1920, 1080, PresentationScaleMode::Integer,
                    PresentationPixelAspect::DosVga),
                240, 0, 1440, 1080, 0, "dos-vga-integer-fit-fallback");
    ok &= check(engine::render::computePresentationLayout(
                    320, 200, 1024, 768, PresentationScaleMode::Stretch,
                    PresentationPixelAspect::DosVga),
                0, 0, 1024, 768, 0, "configured-stretch");
    return ok ? 0 : 1;
}
