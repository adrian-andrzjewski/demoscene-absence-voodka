#include "sprite_validation.h"

#include <cmath>
#include <limits>

namespace voodka {
namespace render {

namespace {
constexpr double kMaximumTransformValue = 1.0e9;
constexpr double kMinimumDeterminant = 1.0e-18;
}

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
                  bool projective) noexcept {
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
          !factorValid(command.destination_factor))))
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

}  // namespace render
}  // namespace voodka
