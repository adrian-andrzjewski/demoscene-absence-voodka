#include "sprite_color_q16.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace voodka {
namespace render {
namespace color {

bool q32FromDouble(double value, int64_t& result) noexcept {
    constexpr double limit =
        static_cast<double>(std::numeric_limits<int64_t>::max()) / kQ32One;
    if (!std::isfinite(value) || std::abs(value) >= limit) return false;
    const double scaled = std::round(value * static_cast<double>(kQ32One));
    if (scaled < static_cast<double>(std::numeric_limits<int64_t>::min()) ||
        scaled > static_cast<double>(std::numeric_limits<int64_t>::max()))
        return false;
    result = static_cast<int64_t>(scaled);
    return true;
}

int64_t floorQ32(int64_t value) noexcept {
    int64_t whole = value / kQ32One;
    if (value < 0 && value % kQ32One != 0) --whole;
    return whole;
}

uint16_t q16Fraction(int64_t value, int64_t whole) noexcept {
    const uint64_t fraction = static_cast<uint64_t>(
        value - whole * kQ32One);
    return static_cast<uint16_t>(fraction >> 16);
}

uint16_t lerp16(uint16_t a, uint16_t b, uint16_t weight) noexcept {
    const uint64_t inverse = kUnorm16One - weight;
    const uint64_t value = static_cast<uint64_t>(a) * inverse +
                           static_cast<uint64_t>(b) * weight + 32767u;
    return static_cast<uint16_t>(value / kUnorm16One);
}

uint16_t clampRound16(double value) noexcept {
    if (!(value > 0.0)) return 0;
    if (value >= 65535.0) return 65535;
    return static_cast<uint16_t>(std::floor(value + 0.5));
}

uint16_t expandByte(uint8_t value) noexcept {
    return static_cast<uint16_t>(static_cast<uint32_t>(value) * 257u);
}

uint8_t expandDac6(uint8_t value) noexcept {
    const uint32_t clamped = std::min<uint32_t>(value, 63u);
    return static_cast<uint8_t>((clamped * 255u + 31u) / 63u);
}

uint16_t decodeRgb8(uint8_t value, uint32_t encoding) noexcept {
    if (encoding == VOODKA_SPRITE_ENCODING_LINEAR)
        return expandByte(value);
    return srgbToLinearQ16V1()[value];
}

uint8_t paletteComponentSrgb8(const VoodkaSpriteAssetViewV1& asset,
                              uint8_t value) noexcept {
    if (asset.palette_format == VOODKA_SPRITE_PALETTE_DAC6_RGB)
        return expandDac6(value);
    if (asset.color_encoding == VOODKA_SPRITE_ENCODING_LINEAR)
        return linearQ16ToSrgb8V1()[expandByte(value)];
    return value;
}

const std::array<uint16_t, 256>& srgbToLinearQ16V1() noexcept {
    static const std::array<uint16_t, 256> table = [] {
        std::array<uint16_t, 256> result{};
        for (uint32_t i = 0; i < result.size(); ++i) {
            const double encoded = static_cast<double>(i) / 255.0;
            const double linear = encoded <= 0.04045
                ? encoded / 12.92
                : std::pow((encoded + 0.055) / 1.055, 2.4);
            result[i] = static_cast<uint16_t>(std::lround(linear * 65535.0));
        }
        return result;
    }();
    return table;
}

const std::array<uint8_t, 65536>& linearQ16ToSrgb8V1() noexcept {
    static const std::array<uint8_t, 65536> table = [] {
        std::array<uint8_t, 65536> result{};
        const auto& linear = srgbToLinearQ16V1();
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
    return table;
}

uint16_t multiplyUnorm16(uint16_t a, uint16_t b) noexcept {
    return static_cast<uint16_t>(
        (static_cast<uint64_t>(a) * b + 32767u) / 65535u);
}

}  // namespace color
}  // namespace render
}  // namespace voodka
