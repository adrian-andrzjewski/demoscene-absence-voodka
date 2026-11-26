#include "software_sprite_compositor.h"
#include "geometry_pipeline.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <list>
#include <limits>
#include <memory>
#include <mutex>
#include <vector>

namespace voodka::render {
namespace {

constexpr int64_t kQ32One = INT64_C(1) << 32;
constexpr double kMaximumTransformValue = 1.0e9;
constexpr double kMinimumDeterminant = 1.0e-18;
constexpr uint16_t kUnorm16One = 65535;
constexpr size_t kSpriteMipCacheBudgetBytes = 8u * 1024u * 1024u;
constexpr uint64_t kMaximumSpriteMipSourcePixels = 1024u * 1024u;

struct ClipRect {
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
};

struct Bounds {
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
};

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

struct SpriteMipKey {
    const uint8_t* pixels = nullptr;
    const uint8_t* palette = nullptr;
    uint64_t byteLength = 0;
    uint64_t contentIdentity = 0;
    uint64_t paletteByteLength = 0;
    uint64_t paletteIdentity = 0;
    uint64_t paletteEpoch = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t rowStride = 0;
    uint32_t pixelFormat = 0;
    uint32_t alphaMode = 0;
    uint32_t colorEncoding = 0;
    uint32_t keyIndex = 0;
    uint32_t paletteFormat = 0;
    uint32_t sourceX = 0;
    uint32_t sourceY = 0;
    uint32_t sourceWidth = 0;
    uint32_t sourceHeight = 0;
    uint32_t indexOperation = 0;
    int32_t indexOffset = 0;

    bool operator==(const SpriteMipKey& other) const noexcept {
        return pixels == other.pixels && palette == other.palette &&
               byteLength == other.byteLength &&
               contentIdentity == other.contentIdentity &&
               paletteByteLength == other.paletteByteLength &&
               paletteIdentity == other.paletteIdentity &&
               paletteEpoch == other.paletteEpoch && width == other.width &&
               height == other.height && rowStride == other.rowStride &&
               pixelFormat == other.pixelFormat && alphaMode == other.alphaMode &&
               colorEncoding == other.colorEncoding &&
               keyIndex == other.keyIndex && paletteFormat == other.paletteFormat &&
               sourceX == other.sourceX && sourceY == other.sourceY &&
               sourceWidth == other.sourceWidth &&
               sourceHeight == other.sourceHeight &&
               indexOperation == other.indexOperation &&
               indexOffset == other.indexOffset;
    }
};

struct SpriteMipCacheEntry {
    SpriteMipKey key{};
    std::shared_ptr<const SpriteMipChain> chain;
};

std::mutex g_spriteMipCacheMutex;
std::list<SpriteMipCacheEntry> g_spriteMipCache;
size_t g_spriteMipCacheBytes = 0;

uint32_t bytesPerPixel(uint32_t format) noexcept {
    switch (format) {
    case VOODKA_SPRITE_PIXEL_INDEX8: return 1;
    case VOODKA_SPRITE_PIXEL_RGBA8: return 4;
    case VOODKA_SPRITE_PIXEL_RGBA16_LINEAR_PREMULTIPLIED: return 8;
    case VOODKA_SPRITE_PIXEL_MASK8: return 1;
    default: return 0;
    }
}

bool hasExtent(uint64_t byteLength, uint32_t width, uint32_t height,
               uint32_t stride, uint64_t rowBytes) noexcept {
    if (height == 0 || rowBytes > stride) return false;
    const uint64_t precedingRows = static_cast<uint64_t>(height - 1u);
    if (precedingRows != 0 && stride >
            (std::numeric_limits<uint64_t>::max() - rowBytes) /
                precedingRows)
        return false;
    const uint64_t extent = precedingRows * stride + rowBytes;
    return extent <= byteLength && width != 0;
}

bool validAddressRange(const void* pointer, uint64_t byteLength) noexcept {
    if (!pointer || byteLength == 0) return false;
    const uintptr_t begin = reinterpret_cast<uintptr_t>(pointer);
    return byteLength <= std::numeric_limits<uintptr_t>::max() - begin;
}

bool addressRangesOverlap(const void* first, uint64_t firstBytes,
                          const void* second, uint64_t secondBytes) noexcept {
    const uintptr_t firstBegin = reinterpret_cast<uintptr_t>(first);
    const uintptr_t secondBegin = reinterpret_cast<uintptr_t>(second);
    return firstBegin < secondBegin + secondBytes &&
           secondBegin < firstBegin + firstBytes;
}

bool allZero(const uint32_t* values, size_t count) noexcept {
    for (size_t i = 0; i < count; ++i)
        if (values[i] != 0) return false;
    return true;
}

bool validAsset(const VoodkaSpriteAssetViewV1& asset) noexcept {
    if (asset.struct_size != sizeof(asset) ||
        asset.version != VOODKA_SPRITE_ASSET_VIEW_VERSION_1 ||
        !asset.pixels || asset.width == 0 || asset.height == 0 ||
        asset.width > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
        asset.height > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
        asset.reserved0 != 0 || !allZero(asset.reserved, 3))
        return false;
    const uint32_t pixelBytes = bytesPerPixel(asset.pixel_format);
    if (pixelBytes == 0 ||
        asset.width > std::numeric_limits<uint32_t>::max() / pixelBytes ||
        !validAddressRange(asset.pixels, asset.byte_length) ||
        !hasExtent(asset.byte_length, asset.width, asset.height,
                   asset.row_stride_bytes,
                   static_cast<uint64_t>(asset.width) * pixelBytes))
        return false;

    switch (asset.pixel_format) {
    case VOODKA_SPRITE_PIXEL_INDEX8: {
        if (asset.alpha_mode != VOODKA_SPRITE_ALPHA_OPAQUE &&
            asset.alpha_mode != VOODKA_SPRITE_ALPHA_COLOR_KEY)
            return false;
        if (asset.alpha_mode == VOODKA_SPRITE_ALPHA_COLOR_KEY &&
            asset.key_index > 255u)
            return false;
        const uint64_t expectedPaletteBytes = 256u * 3u;
        if (!asset.palette || asset.palette_byte_length < expectedPaletteBytes ||
            !validAddressRange(asset.palette, asset.palette_byte_length))
            return false;
        if (asset.palette_format == VOODKA_SPRITE_PALETTE_DAC6_RGB) {
            if (asset.color_encoding != VOODKA_SPRITE_ENCODING_VGA_DAC6)
                return false;
        } else if (asset.palette_format == VOODKA_SPRITE_PALETTE_RGB8) {
            if (asset.color_encoding != VOODKA_SPRITE_ENCODING_SRGB &&
                asset.color_encoding != VOODKA_SPRITE_ENCODING_LINEAR)
                return false;
        } else {
            return false;
        }
        break;
    }
    case VOODKA_SPRITE_PIXEL_RGBA8:
        if ((asset.alpha_mode != VOODKA_SPRITE_ALPHA_OPAQUE &&
             asset.alpha_mode != VOODKA_SPRITE_ALPHA_STRAIGHT &&
             asset.alpha_mode != VOODKA_SPRITE_ALPHA_PREMULTIPLIED) ||
            (asset.color_encoding != VOODKA_SPRITE_ENCODING_SRGB &&
             asset.color_encoding != VOODKA_SPRITE_ENCODING_LINEAR) ||
            asset.palette || asset.palette_byte_length != 0 ||
            asset.palette_identity != 0 || asset.palette_epoch != 0 ||
            asset.palette_format != 0)
            return false;
        break;
    case VOODKA_SPRITE_PIXEL_MASK8:
        if (asset.alpha_mode != VOODKA_SPRITE_ALPHA_STRAIGHT ||
            asset.color_encoding != VOODKA_SPRITE_ENCODING_LINEAR ||
            asset.palette || asset.palette_byte_length != 0 ||
            asset.palette_identity != 0 || asset.palette_epoch != 0 ||
            asset.palette_format != 0)
            return false;
        break;
    case VOODKA_SPRITE_PIXEL_RGBA16_LINEAR_PREMULTIPLIED:
        if ((asset.alpha_mode != VOODKA_SPRITE_ALPHA_OPAQUE &&
             asset.alpha_mode != VOODKA_SPRITE_ALPHA_PREMULTIPLIED) ||
            asset.color_encoding != VOODKA_SPRITE_ENCODING_LINEAR ||
            asset.palette || asset.palette_byte_length != 0 ||
            asset.palette_identity != 0 || asset.palette_epoch != 0 ||
            asset.palette_format != 0)
            return false;
        break;
    default:
        return false;
    }
    return true;
}

bool validTarget(const VoodkaSpriteTargetV1& target) noexcept {
    if (target.struct_size != sizeof(target) ||
        target.version != VOODKA_SPRITE_TARGET_VERSION_1 ||
        !target.pixels || target.width == 0 || target.height == 0 ||
        target.width > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
        target.height > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
        target.pixel_format !=
            VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED ||
        !validAddressRange(target.pixels, target.byte_length) ||
        !hasExtent(target.byte_length, target.width, target.height,
                   target.row_stride_bytes,
                   static_cast<uint64_t>(target.width) *
                       sizeof(VoodkaRgba16LinearPremultiplied)) ||
        !allZero(target.reserved, 5))
        return false;
    if (target.depth_format == VOODKA_SPRITE_TARGET_DEPTH_NONE)
        return target.depth == nullptr && target.depth_byte_length == 0 &&
               target.depth_row_stride_bytes == 0;
    if (target.depth_format != VOODKA_SPRITE_TARGET_DEPTH_FLOAT32 ||
        !target.depth ||
        !validAddressRange(target.depth, target.depth_byte_length) ||
        addressRangesOverlap(target.pixels, target.byte_length,
                             target.depth, target.depth_byte_length) ||
        !hasExtent(target.depth_byte_length, target.width, target.height,
                   target.depth_row_stride_bytes,
                   static_cast<uint64_t>(target.width) * sizeof(float)))
        return false;
    return true;
}

bool validRgba8SrgbTarget(
    const VoodkaSpriteRgba8SrgbTargetV1& target) noexcept {
    return target.struct_size == sizeof(target) &&
           target.version == VOODKA_SPRITE_RGBA8_SRGB_TARGET_VERSION_1 &&
           target.pixels && target.width != 0 && target.height != 0 &&
           target.width <= static_cast<uint32_t>(
               std::numeric_limits<int32_t>::max()) &&
           target.height <= static_cast<uint32_t>(
               std::numeric_limits<int32_t>::max()) &&
           target.width <= std::numeric_limits<uint32_t>::max() / 4u &&
           validAddressRange(target.pixels, target.byte_length) &&
           hasExtent(target.byte_length, target.width, target.height,
                     target.row_stride_bytes,
                     static_cast<uint64_t>(target.width) * 4u) &&
           allZero(target.reserved, 3);
}

bool factorValid(uint32_t factor) noexcept {
    return factor <= VOODKA_SPRITE_FACTOR_INV_DEST_COLOR;
}

bool validCommand(const VoodkaSpriteAssetViewV1& asset,
                  const VoodkaSpriteCommandV1& command,
                  const VoodkaSpriteTargetV1& target,
                  bool projective = false) noexcept {
    if (command.struct_size != sizeof(command) ||
        command.version != VOODKA_SPRITE_COMMAND_VERSION_1 ||
        !allZero(command.reserved, 2) ||
        command.source_width == 0 || command.source_height == 0 ||
        command.source_x > asset.width || command.source_y > asset.height ||
        command.source_width > asset.width - command.source_x ||
        command.source_height > asset.height - command.source_y ||
        command.clip_right < command.clip_left ||
        command.clip_bottom < command.clip_top ||
        command.sampler > VOODKA_SPRITE_FILTER_TRILINEAR ||
        command.blend_mode > VOODKA_SPRITE_BLEND_CUSTOM_FACTORS ||
        command.coverage_mode > VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2 ||
        command.index_operation > VOODKA_SPRITE_INDEX_ADD_OFFSET ||
        (command.flags & ~VOODKA_SPRITE_COMMAND_FLAG_PIXEL_ART_SNAP) != 0 ||
        command.depth_policy > VOODKA_SPRITE_DEPTH_TEST_WRITE ||
        (command.depth_policy != VOODKA_SPRITE_DEPTH_DISABLED &&
         (target.depth_format != VOODKA_SPRITE_TARGET_DEPTH_FLOAT32 ||
          (!projective && (!std::isfinite(command.depth_value) ||
                           command.depth_value <= 0.0f)))) ||
        (command.blend_mode == VOODKA_SPRITE_BLEND_CUSTOM_FACTORS &&
         (!factorValid(command.source_factor) ||
          !factorValid(command.destination_factor)))
        )
        return false;
    if (projective) return true;
    for (double value : command.transform)
        if (!std::isfinite(value) || std::abs(value) > kMaximumTransformValue)
            return false;
    const double determinant = command.transform[0] * command.transform[4] -
                               command.transform[1] * command.transform[3];
    if (!std::isfinite(determinant) ||
        std::abs(determinant) < kMinimumDeterminant)
        return false;
    return true;
}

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

uint8_t pixelIndex(const VoodkaSpriteAssetViewV1& asset, uint32_t x,
                   uint32_t y) noexcept {
    return asset.pixels[static_cast<size_t>(y) * asset.row_stride_bytes + x];
}

VoodkaRgba16LinearPremultiplied makePaletteColor(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command, uint8_t sourceIndex) noexcept {
    if (asset.alpha_mode == VOODKA_SPRITE_ALPHA_COLOR_KEY &&
        sourceIndex == static_cast<uint8_t>(asset.key_index))
        return {};
    const uint8_t index = command.index_operation ==
            VOODKA_SPRITE_INDEX_ADD_OFFSET
        ? static_cast<uint8_t>(sourceIndex + command.index_offset)
        : sourceIndex;
    const uint8_t* entry = asset.palette + static_cast<size_t>(index) * 3u;
    VoodkaRgba16LinearPremultiplied color{};
    if (asset.palette_format == VOODKA_SPRITE_PALETTE_DAC6_RGB) {
        color.r = decodeRgb8(expandDac6(entry[0]),
                             VOODKA_SPRITE_ENCODING_SRGB);
        color.g = decodeRgb8(expandDac6(entry[1]),
                             VOODKA_SPRITE_ENCODING_SRGB);
        color.b = decodeRgb8(expandDac6(entry[2]),
                             VOODKA_SPRITE_ENCODING_SRGB);
    } else {
        color.r = decodeRgb8(entry[0], asset.color_encoding);
        color.g = decodeRgb8(entry[1], asset.color_encoding);
        color.b = decodeRgb8(entry[2], asset.color_encoding);
    }
    color.a = kUnorm16One;
    return color;
}

VoodkaRgba16LinearPremultiplied readTexel(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command, uint32_t x, uint32_t y) noexcept {
    const size_t offset = static_cast<size_t>(y) * asset.row_stride_bytes +
                          static_cast<size_t>(x) * bytesPerPixel(asset.pixel_format);
    if (asset.pixel_format == VOODKA_SPRITE_PIXEL_INDEX8)
        return makePaletteColor(asset, command, asset.pixels[offset]);

    if (asset.pixel_format == VOODKA_SPRITE_PIXEL_MASK8) {
        const uint16_t coverage = expandByte(asset.pixels[offset]);
        return {coverage, coverage, coverage, coverage};
    }

    VoodkaRgba16LinearPremultiplied result{};
    if (asset.pixel_format == VOODKA_SPRITE_PIXEL_RGBA8) {
        const uint8_t* texel = asset.pixels + offset;
        result.a = asset.alpha_mode == VOODKA_SPRITE_ALPHA_OPAQUE
            ? kUnorm16One : expandByte(texel[3]);
        for (uint32_t channel = 0; channel < 3; ++channel) {
            uint8_t encoded = texel[channel];
            if (asset.alpha_mode == VOODKA_SPRITE_ALPHA_PREMULTIPLIED &&
                asset.color_encoding == VOODKA_SPRITE_ENCODING_SRGB) {
                if (result.a == 0) encoded = 0;
                else encoded = static_cast<uint8_t>(std::min<uint32_t>(
                    255u, (static_cast<uint32_t>(encoded) * 255u +
                           result.a / 2u) / result.a));
            }
            const uint16_t straight = decodeRgb8(encoded,
                                                  asset.color_encoding);
            const uint16_t premultiplied =
                asset.alpha_mode == VOODKA_SPRITE_ALPHA_STRAIGHT ||
                (asset.alpha_mode == VOODKA_SPRITE_ALPHA_PREMULTIPLIED &&
                 asset.color_encoding == VOODKA_SPRITE_ENCODING_SRGB)
                    ? multiplyUnorm16(straight, result.a)
                    : asset.alpha_mode == VOODKA_SPRITE_ALPHA_PREMULTIPLIED
                        ? std::min(straight, result.a)
                        : straight;
            if (channel == 0) result.r = premultiplied;
            else if (channel == 1) result.g = premultiplied;
            else result.b = premultiplied;
        }
        if (asset.alpha_mode == VOODKA_SPRITE_ALPHA_OPAQUE)
            result.a = kUnorm16One;
        return result;
    }

    VoodkaRgba16LinearPremultiplied stored{};
    std::memcpy(&stored, asset.pixels + offset, sizeof(stored));
    if (asset.alpha_mode == VOODKA_SPRITE_ALPHA_OPAQUE) {
        stored.a = kUnorm16One;
        result = stored;
    } else {
        stored.r = std::min(stored.r, stored.a);
        stored.g = std::min(stored.g, stored.a);
        stored.b = std::min(stored.b, stored.a);
        result = stored;
    }
    return result;
}

SpriteMipKey spriteMipKey(const VoodkaSpriteAssetViewV1& asset,
                          const VoodkaSpriteCommandV1& command) noexcept {
    return {asset.pixels, asset.palette, asset.byte_length,
            asset.content_identity, asset.palette_byte_length,
            asset.palette_identity, asset.palette_epoch, asset.width,
            asset.height, asset.row_stride_bytes, asset.pixel_format,
            asset.alpha_mode, asset.color_encoding, asset.key_index,
            asset.palette_format, command.source_x, command.source_y,
            command.source_width, command.source_height,
            command.index_operation, command.index_offset};
}

std::shared_ptr<const SpriteMipChain> buildSpriteMipChain(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command) noexcept {
    const uint64_t basePixels =
        static_cast<uint64_t>(command.source_width) * command.source_height;
    if (basePixels == 0 || basePixels > kMaximumSpriteMipSourcePixels)
        return {};
    try {
        auto chain = std::make_shared<SpriteMipChain>();
        chain->baseWidth = command.source_width;
        chain->baseHeight = command.source_height;
        uint32_t previousWidth = command.source_width;
        uint32_t previousHeight = command.source_height;
        while (previousWidth > 1 || previousHeight > 1) {
            SpriteMipLevel level{};
            level.width = std::max(1u, (previousWidth + 1u) / 2u);
            level.height = std::max(1u, (previousHeight + 1u) / 2u);
            const uint64_t levelPixels =
                static_cast<uint64_t>(level.width) * level.height;
            if (levelPixels > std::numeric_limits<size_t>::max() /
                                 sizeof(VoodkaRgba16LinearPremultiplied))
                return {};
            level.pixels.resize(static_cast<size_t>(levelPixels));
            const SpriteMipLevel* previousLevel = chain->levels.empty()
                ? nullptr : &chain->levels.back();
            for (uint32_t y = 0; y < level.height; ++y) {
                for (uint32_t x = 0; x < level.width; ++x) {
                    uint32_t sum[4]{};
                    for (uint32_t dy = 0; dy < 2; ++dy) {
                        const uint32_t sourceY = std::min(
                            previousHeight - 1u, y * 2u + dy);
                        for (uint32_t dx = 0; dx < 2; ++dx) {
                            const uint32_t sourceX = std::min(
                                previousWidth - 1u, x * 2u + dx);
                            const VoodkaRgba16LinearPremultiplied texel =
                                previousLevel
                                    ? previousLevel->pixels[
                                          static_cast<size_t>(sourceY) *
                                              previousWidth + sourceX]
                                    : readTexel(
                                          asset, command,
                                          command.source_x + sourceX,
                                          command.source_y + sourceY);
                            sum[0] += texel.r;
                            sum[1] += texel.g;
                            sum[2] += texel.b;
                            sum[3] += texel.a;
                        }
                    }
                    VoodkaRgba16LinearPremultiplied filtered{
                        static_cast<uint16_t>((sum[0] + 2u) / 4u),
                        static_cast<uint16_t>((sum[1] + 2u) / 4u),
                        static_cast<uint16_t>((sum[2] + 2u) / 4u),
                        static_cast<uint16_t>((sum[3] + 2u) / 4u)};
                    filtered.r = std::min(filtered.r, filtered.a);
                    filtered.g = std::min(filtered.g, filtered.a);
                    filtered.b = std::min(filtered.b, filtered.a);
                    level.pixels[static_cast<size_t>(y) * level.width + x] =
                        filtered;
                }
            }
            if (level.pixels.size() >
                (std::numeric_limits<size_t>::max() - chain->byteSize) /
                    sizeof(VoodkaRgba16LinearPremultiplied))
                return {};
            chain->byteSize += level.pixels.size() *
                               sizeof(VoodkaRgba16LinearPremultiplied);
            chain->levels.push_back(std::move(level));
            previousWidth = chain->levels.back().width;
            previousHeight = chain->levels.back().height;
        }
        return chain;
    } catch (...) {
        return {};
    }
}

std::shared_ptr<const SpriteMipChain> spriteMipChain(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command) noexcept {
    if (asset.content_identity == 0 ||
        (asset.pixel_format == VOODKA_SPRITE_PIXEL_INDEX8 &&
         (asset.palette_identity == 0 || asset.palette_epoch == 0)))
        return {};
    const SpriteMipKey key = spriteMipKey(asset, command);
    {
        std::lock_guard<std::mutex> lock(g_spriteMipCacheMutex);
        const auto found = std::find_if(
            g_spriteMipCache.begin(), g_spriteMipCache.end(),
            [&](const SpriteMipCacheEntry& entry) {
                return entry.key == key;
            });
        if (found != g_spriteMipCache.end()) {
            g_spriteMipCache.splice(g_spriteMipCache.begin(),
                                    g_spriteMipCache, found);
            return g_spriteMipCache.front().chain;
        }
    }

    std::shared_ptr<const SpriteMipChain> candidate =
        buildSpriteMipChain(asset, command);
    if (!candidate) return {};
    std::lock_guard<std::mutex> lock(g_spriteMipCacheMutex);
    const auto found = std::find_if(
        g_spriteMipCache.begin(), g_spriteMipCache.end(),
        [&](const SpriteMipCacheEntry& entry) { return entry.key == key; });
    if (found != g_spriteMipCache.end()) {
        g_spriteMipCache.splice(g_spriteMipCache.begin(), g_spriteMipCache,
                                found);
        return g_spriteMipCache.front().chain;
    }
    if (candidate->byteSize > kSpriteMipCacheBudgetBytes) return candidate;
    while (!g_spriteMipCache.empty() &&
           g_spriteMipCacheBytes >
               kSpriteMipCacheBudgetBytes - candidate->byteSize) {
        g_spriteMipCacheBytes -= g_spriteMipCache.back().chain->byteSize;
        g_spriteMipCache.pop_back();
    }
    g_spriteMipCacheBytes += candidate->byteSize;
    g_spriteMipCache.push_front({key, candidate});
    return candidate;
}

uint16_t blendSampleChannel(const VoodkaRgba16LinearPremultiplied& a,
                            const VoodkaRgba16LinearPremultiplied& b,
                            uint32_t channel) noexcept {
    (void)b;
    switch (channel) {
    case 0: return a.r;
    case 1: return a.g;
    case 2: return a.b;
    default: return a.a;
    }
}

uint16_t factor(uint32_t id, uint32_t channel,
                const VoodkaRgba16LinearPremultiplied& source,
                const VoodkaRgba16LinearPremultiplied& destination) noexcept {
    const uint16_t s = blendSampleChannel(source, destination, channel);
    const uint16_t d = blendSampleChannel(destination, source, channel);
    switch (id) {
    case VOODKA_SPRITE_FACTOR_ZERO: return 0;
    case VOODKA_SPRITE_FACTOR_ONE: return 65535;
    case VOODKA_SPRITE_FACTOR_SOURCE_ALPHA: return source.a;
    case VOODKA_SPRITE_FACTOR_INV_SOURCE_ALPHA:
        return static_cast<uint16_t>(65535u - source.a);
    case VOODKA_SPRITE_FACTOR_DEST_ALPHA: return destination.a;
    case VOODKA_SPRITE_FACTOR_INV_DEST_ALPHA:
        return static_cast<uint16_t>(65535u - destination.a);
    case VOODKA_SPRITE_FACTOR_SOURCE_COLOR: return channel == 3 ? source.a : s;
    case VOODKA_SPRITE_FACTOR_INV_SOURCE_COLOR:
        return static_cast<uint16_t>(65535u - (channel == 3 ? source.a : s));
    case VOODKA_SPRITE_FACTOR_DEST_COLOR: return channel == 3 ? destination.a : d;
    case VOODKA_SPRITE_FACTOR_INV_DEST_COLOR:
        return static_cast<uint16_t>(65535u - (channel == 3 ? destination.a : d));
    default: return 0;
    }
}

uint16_t blendChannel(uint16_t source, uint16_t destination,
                      uint32_t mode) noexcept {
    const double s = static_cast<double>(source) / 65535.0;
    const double d = static_cast<double>(destination) / 65535.0;
    double result = 0.0;
    switch (mode) {
    case VOODKA_SPRITE_BLEND_ADD:
        result = std::min(1.0, s + d);
        break;
    case VOODKA_SPRITE_BLEND_SUBTRACT:
        result = std::max(0.0, d - s);
        break;
    case VOODKA_SPRITE_BLEND_MULTIPLY:
        result = s * d;
        break;
    case VOODKA_SPRITE_BLEND_SCREEN:
        result = s + d - s * d;
        break;
    case VOODKA_SPRITE_BLEND_OVERLAY:
        result = d <= 0.5 ? 2.0 * s * d
                           : 1.0 - 2.0 * (1.0 - s) * (1.0 - d);
        break;
    case VOODKA_SPRITE_BLEND_HARD_LIGHT:
        result = s <= 0.5 ? 2.0 * s * d
                           : 1.0 - 2.0 * (1.0 - s) * (1.0 - d);
        break;
    case VOODKA_SPRITE_BLEND_SOFT_LIGHT:
        if (s <= 0.5) {
            result = d - (1.0 - 2.0 * s) * d * (1.0 - d);
        } else {
            const double curve = d <= 0.25
                ? ((16.0 * d - 12.0) * d + 4.0) * d
                : std::sqrt(d);
            result = d + (2.0 * s - 1.0) * (curve - d);
        }
        break;
    case VOODKA_SPRITE_BLEND_MINIMUM:
        result = std::min(s, d);
        break;
    case VOODKA_SPRITE_BLEND_MAXIMUM:
        result = std::max(s, d);
        break;
    case VOODKA_SPRITE_BLEND_DIFFERENCE:
        result = std::abs(s - d);
        break;
    default:
        result = s;
        break;
    }
    return clampRound16(result * 65535.0);
}

void setChannel(VoodkaRgba16LinearPremultiplied& color, uint32_t channel,
                uint16_t value) noexcept {
    switch (channel) {
    case 0: color.r = value; break;
    case 1: color.g = value; break;
    case 2: color.b = value; break;
    default: color.a = value; break;
    }
}

VoodkaRgba16LinearPremultiplied lerpColor(
    const VoodkaRgba16LinearPremultiplied& a,
    const VoodkaRgba16LinearPremultiplied& b, uint16_t weight) noexcept {
    return {lerp16(a.r, b.r, weight), lerp16(a.g, b.g, weight),
            lerp16(a.b, b.b, weight), lerp16(a.a, b.a, weight)};
}

VoodkaRgba16LinearPremultiplied sampleNearest(
    const VoodkaSpriteAssetViewV1& asset, const VoodkaSpriteCommandV1& command,
    int64_t uQ32, int64_t vQ32) noexcept {
    const int64_t x = floorQ32(uQ32);
    const int64_t y = floorQ32(vQ32);
    const uint32_t sx = command.source_x + static_cast<uint32_t>(x);
    const uint32_t sy = command.source_y + static_cast<uint32_t>(y);
    return readTexel(asset, command, sx, sy);
}

VoodkaRgba16LinearPremultiplied sampleBilinear(
    const VoodkaSpriteAssetViewV1& asset, const VoodkaSpriteCommandV1& command,
    int64_t uQ32, int64_t vQ32) noexcept {
    const int64_t x0 = floorQ32(uQ32 - kQ32One / 2);
    const int64_t y0 = floorQ32(vQ32 - kQ32One / 2);
    const uint16_t fx = q16Fraction(uQ32 - kQ32One / 2, x0);
    const uint16_t fy = q16Fraction(vQ32 - kQ32One / 2, y0);
    const auto clampX = [&](int64_t x) {
        return command.source_x + static_cast<uint32_t>(std::clamp<int64_t>(
            x, 0, static_cast<int64_t>(command.source_width) - 1));
    };
    const auto clampY = [&](int64_t y) {
        return command.source_y + static_cast<uint32_t>(std::clamp<int64_t>(
            y, 0, static_cast<int64_t>(command.source_height) - 1));
    };
    const auto top = lerpColor(
        readTexel(asset, command, clampX(x0), clampY(y0)),
        readTexel(asset, command, clampX(x0 + 1), clampY(y0)), fx);
    const auto bottom = lerpColor(
        readTexel(asset, command, clampX(x0), clampY(y0 + 1)),
        readTexel(asset, command, clampX(x0 + 1), clampY(y0 + 1)), fx);
    return lerpColor(top, bottom, fy);
}

VoodkaRgba16LinearPremultiplied sampleMipBilinear(
    const SpriteMipChain& chain, uint32_t levelIndex,
    int64_t uQ32, int64_t vQ32) noexcept {
    const SpriteMipLevel& level = chain.levels[levelIndex - 1u];
    const double scaleX = static_cast<double>(level.width) / chain.baseWidth;
    const double scaleY = static_cast<double>(level.height) / chain.baseHeight;
    const double u = static_cast<double>(uQ32) / kQ32One * scaleX - 0.5;
    const double v = static_cast<double>(vQ32) / kQ32One * scaleY - 0.5;
    const int64_t x0 = static_cast<int64_t>(std::floor(u));
    const int64_t y0 = static_cast<int64_t>(std::floor(v));
    const uint16_t fx = clampRound16((u - x0) * 65535.0);
    const uint16_t fy = clampRound16((v - y0) * 65535.0);
    const auto at = [&](int64_t x, int64_t y) {
        const uint32_t sx = static_cast<uint32_t>(std::clamp<int64_t>(
            x, 0, static_cast<int64_t>(level.width) - 1));
        const uint32_t sy = static_cast<uint32_t>(std::clamp<int64_t>(
            y, 0, static_cast<int64_t>(level.height) - 1));
        return level.pixels[static_cast<size_t>(sy) * level.width + sx];
    };
    return lerpColor(lerpColor(at(x0, y0), at(x0 + 1, y0), fx),
                     lerpColor(at(x0, y0 + 1), at(x0 + 1, y0 + 1), fx),
                     fy);
}

double mitchellWeight(double x) noexcept {
    constexpr double b = 1.0 / 3.0;
    constexpr double c = 1.0 / 3.0;
    x = std::abs(x);
    if (x < 1.0)
        return ((12.0 - 9.0 * b - 6.0 * c) * x * x * x +
                (-18.0 + 12.0 * b + 6.0 * c) * x * x +
                (6.0 - 2.0 * b)) / 6.0;
    if (x < 2.0)
        return ((-b - 6.0 * c) * x * x * x +
                (6.0 * b + 30.0 * c) * x * x +
                (-12.0 * b - 48.0 * c) * x +
                (8.0 * b + 24.0 * c)) / 6.0;
    return 0.0;
}

VoodkaRgba16LinearPremultiplied sampleBicubic(
    const VoodkaSpriteAssetViewV1& asset, const VoodkaSpriteCommandV1& command,
    int64_t uQ32, int64_t vQ32) noexcept {
    const double x = static_cast<double>(uQ32) / kQ32One - 0.5;
    const double y = static_cast<double>(vQ32) / kQ32One - 0.5;
    const int64_t baseX = static_cast<int64_t>(std::floor(x));
    const int64_t baseY = static_cast<int64_t>(std::floor(y));
    const auto clampX = [&](int64_t sx) {
        return command.source_x + static_cast<uint32_t>(std::clamp<int64_t>(
            sx, 0, static_cast<int64_t>(command.source_width) - 1));
    };
    const auto clampY = [&](int64_t sy) {
        return command.source_y + static_cast<uint32_t>(std::clamp<int64_t>(
            sy, 0, static_cast<int64_t>(command.source_height) - 1));
    };
    double accum[4]{};
    double weightSum = 0.0;
    for (int32_t j = -1; j <= 2; ++j) {
        const double wy = mitchellWeight(y - (baseY + j));
        for (int32_t i = -1; i <= 2; ++i) {
            const double weight = wy * mitchellWeight(x - (baseX + i));
            const auto sample = readTexel(
                asset, command, clampX(baseX + i), clampY(baseY + j));
            accum[0] += sample.r * weight;
            accum[1] += sample.g * weight;
            accum[2] += sample.b * weight;
            accum[3] += sample.a * weight;
            weightSum += weight;
        }
    }
    VoodkaRgba16LinearPremultiplied result{};
    if (std::abs(weightSum) < 1e-12) return result;
    result.a = clampRound16(accum[3] / weightSum);
    result.r = std::min(result.a, clampRound16(accum[0] / weightSum));
    result.g = std::min(result.a, clampRound16(accum[1] / weightSum));
    result.b = std::min(result.a, clampRound16(accum[2] / weightSum));
    return result;
}

void applyTint(VoodkaRgba16LinearPremultiplied& color,
               const VoodkaSpriteCommandV1& command) noexcept {
    color.r = multiplyUnorm16(color.r, command.tint_linear_rgba[0]);
    color.g = multiplyUnorm16(color.g, command.tint_linear_rgba[1]);
    color.b = multiplyUnorm16(color.b, command.tint_linear_rgba[2]);
    color.a = multiplyUnorm16(color.a, command.tint_linear_rgba[3]);
    color.r = std::min(color.r, color.a);
    color.g = std::min(color.g, color.a);
    color.b = std::min(color.b, color.a);
}

uint32_t compositeBounds(const VoodkaSpriteCommandV1& command,
                         const VoodkaSpriteTargetV1& target,
                         Bounds& output, double inverse[4]) noexcept {
    const double a = command.transform[0];
    const double c = command.transform[1];
    const double tx = command.transform[2];
    const double b = command.transform[3];
    const double d = command.transform[4];
    const double ty = command.transform[5];
    const double determinant = a * d - c * b;
    const double srcW = command.source_width;
    const double srcH = command.source_height;
    const double xs[4] = {0.0, srcW, 0.0, srcW};
    const double ys[4] = {0.0, 0.0, srcH, srcH};
    double minX = std::numeric_limits<double>::infinity();
    double minY = std::numeric_limits<double>::infinity();
    double maxX = -std::numeric_limits<double>::infinity();
    double maxY = -std::numeric_limits<double>::infinity();
    for (uint32_t i = 0; i < 4; ++i) {
        const double x = a * xs[i] + c * ys[i] + tx;
        const double y = b * xs[i] + d * ys[i] + ty;
        if (!std::isfinite(x) || !std::isfinite(y) ||
            std::abs(x) > kMaximumTransformValue ||
            std::abs(y) > kMaximumTransformValue)
            return VOODKA_SPRITE_STATUS_INVALID;
        minX = std::min(minX, x);
        minY = std::min(minY, y);
        maxX = std::max(maxX, x);
        maxY = std::max(maxY, y);
    }
    const double left = std::floor(minX);
    const double top = std::floor(minY);
    const double right = std::ceil(maxX);
    const double bottom = std::ceil(maxY);
    if (left < std::numeric_limits<int32_t>::min() ||
        top < std::numeric_limits<int32_t>::min() ||
        right > std::numeric_limits<int32_t>::max() ||
        bottom > std::numeric_limits<int32_t>::max())
        return VOODKA_SPRITE_STATUS_INVALID;

    const ClipRect clip{
        std::max<int32_t>(0, command.clip_left),
        std::max<int32_t>(0, command.clip_top),
        std::min<int32_t>(static_cast<int32_t>(target.width), command.clip_right),
        std::min<int32_t>(static_cast<int32_t>(target.height), command.clip_bottom)};
    output.left = std::max<int32_t>(static_cast<int32_t>(left), clip.left);
    output.top = std::max<int32_t>(static_cast<int32_t>(top), clip.top);
    output.right = std::min<int32_t>(static_cast<int32_t>(right), clip.right);
    output.bottom = std::min<int32_t>(static_cast<int32_t>(bottom), clip.bottom);
    if (output.left >= output.right || output.top >= output.bottom)
        return VOODKA_SPRITE_STATUS_CLIPPED;

    inverse[0] = d / determinant;    // du/dx
    inverse[1] = -c / determinant;   // du/dy
    inverse[2] = -b / determinant;   // dv/dx
    inverse[3] = a / determinant;    // dv/dy
    for (double value : {inverse[0], inverse[1], inverse[2], inverse[3]})
        if (!std::isfinite(value) || std::abs(value) > 1.0e6)
            return VOODKA_SPRITE_STATUS_INVALID;
    return VOODKA_SPRITE_STATUS_DRAWN;
}

VoodkaRgba16LinearPremultiplied sample(
    const VoodkaSpriteAssetViewV1& asset, const VoodkaSpriteCommandV1& command,
    int64_t uQ32, int64_t vQ32, const SpriteMipChain* mipChain,
    double lod) noexcept {
    switch (command.sampler) {
    case VOODKA_SPRITE_FILTER_NEAREST:
        return sampleNearest(asset, command, uQ32, vQ32);
    case VOODKA_SPRITE_FILTER_BILINEAR:
        return sampleBilinear(asset, command, uQ32, vQ32);
    case VOODKA_SPRITE_FILTER_TRILINEAR: {
        if (!mipChain || mipChain->levels.empty() || lod <= 0.0)
            return sampleBilinear(asset, command, uQ32, vQ32);
        const uint32_t lower = std::min<uint32_t>(
            static_cast<uint32_t>(std::floor(lod)),
            static_cast<uint32_t>(mipChain->levels.size()));
        const uint32_t upper = std::min<uint32_t>(
            lower + 1u, static_cast<uint32_t>(mipChain->levels.size()));
        const uint16_t weight = lower == upper ? 0 : clampRound16(
            (lod - lower) * 65535.0);
        const auto lowColor = lower == 0
            ? sampleBilinear(asset, command, uQ32, vQ32)
            : sampleMipBilinear(*mipChain, lower, uQ32, vQ32);
        if (lower == upper) return lowColor;
        const auto highColor = upper == 0
            ? sampleBilinear(asset, command, uQ32, vQ32)
            : sampleMipBilinear(*mipChain, upper, uQ32, vQ32);
        return lerpColor(lowColor, highColor, weight);
    }
    default:
        return sampleBicubic(asset, command, uQ32, vQ32);
    }
}

VoodkaRgba16LinearPremultiplied readTarget(
    const VoodkaSpriteTargetV1& target, uint32_t x, uint32_t y) noexcept {
    VoodkaRgba16LinearPremultiplied color{};
    const size_t offset = static_cast<size_t>(y) * target.row_stride_bytes +
                          static_cast<size_t>(x) * sizeof(color);
    std::memcpy(&color, target.pixels + offset, sizeof(color));
    color.r = std::min(color.r, color.a);
    color.g = std::min(color.g, color.a);
    color.b = std::min(color.b, color.a);
    return color;
}

void writeTarget(VoodkaSpriteTargetV1& target, uint32_t x, uint32_t y,
                 const VoodkaRgba16LinearPremultiplied& color) noexcept {
    const size_t offset = static_cast<size_t>(y) * target.row_stride_bytes +
                          static_cast<size_t>(x) * sizeof(color);
    std::memcpy(target.pixels + offset, &color, sizeof(color));
}

float readDepth(const VoodkaSpriteTargetV1& target, uint32_t x,
                uint32_t y) noexcept {
    float value = std::numeric_limits<float>::infinity();
    const size_t offset = static_cast<size_t>(y) * target.depth_row_stride_bytes +
                          static_cast<size_t>(x) * sizeof(float);
    std::memcpy(&value, reinterpret_cast<const uint8_t*>(target.depth) + offset,
                sizeof(value));
    return value;
}

void writeDepth(VoodkaSpriteTargetV1& target, uint32_t x, uint32_t y,
                float value) noexcept {
    const size_t offset = static_cast<size_t>(y) * target.depth_row_stride_bytes +
                          static_cast<size_t>(x) * sizeof(float);
    std::memcpy(reinterpret_cast<uint8_t*>(target.depth) + offset, &value,
                sizeof(value));
}

uint32_t edgeCoverage(int64_t centerU, int64_t centerV,
                      int64_t duDx, int64_t duDy,
                      int64_t dvDx, int64_t dvDy,
                      uint32_t sourceWidth, uint32_t sourceHeight) noexcept {
    uint32_t covered = 0;
    const int64_t quarterX = duDx / 4;
    const int64_t quarterY = dvDx / 4;
    const int64_t quarterUFromY = duDy / 4;
    const int64_t quarterVFromY = dvDy / 4;
    for (int32_t sy = -1; sy <= 1; sy += 2) {
        for (int32_t sx = -1; sx <= 1; sx += 2) {
            const int64_t u = centerU + sx * quarterX + sy * quarterUFromY;
            const int64_t v = centerV + sx * quarterY + sy * quarterVFromY;
            if (u >= 0 && v >= 0 &&
                u < static_cast<int64_t>(sourceWidth) * kQ32One &&
                v < static_cast<int64_t>(sourceHeight) * kQ32One)
                ++covered;
        }
    }
    return covered;
}

bool makeProjectedVertices(
    const VoodkaSpriteCommandV1& command,
    const VoodkaSpriteProjectedPolygonV1& polygon,
    voodka::engine::render::ScreenVertex* vertices) noexcept {
    if (!vertices) return false;
    for (uint32_t i = 0; i < polygon.vertex_count; ++i) {
        const VoodkaSpriteProjectedVertexV1& source = polygon.vertex[i];
        int64_t x = source.x_24_8;
        int64_t y = source.y_24_8;
        if (command.flags & VOODKA_SPRITE_COMMAND_FLAG_PIXEL_ART_SNAP) {
            x = static_cast<int64_t>(std::floor(
                    static_cast<double>(x) / 256.0 + 0.5)) * 256;
            y = static_cast<int64_t>(std::floor(
                    static_cast<double>(y) / 256.0 + 0.5)) * 256;
        }
        if (x < -voodka::engine::render::kMaximumSafeTriangleCoordinate ||
            x > voodka::engine::render::kMaximumSafeTriangleCoordinate ||
            y < -voodka::engine::render::kMaximumSafeTriangleCoordinate ||
            y > voodka::engine::render::kMaximumSafeTriangleCoordinate ||
            !std::isfinite(source.inverse_depth) ||
            !(source.inverse_depth > 0.0) ||
            !std::isfinite(1.0 / source.inverse_depth) ||
            1.0 / source.inverse_depth >
                std::numeric_limits<float>::max() ||
            1.0 / source.inverse_depth <
                std::numeric_limits<float>::denorm_min() ||
            !std::isfinite(source.u_over_depth) ||
            !std::isfinite(source.v_over_depth))
            return false;
        const double u = source.u_over_depth / source.inverse_depth;
        const double v = source.v_over_depth / source.inverse_depth;
        if (!std::isfinite(u) || !std::isfinite(v) ||
            std::abs(u) > kMaximumTransformValue ||
            std::abs(v) > kMaximumTransformValue)
            return false;
        vertices[i] = {
            static_cast<int32_t>(x), static_cast<int32_t>(y),
            source.inverse_depth, source.u_over_depth, source.v_over_depth,
            0.0, 0.0};
    }

    int winding = 0;
    for (uint32_t i = 0; i < polygon.vertex_count; ++i) {
        const auto& a = vertices[i];
        const auto& b = vertices[(i + 1u) % polygon.vertex_count];
        const auto& c = vertices[(i + 2u) % polygon.vertex_count];
        const int64_t turn = voodka::engine::render::edgeFunction(
            a, b, c.x, c.y);
        if (turn == std::numeric_limits<int64_t>::min()) return false;
        if (turn == 0) continue;
        const int currentWinding = turn < 0 ? -1 : 1;
        if (winding != 0 && winding != currentWinding) return false;
        winding = currentWinding;
    }
    return winding != 0;
}

uint32_t projectedPolygonBounds(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command,
    const VoodkaSpriteProjectedPolygonV1& polygon,
    uint32_t targetWidth, uint32_t targetHeight,
    uint32_t targetDepthFormat, Bounds& output) noexcept {
    if (!validAsset(asset) || targetWidth == 0 || targetHeight == 0 ||
        targetWidth > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
        targetHeight > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
        polygon.struct_size != sizeof(polygon) ||
        polygon.version != VOODKA_SPRITE_PROJECTED_POLYGON_VERSION_1 ||
        polygon.vertex_count < 3 ||
        polygon.vertex_count > VOODKA_SPRITE_PROJECTED_POLYGON_MAX_VERTICES ||
        polygon.reserved != 0)
        return VOODKA_SPRITE_STATUS_INVALID;

    VoodkaSpriteTargetV1 boundsTarget{};
    boundsTarget.struct_size = sizeof(boundsTarget);
    boundsTarget.version = VOODKA_SPRITE_TARGET_VERSION_1;
    boundsTarget.width = targetWidth;
    boundsTarget.height = targetHeight;
    boundsTarget.pixel_format =
        VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED;
    boundsTarget.depth_format = targetDepthFormat;
    if (!validCommand(asset, command, boundsTarget, true))
        return VOODKA_SPRITE_STATUS_INVALID;

    voodka::engine::render::ScreenVertex vertices[
        VOODKA_SPRITE_PROJECTED_POLYGON_MAX_VERTICES]{};
    if (!makeProjectedVertices(command, polygon, vertices))
        return VOODKA_SPRITE_STATUS_INVALID;

    int32_t minX = vertices[0].x;
    int32_t minY = vertices[0].y;
    int32_t maxX = vertices[0].x;
    int32_t maxY = vertices[0].y;
    for (uint32_t i = 1; i < polygon.vertex_count; ++i) {
        minX = std::min(minX, vertices[i].x);
        minY = std::min(minY, vertices[i].y);
        maxX = std::max(maxX, vertices[i].x);
        maxY = std::max(maxY, vertices[i].y);
    }
    const int64_t left = static_cast<int64_t>(std::floor(minX / 256.0));
    const int64_t top = static_cast<int64_t>(std::floor(minY / 256.0));
    const int64_t right = static_cast<int64_t>(std::ceil(maxX / 256.0));
    const int64_t bottom = static_cast<int64_t>(std::ceil(maxY / 256.0));
    const int64_t clipLeft = std::max<int64_t>(0, command.clip_left);
    const int64_t clipTop = std::max<int64_t>(0, command.clip_top);
    const int64_t clipRight = std::min<int64_t>(targetWidth,
                                                command.clip_right);
    const int64_t clipBottom = std::min<int64_t>(targetHeight,
                                                 command.clip_bottom);
    output.left = static_cast<int32_t>(std::max(left, clipLeft));
    output.top = static_cast<int32_t>(std::max(top, clipTop));
    output.right = static_cast<int32_t>(std::min(right, clipRight));
    output.bottom = static_cast<int32_t>(std::min(bottom, clipBottom));
    if (output.left >= output.right || output.top >= output.bottom)
        return VOODKA_SPRITE_STATUS_CLIPPED;
    return VOODKA_SPRITE_STATUS_DRAWN;
}

}  // namespace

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

uint32_t indexedSpriteBlitScalarV1(
    const VoodkaLegacyIndexedSpriteV1& command) noexcept {
    if (command.struct_size != sizeof(command) || command.version != 1 ||
        !command.source || !command.target ||
        command.source_width == 0 || command.source_height == 0 ||
        command.target_width == 0 || command.target_height == 0 ||
        command.source_width > static_cast<uint32_t>(
            std::numeric_limits<int32_t>::max()) ||
        command.source_height > static_cast<uint32_t>(
            std::numeric_limits<int32_t>::max()) ||
        command.target_width > static_cast<uint32_t>(
            std::numeric_limits<int32_t>::max()) ||
        command.target_height > static_cast<uint32_t>(
            std::numeric_limits<int32_t>::max()) ||
        command.source_row_stride_bytes < command.source_width ||
        command.target_row_stride_bytes < command.target_width ||
        command.key_mode > VOODKA_SPRITE_ALPHA_COLOR_KEY ||
        (command.key_mode == VOODKA_SPRITE_ALPHA_COLOR_KEY &&
         command.key_index > 255u) ||
        command.index_operation > VOODKA_SPRITE_INDEX_ADD_OFFSET ||
        !allZero(command.reserved, 2) ||
        !validAddressRange(command.source, command.source_byte_length) ||
        !validAddressRange(command.target, command.target_byte_length) ||
        addressRangesOverlap(command.source, command.source_byte_length,
                             command.target, command.target_byte_length) ||
        !hasExtent(command.source_byte_length, command.source_width,
                   command.source_height, command.source_row_stride_bytes,
                   command.source_width) ||
        !hasExtent(command.target_byte_length, command.target_width,
                   command.target_height, command.target_row_stride_bytes,
                   command.target_width))
        return VOODKA_SPRITE_STATUS_INVALID;

    const int64_t left = std::max<int64_t>(command.destination_x, 0);
    const int64_t top = std::max<int64_t>(command.destination_y, 0);
    const int64_t right = std::min<int64_t>(
        static_cast<int64_t>(command.destination_x) + command.source_width,
        command.target_width);
    const int64_t bottom = std::min<int64_t>(
        static_cast<int64_t>(command.destination_y) + command.source_height,
        command.target_height);
    if (left >= right || top >= bottom) return VOODKA_SPRITE_STATUS_CLIPPED;

    const uint32_t sourceX = static_cast<uint32_t>(left - command.destination_x);
    const uint32_t sourceY = static_cast<uint32_t>(top - command.destination_y);
    const uint32_t drawWidth = static_cast<uint32_t>(right - left);
    const uint32_t drawHeight = static_cast<uint32_t>(bottom - top);
    const uint8_t* sourceRow = command.source +
        static_cast<size_t>(sourceY) * command.source_row_stride_bytes + sourceX;
    uint8_t* targetRow = command.target +
        static_cast<size_t>(top) * command.target_row_stride_bytes +
        static_cast<size_t>(left);
    const uint8_t key = static_cast<uint8_t>(command.key_index);
    const uint8_t offset = static_cast<uint8_t>(command.index_offset);
    for (uint32_t y = 0; y < drawHeight; ++y) {
        const uint8_t* sourcePixel = sourceRow;
        uint8_t* targetPixel = targetRow;
        for (uint32_t x = 0; x < drawWidth; ++x) {
            const uint8_t index = *sourcePixel++;
            if (command.key_mode != VOODKA_SPRITE_ALPHA_COLOR_KEY ||
                index != key) {
                *targetPixel = command.index_operation ==
                        VOODKA_SPRITE_INDEX_ADD_OFFSET
                    ? static_cast<uint8_t>(index + offset) : index;
            }
            ++targetPixel;
        }
        sourceRow += command.source_row_stride_bytes;
        targetRow += command.target_row_stride_bytes;
    }
    return VOODKA_SPRITE_STATUS_DRAWN;
}

void sourceOverPremultiplied(
    const VoodkaRgba16LinearPremultiplied& source,
    VoodkaRgba16LinearPremultiplied& destination) noexcept {
    const uint16_t inverseAlpha = static_cast<uint16_t>(65535u - source.a);
    destination.r = static_cast<uint16_t>(std::min<uint32_t>(
        65535u, source.r + multiplyUnorm16(destination.r, inverseAlpha)));
    destination.g = static_cast<uint16_t>(std::min<uint32_t>(
        65535u, source.g + multiplyUnorm16(destination.g, inverseAlpha)));
    destination.b = static_cast<uint16_t>(std::min<uint32_t>(
        65535u, source.b + multiplyUnorm16(destination.b, inverseAlpha)));
    destination.a = static_cast<uint16_t>(std::min<uint32_t>(
        65535u, source.a + multiplyUnorm16(destination.a, inverseAlpha)));
    destination.r = std::min(destination.r, destination.a);
    destination.g = std::min(destination.g, destination.a);
    destination.b = std::min(destination.b, destination.a);
}

void sourceOverPremultipliedSpanScalarV1(const uint8_t* source,
                                         uint8_t* destination,
                                         uint32_t pixelCount) noexcept {
    if (!source || !destination) return;
    for (uint32_t pixel = 0; pixel < pixelCount; ++pixel) {
        VoodkaRgba16LinearPremultiplied sourceColor{};
        VoodkaRgba16LinearPremultiplied destinationColor{};
        const size_t offset = static_cast<size_t>(pixel) * sizeof(sourceColor);
        std::memcpy(&sourceColor, source + offset, sizeof(sourceColor));
        std::memcpy(&destinationColor, destination + offset,
                    sizeof(destinationColor));
        sourceColor.r = std::min(sourceColor.r, sourceColor.a);
        sourceColor.g = std::min(sourceColor.g, sourceColor.a);
        sourceColor.b = std::min(sourceColor.b, sourceColor.a);
        destinationColor.r = std::min(destinationColor.r, destinationColor.a);
        destinationColor.g = std::min(destinationColor.g, destinationColor.a);
        destinationColor.b = std::min(destinationColor.b, destinationColor.a);
        sourceOverPremultiplied(sourceColor, destinationColor);
        std::memcpy(destination + offset, &destinationColor,
                    sizeof(destinationColor));
    }
}

void sourceOverPremultipliedSpanV1(const uint8_t* source,
                                   uint8_t* destination,
                                   uint32_t pixelCount) noexcept {
    if (!source || !destination || pixelCount == 0) return;
    const uint32_t backend = voodka_indexed_sprite_backend_v1();
    if (backend == VOODKA_SPRITE_SIMD_BACKEND_AVX2) {
        sourceOverPremultipliedSpanAvx2V1(source, destination, pixelCount);
    } else if (backend == VOODKA_SPRITE_SIMD_BACKEND_SSE2) {
        sourceOverPremultipliedSpanSse2V1(source, destination, pixelCount);
    } else {
        sourceOverPremultipliedSpanScalarV1(source, destination, pixelCount);
    }
}

void blendPremultiplied(const VoodkaRgba16LinearPremultiplied& source,
                        VoodkaRgba16LinearPremultiplied& destination,
                        uint32_t mode, uint32_t sourceFactor,
                        uint32_t destinationFactor) noexcept {
    if (mode == VOODKA_SPRITE_BLEND_SOURCE_OVER) {
        sourceOverPremultiplied(source, destination);
        return;
    }
    if (mode == VOODKA_SPRITE_BLEND_CUSTOM_FACTORS) {
        for (uint32_t channel = 0; channel < 4; ++channel) {
            const uint16_t s = blendSampleChannel(source, destination, channel);
            const uint16_t d = blendSampleChannel(destination, source, channel);
            const uint16_t sf = factor(sourceFactor, channel, source, destination);
            const uint16_t df = factor(destinationFactor, channel, source, destination);
            const uint32_t sum = multiplyUnorm16(s, sf) +
                                 multiplyUnorm16(d, df);
            setChannel(destination, channel,
                       static_cast<uint16_t>(std::min<uint32_t>(65535u, sum)));
        }
        destination.r = std::min(destination.r, destination.a);
        destination.g = std::min(destination.g, destination.a);
        destination.b = std::min(destination.b, destination.a);
        return;
    }

    const uint16_t inverseSourceAlpha =
        static_cast<uint16_t>(65535u - source.a);
    const uint16_t inverseDestinationAlpha =
        static_cast<uint16_t>(65535u - destination.a);
    const uint16_t overlap = multiplyUnorm16(source.a, destination.a);
    VoodkaRgba16LinearPremultiplied result{};
    result.a = static_cast<uint16_t>(std::min<uint32_t>(
        65535u, source.a + destination.a - overlap));
    for (uint32_t channel = 0; channel < 3; ++channel) {
        const uint16_t sourcePremul = blendSampleChannel(source, destination,
                                                         channel);
        const uint16_t destinationPremul = blendSampleChannel(destination, source,
                                                              channel);
        const uint16_t sourceStraight = source.a == 0 ? 0 :
            static_cast<uint16_t>(std::min<uint32_t>(65535u,
                (static_cast<uint64_t>(sourcePremul) * 65535u + source.a / 2u) /
                    source.a));
        const uint16_t destinationStraight = destination.a == 0 ? 0 :
            static_cast<uint16_t>(std::min<uint32_t>(65535u,
                (static_cast<uint64_t>(destinationPremul) * 65535u +
                 destination.a / 2u) / destination.a));
        const uint16_t blended = blendChannel(sourceStraight,
                                               destinationStraight, mode);
        uint32_t output = multiplyUnorm16(sourcePremul,
                                          inverseDestinationAlpha) +
                          multiplyUnorm16(destinationPremul,
                                          inverseSourceAlpha) +
                          multiplyUnorm16(blended, overlap);
        output = std::min<uint32_t>(output, result.a);
        setChannel(result, channel, static_cast<uint16_t>(output));
    }
    destination = result;
}

uint32_t compositeSpriteScalarV1(const VoodkaSpriteAssetViewV1& asset,
                                 const VoodkaSpriteCommandV1& command,
                                 VoodkaSpriteTargetV1& target) noexcept {
    if (!validAsset(asset) || !validTarget(target) ||
        !validCommand(asset, command, target))
        return VOODKA_SPRITE_STATUS_INVALID;
    if (addressRangesOverlap(asset.pixels, asset.byte_length,
                             target.pixels, target.byte_length) ||
        (asset.palette && addressRangesOverlap(
            asset.palette, asset.palette_byte_length,
            target.pixels, target.byte_length)) ||
        (target.depth &&
         (addressRangesOverlap(asset.pixels, asset.byte_length,
                               target.depth, target.depth_byte_length) ||
          (asset.palette && addressRangesOverlap(
              asset.palette, asset.palette_byte_length,
              target.depth, target.depth_byte_length)))))
        return VOODKA_SPRITE_STATUS_INVALID;

    double inverse[4]{};
    Bounds bounds{};
    const uint32_t boundsStatus = compositeBounds(command, target,
                                                  bounds, inverse);
    if (boundsStatus != VOODKA_SPRITE_STATUS_DRAWN) return boundsStatus;

    const double a = command.transform[0];
    const double c = command.transform[1];
    const double tx = (command.flags & VOODKA_SPRITE_COMMAND_FLAG_PIXEL_ART_SNAP)
        ? std::floor(command.transform[2] + 0.5) : command.transform[2];
    const double b = command.transform[3];
    const double d = command.transform[4];
    const double ty = (command.flags & VOODKA_SPRITE_COMMAND_FLAG_PIXEL_ART_SNAP)
        ? std::floor(command.transform[5] + 0.5) : command.transform[5];
    const double determinant = a * d - c * b;
    const double duDx = d / determinant;
    const double duDy = -c / determinant;
    const double dvDx = -b / determinant;
    const double dvDy = a / determinant;
    const double footprint = std::max(std::hypot(duDx, dvDx),
                                      std::hypot(duDy, dvDy));
    double lod = command.sampler == VOODKA_SPRITE_FILTER_TRILINEAR &&
                         footprint > 1.0
        ? std::log2(footprint) : 0.0;
    int64_t duDxQ32 = 0, duDyQ32 = 0, dvDxQ32 = 0, dvDyQ32 = 0;
    if (!q32FromDouble(duDx, duDxQ32) || !q32FromDouble(duDy, duDyQ32) ||
        !q32FromDouble(dvDx, dvDxQ32) || !q32FromDouble(dvDy, dvDyQ32))
        return VOODKA_SPRITE_STATUS_INVALID;

    const auto inverseAt = [&](double x, double y, int64_t& u,
                               int64_t& v) {
        const double dx = x - tx;
        const double dy = y - ty;
        return q32FromDouble((d * dx - c * dy) / determinant, u) &&
               q32FromDouble((-b * dx + a * dy) / determinant, v);
    };
    int64_t rowU = 0, rowV = 0;
    if (!inverseAt(bounds.left + 0.5, bounds.top + 0.5, rowU, rowV))
        return VOODKA_SPRITE_STATUS_INVALID;

    std::shared_ptr<const SpriteMipChain> mipChain;
    if (lod > 0.0 &&
        (command.source_width > 1 || command.source_height > 1)) {
        mipChain = spriteMipChain(asset, command);
        if (!mipChain) return VOODKA_SPRITE_STATUS_INVALID;
        lod = std::min(lod, static_cast<double>(mipChain->levels.size()));
    } else {
        lod = 0.0;
    }

    for (int32_t y = bounds.top; y < bounds.bottom; ++y) {
        int64_t u = rowU;
        int64_t v = rowV;
        for (int32_t x = bounds.left; x < bounds.right; ++x) {
            VoodkaRgba16LinearPremultiplied source{};
            uint16_t geometryCoverageWeight = kUnorm16One;
            if (command.coverage_mode == VOODKA_SPRITE_COVERAGE_EDGE_2X2 ||
                command.coverage_mode ==
                    VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2) {
                const uint32_t coverage = edgeCoverage(
                    u, v, duDxQ32, duDyQ32, dvDxQ32, dvDyQ32,
                    command.source_width, command.source_height);
                if (command.coverage_mode ==
                    VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2) {
                    static constexpr uint16_t coverageWeights[5]{
                        0, 16384, 32768, 49151, 65535};
                    if (coverage != 0) {
                        const int64_t maxU =
                            static_cast<int64_t>(command.source_width) *
                                kQ32One - 1;
                        const int64_t maxV =
                            static_cast<int64_t>(command.source_height) *
                                kQ32One - 1;
                        const int64_t shadeU = std::clamp<int64_t>(u, 0, maxU);
                        const int64_t shadeV = std::clamp<int64_t>(v, 0, maxV);
                        source = sample(asset, command, shadeU, shadeV,
                                        mipChain.get(), lod);
                        geometryCoverageWeight = coverageWeights[coverage];
                    }
                } else if (coverage != 0) {
                    uint32_t sampleSum[4]{};
                    const int64_t quarterUFromX = duDxQ32 / 4;
                    const int64_t quarterVFromX = dvDxQ32 / 4;
                    const int64_t quarterUFromY = duDyQ32 / 4;
                    const int64_t quarterVFromY = dvDyQ32 / 4;
                    for (int32_t sy = -1; sy <= 1; sy += 2) {
                        for (int32_t sx = -1; sx <= 1; sx += 2) {
                            const int64_t sampleU = u + sx * quarterUFromX +
                                                    sy * quarterUFromY;
                            const int64_t sampleV = v + sx * quarterVFromX +
                                                    sy * quarterVFromY;
                            if (sampleU < 0 || sampleV < 0 ||
                                sampleU >= static_cast<int64_t>(command.source_width) * kQ32One ||
                                sampleV >= static_cast<int64_t>(command.source_height) * kQ32One)
                                continue;
                            const auto texel = sample(
                                asset, command, sampleU, sampleV,
                                mipChain.get(), lod);
                            sampleSum[0] += texel.r;
                            sampleSum[1] += texel.g;
                            sampleSum[2] += texel.b;
                            sampleSum[3] += texel.a;
                        }
                    }
                    source.r = static_cast<uint16_t>((sampleSum[0] + 2u) / 4u);
                    source.g = static_cast<uint16_t>((sampleSum[1] + 2u) / 4u);
                    source.b = static_cast<uint16_t>((sampleSum[2] + 2u) / 4u);
                    source.a = static_cast<uint16_t>((sampleSum[3] + 2u) / 4u);
                }
            } else if (u >= 0 && v >= 0 &&
                       u < static_cast<int64_t>(command.source_width) * kQ32One &&
                       v < static_cast<int64_t>(command.source_height) * kQ32One) {
                source = sample(asset, command, u, v, mipChain.get(), lod);
            }

            if (source.a != 0) {
                applyTint(source, command);
                if (source.a != 0) {
                    const uint32_t targetX = static_cast<uint32_t>(x);
                    const uint32_t targetY = static_cast<uint32_t>(y);
                    if (command.depth_policy != VOODKA_SPRITE_DEPTH_DISABLED) {
                        const float oldDepth = readDepth(target, targetX, targetY);
                        if (!(command.depth_value < oldDepth)) {
                            u += duDxQ32;
                            v += dvDxQ32;
                            continue;
                        }
                    }
                    auto destination = readTarget(target, targetX, targetY);
                    const auto destinationBeforeBlend = destination;
                    blendPremultiplied(source, destination, command.blend_mode,
                                       command.source_factor,
                                       command.destination_factor);
                    if (command.coverage_mode ==
                        VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2)
                        destination = lerpColor(
                            destinationBeforeBlend, destination,
                            geometryCoverageWeight);
                    writeTarget(target, targetX, targetY, destination);
                    if (command.depth_policy == VOODKA_SPRITE_DEPTH_TEST_WRITE)
                        writeDepth(target, targetX, targetY,
                                   command.depth_value);
                }
            }
            u += duDxQ32;
            v += dvDxQ32;
        }
        rowU += duDyQ32;
        rowV += dvDyQ32;
    }
    return VOODKA_SPRITE_STATUS_DRAWN;
}

uint32_t compositeSpriteV1(const VoodkaSpriteAssetViewV1& asset,
                           const VoodkaSpriteCommandV1& command,
                           VoodkaSpriteTargetV1& target) noexcept {
    const bool identityTranslation =
        command.transform[0] == 1.0 && command.transform[1] == 0.0 &&
        command.transform[3] == 0.0 && command.transform[4] == 1.0 &&
        std::trunc(command.transform[2]) == command.transform[2] &&
        std::trunc(command.transform[5]) == command.transform[5];
    bool fastEligible =
        asset.pixel_format ==
            VOODKA_SPRITE_PIXEL_RGBA16_LINEAR_PREMULTIPLIED &&
        asset.alpha_mode == VOODKA_SPRITE_ALPHA_PREMULTIPLIED &&
        asset.color_encoding == VOODKA_SPRITE_ENCODING_LINEAR &&
        target.pixel_format ==
            VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED &&
        command.sampler == VOODKA_SPRITE_FILTER_NEAREST &&
        command.blend_mode == VOODKA_SPRITE_BLEND_SOURCE_OVER &&
        command.coverage_mode == VOODKA_SPRITE_COVERAGE_BINARY &&
        command.depth_policy == VOODKA_SPRITE_DEPTH_DISABLED &&
        command.flags == 0 && identityTranslation;
    for (uint16_t tint : command.tint_linear_rgba)
        fastEligible = fastEligible && tint == kUnorm16One;

    if (!fastEligible || !validAsset(asset) || !validTarget(target) ||
        !validCommand(asset, command, target) ||
        addressRangesOverlap(asset.pixels, asset.byte_length,
                             target.pixels, target.byte_length) ||
        (target.depth && addressRangesOverlap(
            asset.pixels, asset.byte_length,
            target.depth, target.depth_byte_length)))
        return compositeSpriteScalarV1(asset, command, target);

    double inverse[4]{};
    Bounds bounds{};
    const uint32_t boundsStatus = compositeBounds(command, target,
                                                   bounds, inverse);
    if (boundsStatus != VOODKA_SPRITE_STATUS_DRAWN) return boundsStatus;
    const int64_t originX = static_cast<int64_t>(command.transform[2]);
    const int64_t originY = static_cast<int64_t>(command.transform[5]);
    const uint32_t sourceX = command.source_x + static_cast<uint32_t>(
        static_cast<int64_t>(bounds.left) - originX);
    const uint32_t sourceY = command.source_y + static_cast<uint32_t>(
        static_cast<int64_t>(bounds.top) - originY);
    const uint32_t width = static_cast<uint32_t>(bounds.right - bounds.left);
    const uint32_t height = static_cast<uint32_t>(bounds.bottom - bounds.top);
    const size_t sourcePixelBytes =
        sizeof(VoodkaRgba16LinearPremultiplied);
    for (uint32_t row = 0; row < height; ++row) {
        const uint8_t* source = asset.pixels +
            static_cast<size_t>(sourceY + row) * asset.row_stride_bytes +
            static_cast<size_t>(sourceX) * sourcePixelBytes;
        uint8_t* destination = target.pixels +
            static_cast<size_t>(bounds.top + static_cast<int32_t>(row)) *
                target.row_stride_bytes +
            static_cast<size_t>(bounds.left) * sourcePixelBytes;
        sourceOverPremultipliedSpanV1(source, destination, width);
    }
    return VOODKA_SPRITE_STATUS_DRAWN;
}

uint32_t validateSpriteProjectedPolygonV1(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command,
    const VoodkaSpriteProjectedPolygonV1& polygon,
    uint32_t targetWidth, uint32_t targetHeight,
    uint32_t targetDepthFormat,
    VoodkaSpriteProjectedBoundsV1& bounds) noexcept {
    Bounds result{};
    const uint32_t status = projectedPolygonBounds(
        asset, command, polygon, targetWidth, targetHeight,
        targetDepthFormat, result);
    bounds = {result.left, result.top, result.right, result.bottom};
    return status;
}

uint32_t compositeSpriteProjectedPolygonV1(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command,
    const VoodkaSpriteProjectedPolygonV1& polygon,
    VoodkaSpriteTargetV1& target) noexcept {
    if (!validAsset(asset) || !validTarget(target))
        return VOODKA_SPRITE_STATUS_INVALID;
    if (addressRangesOverlap(asset.pixels, asset.byte_length,
                             target.pixels, target.byte_length) ||
        (asset.palette && addressRangesOverlap(
            asset.palette, asset.palette_byte_length,
            target.pixels, target.byte_length)) ||
        (target.depth &&
         (addressRangesOverlap(asset.pixels, asset.byte_length,
                               target.depth, target.depth_byte_length) ||
          (asset.palette && addressRangesOverlap(
              asset.palette, asset.palette_byte_length,
              target.depth, target.depth_byte_length))))
        )
        return VOODKA_SPRITE_STATUS_INVALID;

    Bounds bounds{};
    const uint32_t boundsStatus = projectedPolygonBounds(
        asset, command, polygon, target.width, target.height,
        target.depth_format, bounds);
    if (boundsStatus != VOODKA_SPRITE_STATUS_DRAWN) return boundsStatus;

    using voodka::engine::render::ScreenVertex;
    using voodka::engine::render::TriangleRasterSetup;
    constexpr size_t kMaximumTriangles =
        VOODKA_SPRITE_PROJECTED_POLYGON_MAX_VERTICES - 2u;
    struct Triangle {
        ScreenVertex vertex[3]{};
        TriangleRasterSetup setup{};
    };
    ScreenVertex vertices[VOODKA_SPRITE_PROJECTED_POLYGON_MAX_VERTICES]{};
    if (!makeProjectedVertices(command, polygon, vertices))
        return VOODKA_SPRITE_STATUS_INVALID;
    Triangle triangles[kMaximumTriangles]{};
    size_t triangleCount = 0;
    bool requiresMipChain = false;
    for (uint32_t i = 1; i + 1u < polygon.vertex_count; ++i) {
        Triangle triangle{};
        triangle.vertex[0] = vertices[0];
        triangle.vertex[1] = vertices[i];
        triangle.vertex[2] = vertices[i + 1u];
        int64_t area = voodka::engine::render::edgeFunction(
            triangle.vertex[0], triangle.vertex[1], triangle.vertex[2].x,
            triangle.vertex[2].y);
        if (area == 0) continue;
        if (area < 0) {
            if (area == std::numeric_limits<int64_t>::min())
                return VOODKA_SPRITE_STATUS_INVALID;
            std::swap(triangle.vertex[1], triangle.vertex[2]);
            area = -area;
        }
        if (!voodka::engine::render::areTriangleCoordinatesSafeForEdgeMath(
                triangle.vertex))
            return VOODKA_SPRITE_STATUS_INVALID;
        voodka::engine::render::initializeTriangleRasterSetup(
            triangle.setup, triangle.vertex, area, false,
            command.source_width, command.source_height);

        const auto& gradient = triangle.setup.attributeGradients;
        double qMin = triangle.vertex[0].invDepth;
        double qMax = qMin;
        double maxAbsUOverQ = std::abs(triangle.vertex[0].uOverDepth);
        double maxAbsVOverQ = std::abs(triangle.vertex[0].vOverDepth);
        for (size_t vertex = 1; vertex < 3; ++vertex) {
            qMin = std::min(qMin, triangle.vertex[vertex].invDepth);
            qMax = std::max(qMax, triangle.vertex[vertex].invDepth);
            maxAbsUOverQ = std::max(
                maxAbsUOverQ,
                std::abs(triangle.vertex[vertex].uOverDepth));
            maxAbsVOverQ = std::max(
                maxAbsVOverQ,
                std::abs(triangle.vertex[vertex].vOverDepth));
        }
        if (command.sampler == VOODKA_SPRITE_FILTER_TRILINEAR &&
            (command.source_width > 1 || command.source_height > 1)) {
            const double denominator = qMin * qMin;
            if (!(denominator > 0.0) || !std::isfinite(denominator))
                return VOODKA_SPRITE_STATUS_INVALID;
            const double duDxBound =
                (std::abs(gradient.uOverDepthDx) * qMax +
                 maxAbsUOverQ * std::abs(gradient.reciprocalDepthDx)) /
                denominator;
            const double duDyBound =
                (std::abs(gradient.uOverDepthDy) * qMax +
                 maxAbsUOverQ * std::abs(gradient.reciprocalDepthDy)) /
                denominator;
            const double dvDxBound =
                (std::abs(gradient.vOverDepthDx) * qMax +
                 maxAbsVOverQ * std::abs(gradient.reciprocalDepthDx)) /
                denominator;
            const double dvDyBound =
                (std::abs(gradient.vOverDepthDy) * qMax +
                 maxAbsVOverQ * std::abs(gradient.reciprocalDepthDy)) /
                denominator;
            const double footprintBound = std::max(
                std::hypot(duDxBound, dvDxBound),
                std::hypot(duDyBound, dvDyBound));
            if (!std::isfinite(footprintBound))
                return VOODKA_SPRITE_STATUS_INVALID;
            requiresMipChain = requiresMipChain || footprintBound > 1.0;
        }
        triangles[triangleCount++] = triangle;
    }
    if (triangleCount == 0) return VOODKA_SPRITE_STATUS_CLIPPED;

    std::shared_ptr<const SpriteMipChain> mipChain;
    if (requiresMipChain) {
        mipChain = spriteMipChain(asset, command);
        if (!mipChain) return VOODKA_SPRITE_STATUS_INVALID;
    }

    static constexpr int32_t kBinarySampleOffset = 128;
    const uint32_t sampleCount =
        command.coverage_mode == VOODKA_SPRITE_COVERAGE_BINARY ? 1u : 4u;
    const bool singleShadeCoverage = command.coverage_mode ==
        VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2;
    static constexpr int32_t kSampleOffsetX[4] = {64, 192, 64, 192};
    static constexpr int32_t kSampleOffsetY[4] = {64, 64, 192, 192};
    static constexpr size_t kEdgeStartVertex[3] = {1, 2, 0};
    int64_t edgeAtRowStart[4][kMaximumTriangles][3]{};
    int64_t edgeAtSample[4][kMaximumTriangles][3]{};
    double rowQ[kMaximumTriangles]{};
    double rowUOverQ[kMaximumTriangles]{};
    double rowVOverQ[kMaximumTriangles]{};
    double sampleQOffset[kMaximumTriangles][4]{};
    double sampleUOverQOffset[kMaximumTriangles][4]{};
    double sampleVOverQOffset[kMaximumTriangles][4]{};
    for (size_t triangleIndex = 0; triangleIndex < triangleCount;
         ++triangleIndex) {
        const Triangle& triangle = triangles[triangleIndex];
        const auto& gradient = triangle.setup.attributeGradients;
        const ScreenVertex& anchor = triangle.vertex[0];
        const double deltaX = bounds.left + 0.5 - anchor.x / 256.0;
        const double deltaY = bounds.top + 0.5 - anchor.y / 256.0;
        rowQ[triangleIndex] = anchor.invDepth +
            gradient.reciprocalDepthDx * deltaX +
            gradient.reciprocalDepthDy * deltaY;
        rowUOverQ[triangleIndex] = anchor.uOverDepth +
            gradient.uOverDepthDx * deltaX +
            gradient.uOverDepthDy * deltaY;
        rowVOverQ[triangleIndex] = anchor.vOverDepth +
            gradient.vOverDepthDx * deltaX +
            gradient.vOverDepthDy * deltaY;
        for (uint32_t sampleIndex = 0; sampleIndex < sampleCount;
             ++sampleIndex) {
            const double sampleDeltaX = sampleCount == 1
                ? 0.0 : (kSampleOffsetX[sampleIndex] - kBinarySampleOffset) /
                              256.0;
            const double sampleDeltaY = sampleCount == 1
                ? 0.0 : (kSampleOffsetY[sampleIndex] - kBinarySampleOffset) /
                              256.0;
            sampleQOffset[triangleIndex][sampleIndex] =
                gradient.reciprocalDepthDx * sampleDeltaX +
                gradient.reciprocalDepthDy * sampleDeltaY;
            sampleUOverQOffset[triangleIndex][sampleIndex] =
                gradient.uOverDepthDx * sampleDeltaX +
                gradient.uOverDepthDy * sampleDeltaY;
            sampleVOverQOffset[triangleIndex][sampleIndex] =
                gradient.vOverDepthDx * sampleDeltaX +
                gradient.vOverDepthDy * sampleDeltaY;
        }
    }
    for (uint32_t sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex) {
        const int32_t offsetX = sampleCount == 1
            ? kBinarySampleOffset : kSampleOffsetX[sampleIndex];
        const int32_t offsetY = sampleCount == 1
            ? kBinarySampleOffset : kSampleOffsetY[sampleIndex];
        const int64_t sampleX = static_cast<int64_t>(bounds.left) * 256 +
                                offsetX;
        const int64_t sampleY = static_cast<int64_t>(bounds.top) * 256 +
                                offsetY;
        for (size_t triangleIndex = 0; triangleIndex < triangleCount;
             ++triangleIndex) {
            const Triangle& triangle = triangles[triangleIndex];
            for (size_t edgeIndex = 0; edgeIndex < 3; ++edgeIndex) {
                const ScreenVertex& start =
                    triangle.vertex[kEdgeStartVertex[edgeIndex]];
                const int64_t coefficientX =
                    triangle.setup.edgeStepX[edgeIndex] / 256;
                const int64_t coefficientY =
                    triangle.setup.edgeStepY[edgeIndex] / 256;
                edgeAtRowStart[sampleIndex][triangleIndex][edgeIndex] =
                    coefficientY * (sampleY - start.y) +
                    coefficientX * (sampleX - start.x);
            }
        }
    }

    for (int32_t y = bounds.top; y < bounds.bottom; ++y) {
        std::memcpy(edgeAtSample, edgeAtRowStart, sizeof(edgeAtSample));
        double qAtPixel[kMaximumTriangles]{};
        double uOverQAtPixel[kMaximumTriangles]{};
        double vOverQAtPixel[kMaximumTriangles]{};
        std::copy_n(rowQ, triangleCount, qAtPixel);
        std::copy_n(rowUOverQ, triangleCount, uOverQAtPixel);
        std::copy_n(rowVOverQ, triangleCount, vOverQAtPixel);
        for (int32_t x = bounds.left; x < bounds.right; ++x) {
            const VoodkaRgba16LinearPremultiplied destination =
                readTarget(target, static_cast<uint32_t>(x),
                           static_cast<uint32_t>(y));
            VoodkaRgba16LinearPremultiplied results[4]{
                destination, destination, destination, destination};
            bool pixelTouched = false;
            double nearestWriteDepth =
                std::numeric_limits<double>::infinity();
            double coverageQ = 0.0;
            double coverageUOverQ = 0.0;
            double coverageVOverQ = 0.0;
            uint32_t geometryCoveredSamples = 0;
            size_t coverageShadeTriangle = 0;
            for (uint32_t sampleIndex = 0; sampleIndex < sampleCount;
                 ++sampleIndex) {
                for (size_t triangleIndex = 0;
                     triangleIndex < triangleCount; ++triangleIndex) {
                    const Triangle& triangle = triangles[triangleIndex];
                    const int64_t* edge =
                        edgeAtSample[sampleIndex][triangleIndex];
                    bool inside = true;
                    for (size_t edgeIndex = 0; edgeIndex < 3; ++edgeIndex) {
                        const bool ownsBoundary =
                            (triangle.setup.topLeftMask &
                             (1u << edgeIndex)) != 0;
                        if (edge[edgeIndex] < 0 ||
                            (edge[edgeIndex] == 0 && !ownsBoundary)) {
                            inside = false;
                            break;
                        }
                    }
                    if (!inside) continue;

                    const double q = qAtPixel[triangleIndex] +
                                     sampleQOffset[triangleIndex][sampleIndex];
                    const double uOverQ = uOverQAtPixel[triangleIndex] +
                        sampleUOverQOffset[triangleIndex][sampleIndex];
                    const double vOverQ = vOverQAtPixel[triangleIndex] +
                        sampleVOverQOffset[triangleIndex][sampleIndex];
                    if (!(q > 0.0) || !std::isfinite(q)) break;
                    const double z = 1.0 / q;
                    if (!std::isfinite(z) || z <= 0.0) break;
                    if (command.depth_policy != VOODKA_SPRITE_DEPTH_DISABLED &&
                        !(z < readDepth(target, static_cast<uint32_t>(x),
                                        static_cast<uint32_t>(y))))
                        break;

                    if (singleShadeCoverage) {
                        if (geometryCoveredSamples == 0)
                            coverageShadeTriangle = triangleIndex;
                        coverageQ += q;
                        coverageUOverQ += uOverQ;
                        coverageVOverQ += vOverQ;
                        ++geometryCoveredSamples;
                        nearestWriteDepth = std::min(nearestWriteDepth, z);
                        break;
                    }

                    const double u = uOverQ / q;
                    const double v = vOverQ / q;
                    VoodkaRgba16LinearPremultiplied source{};
                    if (u >= 0.0 && v >= 0.0 &&
                        u < command.source_width &&
                        v < command.source_height) {
                        int64_t uQ32 = 0;
                        int64_t vQ32 = 0;
                        if (!q32FromDouble(u, uQ32) ||
                            !q32FromDouble(v, vQ32))
                            return VOODKA_SPRITE_STATUS_INVALID;
                        double lod = 0.0;
                        if (command.sampler ==
                                VOODKA_SPRITE_FILTER_TRILINEAR && mipChain) {
                            const auto& gradients =
                                triangle.setup.attributeGradients;
                            const double inverseQSquared = 1.0 / (q * q);
                            const double duDx =
                                (gradients.uOverDepthDx * q -
                                 uOverQ * gradients.reciprocalDepthDx) *
                                inverseQSquared;
                            const double duDy =
                                (gradients.uOverDepthDy * q -
                                 uOverQ * gradients.reciprocalDepthDy) *
                                inverseQSquared;
                            const double dvDx =
                                (gradients.vOverDepthDx * q -
                                 vOverQ * gradients.reciprocalDepthDx) *
                                inverseQSquared;
                            const double dvDy =
                                (gradients.vOverDepthDy * q -
                                 vOverQ * gradients.reciprocalDepthDy) *
                                inverseQSquared;
                            const double footprint = std::max(
                                std::hypot(duDx, dvDx),
                                std::hypot(duDy, dvDy));
                            if (!std::isfinite(footprint))
                                return VOODKA_SPRITE_STATUS_INVALID;
                            if (footprint > 1.0)
                                lod = std::min(
                                    std::log2(footprint),
                                    static_cast<double>(mipChain->levels.size()));
                        }
                        source = sample(asset, command, uQ32, vQ32,
                                        mipChain.get(), lod);
                    }
                    if (source.a != 0) {
                        applyTint(source, command);
                        if (source.a != 0) {
                            VoodkaRgba16LinearPremultiplied composited =
                                destination;
                            blendPremultiplied(
                                source, composited, command.blend_mode,
                                command.source_factor,
                                command.destination_factor);
                            results[sampleIndex] = composited;
                            pixelTouched = true;
                            nearestWriteDepth = std::min(nearestWriteDepth, z);
                        }
                    }
                    break; // Convex fan triangles have single-sample ownership.
                }
            }

            if (singleShadeCoverage && geometryCoveredSamples != 0) {
                const double sampleCountReciprocal =
                    1.0 / geometryCoveredSamples;
                const double q = coverageQ * sampleCountReciprocal;
                const double uOverQ = coverageUOverQ * sampleCountReciprocal;
                const double vOverQ = coverageVOverQ * sampleCountReciprocal;
                const double u = uOverQ / q;
                const double v = vOverQ / q;
                VoodkaRgba16LinearPremultiplied source{};
                if (u >= 0.0 && v >= 0.0 && u < command.source_width &&
                    v < command.source_height) {
                    int64_t uQ32 = 0;
                    int64_t vQ32 = 0;
                    if (!q32FromDouble(u, uQ32) ||
                        !q32FromDouble(v, vQ32))
                        return VOODKA_SPRITE_STATUS_INVALID;
                    double lod = 0.0;
                    const Triangle& triangle =
                        triangles[coverageShadeTriangle];
                    if (command.sampler ==
                            VOODKA_SPRITE_FILTER_TRILINEAR && mipChain) {
                        const auto& gradients =
                            triangle.setup.attributeGradients;
                        const double inverseQSquared = 1.0 / (q * q);
                        const double duDx =
                            (gradients.uOverDepthDx * q -
                             uOverQ * gradients.reciprocalDepthDx) *
                            inverseQSquared;
                        const double duDy =
                            (gradients.uOverDepthDy * q -
                             uOverQ * gradients.reciprocalDepthDy) *
                            inverseQSquared;
                        const double dvDx =
                            (gradients.vOverDepthDx * q -
                             vOverQ * gradients.reciprocalDepthDx) *
                            inverseQSquared;
                        const double dvDy =
                            (gradients.vOverDepthDy * q -
                             vOverQ * gradients.reciprocalDepthDy) *
                            inverseQSquared;
                        const double footprint = std::max(
                            std::hypot(duDx, dvDx),
                            std::hypot(duDy, dvDy));
                        if (!std::isfinite(footprint))
                            return VOODKA_SPRITE_STATUS_INVALID;
                        if (footprint > 1.0)
                            lod = std::min(
                                std::log2(footprint),
                                static_cast<double>(mipChain->levels.size()));
                    }
                    source = sample(asset, command, uQ32, vQ32,
                                    mipChain.get(), lod);
                }
                if (source.a != 0) {
                    applyTint(source, command);
                    if (source.a != 0) {
                        VoodkaRgba16LinearPremultiplied composited =
                            destination;
                        blendPremultiplied(
                            source, composited, command.blend_mode,
                            command.source_factor,
                            command.destination_factor);
                        static constexpr uint16_t coverageWeights[5]{
                            0, 16384, 32768, 49151, 65535};
                        composited = lerpColor(
                            destination, composited,
                            coverageWeights[geometryCoveredSamples]);
                        for (auto& result : results) result = composited;
                        pixelTouched = true;
                    }
                }
            }

            if (x + 1 < bounds.right) {
                for (uint32_t sampleIndex = 0; sampleIndex < sampleCount;
                     ++sampleIndex)
                    for (size_t triangleIndex = 0;
                         triangleIndex < triangleCount; ++triangleIndex)
                        for (size_t edgeIndex = 0; edgeIndex < 3; ++edgeIndex)
                            edgeAtSample[sampleIndex][triangleIndex][edgeIndex] +=
                                triangles[triangleIndex].setup.edgeStepX[edgeIndex];
                for (size_t triangleIndex = 0; triangleIndex < triangleCount;
                     ++triangleIndex) {
                    qAtPixel[triangleIndex] +=
                        triangles[triangleIndex].setup.attributeGradients
                            .reciprocalDepthDx;
                    uOverQAtPixel[triangleIndex] +=
                        triangles[triangleIndex].setup.attributeGradients
                            .uOverDepthDx;
                    vOverQAtPixel[triangleIndex] +=
                        triangles[triangleIndex].setup.attributeGradients
                            .vOverDepthDx;
                }
            }
            if (!pixelTouched) continue;
            VoodkaRgba16LinearPremultiplied output{};
            uint64_t sum[4]{};
            for (uint32_t sampleIndex = 0; sampleIndex < sampleCount;
                 ++sampleIndex) {
                sum[0] += results[sampleIndex].r;
                sum[1] += results[sampleIndex].g;
                sum[2] += results[sampleIndex].b;
                sum[3] += results[sampleIndex].a;
            }
            output.r = static_cast<uint16_t>(
                (sum[0] + sampleCount / 2u) / sampleCount);
            output.g = static_cast<uint16_t>(
                (sum[1] + sampleCount / 2u) / sampleCount);
            output.b = static_cast<uint16_t>(
                (sum[2] + sampleCount / 2u) / sampleCount);
            output.a = static_cast<uint16_t>(
                (sum[3] + sampleCount / 2u) / sampleCount);
            output.r = std::min(output.r, output.a);
            output.g = std::min(output.g, output.a);
            output.b = std::min(output.b, output.a);
            writeTarget(target, static_cast<uint32_t>(x),
                        static_cast<uint32_t>(y), output);
            if (command.depth_policy == VOODKA_SPRITE_DEPTH_TEST_WRITE &&
                std::isfinite(nearestWriteDepth))
                writeDepth(target, static_cast<uint32_t>(x),
                           static_cast<uint32_t>(y),
                           static_cast<float>(nearestWriteDepth));
        }
        for (uint32_t sampleIndex = 0; sampleIndex < sampleCount;
             ++sampleIndex)
            for (size_t triangleIndex = 0; triangleIndex < triangleCount;
                 ++triangleIndex)
                for (size_t edgeIndex = 0; edgeIndex < 3; ++edgeIndex)
                    edgeAtRowStart[sampleIndex][triangleIndex][edgeIndex] +=
                        triangles[triangleIndex].setup.edgeStepY[edgeIndex];
        for (size_t triangleIndex = 0; triangleIndex < triangleCount;
             ++triangleIndex) {
            rowQ[triangleIndex] +=
                triangles[triangleIndex].setup.attributeGradients
                    .reciprocalDepthDy;
            rowUOverQ[triangleIndex] +=
                triangles[triangleIndex].setup.attributeGradients
                    .uOverDepthDy;
            rowVOverQ[triangleIndex] +=
                triangles[triangleIndex].setup.attributeGradients
                    .vOverDepthDy;
        }
    }
    return VOODKA_SPRITE_STATUS_DRAWN;
}

uint32_t validateSpriteCommandScalarV1(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command,
    uint32_t targetWidth, uint32_t targetHeight,
    uint32_t targetDepthFormat) noexcept {
    if (!validAsset(asset) || targetWidth == 0 || targetHeight == 0 ||
        targetWidth > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
        targetHeight > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()))
        return VOODKA_SPRITE_STATUS_INVALID;
    VoodkaSpriteTargetV1 boundsTarget{};
    boundsTarget.struct_size = sizeof(boundsTarget);
    boundsTarget.version = VOODKA_SPRITE_TARGET_VERSION_1;
    boundsTarget.width = targetWidth;
    boundsTarget.height = targetHeight;
    boundsTarget.pixel_format = VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED;
    boundsTarget.depth_format = targetDepthFormat;
    if (!validCommand(asset, command, boundsTarget))
        return VOODKA_SPRITE_STATUS_INVALID;
    Bounds bounds{};
    double inverse[4]{};
    return compositeBounds(command, boundsTarget, bounds, inverse);
}

uint32_t compositeIndexedSpriteSrgb8OpaqueV1(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command,
    VoodkaSpriteRgba8SrgbTargetV1& target) noexcept {
    if (!validAsset(asset) || !validRgba8SrgbTarget(target) ||
        asset.pixel_format != VOODKA_SPRITE_PIXEL_INDEX8 ||
        command.struct_size != sizeof(command) ||
        command.version != VOODKA_SPRITE_COMMAND_VERSION_1 ||
        !allZero(command.reserved, 2) ||
        command.source_width == 0 || command.source_height == 0 ||
        command.source_x > asset.width || command.source_y > asset.height ||
        command.source_width > asset.width - command.source_x ||
        command.source_height > asset.height - command.source_y ||
        command.clip_right < command.clip_left ||
        command.clip_bottom < command.clip_top ||
        command.sampler != VOODKA_SPRITE_FILTER_NEAREST ||
        command.blend_mode != VOODKA_SPRITE_BLEND_SOURCE_OVER ||
        command.coverage_mode != VOODKA_SPRITE_COVERAGE_BINARY ||
        command.depth_policy != VOODKA_SPRITE_DEPTH_DISABLED ||
        command.index_operation > VOODKA_SPRITE_INDEX_ADD_OFFSET ||
        (command.flags & ~VOODKA_SPRITE_COMMAND_FLAG_PIXEL_ART_SNAP) != 0 ||
        command.transform[0] != 1.0 || command.transform[1] != 0.0 ||
        !std::isfinite(command.transform[2]) ||
        std::trunc(command.transform[2]) != command.transform[2] ||
        command.transform[3] != 0.0 || command.transform[4] != 1.0 ||
        !std::isfinite(command.transform[5]) ||
        std::trunc(command.transform[5]) != command.transform[5])
        return VOODKA_SPRITE_STATUS_INVALID;
    for (uint16_t tint : command.tint_linear_rgba)
        if (tint != 65535) return VOODKA_SPRITE_STATUS_INVALID;
    if (addressRangesOverlap(asset.pixels, asset.byte_length,
                             target.pixels, target.byte_length) ||
        addressRangesOverlap(asset.palette, asset.palette_byte_length,
                             target.pixels, target.byte_length))
        return VOODKA_SPRITE_STATUS_INVALID;

    const double destinationX = command.transform[2];
    const double destinationY = command.transform[5];
    if (destinationX < std::numeric_limits<int32_t>::min() ||
        destinationX > std::numeric_limits<int32_t>::max() ||
        destinationY < std::numeric_limits<int32_t>::min() ||
        destinationY > std::numeric_limits<int32_t>::max())
        return VOODKA_SPRITE_STATUS_INVALID;
    const int64_t originX = static_cast<int64_t>(destinationX);
    const int64_t originY = static_cast<int64_t>(destinationY);
    const int64_t left = std::max<int64_t>(
        {0, command.clip_left, originX});
    const int64_t top = std::max<int64_t>(
        {0, command.clip_top, originY});
    const int64_t right = std::min<int64_t>(
        {static_cast<int64_t>(target.width), command.clip_right,
         originX + command.source_width});
    const int64_t bottom = std::min<int64_t>(
        {static_cast<int64_t>(target.height), command.clip_bottom,
         originY + command.source_height});
    if (left >= right || top >= bottom) return VOODKA_SPRITE_STATUS_CLIPPED;

    const uint32_t sourceX = command.source_x +
        static_cast<uint32_t>(left - originX);
    const uint32_t sourceY = command.source_y +
        static_cast<uint32_t>(top - originY);
    const uint32_t drawWidth = static_cast<uint32_t>(right - left);
    const uint32_t drawHeight = static_cast<uint32_t>(bottom - top);
    for (uint32_t row = 0; row < drawHeight; ++row) {
        const uint8_t* source = asset.pixels +
            static_cast<size_t>(sourceY + row) * asset.row_stride_bytes +
            sourceX;
        uint8_t* destination = target.pixels +
            static_cast<size_t>(top + row) * target.row_stride_bytes +
            static_cast<size_t>(left) * 4u;
        for (uint32_t column = 0; column < drawWidth; ++column) {
            const uint8_t sourceIndex = source[column];
            if (asset.alpha_mode == VOODKA_SPRITE_ALPHA_COLOR_KEY &&
                sourceIndex == static_cast<uint8_t>(asset.key_index))
                continue;
            const uint8_t paletteIndex = command.index_operation ==
                    VOODKA_SPRITE_INDEX_ADD_OFFSET
                ? static_cast<uint8_t>(sourceIndex + command.index_offset)
                : sourceIndex;
            const uint8_t* color = asset.palette +
                static_cast<size_t>(paletteIndex) * 3u;
            uint8_t* pixel = destination + static_cast<size_t>(column) * 4u;
            pixel[0] = paletteComponentSrgb8(asset, color[0]);
            pixel[1] = paletteComponentSrgb8(asset, color[1]);
            pixel[2] = paletteComponentSrgb8(asset, color[2]);
            pixel[3] = 255;
        }
    }
    return VOODKA_SPRITE_STATUS_DRAWN;
}

}  // namespace voodka::render

extern "C" uint32_t voodka_sprite_composite_scalar_v1(
    const VoodkaSpriteAssetViewV1* asset,
    const VoodkaSpriteCommandV1* command,
    VoodkaSpriteTargetV1* target) {
    if (!asset || !command || !target) return VOODKA_SPRITE_STATUS_INVALID;
    return voodka::render::compositeSpriteScalarV1(*asset, *command, *target);
}

extern "C" uint32_t voodka_sprite_validate_v1(
    const VoodkaSpriteAssetViewV1* asset,
    const VoodkaSpriteCommandV1* command,
    uint32_t targetWidth, uint32_t targetHeight,
    uint32_t targetDepthFormat) {
    if (!asset || !command) return VOODKA_SPRITE_STATUS_INVALID;
    return voodka::render::validateSpriteCommandScalarV1(
        *asset, *command, targetWidth, targetHeight, targetDepthFormat);
}

extern "C" uint16_t voodka_srgb8_to_linear16_v1(uint8_t value) {
    return voodka::render::srgbToLinearQ16V1()[value];
}

extern "C" uint8_t voodka_linear16_to_srgb8_v1(uint16_t value) {
    return voodka::render::linearQ16ToSrgb8V1()[value];
}
