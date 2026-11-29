#include "enhanced_generated_mip_builder.h"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace voodka::enhanced::mip_builder {
namespace {

template<typename Component, uint32_t ColorSpace>
bool buildLevelsForColorSpace(
    const VoodkaEnhancedTextureViewV1& view,
    const VoodkaEnhancedSamplerStateV1& sampler,
    const PaletteQuantizer& palette,
    const std::array<GeneratedMipExtent, 32>& extents,
    uint32_t levelCount, GeneratedMipChain& chain) {
    chain.levels.reserve(levelCount);
    for (uint32_t levelIndex = 0; levelIndex < levelCount; ++levelIndex) {
        GeneratedMipLevel level{};
        level.width = extents[levelIndex].width;
        level.height = extents[levelIndex].height;
        const size_t componentCount =
            static_cast<size_t>(level.width) * level.height * 3u;
        if constexpr (sizeof(Component) == 1)
            level.rgb8.resize(componentCount);
        else
            level.linearQ16.resize(componentCount);

        const uint32_t sourceWidth = levelIndex == 0
            ? view.width : chain.levels.back().width;
        const uint32_t sourceHeight = levelIndex == 0
            ? view.height : chain.levels.back().height;
        const GeneratedMipLevel* previous = levelIndex == 0
            ? nullptr : &chain.levels.back();
        auto wrappedNext = [](uint32_t coordinate, uint32_t extent,
                              uint32_t wrapMode) {
            if (wrapMode == VK_ENHANCED_WRAP_REPEAT)
                return coordinate + 1 < extent ? coordinate + 1 : 0;
            return std::min(coordinate + 1, extent - 1);
        };
        for (uint32_t y = 0; y < level.height; ++y) {
            const uint32_t y0 = y * 2u;
            const uint32_t y1 = wrappedNext(y0, sourceHeight, sampler.wrap_v);
            for (uint32_t x = 0; x < level.width; ++x) {
                const uint32_t x0 = x * 2u;
                const uint32_t x1 = wrappedNext(x0, sourceWidth, sampler.wrap_u);
                const size_t sourcePixels[4]{
                    static_cast<size_t>(y0) * sourceWidth + x0,
                    static_cast<size_t>(y0) * sourceWidth + x1,
                    static_cast<size_t>(y1) * sourceWidth + x0,
                    static_cast<size_t>(y1) * sourceWidth + x1,
                };
                uint8_t baseIndices[4]{};
                if (!previous) {
                    baseIndices[0] = view.pixels[
                        static_cast<size_t>(y0) * view.row_stride + x0];
                    baseIndices[1] = view.pixels[
                        static_cast<size_t>(y0) * view.row_stride + x1];
                    baseIndices[2] = view.pixels[
                        static_cast<size_t>(y1) * view.row_stride + x0];
                    baseIndices[3] = view.pixels[
                        static_cast<size_t>(y1) * view.row_stride + x1];
                    if (view.transform_flags &
                        VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET) {
                        for (uint8_t& index : baseIndices)
                            index = static_cast<uint8_t>(
                                static_cast<uint32_t>(index) +
                                static_cast<uint32_t>(view.index_offset));
                    }
                }
                const size_t outputPixel =
                    (static_cast<size_t>(y) * level.width + x) * 3u;
                for (uint32_t channel = 0; channel < 3; ++channel) {
                    uint32_t sum = 0;
                    if (previous) {
                        for (size_t sample = 0; sample < 4; ++sample) {
                            const size_t component =
                                sourcePixels[sample] * 3u + channel;
                            if constexpr (sizeof(Component) == 1)
                                sum += previous->rgb8[component];
                            else
                                sum += previous->linearQ16[component];
                        }
                    } else {
                        for (uint32_t sample = 0; sample < 4; ++sample)
                            sum += palette.paletteWorkingComponent<ColorSpace>(
                                baseIndices[sample], channel);
                    }
                    const Component value =
                        static_cast<Component>((sum + 2u) / 4u);
                    if constexpr (sizeof(Component) == 1)
                        level.rgb8[outputPixel + channel] = value;
                    else
                        level.linearQ16[outputPixel + channel] = value;
                }
            }
        }
        chain.levels.push_back(std::move(level));
    }
    return true;
}

} // namespace

bool calculateLayout(uint32_t width, uint32_t height, uint32_t colorSpace,
                     std::array<GeneratedMipExtent, 32>& extents,
                     uint32_t& levelCount, size_t& payloadBytes) {
    levelCount = 0;
    payloadBytes = 0;
    const size_t bytesPerTexel =
        colorSpace == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT ? 6u : 3u;
    while (width > 1 || height > 1) {
        if (levelCount >= extents.size()) return false;
        width = width / 2 + width % 2;
        height = height / 2 + height % 2;
        const uint64_t texels = static_cast<uint64_t>(width) * height;
        const size_t remaining =
            GeneratedMipCache::kPayloadBudgetBytes - payloadBytes;
        if (texels > remaining / bytesPerTexel) return false;
        const size_t levelBytes = static_cast<size_t>(texels) * bytesPerTexel;
        payloadBytes += levelBytes;
        extents[levelCount++] = {width, height};
    }
    return levelCount != 0;
}

bool buildLevels(const VoodkaEnhancedTextureViewV1& view,
                 const VoodkaEnhancedSamplerStateV1& sampler,
                 const PaletteQuantizer& palette, uint32_t colorSpace,
                 const std::array<GeneratedMipExtent, 32>& extents,
                 uint32_t levelCount, GeneratedMipChain& chain) {
    switch (colorSpace) {
    case VK_ENHANCED_COLOR_SPACE_COMPATIBILITY:
        return buildLevelsForColorSpace<
            uint8_t, VK_ENHANCED_COLOR_SPACE_COMPATIBILITY>(
            view, sampler, palette, extents, levelCount, chain);
    case VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB:
        return buildLevelsForColorSpace<
            uint8_t, VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB>(
            view, sampler, palette, extents, levelCount, chain);
    case VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT:
        return buildLevelsForColorSpace<
            uint16_t, VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT>(
            view, sampler, palette, extents, levelCount, chain);
    default:
        return false;
    }
}

} // namespace voodka::enhanced::mip_builder
