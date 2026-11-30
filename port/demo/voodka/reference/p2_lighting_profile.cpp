#include "p2_lighting_profile.h"

#include "scene_geometry_policy.h"

#include <algorithm>
#include <cmath>

namespace voodka::demo::reference::lighting_profile {
namespace {

namespace sceneGeometry = voodka::demo::reference;

/* P2 world-record texture slots from WORLD_ARCHITECTURE.md §10.1. Slot 5 is
 * the historical normal-derived environment lookup, not an albedo texture. */
constexpr uint32_t kP2WaterTextureSlot = 0;
constexpr uint32_t kP2FirstSurfaceTextureSlot = 1;
constexpr uint32_t kP2LastSurfaceTextureSlot = 4;
constexpr uint32_t kP2LegacyEnvironmentTextureSlot = 5;
constexpr uint32_t kP2RequiredTextureSlotCount =
    kP2LegacyEnvironmentTextureSlot + 1;

constexpr uint64_t kP2MaterialStableIdBase = 0x5032000000000000ull;
constexpr uint64_t kP2AmbientLightStableId = 0x5032000000000001ull;
constexpr uint64_t kP2CameraLightStableId = 0x5032000000000002ull;
constexpr uint64_t kP2SceneRevision = 1;
constexpr uint64_t kP2LightingRevision = 1;
constexpr uint64_t kP2MaterialRevision = 1;
constexpr uint64_t kP2MaterialStableIdSlotOffset = 1;
constexpr float kP2MaterialBaseColorLinear = 1.0f;

constexpr std::array<float, 3> kP2AmbientColorLinear{0.58f, 0.72f, 1.0f};
constexpr std::array<float, 3> kP2CameraLightColorLinear{1.0f, 0.94f, 0.82f};

/* Preview values use SI units but are display-oriented artist inputs. The
 * 1996 demo has no authored radiometry, exposure, or world-space sun record. */
constexpr float kP2CameraLightIntensityWattsPerSteradian = 1600.0f;
constexpr float kP2CameraLightRangeMeters = 96.0f;
constexpr float kP2CameraLightSourceRadiusMeters = 0.1f;
constexpr float kP2SkyIrradianceWattsPerSquareMeter = 0.8f;
constexpr float kP2SurfaceRoughness = 0.76f;
constexpr float kP2SurfaceIndexOfRefraction = 1.5f;
constexpr float kP2PreviewExposureScale = 1.0f;
constexpr float kP2DepthBiasMeters = 0.02f;
constexpr float kP2DepthSlopeBiasScale = 1.0f;
constexpr float kP2MaximumDepthBiasMeters = 0.5f;

VoodkaEnhancedLightingMaterialV1 makeMaterial(uint32_t slot) {
    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model =
        slot != kP2WaterTextureSlot &&
                slot >= kP2FirstSurfaceTextureSlot &&
                slot <= kP2LastSurfaceTextureSlot
            ? VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS
            : VK_ENHANCED_LIGHTING_MODEL_UNLIT;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_NONE;
    material.stable_id =
        kP2MaterialStableIdBase + slot + kP2MaterialStableIdSlotOffset;
    material.revision = kP2MaterialRevision;
    for (float& component : material.base_color_linear_rgba)
        component = kP2MaterialBaseColorLinear;
    material.roughness_factor = kP2SurfaceRoughness;
    material.index_of_refraction = kP2SurfaceIndexOfRefraction;
    return material;
}

VoodkaEnhancedLightingLightV1 makeAmbientLight() {
    VoodkaEnhancedLightingLightV1 light{};
    light.struct_size = sizeof(light);
    light.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    light.type = VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE;
    light.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    light.stable_id = kP2AmbientLightStableId;
    light.revision = kP2LightingRevision;
    std::copy_n(kP2AmbientColorLinear.begin(), kP2AmbientColorLinear.size(),
                light.color_linear_rgb);
    light.radiometric_value = kP2SkyIrradianceWattsPerSquareMeter;
    return light;
}

VoodkaEnhancedLightingLightV1 makeCameraLight(
    const float positionWorldMeters[3]) {
    VoodkaEnhancedLightingLightV1 light{};
    light.struct_size = sizeof(light);
    light.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    light.type = VK_ENHANCED_LIGHTING_LIGHT_POINT;
    light.mobility = VK_ENHANCED_LIGHTING_MOBILITY_DYNAMIC;
    /* A camera-coincident point source reaches an opaque visible sample along
     * the same unoccluded segment used by camera visibility. BVH shadow rays
     * would therefore duplicate the depth test for this profile. */
    light.casts_shadow = 0;
    light.stable_id = kP2CameraLightStableId;
    light.revision = kP2LightingRevision;
    std::copy_n(positionWorldMeters, 3, light.position_world_m);
    std::copy_n(kP2CameraLightColorLinear.begin(),
                kP2CameraLightColorLinear.size(),
                light.color_linear_rgb);
    light.radiometric_value =
        kP2CameraLightIntensityWattsPerSteradian;
    light.range_m = kP2CameraLightRangeMeters;
    light.source_radius_m = kP2CameraLightSourceRadiusMeters;
    return light;
}

} // namespace

bool buildP2DaylightPreviewFrameV1(
    uint32_t textureSlotCount, uint64_t frameId,
    const float cameraPositionWorldMeters[3],
    P2DaylightPreviewFrameV1& output) {
    if (textureSlotCount != VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY ||
        textureSlotCount < kP2RequiredTextureSlotCount || frameId == 0 ||
        !cameraPositionWorldMeters)
        return false;
    for (size_t axis = 0; axis < 3; ++axis)
        if (!std::isfinite(cameraPositionWorldMeters[axis])) return false;

    output = {};
    for (uint32_t slot = 0; slot < textureSlotCount; ++slot)
        output.materials[slot] = makeMaterial(slot);
    output.lights[0] = makeAmbientLight();
    output.lights[1] = makeCameraLight(cameraPositionWorldMeters);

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
    frame.scene_revision = kP2SceneRevision;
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
        VK_ENHANCED_P2_SOURCE_UNITS_PER_METER);
    frame.depth.far_m = static_cast<float>(
        sceneGeometry::kVoodkaFarDepth /
        VK_ENHANCED_P2_SOURCE_UNITS_PER_METER);
    frame.depth.constant_bias_m = kP2DepthBiasMeters;
    frame.depth.slope_bias_scale = kP2DepthSlopeBiasScale;
    frame.depth.max_bias_m = kP2MaximumDepthBiasMeters;

    VoodkaEnhancedLightingResolveV1& resolve = output.resolve;
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    std::copy_n(cameraPositionWorldMeters, 3,
                resolve.camera_position_world_m);
    resolve.exposure_scale = kP2PreviewExposureScale;

    return vk_enhanced_lighting_validate_frame_v1(&frame) ==
               VK_ENHANCED_LIGHTING_VALID &&
           vk_enhanced_lighting_validate_resolve_v1(&resolve) ==
               VK_ENHANCED_LIGHTING_VALID;
}

} // namespace voodka::demo::reference::lighting_profile
