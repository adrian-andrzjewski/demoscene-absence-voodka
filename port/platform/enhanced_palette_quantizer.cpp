#include "enhanced_palette_quantizer.h"
#include "enhanced_perspective_math.h"
#include "sprite_color_q16.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace voodka {
namespace enhanced {

void PaletteQuantizer::updateSnapshot(const Palette &incoming, uint32_t colorSpace) {
    colorSpace_ = colorSpace;
    const bool paletteChanged = !hasPaletteSnapshot_ || incoming != palette_;
    const bool colorSpaceChanged = paletteTablesColorSpace_ != colorSpace_;
    if (!paletteChanged && !colorSpaceChanged)
        return;

    if (paletteChanged) {
        palette_ = incoming;
        hasPaletteSnapshot_ = true;
        if (paletteEpoch_ == std::numeric_limits<uint64_t>::max())
            paletteEpoch_ = 1;
        else
            ++paletteEpoch_;
        for (size_t i = 0; i < palette_.size(); ++i) {
            const uint8_t encoded = voodka::render::color::expandDac6(palette_[i]);
            displayPalette_[i] = encoded;
            linearPalette_[i] = voodka::render::color::srgbToLinearQ16V1()[encoded];
        }
    }
    rebuildPaletteSearchTree();

    if (colorSpace_ == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) {
        for (uint32_t r = 0; r < 16; ++r) {
            for (uint32_t g = 0; g < 16; ++g) {
                for (uint32_t b = 0; b < 16; ++b) {
                    const uint8_t rr = static_cast<uint8_t>(r * 17);
                    const uint8_t gg = static_cast<uint8_t>(g * 17);
                    const uint8_t bb = static_cast<uint8_t>(b * 17);
                    colorCube_[(r << 8) | (g << 4) | b] = nearestPaletteCompatibility(rr, gg, bb);
                }
            }
        }
    } else {
        const bool linear = colorSpace_ == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT;
        buildHighColorCube(linear);
    }

    for (uint32_t shade = 0; shade < 16; ++shade) {
        const double factor = 0.25 + 0.75 * shade / 15.0;
        for (uint32_t index = 0; index < 256; ++index) {
            if (colorSpace_ == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) {
                shadeMap_[shade][index] = nearestPaletteCompatibility(
                    static_cast<uint8_t>(std::lround(palette_[index * 3 + 0] * factor)),
                    static_cast<uint8_t>(std::lround(palette_[index * 3 + 1] * factor)),
                    static_cast<uint8_t>(std::lround(palette_[index * 3 + 2] * factor)));
            } else if (colorSpace_ == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB) {
                shadeMap_[shade][index] = nearestPaletteDisplay(
                    static_cast<uint32_t>(std::lround(displayPalette_[index * 3 + 0] * factor)),
                    static_cast<uint32_t>(std::lround(displayPalette_[index * 3 + 1] * factor)),
                    static_cast<uint32_t>(std::lround(displayPalette_[index * 3 + 2] * factor)));
            } else {
                shadeMap_[shade][index] = nearestPaletteLinear(
                    static_cast<uint32_t>(std::lround(linearPalette_[index * 3 + 0] * factor)),
                    static_cast<uint32_t>(std::lround(linearPalette_[index * 3 + 1] * factor)),
                    static_cast<uint32_t>(std::lround(linearPalette_[index * 3 + 2] * factor)));
            }
        }
    }
    paletteTablesColorSpace_ = colorSpace_;
    ditherAmplitudeValid_ = false;
    if (orderedDitherEnabled_)
        rebuildDitherAmplitude();
}

uint8_t PaletteQuantizer::nearestPaletteCompatibility(uint8_t r, uint8_t g, uint8_t b) const {
    return nearestPaletteInSearchTree(r, g, b);
}

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
uint8_t PaletteQuantizer::nearestPaletteCompatibilityExact(uint8_t r, uint8_t g, uint8_t b) const {
    uint32_t bestDistance = std::numeric_limits<uint32_t>::max();
    uint8_t bestIndex = 0;
    for (uint32_t i = 0; i < 256; ++i) {
        const int dr = static_cast<int>(r) - palette_[i * 3 + 0];
        const int dg = static_cast<int>(g) - palette_[i * 3 + 1];
        const int db = static_cast<int>(b) - palette_[i * 3 + 2];
        const uint32_t distance = static_cast<uint32_t>(dr * dr + dg * dg + db * db);
        if (distance < bestDistance) {
            bestDistance = distance;
            bestIndex = static_cast<uint8_t>(i);
        }
    }
    return bestIndex;
}
#endif

uint32_t PaletteQuantizer::paletteSearchCoordinate(uint16_t index, uint32_t channel) const {
    const size_t offset = static_cast<size_t>(index) * 3 + channel;
    if (colorSpace_ == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY)
        return palette_[offset];
    if (colorSpace_ == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT)
        return linearPalette_[offset];
    return displayPalette_[offset];
}

uint64_t PaletteQuantizer::paletteSearchKey(uint16_t index) const {
    return (static_cast<uint64_t>(paletteSearchCoordinate(index, 0)) << 32) |
           (static_cast<uint64_t>(paletteSearchCoordinate(index, 1)) << 16) |
           paletteSearchCoordinate(index, 2);
}

int32_t PaletteQuantizer::buildPaletteSearchTree(std::array<uint16_t, 256> &indices, size_t begin,
                                                 size_t end) {
    if (begin >= end)
        return -1;
    uint32_t minimum[3]{std::numeric_limits<uint32_t>::max(), std::numeric_limits<uint32_t>::max(),
                        std::numeric_limits<uint32_t>::max()};
    uint32_t maximum[3]{};
    for (size_t i = begin; i < end; ++i) {
        for (uint32_t channel = 0; channel < 3; ++channel) {
            const uint32_t value = paletteSearchCoordinate(indices[i], channel);
            minimum[channel] = std::min(minimum[channel], value);
            maximum[channel] = std::max(maximum[channel], value);
        }
    }
    uint8_t axis = 0;
    for (uint8_t channel = 1; channel < 3; ++channel) {
        if (maximum[channel] - minimum[channel] > maximum[axis] - minimum[axis])
            axis = channel;
    }
    const size_t middle = begin + (end - begin) / 2;
    std::nth_element(indices.begin() + begin, indices.begin() + middle, indices.begin() + end,
                     [this, axis](uint16_t left, uint16_t right) {
                         const uint32_t a = paletteSearchCoordinate(left, axis);
                         const uint32_t b = paletteSearchCoordinate(right, axis);
                         return a == b ? left < right : a < b;
                     });

    const int32_t nodeIndex = static_cast<int32_t>(paletteTreeNodeCount_++);
    PaletteSearchNode &node = paletteTree_[nodeIndex];
    node.paletteIndex = indices[middle];
    node.axis = axis;
    for (uint32_t channel = 0; channel < 3; ++channel) {
        node.color[channel] = paletteSearchCoordinate(node.paletteIndex, channel);
        node.minimum[channel] = node.color[channel];
        node.maximum[channel] = node.color[channel];
    }
    const int32_t left = buildPaletteSearchTree(indices, begin, middle);
    const int32_t right = buildPaletteSearchTree(indices, middle + 1, end);
    paletteTree_[nodeIndex].left = left;
    paletteTree_[nodeIndex].right = right;
    for (uint32_t channel = 0; channel < 3; ++channel) {
        if (left >= 0) {
            paletteTree_[nodeIndex].minimum[channel] = std::min(
                paletteTree_[nodeIndex].minimum[channel], paletteTree_[left].minimum[channel]);
            paletteTree_[nodeIndex].maximum[channel] = std::max(
                paletteTree_[nodeIndex].maximum[channel], paletteTree_[left].maximum[channel]);
        }
        if (right >= 0) {
            paletteTree_[nodeIndex].minimum[channel] = std::min(
                paletteTree_[nodeIndex].minimum[channel], paletteTree_[right].minimum[channel]);
            paletteTree_[nodeIndex].maximum[channel] = std::max(
                paletteTree_[nodeIndex].maximum[channel], paletteTree_[right].maximum[channel]);
        }
    }
    return nodeIndex;
}

void PaletteQuantizer::rebuildPaletteSearchTree() {
    for (uint32_t i = 0; i < paletteByRed_.size(); ++i) {
        paletteByRed_[i] = static_cast<uint16_t>(i);
        paletteExactColors_[i] = {paletteSearchKey(static_cast<uint16_t>(i)),
                                  static_cast<uint8_t>(i)};
    }
    std::sort(paletteExactColors_.begin(), paletteExactColors_.end(),
              [](const PaletteExactColor &left, const PaletteExactColor &right) {
                  return left.key == right.key ? left.paletteIndex < right.paletteIndex
                                               : left.key < right.key;
              });
    std::sort(paletteByRed_.begin(), paletteByRed_.end(), [this](uint16_t left, uint16_t right) {
        const uint32_t a = paletteSearchCoordinate(left, 0);
        const uint32_t b = paletteSearchCoordinate(right, 0);
        return a == b ? left < right : a < b;
    });
    paletteRedGroupCount_ = 0;
    for (uint32_t begin = 0; begin < paletteByRed_.size();) {
        uint32_t end = begin + 1;
        const uint32_t coordinate = paletteSearchCoordinate(paletteByRed_[begin], 0);
        while (end < paletteByRed_.size() &&
               paletteSearchCoordinate(paletteByRed_[end], 0) == coordinate)
            ++end;
        PaletteRedGroup &group = paletteRedGroups_[paletteRedGroupCount_++];
        group.coordinate = coordinate;
        group.offset = static_cast<uint16_t>(begin);
        group.count = static_cast<uint16_t>(end - begin);
        begin = end;
    }

    std::array<uint16_t, 256> indices = paletteByRed_;
    paletteTreeNodeCount_ = 0;
    paletteTreeRoot_ = buildPaletteSearchTree(indices, 0, indices.size());
}

void PaletteQuantizer::buildHighColorCube(bool linear) {
    const uint32_t maximum = linear ? 65535u : 255u;
    std::array<uint32_t, kColorCubeSide> grid{};
    for (uint32_t i = 0; i < kColorCubeSide; ++i)
        grid[i] = (i * maximum + 15u) / 31u;

    std::array<PaletteGroupCandidate, 256> candidates{};
    for (uint32_t g = 0; g < kColorCubeSide; ++g) {
        for (uint32_t b = 0; b < kColorCubeSide; ++b) {
            const uint32_t queryG = grid[g];
            const uint32_t queryB = grid[b];
            for (uint32_t groupIndex = 0; groupIndex < paletteRedGroupCount_; ++groupIndex) {
                const PaletteRedGroup &group = paletteRedGroups_[groupIndex];
                uint64_t bestGreenBlueDistance = std::numeric_limits<uint64_t>::max();
                uint8_t bestPaletteIndex = 0xff;
                for (uint32_t member = 0; member < group.count; ++member) {
                    const uint16_t paletteIndex = paletteByRed_[group.offset + member];
                    const int64_t dg =
                        static_cast<int64_t>(queryG) - paletteSearchCoordinate(paletteIndex, 1);
                    const int64_t db =
                        static_cast<int64_t>(queryB) - paletteSearchCoordinate(paletteIndex, 2);
                    const uint64_t distance = static_cast<uint64_t>(dg * dg + db * db);
                    if (distance < bestGreenBlueDistance ||
                        (distance == bestGreenBlueDistance && paletteIndex < bestPaletteIndex)) {
                        bestGreenBlueDistance = distance;
                        bestPaletteIndex = static_cast<uint8_t>(paletteIndex);
                    }
                }
                candidates[groupIndex] = {group.coordinate, bestGreenBlueDistance,
                                          bestPaletteIndex};
            }

            for (uint32_t r = 0; r < kColorCubeSide; ++r) {
                const uint32_t queryR = grid[r];
                uint64_t bestDistance = std::numeric_limits<uint64_t>::max();
                uint8_t bestIndex = 0xff;
                for (uint32_t groupIndex = 0; groupIndex < paletteRedGroupCount_; ++groupIndex) {
                    const PaletteGroupCandidate &candidate = candidates[groupIndex];
                    const int64_t dr = static_cast<int64_t>(queryR) - candidate.red;
                    const uint64_t distance =
                        candidate.greenBlueDistance + static_cast<uint64_t>(dr * dr);
                    if (distance < bestDistance ||
                        (distance == bestDistance && candidate.paletteIndex < bestIndex)) {
                        bestDistance = distance;
                        bestIndex = candidate.paletteIndex;
                    }
                }
                const size_t cell =
                    (static_cast<size_t>(r) << 10) | (static_cast<size_t>(g) << 5) | b;
                highColorCube_[cell] = bestIndex;
            }
        }
    }
}

void PaletteQuantizer::searchPaletteTree(int32_t nodeIndex, const uint32_t query[3],
                                         uint64_t &bestDistance, uint8_t &bestIndex) const {
    if (nodeIndex < 0)
        return;
    const PaletteSearchNode &node = paletteTree_[nodeIndex];
    const int64_t dr = static_cast<int64_t>(query[0]) - node.color[0];
    const int64_t dg = static_cast<int64_t>(query[1]) - node.color[1];
    const int64_t db = static_cast<int64_t>(query[2]) - node.color[2];
    const uint64_t distance = static_cast<uint64_t>(dr * dr + dg * dg + db * db);
    if (distance < bestDistance || (distance == bestDistance && node.paletteIndex < bestIndex)) {
        bestDistance = distance;
        bestIndex = static_cast<uint8_t>(node.paletteIndex);
    }
    auto boundsDistance = [this, query](int32_t child) {
        if (child < 0)
            return std::numeric_limits<uint64_t>::max();
        uint64_t bound = 0;
        const PaletteSearchNode &box = paletteTree_[child];
        for (uint32_t channel = 0; channel < 3; ++channel) {
            int64_t delta = 0;
            if (query[channel] < box.minimum[channel])
                delta = static_cast<int64_t>(box.minimum[channel]) - query[channel];
            else if (query[channel] > box.maximum[channel])
                delta = static_cast<int64_t>(query[channel]) - box.maximum[channel];
            bound += static_cast<uint64_t>(delta * delta);
        }
        return bound;
    };
    const uint64_t leftBound = boundsDistance(node.left);
    const uint64_t rightBound = boundsDistance(node.right);
    const int32_t first = leftBound <= rightBound ? node.left : node.right;
    const int32_t second = leftBound <= rightBound ? node.right : node.left;
    const uint64_t firstBound = std::min(leftBound, rightBound);
    const uint64_t secondBound = std::max(leftBound, rightBound);
    if (firstBound <= bestDistance)
        searchPaletteTree(first, query, bestDistance, bestIndex);
    if (secondBound <= bestDistance)
        searchPaletteTree(second, query, bestDistance, bestIndex);
}

uint8_t PaletteQuantizer::nearestPaletteInSearchTree(uint32_t r, uint32_t g, uint32_t b) const {
    const uint32_t query[3]{r, g, b};
    uint64_t bestDistance = std::numeric_limits<uint64_t>::max();
    uint8_t bestIndex = 0xff;
    searchPaletteTree(paletteTreeRoot_, query, bestDistance, bestIndex);
    return bestIndex;
}

uint8_t PaletteQuantizer::nearestPaletteDisplay(uint32_t r, uint32_t g, uint32_t b) const {
    return nearestPaletteInSearchTree(r, g, b);
}

uint8_t PaletteQuantizer::nearestPaletteLinear(uint32_t r, uint32_t g, uint32_t b) const {
    return nearestPaletteInSearchTree(r, g, b);
}

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
uint8_t PaletteQuantizer::nearestPaletteDisplayExact(uint32_t r, uint32_t g, uint32_t b) const {
    uint32_t bestDistance = std::numeric_limits<uint32_t>::max();
    uint8_t bestIndex = 0;
    for (uint32_t i = 0; i < 256; ++i) {
        const int64_t dr = static_cast<int64_t>(r) - displayPalette_[i * 3 + 0];
        const int64_t dg = static_cast<int64_t>(g) - displayPalette_[i * 3 + 1];
        const int64_t db = static_cast<int64_t>(b) - displayPalette_[i * 3 + 2];
        const uint32_t distance = static_cast<uint32_t>(dr * dr + dg * dg + db * db);
        if (distance < bestDistance) {
            bestDistance = distance;
            bestIndex = static_cast<uint8_t>(i);
        }
    }
    return bestIndex;
}

uint8_t PaletteQuantizer::nearestPaletteLinearExact(uint32_t r, uint32_t g, uint32_t b) const {
    uint64_t bestDistance = std::numeric_limits<uint64_t>::max();
    uint8_t bestIndex = 0;
    for (uint32_t i = 0; i < 256; ++i) {
        const int64_t dr = static_cast<int64_t>(r) - linearPalette_[i * 3 + 0];
        const int64_t dg = static_cast<int64_t>(g) - linearPalette_[i * 3 + 1];
        const int64_t db = static_cast<int64_t>(b) - linearPalette_[i * 3 + 2];
        const uint64_t distance = static_cast<uint64_t>(dr * dr + dg * dg + db * db);
        if (distance < bestDistance) {
            bestDistance = distance;
            bestIndex = static_cast<uint8_t>(i);
        }
    }
    return bestIndex;
}
#endif

void PaletteQuantizer::rebuildDitherAmplitude() {
    if (ditherAmplitudeValid_)
        return;
    std::array<uint64_t, 256> nearestDistances{};
    size_t distanceCount = 0;
    for (uint32_t i = 0; i < 256; ++i) {
        uint64_t nearest = std::numeric_limits<uint64_t>::max();
        for (uint32_t j = 0; j < 256; ++j) {
            if (i == j)
                continue;
            uint64_t distance = 0;
            for (uint32_t channel = 0; channel < 3; ++channel) {
                const int64_t delta = static_cast<int64_t>(paletteSearchCoordinate(
                                          static_cast<uint16_t>(i), channel)) -
                                      paletteSearchCoordinate(static_cast<uint16_t>(j), channel);
                distance += static_cast<uint64_t>(delta * delta);
            }
            if (distance != 0)
                nearest = std::min(nearest, distance);
        }
        if (nearest != std::numeric_limits<uint64_t>::max())
            nearestDistances[distanceCount++] = nearest;
    }
    ditherAmplitude_ = 0;
    if (distanceCount != 0) {
        auto middle = nearestDistances.begin() + distanceCount / 2;
        std::nth_element(nearestDistances.begin(), middle,
                         nearestDistances.begin() + distanceCount);
        const double perChannelHalfGap =
            std::sqrt(static_cast<double>(*middle)) / (2.0 * std::sqrt(3.0));
        const uint32_t maximum = colorSpace_ == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY ? 63u
                                 : colorSpace_ == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB ? 255u
                                                                                      : 65535u;
        ditherAmplitude_ = static_cast<uint32_t>(
            std::clamp(std::lround(perChannelHalfGap), 0l, static_cast<long>(maximum / 2u)));
    }
    ditherAmplitudeValid_ = true;
}

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
void PaletteQuantizer::testGetPaletteEntry(uint32_t index, uint8_t displayRgb[3],
                                           uint16_t linearRgb[3]) const {
    if (index >= 256 || !displayRgb || !linearRgb)
        return;
    std::copy_n(displayPalette_.data() + index * 3, 3, displayRgb);
    std::copy_n(linearPalette_.data() + index * 3, 3, linearRgb);
}

uint32_t PaletteQuantizer::testVerifyQuantizer() const {
    if (colorSpace_ == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) {
        for (uint32_t r = 0; r < 16; ++r)
            for (uint32_t g = 0; g < 16; ++g)
                for (uint32_t b = 0; b < 16; ++b) {
                    const uint8_t rr = static_cast<uint8_t>(r * 17);
                    const uint8_t gg = static_cast<uint8_t>(g * 17);
                    const uint8_t bb = static_cast<uint8_t>(b * 17);
                    if (colorCube_[(r << 8) | (g << 4) | b] !=
                        nearestPaletteCompatibilityExact(rr, gg, bb))
                        return 0;
                }
    } else {
        const uint32_t maximum =
            colorSpace_ == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT ? 65535u : 255u;
        for (uint32_t r = 0; r < kColorCubeSide; ++r)
            for (uint32_t g = 0; g < kColorCubeSide; ++g)
                for (uint32_t b = 0; b < kColorCubeSide; ++b) {
                    const uint32_t rr = (r * maximum + 15u) / 31u;
                    const uint32_t gg = (g * maximum + 15u) / 31u;
                    const uint32_t bb = (b * maximum + 15u) / 31u;
                    const size_t cell =
                        (static_cast<size_t>(r) << 10) | (static_cast<size_t>(g) << 5) | b;
                    const uint8_t expected = colorSpace_ == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB
                                                 ? nearestPaletteDisplayExact(rr, gg, bb)
                                                 : nearestPaletteLinearExact(rr, gg, bb);
                    if (highColorCube_[cell] != expected)
                        return 0;
                }
    }
    return 1;
}
#endif

} // namespace enhanced
} // namespace voodka
