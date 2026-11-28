#ifndef VOODKA_SPRITE_VALIDATION_H
#define VOODKA_SPRITE_VALIDATION_H

#include "software_sprite_compositor.h"

#include <cstddef>
#include <cstdint>

namespace voodka {
namespace render {

uint32_t bytesPerPixel(uint32_t format) noexcept;
bool hasExtent(uint64_t byteLength, uint32_t width, uint32_t height,
               uint32_t stride, uint64_t rowBytes) noexcept;
bool validAddressRange(const void* pointer, uint64_t byteLength) noexcept;
bool addressRangesOverlap(const void* first, uint64_t firstBytes,
                          const void* second, uint64_t secondBytes) noexcept;
bool allZero(const uint32_t* values, size_t count) noexcept;
bool validAsset(const VoodkaSpriteAssetViewV1& asset) noexcept;
bool validTarget(const VoodkaSpriteTargetV1& target) noexcept;
bool validRgba8SrgbTarget(
    const VoodkaSpriteRgba8SrgbTargetV1& target) noexcept;
bool factorValid(uint32_t factor) noexcept;
bool validCommand(const VoodkaSpriteAssetViewV1& asset,
                  const VoodkaSpriteCommandV1& command,
                  const VoodkaSpriteTargetV1& target,
                  bool projective = false) noexcept;

}  // namespace render
}  // namespace voodka

#endif
