#include "aa_post_filter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

constexpr uint32_t kWidth = 64;
constexpr uint32_t kHeight = 64;
constexpr uint32_t kStride = kWidth * 4u + 8u;
constexpr uint8_t kSourceGuard = 0xcd;
constexpr uint8_t kOutputGuard = 0xa5;

void setPixel(std::vector<uint8_t>& image, uint32_t x, uint32_t y,
              uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    const size_t offset = static_cast<size_t>(y) * kStride + x * 4u;
    image[offset + 0] = r;
    image[offset + 1] = g;
    image[offset + 2] = b;
    image[offset + 3] = a;
}

bool testDiagonalQuality() {
    std::vector<uint8_t> source(static_cast<size_t>(kStride) * kHeight,
                                kSourceGuard);
    std::vector<uint8_t> output(static_cast<size_t>(kStride) * kHeight,
                                kOutputGuard);
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x)
            setPixel(source, x, y, x < y ? 255 : 0, x < y ? 255 : 0,
                     x < y ? 255 : 0);

    if (!voodka::render::applyFxaaRgba8(source.data(), kStride, output.data(),
                                         kStride, kWidth, kHeight))
        return false;

    uint64_t baselineError = 0;
    uint64_t filteredError = 0;
    uint32_t measured = 0;
    for (uint32_t y = 2; y + 2 < kHeight; ++y) {
        for (uint32_t x = 2; x + 2 < kWidth; ++x) {
            if (std::abs(static_cast<int>(x) - static_cast<int>(y)) > 2)
                continue;
            const uint8_t expected = x < y ? 255 : x > y ? 0 : 128;
            const uint8_t original = source[static_cast<size_t>(y) * kStride + x * 4u];
            const uint8_t filtered = output[static_cast<size_t>(y) * kStride + x * 4u];
            baselineError += static_cast<uint64_t>(std::abs(
                static_cast<int>(original) - expected));
            filteredError += static_cast<uint64_t>(std::abs(
                static_cast<int>(filtered) - expected));
            if (output[static_cast<size_t>(y) * kStride + x * 4u + 3u] != 255)
                return false;
            ++measured;
        }
    }
    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = kWidth * 4u; x < kStride; ++x) {
            if (source[static_cast<size_t>(y) * kStride + x] != kSourceGuard ||
                output[static_cast<size_t>(y) * kStride + x] != kOutputGuard)
                return false;
        }
    }
    const double baselineMae = static_cast<double>(baselineError) / measured;
    const double filteredMae = static_cast<double>(filteredError) / measured;
    std::printf("FXAA diagonal-edge MAE baseline=%.4f filtered=%.4f pixels=%u\n",
                baselineMae, filteredMae, measured);
    return filteredMae < baselineMae;
}

bool testPixelArtPreservation() {
    std::vector<uint8_t> source(static_cast<size_t>(kStride) * kHeight,
                                kSourceGuard);
    std::vector<uint8_t> output(static_cast<size_t>(kStride) * kHeight,
                                kOutputGuard);
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x) {
            const uint8_t value = ((x ^ y) & 1u) ? 240 : 12;
            setPixel(source, x, y, value, value, value);
        }
    if (!voodka::render::applyFxaaRgba8(source.data(), kStride, output.data(),
                                         kStride, kWidth, kHeight))
        return false;
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth * 4u; ++x)
            if (source[static_cast<size_t>(y) * kStride + x] !=
                output[static_cast<size_t>(y) * kStride + x])
                return false;
    return true;
}

bool testPaletteFlashHasNoHistory() {
    std::vector<uint8_t> source(static_cast<size_t>(kStride) * kHeight,
                                kSourceGuard);
    std::vector<uint8_t> output(static_cast<size_t>(kStride) * kHeight,
                                kOutputGuard);
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x)
            setPixel(source, x, y, 250, 8, 4);
    if (!voodka::render::applyFxaaRgba8(source.data(), kStride, output.data(),
                                         kStride, kWidth, kHeight))
        return false;
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x)
            setPixel(source, x, y, 3, 12, 252);
    if (!voodka::render::applyFxaaRgba8(source.data(), kStride, output.data(),
                                         kStride, kWidth, kHeight))
        return false;
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x) {
            const size_t offset = static_cast<size_t>(y) * kStride + x * 4u;
            if (output[offset + 0] != 3 || output[offset + 1] != 12 ||
                output[offset + 2] != 252 || output[offset + 3] != 255)
                return false;
        }
    return true;
}

bool testSceneCutHasNoHistory() {
    std::vector<uint8_t> source(static_cast<size_t>(kStride) * kHeight,
                                kSourceGuard);
    std::vector<uint8_t> output(static_cast<size_t>(kStride) * kHeight,
                                kOutputGuard);
    std::vector<uint8_t> repeated(static_cast<size_t>(kStride) * kHeight,
                                  kOutputGuard);
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x) {
            const uint8_t value = ((x + y) & 1u) ? 24 : 220;
            setPixel(source, x, y, value, value, value);
        }
    if (!voodka::render::applyFxaaRgba8(source.data(), kStride, output.data(),
                                         kStride, kWidth, kHeight))
        return false;
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x) {
            const uint8_t value = x < y ? 255 : 0;
            setPixel(source, x, y, value, value, value);
        }
    if (!voodka::render::applyFxaaRgba8(source.data(), kStride, output.data(),
                                         kStride, kWidth, kHeight) ||
        !voodka::render::applyFxaaRgba8(source.data(), kStride, repeated.data(),
                                         kStride, kWidth, kHeight))
        return false;
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth * 4u; ++x) {
            const size_t offset = static_cast<size_t>(y) * kStride + x;
            if (output[offset] != repeated[offset]) return false;
        }
    return true;
}

bool testContract() {
    std::array<uint8_t, 16> pixels{};
    return !voodka::render::applyFxaaRgba8(nullptr, 8, pixels.data(), 8, 2, 2) &&
           !voodka::render::applyFxaaRgba8(pixels.data(), 8, pixels.data(), 8,
                                            2, 2) &&
           !voodka::render::applyFxaaRgba8(pixels.data(), 7, pixels.data() + 8,
                                            8, 2, 2);
}

} // namespace

int main() {
    if (!testContract() || !testPixelArtPreservation() ||
        !testPaletteFlashHasNoHistory() || !testSceneCutHasNoHistory() ||
        !testDiagonalQuality()) {
        std::fprintf(stderr, "AA post-filter validation failed\n");
        return 1;
    }
    std::puts("AA post-filter validation passed");
    return 0;
}
