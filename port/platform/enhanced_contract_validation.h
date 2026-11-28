#ifndef VOODKA_ENHANCED_CONTRACT_VALIDATION_H
#define VOODKA_ENHANCED_CONTRACT_VALIDATION_H

#include "enhanced_renderer.h"

namespace voodka {
namespace enhanced {
namespace contract {

bool hasValidImageStorage(const uint8_t* pixels, uint64_t byteLength,
                          uint32_t width, uint32_t height,
                          uint32_t rowStride, uint32_t format);
bool isValidTextureViewV1(const VoodkaEnhancedTextureViewV1& view);
bool isValidSamplerStateV1(const VoodkaEnhancedSamplerStateV1& sampler);
bool isValidSamplerStateV2(const VoodkaEnhancedSamplerStateV2& sampler);
bool isValidFrameQualityV1(const VoodkaEnhancedFrameQualityV1& quality);
VoodkaEnhancedSamplerStateV1 defaultSamplerState();
bool isValidProjectedSceneProfileV1(
    const VoodkaEnhancedProjectedSceneProfileV1* profile, uint32_t sceneId);
bool isValidCameraProjectionV1(
    const VoodkaEnhancedCameraProjectionV1* profile);

}  // namespace contract
}  // namespace enhanced
}  // namespace voodka

#endif
