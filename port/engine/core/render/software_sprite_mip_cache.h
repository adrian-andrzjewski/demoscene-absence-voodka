#ifndef VOODKA_SOFTWARE_SPRITE_MIP_CACHE_H
#define VOODKA_SOFTWARE_SPRITE_MIP_CACHE_H

#include "software_sprite_compositor.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace voodka::render::detail {

struct SpriteMipLevel {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<VoodkaRgba16LinearPremultiplied> pixels;
};

struct SpriteMipChain {
    uint32_t baseWidth = 0;
    uint32_t baseHeight = 0;
    size_t byteSize = 0;
    std::vector<SpriteMipLevel> levels;
};

using SpriteMipBuilder = std::shared_ptr<const SpriteMipChain> (*)(
    const VoodkaSpriteAssetViewV1&, const VoodkaSpriteCommandV1&) noexcept;

// Returns a retained chain when a stable content identity is available. The
// builder runs outside the cache lock and the cache holds at most 8 MiB of
// mip payload; returned shared ownership remains valid across eviction.
std::shared_ptr<const SpriteMipChain> getOrBuildSpriteMipChain(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command,
    SpriteMipBuilder builder) noexcept;

} // namespace voodka::render::detail

#endif
