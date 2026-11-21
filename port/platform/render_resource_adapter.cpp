#include "render_resource_adapter.h"

#include <limits>

namespace voodka {
namespace render {
namespace {

bool isValidRenderTextureViewV1(
    const VoodkaRenderTextureViewV1& view) noexcept {
    return view.struct_size >= VK_RENDER_TEXTURE_VIEW_V1_SIZE &&
           view.version == VK_RENDER_TEXTURE_VIEW_VERSION_1 &&
           view.reserved == 0 &&
           (view.flags & ~VK_RENDER_VIEW_FLAG_PALETTE_DEPENDENT) == 0 &&
           hasValidPixelStorageV1(view.pixels, view.byte_length, view.width,
                                  view.height, view.row_stride_bytes,
                                  view.format);
}

bool mapFilter(uint32_t filter, uint32_t* enhancedFilter) noexcept {
    if (!enhancedFilter) return false;
    switch (filter) {
        case VK_RENDER_SAMPLER_FILTER_INHERIT:
            *enhancedFilter = VK_ENHANCED_SAMPLER_FILTER_INHERIT;
            return true;
        case VK_RENDER_SAMPLER_FILTER_NEAREST:
            *enhancedFilter = VK_ENHANCED_SAMPLER_FILTER_NEAREST;
            return true;
        case VK_RENDER_SAMPLER_FILTER_BILINEAR:
            *enhancedFilter = VK_ENHANCED_SAMPLER_FILTER_BILINEAR;
            return true;
        case VK_RENDER_SAMPLER_FILTER_TRILINEAR:
            *enhancedFilter = VK_ENHANCED_SAMPLER_FILTER_TRILINEAR;
            return true;
        case VK_RENDER_SAMPLER_FILTER_ANISOTROPIC:
            *enhancedFilter = VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC;
            return true;
        case VK_RENDER_SAMPLER_FILTER_EWA:
            *enhancedFilter = VK_ENHANCED_SAMPLER_FILTER_EWA;
            return true;
        default:
            return false;
    }
}

bool mapWrap(uint32_t wrap, uint32_t* enhancedWrap) noexcept {
    if (!enhancedWrap) return false;
    switch (wrap) {
        case VK_RENDER_WRAP_REPEAT:
            *enhancedWrap = VK_ENHANCED_WRAP_REPEAT;
            return true;
        case VK_RENDER_WRAP_CLAMP:
            *enhancedWrap = VK_ENHANCED_WRAP_CLAMP;
            return true;
        default:
            return false;
    }
}

}  // namespace

bool hasValidPixelStorageV1(const uint8_t* pixels, uint64_t byteLength,
                            uint32_t width, uint32_t height,
                            uint32_t rowStrideBytes,
                            uint32_t pixelFormat) noexcept {
    if (!pixels || width == 0 || height == 0) return false;

    uint64_t bytesPerPixel = 0;
    switch (pixelFormat) {
        case VK_RENDER_PIXEL_FORMAT_INDEX8:
            bytesPerPixel = 1;
            break;
        case VK_RENDER_PIXEL_FORMAT_RGB8:
            bytesPerPixel = 3;
            break;
        case VK_RENDER_PIXEL_FORMAT_RGBA8_SRGB:
            bytesPerPixel = 4;
            break;
        default:
            return false;
    }

    const uint64_t rowBytes = static_cast<uint64_t>(width) * bytesPerPixel;
    if (rowStrideBytes < rowBytes) return false;
    const uint64_t priorRows = static_cast<uint64_t>(height - 1);
    if (priorRows != 0 && rowStrideBytes >
        (std::numeric_limits<uint64_t>::max() - rowBytes) / priorRows)
        return false;
    return priorRows * rowStrideBytes + rowBytes <= byteLength;
}

bool makeLegacyIndexedTextureViewV1(
    const uint8_t* pixels, uint64_t byteLength, uint32_t width,
    uint32_t height, uint32_t rowStrideBytes, uint64_t contentIdentity,
    uint64_t paletteEpoch, VoodkaRenderTextureViewV1* output) noexcept {
    if (!output || !hasValidPixelStorageV1(
                       pixels, byteLength, width, height, rowStrideBytes,
                       VK_RENDER_PIXEL_FORMAT_INDEX8))
        return false;

    VoodkaRenderTextureViewV1 view{};
    view.struct_size = VK_RENDER_TEXTURE_VIEW_V1_SIZE;
    view.version = VK_RENDER_TEXTURE_VIEW_VERSION_1;
    view.pixels = pixels;
    view.byte_length = byteLength;
    view.width = width;
    view.height = height;
    view.row_stride_bytes = rowStrideBytes;
    view.format = VK_RENDER_PIXEL_FORMAT_INDEX8;
    view.flags = VK_RENDER_VIEW_FLAG_PALETTE_DEPENDENT;
    view.content_identity = contentIdentity;
    view.palette_epoch = paletteEpoch;
    *output = view;
    return true;
}

bool toEnhancedTextureViewV1(
    const VoodkaRenderTextureViewV1* source,
    VoodkaEnhancedTextureViewV1* output) noexcept {
    if (!source || !output || !isValidRenderTextureViewV1(*source) ||
        source->format != VK_RENDER_PIXEL_FORMAT_INDEX8)
        return false;

    VoodkaEnhancedTextureViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENHANCED_TEXTURE_VIEW_VERSION_1;
    view.pixels = source->pixels;
    view.byte_length = source->byte_length;
    view.width = source->width;
    view.height = source->height;
    view.row_stride = source->row_stride_bytes;
    view.format = VK_ENHANCED_TEXEL_INDEX8;
    view.palette_identity = source->content_identity;
    view.palette_epoch = source->palette_epoch;
    *output = view;
    return true;
}

bool toEnhancedSamplerStateV1(
    uint32_t filter, uint32_t wrapU, uint32_t wrapV,
    VoodkaEnhancedSamplerStateV1* output) noexcept {
    if (!output) return false;

    VoodkaEnhancedSamplerStateV1 state{};
    state.struct_size = sizeof(state);
    state.version = VK_ENHANCED_SAMPLER_STATE_VERSION_1;
    if (!mapFilter(filter, &state.filter) ||
        !mapWrap(wrapU, &state.wrap_u) ||
        !mapWrap(wrapV, &state.wrap_v))
        return false;
    *output = state;
    return true;
}

}  // namespace render
}  // namespace voodka
