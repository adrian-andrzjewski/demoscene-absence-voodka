#ifndef VOODKA_DEMO_REFERENCE_P2_LIGHTING_PROFILE_H
#define VOODKA_DEMO_REFERENCE_P2_LIGHTING_PROFILE_H

#include "../render/demo_render_contract.h"
#include "../../../platform/enhanced_lighting_contract.h"

#include <array>
#include <cstdint>

namespace voodka::demo::reference::lighting_profile {

/* Frame-lifetime storage for an opt-in P2/P5 camera-light preview. The
 * renderer copies these arrays synchronously when the frame is configured. */
struct VrWorldCameraLightPreviewFrameV1 {
    std::array<VoodkaEnhancedLightingMaterialV1,
               VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY> materials{};
    std::array<VoodkaEnhancedLightingLightV1, 2> lights{};
    VoodkaEnhancedLightingFrameV1 frame{};
    VoodkaEnhancedLightingResolveV1 resolve{};
};
using P2DaylightPreviewFrameV1 = VrWorldCameraLightPreviewFrameV1;

bool buildP2DaylightPreviewFrameV1(
    uint32_t textureSlotCount, uint64_t frameId,
    const float cameraPositionWorldMeters[3],
    P2DaylightPreviewFrameV1& output);

bool buildP5CameraLightPreviewFrameV1(
    uint32_t textureSlotCount, uint64_t frameId,
    const float cameraPositionWorldMeters[3],
    VrWorldCameraLightPreviewFrameV1& output);

} // namespace voodka::demo::reference::lighting_profile

#endif
