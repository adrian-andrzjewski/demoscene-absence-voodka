#include "screen_roll_lighting_history.h"

#include <array>
#include <cmath>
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

    size_t p3Required = 0;
    check(lighting::ScreenRollLightingHistory::requiredStorageBytes(
              320, 200, 32, p3Required) &&
              p3Required < 38u * 1024u * 1024u,
          "P3 mixed-precision response history fits within its 38 MiB storage budget");
    std::printf("P3 32-slot mixed-precision history: %zu bytes (%.2f MiB)\n",
                p3Required,
                static_cast<double>(p3Required) / (1024.0 * 1024.0));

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
              3, 1, 3, required),
          "rotation fixture storage size is valid");
    check(history.configure(3, 1, 3, required),
          "rotation fixture configures");

    lighting::PaletteLightingResponse* current = history.current(0);
    check(current != nullptr, "current response sample is addressable");
    *current = {{0.25f, 1.5f, 2.75f}, {0.0f, 0.0f, 0.0f}, 9};
    history.commitCurrent(9);
    lighting::PaletteLightingResponse response{};
    check(history.response(2, 0, 9, response),
          "newest response is stored in the newest logical slot");
    lighting::PaletteLightingResponse rejectedResponse{};
    check(!history.response(1, 0, 9, rejectedResponse),
          "unwritten slots do not expose stale responses");

    const std::array<uint16_t, 3> dark{{0, 0, 0}};
    const std::array<uint16_t, 3> bright{{65535, 32768, 16384}};
    std::array<float, 3> first{};
    std::array<float, 3> second{};
    check(lighting::recomposePaletteLighting(
              response, dark.data(), first.data()),
          "response composes against the current dark palette");
    check(lighting::recomposePaletteLighting(
              response, bright.data(), second.data()),
          "same stored response composes against a later palette");
    check(first[0] == 0.25f && first[1] == 1.5f && first[2] == 2.75f,
          "float response preserves HDR values without history quantization");
    check(first[0] == second[0] && first[1] == second[1] &&
              first[2] == second[2],
          "specular-only P3 response is independent of later palette changes");

    const lighting::PaletteLightingResponse diffuseResponse{
        {0.25f, 0.5f, 0.75f}, {0.5f, 0.25f, 0.125f}, 1};
    check(lighting::recomposePaletteLighting(
              diffuseResponse, dark.data(), first.data()) &&
              lighting::recomposePaletteLighting(
                  diffuseResponse, bright.data(), second.data()) &&
              second[0] > first[0] && second[1] > first[1] &&
              second[2] > first[2],
          "palette recomposition retains the diffuse albedo contract");

    history.rotate();
    check(history.response(1, 0, 9, response),
          "rotation moves historical slot order without copying samples");
    check(!history.response(2, 0, 9, response),
          "rotated newest slot is invalidated until a new frame commits");
    history.commitCurrent(10);
    check(!history.response(2, 0, 10, response),
          "new generation rejects current samples from an older generation");

    current = history.current(0);
    *current = {{0.1f, 0.2f, 0.3f}, {0.4f, 0.5f, 0.6f}, 10};
    *history.current(1) = {{0.1f, 0.2f, 0.3f},
                           {65504.0f, 0.0f, 0.0f}, 10};
    *history.current(2) = {{0.1f, 0.2f, 0.3f},
                           {65505.0f, 0.0f, 0.0f}, 10};
    history.commitCurrent(10);
    check(history.response(2, 0, 10, response),
          "specular and diffuse response commits for the current generation");
    check(std::abs(response.diffuse_per_palette_albedo[0] - 0.4f) < 0.001f &&
              std::abs(response.diffuse_per_palette_albedo[1] - 0.5f) < 0.001f &&
              std::abs(response.diffuse_per_palette_albedo[2] - 0.6f) < 0.001f,
          "binary16 diffuse history stays within the stated precision bound");
    check(history.response(2, 1, 10, response) &&
              response.diffuse_per_palette_albedo[0] == 65504.0f,
          "maximum finite binary16 diffuse response round-trips exactly");
    check(!history.response(2, 2, 10, rejectedResponse),
          "diffuse response above binary16 HDR range is rejected per pixel");
    check(history.response(1, 0, 9, response),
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
