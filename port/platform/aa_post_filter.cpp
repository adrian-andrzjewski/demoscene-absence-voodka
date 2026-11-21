#include "aa_post_filter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace voodka::render {
namespace {

const std::array<uint16_t, 256>& srgbToLinearQ16() {
    static const std::array<uint16_t, 256> table = [] {
        std::array<uint16_t, 256> result{};
        for (uint32_t i = 0; i < result.size(); ++i) {
            const double encoded = static_cast<double>(i) / 255.0;
            const double linear = encoded <= 0.04045
                ? encoded / 12.92
                : std::pow((encoded + 0.055) / 1.055, 2.4);
            result[i] = static_cast<uint16_t>(
                std::lround(linear * 65535.0));
        }
        return result;
    }();
    return table;
}

uint8_t linearQ16ToSrgb8(uint32_t value) {
    static const std::array<uint8_t, 65536> table = [] {
        std::array<uint8_t, 65536> result{};
        const auto& linear = srgbToLinearQ16();
        uint32_t high = 0;
        for (uint32_t value = 0; value < result.size(); ++value) {
            while (high < 255u && linear[high] < value) ++high;
            if (high == 0) {
                result[value] = 0;
                continue;
            }
            const uint32_t lowDistance = value - linear[high - 1u];
            const uint32_t highDistance = linear[high] - value;
            result[value] = static_cast<uint8_t>(
                lowDistance <= highDistance ? high - 1u : high);
        }
        return result;
    }();
    return table[std::min(value, 65535u)];
}

uint32_t luma(const uint8_t* pixel) {
    return (54u * pixel[0] + 183u * pixel[1] + 19u * pixel[2] + 128u) >> 8;
}

void sampleBilinearLinear(const uint8_t* source, uint32_t stride,
                          uint32_t width, uint32_t height,
                          int32_t xQ8, int32_t yQ8,
                          uint32_t result[3]) {
    const int32_t maxX = static_cast<int32_t>((width - 1u) << 8);
    const int32_t maxY = static_cast<int32_t>((height - 1u) << 8);
    xQ8 = std::clamp(xQ8, 0, maxX);
    yQ8 = std::clamp(yQ8, 0, maxY);
    const uint32_t x0 = static_cast<uint32_t>(xQ8) >> 8;
    const uint32_t y0 = static_cast<uint32_t>(yQ8) >> 8;
    const uint32_t x1 = std::min(x0 + 1u, width - 1u);
    const uint32_t y1 = std::min(y0 + 1u, height - 1u);
    const uint32_t fx = static_cast<uint32_t>(xQ8) & 255u;
    const uint32_t fy = static_cast<uint32_t>(yQ8) & 255u;
    const uint8_t* topLeft = source + static_cast<size_t>(y0) * stride + x0 * 4u;
    const uint8_t* topRight = source + static_cast<size_t>(y0) * stride + x1 * 4u;
    const uint8_t* bottomLeft = source + static_cast<size_t>(y1) * stride + x0 * 4u;
    const uint8_t* bottomRight = source + static_cast<size_t>(y1) * stride + x1 * 4u;
    const auto& toLinear = srgbToLinearQ16();
    for (uint32_t channel = 0; channel < 3; ++channel) {
        const uint32_t top =
            (toLinear[topLeft[channel]] * (256u - fx) +
             toLinear[topRight[channel]] * fx + 128u) >> 8;
        const uint32_t bottom =
            (toLinear[bottomLeft[channel]] * (256u - fx) +
             toLinear[bottomRight[channel]] * fx + 128u) >> 8;
        result[channel] =
            (top * (256u - fy) + bottom * fy + 128u) >> 8;
    }
}

void blendDirectional(const uint8_t* source, uint32_t stride,
                      uint32_t width, uint32_t height, uint32_t x, uint32_t y,
                      int32_t directionXQ8, int32_t directionYQ8,
                      uint32_t lowLuma, uint32_t highLuma,
                      uint8_t* destination) {
    const int32_t centerXQ8 = static_cast<int32_t>(x << 8);
    const int32_t centerYQ8 = static_cast<int32_t>(y << 8);
    uint32_t sample[4][3]{};
    sampleBilinearLinear(source, stride, width, height,
                         centerXQ8 - directionXQ8 / 6,
                         centerYQ8 - directionYQ8 / 6, sample[0]);
    sampleBilinearLinear(source, stride, width, height,
                         centerXQ8 + directionXQ8 / 6,
                         centerYQ8 + directionYQ8 / 6, sample[1]);
    sampleBilinearLinear(source, stride, width, height,
                         centerXQ8 - directionXQ8 / 2,
                         centerYQ8 - directionYQ8 / 2, sample[2]);
    sampleBilinearLinear(source, stride, width, height,
                         centerXQ8 + directionXQ8 / 2,
                         centerYQ8 + directionYQ8 / 2, sample[3]);

    uint8_t candidateA[3]{};
    uint8_t candidateB[3]{};
    for (uint32_t channel = 0; channel < 3; ++channel) {
        const uint32_t a = (sample[0][channel] + sample[1][channel] + 1u) / 2u;
        const uint32_t b = (a + (sample[2][channel] + sample[3][channel] + 1u) / 2u + 1u) / 2u;
        candidateA[channel] = linearQ16ToSrgb8(a);
        candidateB[channel] = linearQ16ToSrgb8(b);
    }

    const uint8_t* center = source + static_cast<size_t>(y) * stride + x * 4u;
    const uint8_t* chosen = candidateB;
    const uint32_t candidateLuma = luma(candidateB);
    if (candidateLuma < lowLuma || candidateLuma > highLuma)
        chosen = candidateA;
    std::memcpy(destination, chosen, 3u);
    destination[3] = center[3];
}

} // namespace

bool applyFxaaRgba8(const uint8_t* source, uint32_t sourceStride,
                    uint8_t* destination, uint32_t destinationStride,
                    uint32_t width, uint32_t height) {
    const uint64_t minimumStride = static_cast<uint64_t>(width) * 4u;
    if (!source || !destination || source == destination || width == 0 ||
        height == 0 || width > 8388608u || height > 8388608u ||
        minimumStride > sourceStride ||
        minimumStride > destinationStride)
        return false;

    for (uint32_t y = 0; y < height; ++y)
        std::memcpy(destination + static_cast<size_t>(y) * destinationStride,
                    source + static_cast<size_t>(y) * sourceStride,
                    static_cast<size_t>(width) * 4u);
    if (width < 3u || height < 3u) return true;

    for (uint32_t y = 1; y + 1u < height; ++y) {
        for (uint32_t x = 1; x + 1u < width; ++x) {
            const uint8_t* rowNorth = source + static_cast<size_t>(y - 1u) * sourceStride;
            const uint8_t* rowMiddle = source + static_cast<size_t>(y) * sourceStride;
            const uint8_t* rowSouth = source + static_cast<size_t>(y + 1u) * sourceStride;
            const uint32_t nw = luma(rowNorth + (x - 1u) * 4u);
            const uint32_t n = luma(rowNorth + x * 4u);
            const uint32_t ne = luma(rowNorth + (x + 1u) * 4u);
            const uint32_t w = luma(rowMiddle + (x - 1u) * 4u);
            const uint32_t m = luma(rowMiddle + x * 4u);
            const uint32_t e = luma(rowMiddle + (x + 1u) * 4u);
            const uint32_t sw = luma(rowSouth + (x - 1u) * 4u);
            const uint32_t s = luma(rowSouth + x * 4u);
            const uint32_t se = luma(rowSouth + (x + 1u) * 4u);
            const uint32_t low = std::min({nw, n, ne, w, m, e, sw, s, se});
            const uint32_t high = std::max({nw, n, ne, w, m, e, sw, s, se});
            const uint32_t range = high - low;
            const uint32_t threshold = std::max(8u, high >> 4);
            if (range < threshold) continue;

            const int32_t rawX = static_cast<int32_t>(sw + se) -
                                 static_cast<int32_t>(nw + ne);
            const int32_t rawY = static_cast<int32_t>(nw + sw) -
                                 static_cast<int32_t>(ne + se);
            const uint32_t directionReduce = std::max(1u, (nw + ne + sw + se) >> 3);
            const uint32_t denominator =
                std::min(static_cast<uint32_t>(std::abs(rawX)),
                         static_cast<uint32_t>(std::abs(rawY))) +
                directionReduce;
            if (denominator == 0) continue;
            const auto clampDirection = [denominator](int32_t value) {
                const int32_t q8 = static_cast<int32_t>(
                    (static_cast<int64_t>(value) * 256) / denominator);
                return std::clamp(q8, -2048, 2048);
            };
            const int32_t directionXQ8 = clampDirection(rawX);
            const int32_t directionYQ8 = clampDirection(rawY);
            if (directionXQ8 == 0 && directionYQ8 == 0) continue;

            uint8_t* output = destination + static_cast<size_t>(y) * destinationStride + x * 4u;
            blendDirectional(source, sourceStride, width, height, x, y,
                             directionXQ8, directionYQ8, low, high, output);
        }
    }
    return true;
}

} // namespace voodka::render
