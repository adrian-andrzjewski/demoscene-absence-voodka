#include "screen_roll_lighting_history.h"

#include <array>
#include <cstdint>
#include <cstdio>

namespace lighting = voodka::render::lighting;

namespace {

int failures = 0;

void check(bool condition, const char* message) {
    if (condition) return;
    std::fprintf(stderr, "FAIL: %s\n", message);
    ++failures;
}

void testBoundedStorageAndRows() {
    size_t required = 0;
    check(lighting::ScreenRollLightingHistory::requiredStorageBytes(
              4, 2, 4, required),
          "small response ring has a valid storage size");
    lighting::ScreenRollLightingHistory history;
    check(!history.configure(4, 2, 4, required - 1),
          "storage budget rejects one byte below the requirement");
    check(history.configure(4, 2, 4, required),
          "storage budget accepts the exact requirement");
    check(history.storageBytes() == required,
          "configured vectors stay within the preflighted byte count");

    const std::array<uint8_t, 4> pixels{{0, 7, 0, 11}};
    history.beginCopy();
    check(history.recordRow(0, 2, pixels.data(), 0, 3, 1),
          "row segment with a one-pixel destination is recorded");
    check(!history.recordRow(2, 0, pixels.data(), 0, 0, 1),
          "rows beyond the image are rejected");
    check(!history.recordRow(0, 4, pixels.data(), 0, 0, 1),
          "slots beyond the ring are rejected");
    check(!history.recordRow(0, 0, pixels.data(), 0, 4, 1),
          "row spans outside the output width are rejected");

    uint32_t slot = UINT32_MAX;
    uint8_t index = 0;
    size_t sourcePixel = SIZE_MAX;
    check(!history.copiedPixel(0, 3, slot, index, sourcePixel),
          "transparent index zero is not shaded");
    check(history.recordRow(0, 1, pixels.data() + 1, 1, 0, 3),
          "source segment with nonzero and transparent pixels is recorded");
    check(history.copiedPixel(0, 0, slot, index, sourcePixel) &&
              slot == 1 && index == 7 && sourcePixel == 1,
          "copied pixel retains its ring slot and source pixel");
    check(!history.copiedPixel(0, 1, slot, index, sourcePixel),
          "transparent hole remains distinguishable from copied pixels");
    check(history.copiedPixel(0, 2, slot, index, sourcePixel) &&
              index == 11 && sourcePixel == 3,
          "later copied pixel retains its exact source address");
}

void testRotationGenerationAndLivePalette() {
    lighting::ScreenRollLightingHistory history;
    size_t required = 0;
    check(lighting::ScreenRollLightingHistory::requiredStorageBytes(
              2, 1, 3, required),
          "rotation fixture storage size is valid");
    check(history.configure(2, 1, 3, required),
          "rotation fixture configures");

    lighting::PaletteLightingResponse* current = history.current(0);
    check(current != nullptr, "current response sample is addressable");
    *current = {{0.25f, 0.5f, 0.75f}, {0.5f, 0.25f, 0.125f}, 9};
    history.commitCurrent(9);
    check(history.response(2, 0, 9) != nullptr,
          "newest response is stored in the newest logical slot");
    check(history.response(1, 0, 9) == nullptr,
          "unwritten slots do not expose stale responses");

    const std::array<uint16_t, 3> dark{{0, 0, 0}};
    const std::array<uint16_t, 3> bright{{65535, 32768, 16384}};
    std::array<float, 3> first{};
    std::array<float, 3> second{};
    const auto* response = history.response(2, 0, 9);
    check(lighting::recomposePaletteLighting(
              *response, dark.data(), first.data()),
          "response composes against the current dark palette");
    check(lighting::recomposePaletteLighting(
              *response, bright.data(), second.data()),
          "same stored response composes against a later palette");
    check(first[0] == 0.25f && first[1] == 0.5f && first[2] == 0.75f,
          "dark palette resolves to the base-independent term");
    check(second[0] > first[0] && second[1] > first[1] &&
              second[2] > first[2],
          "palette changes affect diffuse response without rewriting history");

    history.rotate();
    check(history.response(1, 0, 9) != nullptr,
          "rotation moves historical slot order without copying samples");
    check(history.response(2, 0, 9) == nullptr,
          "rotated newest slot is invalidated until a new frame commits");
    history.commitCurrent(10);
    check(history.response(2, 0, 10) == nullptr,
          "new generation rejects current samples from an older generation");

    current = history.current(0);
    *current = {{0.1f, 0.2f, 0.3f}, {0.4f, 0.5f, 0.6f}, 10};
    history.commitCurrent(10);
    check(history.response(2, 0, 10) != nullptr,
          "newly committed generation becomes visible in the newest slot");
    check(history.response(1, 0, 9) != nullptr,
          "older generation remains available in its rotated slot");
}

}  // namespace

int main() {
    testBoundedStorageAndRows();
    testRotationGenerationAndLivePalette();
    if (failures != 0) {
        std::fprintf(stderr, "%d screen-roll history checks failed\n", failures);
        return 1;
    }
    std::puts("screen-roll lighting history: bounded storage, row mapping, "
              "transparency, rotation, generation and live palette passed");
    return 0;
}
