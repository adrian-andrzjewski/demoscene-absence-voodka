#ifndef VOODKA_RENDER_RESOURCE_ADAPTER_H
#define VOODKA_RENDER_RESOURCE_ADAPTER_H

#include "enhanced_renderer.h"

namespace voodka {
namespace render {

bool hasValidPixelStorageV1(const uint8_t* pixels, uint64_t byteLength,
                            uint32_t width, uint32_t height,
                            uint32_t rowStrideBytes,
                            uint32_t pixelFormat) noexcept;

// These adapters describe already-resolved storage; they never load or copy
// archive assets. Outputs remain unchanged when validation or mapping fails.
bool makeLegacyIndexedTextureViewV1(
    const uint8_t* pixels, uint64_t byteLength, uint32_t width,
    uint32_t height, uint32_t rowStrideBytes, uint64_t contentIdentity,
    uint64_t paletteEpoch, VoodkaRenderTextureViewV1* output) noexcept;

// The enhanced rasterizer currently accepts INDEX8 views. Unsupported formats
// and malformed/empty views are rejected before command collection.
bool toEnhancedTextureViewV1(
    const VoodkaRenderTextureViewV1* source,
    VoodkaEnhancedTextureViewV1* output) noexcept;

bool toEnhancedSamplerStateV1(
    uint32_t filter, uint32_t wrapU, uint32_t wrapV,
    VoodkaEnhancedSamplerStateV1* output) noexcept;

}  // namespace render
}  // namespace voodka

#endif  // VOODKA_RENDER_RESOURCE_ADAPTER_H
