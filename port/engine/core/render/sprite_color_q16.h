#ifndef VOODKA_SPRITE_COLOR_Q16_H
#define VOODKA_SPRITE_COLOR_Q16_H

#include "software_sprite_compositor.h"

#include <array>
#include <cstdint>

namespace voodka {
namespace render {
namespace color {

constexpr int64_t kQ32One = INT64_C(1) << 32;
constexpr uint16_t kUnorm16One = 65535;

bool q32FromDouble(double value, int64_t& result) noexcept;
int64_t floorQ32(int64_t value) noexcept;
uint16_t q16Fraction(int64_t value, int64_t whole) noexcept;
uint16_t lerp16(uint16_t a, uint16_t b, uint16_t weight) noexcept;
uint16_t clampRound16(double value) noexcept;
uint16_t expandByte(uint8_t value) noexcept;
uint8_t expandDac6(uint8_t value) noexcept;
uint16_t decodeRgb8(uint8_t value, uint32_t encoding) noexcept;
uint8_t paletteComponentSrgb8(const VoodkaSpriteAssetViewV1& asset,
                              uint8_t value) noexcept;
const std::array<uint16_t, 256>& srgbToLinearQ16V1() noexcept;
const std::array<uint8_t, 65536>& linearQ16ToSrgb8V1() noexcept;
uint16_t multiplyUnorm16(uint16_t a, uint16_t b) noexcept;

}  // namespace color
}  // namespace render
}  // namespace voodka

#endif
