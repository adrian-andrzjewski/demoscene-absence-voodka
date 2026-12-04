#include "scene_lighting_profiles.h"

#include "../render/demo_scene_ids.h"
#include "scene_geometry_policy.h"

#include <algorithm>
#include <cmath>

namespace voodka::demo::reference::lighting_profile {
namespace {

namespace sceneGeometry = voodka::demo::reference;

/* P2/P5 world-record texture slots from WORLD_ARCHITECTURE.md. Slot 0 is the
 * specialized water surface; P2 slot 5 is its legacy environment lookup. */
constexpr uint32_t kP2FirstSurfaceTextureSlot = 1;
constexpr uint32_t kP2LastSurfaceTextureSlot = 4;
constexpr uint32_t kP2LegacyEnvironmentTextureSlot = 5;
constexpr uint32_t kP2RequiredTextureSlotCount =
    kP2LegacyEnvironmentTextureSlot + 1;
constexpr uint32_t kP5FirstSurfaceTextureSlot = 1;
constexpr uint32_t kP5LastSurfaceTextureSlot = 3;
constexpr uint32_t kP5RequiredTextureSlotCount =
    kP5LastSurfaceTextureSlot + 1;

constexpr uint64_t kP2StableIdBase = 0x5032000000000000ull;
constexpr uint64_t kP5StableIdBase = 0x5035000000000000ull;
constexpr uint64_t kP2SceneRevision = 1;
constexpr uint64_t kP5SceneRevision = 1;
constexpr uint64_t kP2LightingRevision = 1;
constexpr uint64_t kP2MaterialRevision = 1;
constexpr uint64_t kP2MaterialStableIdSlotOffset = 1;
constexpr float kP2MaterialBaseColorLinear = 1.0f;

constexpr std::array<float, 3> kP2AmbientColorLinear{0.58f, 0.72f, 1.0f};
constexpr std::array<float, 3> kP2CameraLightColorLinear{1.0f, 0.94f, 0.82f};
constexpr std::array<float, 3> kP5AmbientColorLinear{0.68f, 0.78f, 1.0f};
constexpr std::array<float, 3> kP5CameraLightColorLinear{1.0f, 0.9f, 0.74f};

/* Preview values use SI units but are display-oriented artist inputs. The
 * 1996 demo has no authored radiometry, exposure, or world-space sun record. */
constexpr float kCameraLightSourceRadiusMeters = 1.0f;
/* P2's world-space camera distances need a stronger point source: matched
 * captures showed negligible quantized response at 4 or 32 W/sr, while
 * 8,388,608 W/sr over-brightened the scene. The selected art-directed value
 * improves both the 0x0900 and 0x0B3F exact-trace color comparisons. */
constexpr float kP2CameraLightIntensityWattsPerSteradian = 1048576.0f;
/* P5's legacy indexed palette is already brightly authored. Keep the
 * camera-source preview restrained so it adds surface form without lifting
 * its gold and warm stone materials toward pale yellow. */
constexpr float kP5CameraLightIntensityWattsPerSteradian = 1048576.0f;
constexpr float kWorldCameraLightRangeMeters = static_cast<float>(
    sceneGeometry::kVoodkaFarDepth /
    VK_ENHANCED_VR_WORLD_SOURCE_UNITS_PER_METER);
constexpr float kP2AmbientIrradianceWattsPerSquareMeter = 2.0f;
constexpr float kP5AmbientIrradianceWattsPerSquareMeter = 2.0f;
constexpr float kSurfaceRoughness = 0.76f;
constexpr float kSurfaceIndexOfRefraction = 1.5f;
constexpr float kPreviewExposureScale = 1.0f;
constexpr float kDepthBiasMeters = 0.02f;
constexpr float kDepthSlopeBiasScale = 1.0f;
constexpr float kMaximumDepthBiasMeters = 0.5f;
constexpr uint64_t kCameraGeometryStableIdBase = 0x43414d0000000000ull;
/* Camera-space geometry uses the camera as the coordinate-space origin, so
 * both its view vector and its point-light source are anchored here. */
constexpr std::array<float, 3> kCameraGeometryCameraPositionWorldMeters{
    0.0f, 0.0f, 0.0f};
constexpr std::array<float, 3> kCameraGeometryLightColorLinear{
    1.0f, 0.9f, 0.74f};

uint64_t stableIdBase(uint32_t sceneId) {
    return sceneId == VK_RENDER_SCENE_P2 ? kP2StableIdBase : kP5StableIdBase;
}

bool isLitSurfaceSlot(uint32_t sceneId, uint32_t slot) {
    if (sceneId == VK_RENDER_SCENE_P2)
        return slot >= kP2FirstSurfaceTextureSlot &&
               slot <= kP2LastSurfaceTextureSlot;
    return sceneId == VK_RENDER_SCENE_P5 &&
           slot >= kP5FirstSurfaceTextureSlot &&
           slot <= kP5LastSurfaceTextureSlot;
}

bool isCameraGeometryScene(uint32_t sceneId) {
    return sceneId == VK_RENDER_SCENE_P1 ||
           sceneId == VK_RENDER_SCENE_P3 ||
           sceneId == VK_RENDER_SCENE_P4 ||
           sceneId == VK_RENDER_SCENE_P8;
}

VoodkaEnhancedLightingMaterialV1 makeMaterial(uint32_t sceneId,
                                              uint32_t slot) {
    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model = isLitSurfaceSlot(sceneId, slot)
        ? VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS
        : VK_ENHANCED_LIGHTING_MODEL_UNLIT;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_NONE;
    material.stable_id = stableIdBase(sceneId) + slot +
                         kP2MaterialStableIdSlotOffset;
    material.revision = kP2MaterialRevision;
    for (float& component : material.base_color_linear_rgba)
        component = kP2MaterialBaseColorLinear;
    material.roughness_factor = kSurfaceRoughness;
    material.index_of_refraction = kSurfaceIndexOfRefraction;
    return material;
}

VoodkaEnhancedLightingLightV1 makeAmbientLight(uint32_t sceneId) {
    VoodkaEnhancedLightingLightV1 light{};
    light.struct_size = sizeof(light);
    light.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    light.type = VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE;
    light.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    light.stable_id = stableIdBase(sceneId) + 1u;
    light.revision = kP2LightingRevision;
    const auto& color = sceneId == VK_RENDER_SCENE_P2
        ? kP2AmbientColorLinear
        : kP5AmbientColorLinear;
    std::copy_n(color.begin(), color.size(), light.color_linear_rgb);
    light.radiometric_value = sceneId == VK_RENDER_SCENE_P2
        ? kP2AmbientIrradianceWattsPerSquareMeter
        : kP5AmbientIrradianceWattsPerSquareMeter;
    return light;
}

VoodkaEnhancedLightingLightV1 makeCameraLight(
    uint32_t sceneId, const float positionWorldMeters[3]) {
    VoodkaEnhancedLightingLightV1 light{};
    light.struct_size = sizeof(light);
    light.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    light.type = VK_ENHANCED_LIGHTING_LIGHT_POINT;
    light.mobility = VK_ENHANCED_LIGHTING_MOBILITY_DYNAMIC;
    /* A camera-coincident point source reaches an opaque visible sample along
     * the same unoccluded segment used by camera visibility. BVH shadow rays
     * would therefore duplicate the depth test for this profile. */
    light.casts_shadow = 0;
    light.stable_id = stableIdBase(sceneId) + 2u;
    light.revision = kP2LightingRevision;
    std::copy_n(positionWorldMeters, 3, light.position_world_m);
    const auto& color = sceneId == VK_RENDER_SCENE_P2
        ? kP2CameraLightColorLinear
        : kP5CameraLightColorLinear;
    std::copy_n(color.begin(), color.size(), light.color_linear_rgb);
    light.radiometric_value = sceneId == VK_RENDER_SCENE_P2
        ? kP2CameraLightIntensityWattsPerSteradian
        : kP5CameraLightIntensityWattsPerSteradian;
    light.range_m = kWorldCameraLightRangeMeters;
    light.source_radius_m = kCameraLightSourceRadiusMeters;
    return light;
}

bool buildCameraLightPreviewFrameV1(
    uint32_t sceneId, uint32_t textureSlotCount, uint64_t frameId,
    const float cameraPositionWorldMeters[3],
    VrWorldCameraLightPreviewFrameV1& output) {
    const bool isP2 = sceneId == VK_RENDER_SCENE_P2;
    const bool isP5 = sceneId == VK_RENDER_SCENE_P5;
    if ((!isP2 && !isP5) ||
        textureSlotCount != VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY ||
        textureSlotCount < (isP2 ? kP2RequiredTextureSlotCount
                                 : kP5RequiredTextureSlotCount) ||
        frameId == 0 || !cameraPositionWorldMeters)
        return false;
    for (size_t axis = 0; axis < 3; ++axis)
        if (!std::isfinite(cameraPositionWorldMeters[axis])) return false;

    output = {};
    for (uint32_t slot = 0; slot < textureSlotCount; ++slot)
        output.materials[slot] = makeMaterial(sceneId, slot);
    output.lights[0] = makeAmbientLight(sceneId);
    output.lights[1] = makeCameraLight(sceneId, cameraPositionWorldMeters);

    VoodkaEnhancedLightingFrameV1& frame = output.frame;
    frame.struct_size = sizeof(frame);
    frame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    frame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    frame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    frame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    frame.material_count = textureSlotCount;
    frame.light_count = static_cast<uint32_t>(output.lights.size());
    frame.frame_id = frameId;
    frame.scene_revision = isP2 ? kP2SceneRevision : kP5SceneRevision;
    frame.lighting_revision = kP2LightingRevision;
    frame.materials = output.materials.data();
    frame.materials_byte_length = sizeof(output.materials);
    frame.lights = output.lights.data();
    frame.lights_byte_length = sizeof(output.lights);
    frame.depth.struct_size = sizeof(frame.depth);
    frame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    frame.depth.space = VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    frame.depth.compare =
        VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    frame.depth.near_m = static_cast<float>(
        sceneGeometry::kVoodkaNearDepth /
        VK_ENHANCED_VR_WORLD_SOURCE_UNITS_PER_METER);
    frame.depth.far_m = static_cast<float>(
        sceneGeometry::kVoodkaFarDepth /
        VK_ENHANCED_VR_WORLD_SOURCE_UNITS_PER_METER);
    frame.depth.constant_bias_m = kDepthBiasMeters;
    frame.depth.slope_bias_scale = kDepthSlopeBiasScale;
    frame.depth.max_bias_m = kMaximumDepthBiasMeters;

    VoodkaEnhancedLightingResolveV1& resolve = output.resolve;
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    std::copy_n(cameraPositionWorldMeters, 3,
                resolve.camera_position_world_m);
    resolve.exposure_scale = kPreviewExposureScale;

    return vk_enhanced_lighting_validate_frame_v1(&frame) ==
               VK_ENHANCED_LIGHTING_VALID &&
           vk_enhanced_lighting_validate_resolve_v1(&resolve) ==
               VK_ENHANCED_LIGHTING_VALID;
}

} // namespace

bool buildCameraGeometrySourcePreviewFrameV1(
    uint32_t sceneId, uint32_t materialCount, uint64_t frameId,
    float nearDepthMeters, float farDepthMeters,
    CameraGeometrySourcePreviewFrameV1& output) {
    if (!isCameraGeometryScene(sceneId) || materialCount == 0 ||
        materialCount > output.materials.size() || frameId == 0 ||
        !std::isfinite(nearDepthMeters) ||
        !std::isfinite(farDepthMeters) || !(nearDepthMeters > 0.0f) ||
        !(farDepthMeters > nearDepthMeters))
        return false;

    output = {};
    for (uint32_t index = 0; index < materialCount; ++index) {
        VoodkaEnhancedLightingMaterialV1& material = output.materials[index];
        material.struct_size = sizeof(material);
        material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
        material.shading_model =
            VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
        material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
        material.cull_mode = VK_ENHANCED_LIGHTING_CULL_NONE;
        std::fill_n(material.base_color_linear_rgba, 4, 1.0f);
        /* P3 keeps its authored indexed map + lgmap result as the scene's
         * legacy/base layer. The camera-source BRDF uses that resolved color
         * as reflectance and contributes a separate direct-light response. */
        material.stable_id = kCameraGeometryStableIdBase +
                             static_cast<uint64_t>(sceneId) * 256u + index;
        material.revision = 1;
        material.roughness_factor = kSurfaceRoughness;
        material.index_of_refraction = kSurfaceIndexOfRefraction;
    }

    VoodkaEnhancedLightingLightV1& ambient = output.lights[0];
    ambient.struct_size = sizeof(ambient);
    ambient.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    ambient.type = VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE;
    ambient.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    ambient.stable_id = kCameraGeometryStableIdBase +
                        static_cast<uint64_t>(sceneId) * 256u + 0x80u;
    ambient.revision = 1;
    const auto& ambientColor = sceneId == VK_RENDER_SCENE_P1
        ? kP1CameraGeometryAmbientColorLinearV1
        : sceneId == VK_RENDER_SCENE_P8
            ? kP8CameraGeometryAmbientColorLinearV1
            : kCameraGeometryAmbientColorLinearV1;
    std::copy(ambientColor.begin(), ambientColor.end(),
              ambient.color_linear_rgb);
    ambient.radiometric_value =
        sceneId == VK_RENDER_SCENE_P1
            ? kP1CameraGeometryAmbientIrradianceWattsPerSquareMeterV1
        : sceneId == VK_RENDER_SCENE_P3
            ? kP3CameraGeometryAmbientIrradianceWattsPerSquareMeterV1
            : kCameraGeometryAmbientIrradianceWattsPerSquareMeterV1;

    VoodkaEnhancedLightingLightV1& cameraLight = output.lights[1];
    cameraLight.struct_size = sizeof(cameraLight);
    cameraLight.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    cameraLight.type = VK_ENHANCED_LIGHTING_LIGHT_POINT;
    cameraLight.mobility = VK_ENHANCED_LIGHTING_MOBILITY_DYNAMIC;
    cameraLight.casts_shadow = 0;
    cameraLight.stable_id = kCameraGeometryStableIdBase +
                            static_cast<uint64_t>(sceneId) * 256u + 0x81u;
    cameraLight.revision = 1;
    std::copy(kCameraGeometryLightColorLinear.begin(),
              kCameraGeometryLightColorLinear.end(),
              cameraLight.color_linear_rgb);
    cameraLight.radiometric_value =
        sceneId == VK_RENDER_SCENE_P3
            ? kP3CameraGeometryLightIntensityWattsPerSteradianV1
            : kCameraGeometryLightIntensityWattsPerSteradianV1;
    cameraLight.range_m = farDepthMeters;
    cameraLight.source_radius_m = kCameraLightSourceRadiusMeters;
    std::copy(kCameraGeometryCameraPositionWorldMeters.begin(),
              kCameraGeometryCameraPositionWorldMeters.end(),
              cameraLight.position_world_m);

    VoodkaEnhancedLightingFrameV1& frame = output.frame;
    frame.struct_size = sizeof(frame);
    frame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    frame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    frame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    frame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    frame.material_count = materialCount;
    frame.light_count = static_cast<uint32_t>(output.lights.size());
    frame.frame_id = frameId;
    frame.scene_revision = sceneId;
    frame.lighting_revision = 1;
    frame.materials = output.materials.data();
    frame.materials_byte_length = sizeof(output.materials);
    frame.lights = output.lights.data();
    frame.lights_byte_length = sizeof(output.lights);
    frame.depth.struct_size = sizeof(frame.depth);
    frame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    frame.depth.space = VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    frame.depth.compare =
        VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    frame.depth.near_m = nearDepthMeters;
    frame.depth.far_m = farDepthMeters;
    frame.depth.constant_bias_m = kDepthBiasMeters;
    frame.depth.slope_bias_scale = kDepthSlopeBiasScale;
    frame.depth.max_bias_m = kMaximumDepthBiasMeters;

    VoodkaEnhancedLightingResolveV1& resolve = output.resolve;
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = sceneId == VK_RENDER_SCENE_P3
        ? VK_ENHANCED_LIGHTING_TONE_MAP_LINEAR_CLAMP
        : VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    std::copy(kCameraGeometryCameraPositionWorldMeters.begin(),
              kCameraGeometryCameraPositionWorldMeters.end(),
              resolve.camera_position_world_m);
    resolve.exposure_scale = sceneId == VK_RENDER_SCENE_P1
        ? kP1CameraGeometryExposureScaleV1
        : kPreviewExposureScale;

    return vk_enhanced_lighting_validate_frame_v1(&frame) ==
               VK_ENHANCED_LIGHTING_VALID &&
           vk_enhanced_lighting_validate_resolve_v1(&resolve) ==
               VK_ENHANCED_LIGHTING_VALID;
}

bool buildP2DaylightPreviewFrameV1(
    uint32_t textureSlotCount, uint64_t frameId,
    const float cameraPositionWorldMeters[3],
    P2DaylightPreviewFrameV1& output) {
    return buildCameraLightPreviewFrameV1(
        VK_RENDER_SCENE_P2, textureSlotCount, frameId,
        cameraPositionWorldMeters, output);
}

bool buildP5CameraLightPreviewFrameV1(
    uint32_t textureSlotCount, uint64_t frameId,
    const float cameraPositionWorldMeters[3],
    VrWorldCameraLightPreviewFrameV1& output) {
    return buildCameraLightPreviewFrameV1(
        VK_RENDER_SCENE_P5, textureSlotCount, frameId,
        cameraPositionWorldMeters, output);
}

} // namespace voodka::demo::reference::lighting_profile
