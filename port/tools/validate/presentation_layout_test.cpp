// presentation_layout_test.cpp - deterministic integer-scaling geometry gate.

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
    return ok ? 0 : 1;
}
