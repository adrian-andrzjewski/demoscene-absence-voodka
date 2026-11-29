#ifndef VOODKA_ENHANCED_PALETTE_QUANTIZER_H
#define VOODKA_ENHANCED_PALETTE_QUANTIZER_H

#include "enhanced_perspective_math.h"
#include "enhanced_renderer.h"
#include "sprite_color_q16.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace voodka {
namespace enhanced {

// Owns the palette snapshot and the lookup tables derived from it. The
// renderer reads these immutable tables while a frame is active; updates occur
// at the frame boundary before worker jobs are dispatched.
class PaletteQuantizer {
  public:
    using Palette = std::array<uint8_t, 768>;
    using ShadeMap = std::array<std::array<uint8_t, 256>, 16>;

    void updateSnapshot(const Palette &incoming, uint32_t colorSpace);

    void setOrderedDitherEnabled(bool enabled) {
        orderedDitherEnabled_ = enabled;
        if (enabled && hasPaletteSnapshot_)
            rebuildDitherAmplitude();
    }

    uint64_t paletteEpoch() const noexcept { return paletteEpoch_; }
    bool hasSnapshot() const noexcept { return hasPaletteSnapshot_; }

    const Palette &paletteRgb6() const noexcept { return palette_; }
    const Palette &displayPaletteRgb8() const noexcept { return displayPalette_; }
    const std::array<uint16_t, 768> &linearPaletteQ16() const noexcept { return linearPalette_; }
    const ShadeMap &shadeMap() const noexcept { return shadeMap_; }

    uint8_t colorCubeLookupCompatibility(uint8_t r, uint8_t g, uint8_t b) const noexcept {
        const uint32_t ri = (static_cast<uint32_t>(r) * 15 + 127) / 255;
        const uint32_t gi = (static_cast<uint32_t>(g) * 15 + 127) / 255;
        const uint32_t bi = (static_cast<uint32_t>(b) * 15 + 127) / 255;
        return colorCube_[(ri << 8) | (gi << 4) | bi];
    }

    uint8_t colorCubeLookupDisplay(uint32_t r, uint32_t g, uint32_t b) const noexcept {
        const uint32_t ri = (r * 31u + 127u) / 255u;
        const uint32_t gi = (g * 31u + 127u) / 255u;
        const uint32_t bi = (b * 31u + 127u) / 255u;
        return highColorCube_[(static_cast<size_t>(ri) << 10) | (static_cast<size_t>(gi) << 5) |
                              bi];
    }

    uint8_t colorCubeLookupLinear(uint32_t r, uint32_t g, uint32_t b) const noexcept {
        const uint32_t ri = (r * 31u + 32767u) / 65535u;
        const uint32_t gi = (g * 31u + 32767u) / 65535u;
        const uint32_t bi = (b * 31u + 32767u) / 65535u;
        return highColorCube_[(static_cast<size_t>(ri) << 10) | (static_cast<size_t>(gi) << 5) |
                              bi];
    }

    uint8_t quantizeWorkingColor(uint32_t r, uint32_t g, uint32_t b) const noexcept {
        return colorSpace_ == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT
                   ? colorCubeLookupLinear(r, g, b)
                   : colorCubeLookupDisplay(r, g, b);
    }

    uint32_t paletteWorkingComponent(uint8_t index, uint32_t channel) const noexcept {
        const size_t offset = static_cast<size_t>(index) * 3 + channel;
        if (colorSpace_ == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY)
            return palette_[offset];
        if (colorSpace_ == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT)
            return linearPalette_[offset];
        return displayPalette_[offset];
    }

    template <uint32_t ColorSpace>
    uint32_t paletteWorkingComponent(uint8_t index, uint32_t channel) const noexcept {
        const size_t offset = static_cast<size_t>(index) * 3 + channel;
        if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY)
            return palette_[offset];
        else if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB)
            return displayPalette_[offset];
        else
            return linearPalette_[offset];
    }

    uint8_t orderedDitherPaletteIndex(uint32_t r, uint32_t g, uint32_t b, uint32_t x,
                                      uint32_t y) const {
        uint8_t exactIndex = 0;
        if (exactPaletteColor(r, g, b, exactIndex))
            return exactIndex;

        const int32_t amplitude = static_cast<int32_t>(ditherAmplitude_);
        const int32_t rank = perspective::kBayer8[((y & 7u) << 3) | (x & 7u)];
        const int32_t centered = rank * 2 + 1 - 64;
        const int32_t numerator = centered * amplitude;
        const int32_t rounding = numerator >= 0 ? 32 : -32;
        const int32_t offset = (numerator + rounding) / 64;
        const uint32_t maximum = colorSpace_ == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY ? 63u
                                 : colorSpace_ == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB ? 255u
                                                                                      : 65535u;
        const auto dither = [offset, maximum](uint32_t value) {
            return static_cast<uint32_t>(
                std::clamp<int64_t>(static_cast<int64_t>(value) + offset, 0, maximum));
        };
        const uint32_t ditheredR = dither(r);
        const uint32_t ditheredG = dither(g);
        const uint32_t ditheredB = dither(b);
        if (colorSpace_ == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY)
            return nearestPaletteInSearchTree(ditheredR, ditheredG, ditheredB);
        return quantizeWorkingColor(ditheredR, ditheredG, ditheredB);
    }

    uint8_t workingComponentToSrgb(uint16_t component) const {
        if (colorSpace_ == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY)
            return voodka::render::color::expandDac6(static_cast<uint8_t>(component));
        if (colorSpace_ == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT)
            return voodka::render::color::linearQ16ToSrgb8V1()[component];
        return static_cast<uint8_t>(std::min<uint32_t>(component, 255u));
    }

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    void testGetPaletteEntry(uint32_t index, uint8_t displayRgb[3], uint16_t linearRgb[3]) const;
    uint32_t testVerifyQuantizer() const;
#endif

  private:
    static constexpr uint32_t kColorCubeSide = 32;
    static constexpr size_t kColorCubeEntries =
        static_cast<size_t>(kColorCubeSide) * kColorCubeSide * kColorCubeSide;

    struct PaletteSearchNode {
        uint32_t color[3]{};
        uint32_t minimum[3]{};
        uint32_t maximum[3]{};
        int32_t left = -1;
        int32_t right = -1;
        uint16_t paletteIndex = 0;
        uint8_t axis = 0;
    };

    struct PaletteExactColor {
        uint64_t key = 0;
        uint8_t paletteIndex = 0;
    };

    struct PaletteRedGroup {
        uint32_t coordinate = 0;
        uint16_t offset = 0;
        uint16_t count = 0;
    };

    struct PaletteGroupCandidate {
        uint32_t red = 0;
        uint64_t greenBlueDistance = 0;
        uint8_t paletteIndex = 0;
    };

    uint8_t nearestPaletteCompatibility(uint8_t r, uint8_t g, uint8_t b) const;
    uint32_t paletteSearchCoordinate(uint16_t index, uint32_t channel) const;
    uint64_t paletteSearchKey(uint16_t index) const;
    int32_t buildPaletteSearchTree(std::array<uint16_t, 256> &indices, size_t begin, size_t end);
    void rebuildPaletteSearchTree();
    void buildHighColorCube(bool linear);
    void searchPaletteTree(int32_t nodeIndex, const uint32_t query[3], uint64_t &bestDistance,
                           uint8_t &bestIndex) const;
    uint8_t nearestPaletteInSearchTree(uint32_t r, uint32_t g, uint32_t b) const;
    bool exactPaletteColor(uint32_t r, uint32_t g, uint32_t b, uint8_t &paletteIndex) const {
        const uint64_t key =
            (static_cast<uint64_t>(r) << 32) | (static_cast<uint64_t>(g) << 16) | b;
        const auto found =
            std::lower_bound(paletteExactColors_.begin(), paletteExactColors_.end(), key,
                             [](const PaletteExactColor &color, uint64_t searchKey) {
                                 return color.key < searchKey;
                             });
        if (found == paletteExactColors_.end() || found->key != key)
            return false;
        paletteIndex = found->paletteIndex;
        return true;
    }
    uint8_t nearestPaletteDisplay(uint32_t r, uint32_t g, uint32_t b) const;
    uint8_t nearestPaletteLinear(uint32_t r, uint32_t g, uint32_t b) const;
    void rebuildDitherAmplitude();

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    uint8_t nearestPaletteCompatibilityExact(uint8_t r, uint8_t g, uint8_t b) const;
    uint8_t nearestPaletteDisplayExact(uint32_t r, uint32_t g, uint32_t b) const;
    uint8_t nearestPaletteLinearExact(uint32_t r, uint32_t g, uint32_t b) const;
#endif

    uint32_t colorSpace_ = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
    bool orderedDitherEnabled_ = false;
    uint32_t ditherAmplitude_ = 0;
    bool ditherAmplitudeValid_ = false;
    uint64_t paletteEpoch_ = 0;
    uint32_t paletteTablesColorSpace_ = ~uint32_t{0};
    bool hasPaletteSnapshot_ = false;
    Palette palette_{};
    Palette displayPalette_{};
    std::array<uint16_t, 768> linearPalette_{};
    std::array<uint8_t, 4096> colorCube_{};
    std::array<uint8_t, kColorCubeEntries> highColorCube_{};
    std::array<PaletteSearchNode, 256> paletteTree_{};
    std::array<PaletteExactColor, 256> paletteExactColors_{};
    std::array<uint16_t, 256> paletteByRed_{};
    std::array<PaletteRedGroup, 256> paletteRedGroups_{};
    uint32_t paletteRedGroupCount_ = 0;
    uint32_t paletteTreeNodeCount_ = 0;
    int32_t paletteTreeRoot_ = -1;
    ShadeMap shadeMap_{};
};

} // namespace enhanced
} // namespace voodka

#endif
