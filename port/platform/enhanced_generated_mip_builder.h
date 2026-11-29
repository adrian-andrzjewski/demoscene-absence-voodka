#ifndef VOODKA_ENHANCED_GENERATED_MIP_BUILDER_H
#define VOODKA_ENHANCED_GENERATED_MIP_BUILDER_H

#include "enhanced_generated_mip_cache.h"
#include "enhanced_palette_quantizer.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace voodka::enhanced::mip_builder {

bool calculateLayout(uint32_t width, uint32_t height, uint32_t colorSpace,
                     std::array<GeneratedMipExtent, 32>& extents,
                     uint32_t& levelCount, size_t& payloadBytes);

bool buildLevels(const VoodkaEnhancedTextureViewV1& view,
                 const VoodkaEnhancedSamplerStateV1& sampler,
                 const PaletteQuantizer& palette, uint32_t colorSpace,
                 const std::array<GeneratedMipExtent, 32>& extents,
                 uint32_t levelCount, GeneratedMipChain& chain);

} // namespace voodka::enhanced::mip_builder

#endif
