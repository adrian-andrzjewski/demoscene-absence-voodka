#ifndef VOODKA_DEMO_REFERENCE_SCENE_LIGHTING_PROFILES_H
#define VOODKA_DEMO_REFERENCE_SCENE_LIGHTING_PROFILES_H

#include "../render/demo_render_contract.h"
#include "../../../platform/enhanced_lighting_contract.h"

#include <array>
#include <cstdint>

namespace voodka::demo::reference::lighting_profile {

/* Frame-lifetime storage for opt-in scene lighting previews. The renderer
 * copies these arrays synchronously when the frame is configured. */
struct VrWorldCameraLightPreviewFrameV1 {
    std::array<VoodkaEnhancedLightingMaterialV1,
               VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY> materials{};
    std::array<VoodkaEnhancedLightingLightV1, 2> lights{};
    VoodkaEnhancedLightingFrameV1 frame{};
    VoodkaEnhancedLightingResolveV1 resolve{};
};
using P2DaylightPreviewFrameV1 = VrWorldCameraLightPreviewFrameV1;

inline constexpr float kCameraGeometryLightIntensityWattsPerSteradianV1 =
    4.0f;
inline constexpr float kP3CameraGeometryLightIntensityWattsPerSteradianV1 =
    32.0f;
inline constexpr float kCameraGeometryAmbientIrradianceWattsPerSquareMeterV1 =
    2.0f;
/* P1's late indexed palette has very low linear luminance. Its exposure and
 * palette-calibrated ambient fill target the display-oriented bronze palette;
 * the camera emitter and its radiometry remain scene-independent. */
inline constexpr float kP1CameraGeometryExposureScaleV1 = 1.8f;
inline constexpr float kP1CameraGeometryAmbientIrradianceWattsPerSquareMeterV1 =
    3.0f;
inline constexpr std::array<float, 3> kP1CameraGeometryAmbientColorLinearV1{
    0.60f, 0.96f, 0.75f};
inline constexpr std::array<float, 3> kCameraGeometryAmbientColorLinearV1{
    0.68f, 0.78f, 1.0f};
/* P8's legacy ring palette is neutral gray. Keep the camera-source fill
 * neutral too, so the preview adds form without recoloring authored metal. */
inline constexpr std::array<float, 3> kP8CameraGeometryAmbientColorLinearV1{
    1.0f, 1.0f, 1.0f};
inline constexpr float kP3CameraGeometryAmbientIrradianceWattsPerSquareMeterV1 =
    0.15f;

/* The camera-space mesh adapters do not contain authored metric scale. This
 * preview maps 1,000 historical camera-coordinate units to one meter. Keep
 * the conversion named and documented so preview radiometry can be retuned
 * without embedding unit assumptions in rasterization. */
inline constexpr double kCameraGeometrySourceUnitsPerMeterV1 = 1000.0;

using CameraGeometrySourcePreviewFrameV1 =
    VrWorldCameraLightPreviewFrameV1;

bool buildP2DaylightPreviewFrameV1(
    uint32_t textureSlotCount, uint64_t frameId,
    const float cameraPositionWorldMeters[3],
    P2DaylightPreviewFrameV1& output);

bool buildP5CameraLightPreviewFrameV1(
    uint32_t textureSlotCount, uint64_t frameId,
    const float cameraPositionWorldMeters[3],
    VrWorldCameraLightPreviewFrameV1& output);

bool buildCameraGeometrySourcePreviewFrameV1(
    uint32_t sceneId, uint32_t materialCount, uint64_t frameId,
    float nearDepthMeters, float farDepthMeters,
    CameraGeometrySourcePreviewFrameV1& output);

} // namespace voodka::demo::reference::lighting_profile

#endif
