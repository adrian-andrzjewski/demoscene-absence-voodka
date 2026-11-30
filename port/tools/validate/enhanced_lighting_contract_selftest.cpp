#include "../../platform/enhanced_lighting_contract.h"
#include "../../platform/enhanced_light_tile_binner.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

static_assert(sizeof(VoodkaEnhancedLightingDepthV1) ==
              VK_ENHANCED_LIGHTING_DEPTH_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingDepthV1, near_m) == 16);
static_assert(offsetof(VoodkaEnhancedLightingDepthV1, reserved) == 40);
static_assert(sizeof(VoodkaEnhancedShadowSettingsV1) ==
              VK_ENHANCED_SHADOW_SETTINGS_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedShadowSettingsV1,
                       directional_padding_m) == 16);
static_assert(offsetof(VoodkaEnhancedShadowSettingsV1, reserved) == 24);
static_assert(sizeof(VoodkaEnhancedShadowSettingsV2) ==
              VK_ENHANCED_SHADOW_SETTINGS_V2_SIZE);
static_assert(offsetof(VoodkaEnhancedShadowSettingsV2,
                       directional_cascade_count) == 16);
static_assert(offsetof(VoodkaEnhancedShadowSettingsV2,
                       cascade_split_lambda) == 24);
static_assert(offsetof(VoodkaEnhancedShadowSettingsV2, reserved) == 40);
static_assert(sizeof(VoodkaEnhancedLightingMaterialV1) ==
              VK_ENHANCED_LIGHTING_MATERIAL_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingMaterialV1, stable_id) == 32);
static_assert(offsetof(VoodkaEnhancedLightingMaterialV1,
                       base_color_linear_rgba) == 48);
static_assert(offsetof(VoodkaEnhancedLightingMaterialV1,
                       emissive_linear_rgb) == 64);
static_assert(offsetof(VoodkaEnhancedLightingMaterialV1, reserved) == 92);
static_assert(sizeof(VoodkaEnhancedDataTextureViewV1) ==
              VK_ENHANCED_DATA_TEXTURE_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedDataTextureViewV1, pixels) == 8);
static_assert(offsetof(VoodkaEnhancedDataTextureViewV1, width) == 24);
static_assert(offsetof(VoodkaEnhancedDataTextureViewV1, reserved) == 52);
static_assert(sizeof(VoodkaEnhancedLightingSurfaceMapsV1) ==
              VK_ENHANCED_SURFACE_MAPS_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingSurfaceMapsV1,
                       material_stable_id) == 8);
static_assert(offsetof(VoodkaEnhancedLightingSurfaceMapsV1, normal_map) == 32);
static_assert(offsetof(VoodkaEnhancedLightingSurfaceMapsV1, height_map) == 96);
static_assert(sizeof(VoodkaEnhancedLightingLightV1) ==
              VK_ENHANCED_LIGHTING_LIGHT_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingLightV1, stable_id) == 32);
static_assert(offsetof(VoodkaEnhancedLightingLightV1, position_world_m) == 48);
static_assert(offsetof(VoodkaEnhancedLightingLightV1, axis_u_world) == 104);
static_assert(offsetof(VoodkaEnhancedLightingLightV1, reserved) == 136);
static_assert(sizeof(VoodkaEnhancedLightingVertexV1) ==
              VK_ENHANCED_LIGHTING_VERTEX_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingVertexV1, normal_world) == 12);
static_assert(offsetof(VoodkaEnhancedLightingVertexV1,
                       tangent_world_handedness) == 24);
static_assert(offsetof(VoodkaEnhancedLightingVertexV1, uv0) == 40);
static_assert(sizeof(VoodkaEnhancedLightingTriangleV1) ==
              VK_ENHANCED_LIGHTING_TRIANGLE_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingTriangleV1, vertex) == 16);
static_assert(offsetof(VoodkaEnhancedLightingTriangleV1, instance_id) == 184);
static_assert(offsetof(VoodkaEnhancedLightingTriangleV1, reserved) == 208);
static_assert(sizeof(VoodkaEnhancedLightingFrameV1) ==
              VK_ENHANCED_LIGHTING_FRAME_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingFrameV1, frame_id) == 40);
static_assert(offsetof(VoodkaEnhancedLightingFrameV1, materials) == 64);
static_assert(offsetof(VoodkaEnhancedLightingFrameV1, depth) == 96);
static_assert(sizeof(VoodkaEnhancedLightingResolveV1) ==
              VK_ENHANCED_LIGHTING_RESOLVE_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedLightingEnvironmentMipV1) ==
              VK_ENHANCED_LIGHTING_ENVIRONMENT_MIP_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingEnvironmentMipV1, pixels) == 8);
static_assert(offsetof(VoodkaEnhancedLightingEnvironmentMipV1,
                       perceptual_roughness) == 36);
static_assert(sizeof(VoodkaEnhancedLightingEnvironmentV1) ==
              VK_ENHANCED_LIGHTING_ENVIRONMENT_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingEnvironmentV1,
                       diffuse_radiance_sh9_rgb) == 16);
static_assert(offsetof(VoodkaEnhancedLightingEnvironmentV1,
                       specular_mips) == 128);
static_assert(sizeof(VoodkaEnhancedLightingOcclusionMapV1) ==
              VK_ENHANCED_LIGHTING_OCCLUSION_MAP_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingOcclusionMapV1, texture) == 32);
static_assert(sizeof(VoodkaEnhancedLightingGtaoSettingsV1) ==
              VK_ENHANCED_LIGHTING_GTAO_SETTINGS_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedTemporalLightingSettingsV1) ==
              VK_ENHANCED_TEMPORAL_LIGHTING_SETTINGS_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedTemporalMotionV1) ==
              VK_ENHANCED_TEMPORAL_MOTION_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedTemporalMotionMapV1) ==
              VK_ENHANCED_TEMPORAL_MOTION_MAP_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedTemporalLightingStatsV1) ==
              VK_ENHANCED_TEMPORAL_LIGHTING_STATS_V1_SIZE);

namespace {

int failures = 0;

template <typename T>
void setFloatAt(T& value, std::size_t offset, float fieldValue) {
    std::memcpy(reinterpret_cast<unsigned char*>(&value) + offset,
                &fieldValue, sizeof(fieldValue));
}

#define CHECK(expression)                                                     \
    do {                                                                      \
        if (!(expression)) {                                                  \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__,    \
                         #expression);                                        \
            ++failures;                                                       \
        }                                                                     \
    } while (0)

VoodkaEnhancedLightingDepthV1 validDepth() {
    VoodkaEnhancedLightingDepthV1 value{};
    value.struct_size = sizeof(value);
    value.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    value.space = VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    value.compare = VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    value.near_m = 0.1f;
    value.far_m = 1000.0f;
    value.constant_bias_m = 0.001f;
    value.slope_bias_scale = 1.0f;
    value.max_bias_m = 0.05f;
    return value;
}

VoodkaEnhancedLightingMaterialV1 validMaterial() {
    VoodkaEnhancedLightingMaterialV1 value{};
    value.struct_size = sizeof(value);
    value.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    value.shading_model = VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    value.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    value.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
    value.stable_id = 1;
    value.revision = 1;
    value.base_color_linear_rgba[0] = 0.7f;
    value.base_color_linear_rgba[1] = 0.4f;
    value.base_color_linear_rgba[2] = 0.2f;
    value.base_color_linear_rgba[3] = 1.0f;
    value.roughness_factor = 0.5f;
    value.index_of_refraction = 1.5f;
    return value;
}

VoodkaEnhancedLightingLightV1 validLight(uint32_t type) {
    VoodkaEnhancedLightingLightV1 value{};
    value.struct_size = sizeof(value);
    value.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    value.type = type;
    value.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    value.stable_id = 1;
    value.revision = 1;
    value.color_linear_rgb[0] = 1.0f;
    value.color_linear_rgb[1] = 0.8f;
    value.color_linear_rgb[2] = 0.6f;
    value.radiometric_value = 1.0f;
    if (type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL) {
        value.direction_world[1] = -1.0f;
        value.casts_shadow = 1;
    } else if (type == VK_ENHANCED_LIGHTING_LIGHT_POINT) {
        value.position_world_m[1] = 2.0f;
        value.range_m = 20.0f;
        value.source_radius_m = 0.1f;
        value.casts_shadow = 1;
    } else if (type == VK_ENHANCED_LIGHTING_LIGHT_SPOT) {
        value.position_world_m[1] = 2.0f;
        value.direction_world[1] = -1.0f;
        value.range_m = 20.0f;
        value.source_radius_m = 0.1f;
        value.inner_cone_cos = 0.9f;
        value.outer_cone_cos = 0.75f;
        value.casts_shadow = 1;
    } else if (type == VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE) {
        value.axis_u_world[0] = 1.0f;
        value.axis_v_world[2] = 1.0f;
        value.area_size_m[0] = 2.0f;
        value.area_size_m[1] = 3.0f;
        value.casts_shadow = 1;
    }
    return value;
}

VoodkaEnhancedLightingVertexV1 validVertex() {
    VoodkaEnhancedLightingVertexV1 value{};
    value.normal_world[1] = 1.0f;
    return value;
}

VoodkaEnhancedDataTextureViewV1 validDataTexture(
    const uint8_t* pixels, uint64_t byteLength, uint32_t width,
    uint32_t height, uint32_t rowStride, uint32_t format) {
    VoodkaEnhancedDataTextureViewV1 value{};
    value.struct_size = sizeof(value);
    value.version = VK_ENHANCED_DATA_TEXTURE_VERSION_1;
    value.pixels = pixels;
    value.byte_length = byteLength;
    value.width = width;
    value.height = height;
    value.row_stride_bytes = rowStride;
    value.format = format;
    value.wrap_u = VK_ENHANCED_DATA_TEXTURE_REPEAT;
    value.wrap_v = VK_ENHANCED_DATA_TEXTURE_CLAMP;
    value.filter = VK_ENHANCED_DATA_TEXTURE_BILINEAR;
    return value;
}

void testSurfaceMapValidation() {
    const uint8_t normalPixels[12] = {
        128, 128, 255, 128, 128, 255,
        128, 128, 255, 128, 128, 255};
    const uint8_t heightPixels[4] = {0, 255, 0, 255};
    VoodkaEnhancedDataTextureViewV1 normal = validDataTexture(
        normalPixels, sizeof(normalPixels), 2, 2, 6,
        VK_ENHANCED_DATA_TEXTURE_RGB8);
    VoodkaEnhancedDataTextureViewV1 height = validDataTexture(
        heightPixels, sizeof(heightPixels), 2, 2, 2,
        VK_ENHANCED_DATA_TEXTURE_R8);
    CHECK(vk_enhanced_lighting_validate_data_texture_v1(
              &normal, VK_ENHANCED_DATA_TEXTURE_RGB8) ==
          VK_ENHANCED_LIGHTING_VALID);
    CHECK(vk_enhanced_lighting_validate_data_texture_v1(
              &height, VK_ENHANCED_DATA_TEXTURE_R8) ==
          VK_ENHANCED_LIGHTING_VALID);

    VoodkaEnhancedDataTextureViewV1 malformed = normal;
    malformed.byte_length = sizeof(normalPixels) - 1u;
    CHECK(vk_enhanced_lighting_validate_data_texture_v1(
              &malformed, VK_ENHANCED_DATA_TEXTURE_RGB8) ==
          VK_ENHANCED_LIGHTING_BUFFER_TOO_SMALL);
    malformed = normal;
    malformed.row_stride_bytes = 5;
    CHECK(vk_enhanced_lighting_validate_data_texture_v1(
              &malformed, VK_ENHANCED_DATA_TEXTURE_RGB8) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    CHECK(vk_enhanced_lighting_validate_data_texture_v1(
              &normal, VK_ENHANCED_DATA_TEXTURE_R8) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    malformed = normal;
    malformed.wrap_u = 2;
    CHECK(vk_enhanced_lighting_validate_data_texture_v1(
              &malformed, VK_ENHANCED_DATA_TEXTURE_RGB8) ==
          VK_ENHANCED_LIGHTING_INVALID_ENUM);
    malformed = normal;
    malformed.format = 2;
    CHECK(vk_enhanced_lighting_validate_data_texture_v1(
              &malformed, 0) == VK_ENHANCED_LIGHTING_INVALID_ENUM);
    malformed = normal;
    malformed.reserved[1] = 1;
    CHECK(vk_enhanced_lighting_validate_data_texture_v1(
              &malformed, 0) == VK_ENHANCED_LIGHTING_RESERVED_NONZERO);
    malformed = normal;
    malformed.width = VK_ENHANCED_DATA_TEXTURE_MAX_DIMENSION + 1u;
    CHECK(vk_enhanced_lighting_validate_data_texture_v1(
              &malformed, 0) == VK_ENHANCED_LIGHTING_OUT_OF_RANGE);

    VoodkaEnhancedLightingSurfaceMapsV1 maps{};
    maps.struct_size = sizeof(maps);
    maps.version = VK_ENHANCED_SURFACE_MAPS_VERSION_1;
    maps.material_stable_id = 7;
    maps.normal_strength = 1.0f;
    maps.normal_map = normal;
    CHECK(vk_enhanced_lighting_validate_surface_maps_v1(&maps) ==
          VK_ENHANCED_LIGHTING_VALID);
    maps.normal_map = {};
    maps.normal_strength = 0.0f;
    maps.height_strength = 0.5f;
    maps.height_map = height;
    CHECK(vk_enhanced_lighting_validate_surface_maps_v1(&maps) ==
          VK_ENHANCED_LIGHTING_VALID);
    maps.height_map = {};
    maps.height_strength = 0.0f;
    CHECK(vk_enhanced_lighting_validate_surface_maps_v1(&maps) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    maps.normal_map = normal;
    maps.normal_strength = 0.0f;
    CHECK(vk_enhanced_lighting_validate_surface_maps_v1(&maps) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    maps.normal_strength = VK_ENHANCED_SURFACE_MAP_STRENGTH_MAX + 1.0f;
    CHECK(vk_enhanced_lighting_validate_surface_maps_v1(&maps) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    maps.normal_strength = 1.0f;
    maps.flags = 1;
    CHECK(vk_enhanced_lighting_validate_surface_maps_v1(&maps) ==
          VK_ENHANCED_LIGHTING_RESERVED_NONZERO);
    maps.flags = 0;
    maps.normal_map.format = VK_ENHANCED_DATA_TEXTURE_R8;
    CHECK(vk_enhanced_lighting_validate_surface_maps_v1(&maps) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    maps.normal_map = normal;
    maps.version = VK_ENHANCED_SURFACE_MAPS_VERSION_1 + 1u;
    CHECK(vk_enhanced_lighting_validate_surface_maps_v1(&maps) ==
          VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION);
}

void testEnvironmentValidation() {
    const float mip0Pixels[24]{};
    const float mip1Pixels[24]{};
    const float mip2Pixels[3]{};
    VoodkaEnhancedLightingEnvironmentMipV1 mips[3]{};
    const float* pixels[3]{mip0Pixels, mip1Pixels, mip2Pixels};
    const uint32_t widths[3]{4, 2, 1};
    const uint32_t heights[3]{2, 1, 1};
    const float roughness[3]{0.0f, 0.5f, 1.0f};
    for (uint32_t index = 0; index < 3; ++index) {
        mips[index].struct_size = sizeof(mips[index]);
        mips[index].version =
            VK_ENHANCED_LIGHTING_ENVIRONMENT_MIP_VERSION_1;
        mips[index].pixels = pixels[index];
        mips[index].byte_length =
            static_cast<uint64_t>(widths[index]) * heights[index] *
            3u * sizeof(float);
        mips[index].width = widths[index];
        mips[index].height = heights[index];
        mips[index].row_stride_bytes = widths[index] * 3u * sizeof(float);
        mips[index].perceptual_roughness = roughness[index];
    }
    VoodkaEnhancedLightingEnvironmentV1 environment{};
    environment.struct_size = sizeof(environment);
    environment.version = VK_ENHANCED_LIGHTING_ENVIRONMENT_VERSION_1;
    environment.flags = VK_ENHANCED_LIGHTING_ENVIRONMENT_DIFFUSE_SH9 |
                        VK_ENHANCED_LIGHTING_ENVIRONMENT_SPECULAR_GGX;
    environment.specular_mip_count = 3;
    environment.specular_mips = mips;
    environment.specular_mips_byte_length = sizeof(mips);
    CHECK(vk_enhanced_lighting_validate_environment_v1(&environment) ==
          VK_ENHANCED_LIGHTING_VALID);

    VoodkaEnhancedLightingEnvironmentV1 malformedEnvironment = environment;
    malformedEnvironment.flags |= 4u;
    CHECK(vk_enhanced_lighting_validate_environment_v1(
              &malformedEnvironment) == VK_ENHANCED_LIGHTING_INVALID_ENUM);
    malformedEnvironment = environment;
    malformedEnvironment.diffuse_radiance_sh9_rgb[0][0] =
        std::numeric_limits<float>::infinity();
    CHECK(vk_enhanced_lighting_validate_environment_v1(
              &malformedEnvironment) == VK_ENHANCED_LIGHTING_NON_FINITE);
    malformedEnvironment = environment;
    malformedEnvironment.specular_mips_byte_length = sizeof(mips) - 1u;
    CHECK(vk_enhanced_lighting_validate_environment_v1(
              &malformedEnvironment) == VK_ENHANCED_LIGHTING_BUFFER_TOO_SMALL);
    mips[1].perceptual_roughness = 0.0f;
    CHECK(vk_enhanced_lighting_validate_environment_v1(&environment) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    mips[1].perceptual_roughness = 0.5f;
    mips[2].perceptual_roughness = 0.75f;
    CHECK(vk_enhanced_lighting_validate_environment_v1(&environment) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    mips[2].perceptual_roughness = 1.0f;
    mips[1].width = 8;
    mips[1].row_stride_bytes = 8u * 3u * sizeof(float);
    mips[1].byte_length = sizeof(mip1Pixels);
    CHECK(vk_enhanced_lighting_validate_environment_v1(&environment) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);

    VoodkaEnhancedLightingEnvironmentV1 empty{};
    empty.struct_size = sizeof(empty);
    empty.version = VK_ENHANCED_LIGHTING_ENVIRONMENT_VERSION_1;
    CHECK(vk_enhanced_lighting_validate_environment_v1(&empty) ==
          VK_ENHANCED_LIGHTING_VALID);
}

void testOcclusionAndGtaoValidation() {
    const uint8_t aoPixels[4]{0, 64, 192, 255};
    VoodkaEnhancedLightingOcclusionMapV1 map{};
    map.struct_size = sizeof(map);
    map.version = VK_ENHANCED_LIGHTING_OCCLUSION_MAP_VERSION_1;
    map.material_stable_id = 13;
    map.strength = 0.8f;
    map.texture = validDataTexture(
        aoPixels, sizeof(aoPixels), 2, 2, 2,
        VK_ENHANCED_DATA_TEXTURE_R8);
    CHECK(vk_enhanced_lighting_validate_occlusion_map_v1(&map) ==
          VK_ENHANCED_LIGHTING_VALID);
    VoodkaEnhancedLightingOcclusionMapV1 malformedMap = map;
    malformedMap.strength = 1.1f;
    CHECK(vk_enhanced_lighting_validate_occlusion_map_v1(&malformedMap) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    malformedMap = map;
    malformedMap.texture.format = VK_ENHANCED_DATA_TEXTURE_RGB8;
    CHECK(vk_enhanced_lighting_validate_occlusion_map_v1(&malformedMap) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);

    VoodkaEnhancedLightingGtaoSettingsV1 settings{};
    settings.struct_size = sizeof(settings);
    settings.version = VK_ENHANCED_LIGHTING_GTAO_SETTINGS_VERSION_1;
    CHECK(vk_enhanced_lighting_validate_gtao_settings_v1(&settings) ==
          VK_ENHANCED_LIGHTING_VALID);
    settings.enabled = 1;
    settings.sample_count = VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_32;
    settings.radius_m = 1.5f;
    settings.intensity = 1.2f;
    settings.bias_m = 0.02f;
    settings.depth_sigma_m = 0.1f;
    settings.normal_power = 8.0f;
    CHECK(vk_enhanced_lighting_validate_gtao_settings_v1(&settings) ==
          VK_ENHANCED_LIGHTING_VALID);
    VoodkaEnhancedLightingGtaoSettingsV1 malformedSettings = settings;
    malformedSettings.sample_count = 24;
    CHECK(vk_enhanced_lighting_validate_gtao_settings_v1(
              &malformedSettings) == VK_ENHANCED_LIGHTING_INVALID_ENUM);
    malformedSettings = settings;
    malformedSettings.bias_m = malformedSettings.radius_m;
    CHECK(vk_enhanced_lighting_validate_gtao_settings_v1(
              &malformedSettings) == VK_ENHANCED_LIGHTING_OUT_OF_RANGE);

    VoodkaEnhancedTemporalLightingSettingsV1 temporalSettings{};
    temporalSettings.struct_size = sizeof(temporalSettings);
    temporalSettings.version =
        VK_ENHANCED_TEMPORAL_LIGHTING_SETTINGS_VERSION_1;
    CHECK(vk_enhanced_lighting_validate_temporal_settings_v1(
              &temporalSettings) == VK_ENHANCED_LIGHTING_VALID);
    temporalSettings.enabled = 1;
    temporalSettings.maximum_history_length = 8;
    temporalSettings.maximum_history_weight = 0.875f;
    temporalSettings.absolute_depth_tolerance_m = 0.01f;
    temporalSettings.relative_depth_tolerance = 0.01f;
    temporalSettings.minimum_normal_dot = 0.85f;
    temporalSettings.maximum_motion_pixels = 64.0f;
    CHECK(vk_enhanced_lighting_validate_temporal_settings_v1(
              &temporalSettings) == VK_ENHANCED_LIGHTING_VALID);
    VoodkaEnhancedTemporalLightingSettingsV1 badTemporalSettings =
        temporalSettings;
    badTemporalSettings.maximum_history_weight = 1.0f;
    CHECK(vk_enhanced_lighting_validate_temporal_settings_v1(
              &badTemporalSettings) == VK_ENHANCED_LIGHTING_OUT_OF_RANGE);

    VoodkaEnhancedTemporalMotionV1 motion[4]{};
    VoodkaEnhancedTemporalMotionMapV1 motionMap{};
    motionMap.struct_size = sizeof(motionMap);
    motionMap.version = VK_ENHANCED_TEMPORAL_MOTION_MAP_VERSION_1;
    motionMap.width = 2;
    motionMap.height = 2;
    motionMap.row_stride_bytes = 2 * sizeof(motion[0]);
    motionMap.pixels = motion;
    motionMap.byte_length = sizeof(motion);
    motionMap.environment_revision = 3;
    motionMap.caller_epoch = 7;
    CHECK(vk_enhanced_lighting_validate_temporal_motion_map_v1(
              &motionMap) == VK_ENHANCED_LIGHTING_VALID);
    motionMap.row_stride_bytes = sizeof(motion[0]);
    CHECK(vk_enhanced_lighting_validate_temporal_motion_map_v1(
              &motionMap) == VK_ENHANCED_LIGHTING_INVALID_SIZE);
}

void testDepthValidation() {
    VoodkaEnhancedLightingDepthV1 value = validDepth();
    CHECK(vk_enhanced_lighting_validate_depth_v1(&value) ==
          VK_ENHANCED_LIGHTING_VALID);
    value = validDepth();
    value.near_m = 0.0f;
    CHECK(vk_enhanced_lighting_validate_depth_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validDepth();
    value.far_m = std::numeric_limits<float>::infinity();
    CHECK(vk_enhanced_lighting_validate_depth_v1(&value) ==
          VK_ENHANCED_LIGHTING_NON_FINITE);
    value = validDepth();
    value.far_m = value.near_m;
    CHECK(vk_enhanced_lighting_validate_depth_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validDepth();
    value.max_bias_m = value.far_m;
    CHECK(vk_enhanced_lighting_validate_depth_v1(&value) ==
          VK_ENHANCED_LIGHTING_VALID);
    value = validDepth();
    value.max_bias_m = VK_ENHANCED_LIGHTING_MAX_WORLD_METERS * 2.0f;
    CHECK(vk_enhanced_lighting_validate_depth_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validDepth();
    value.constant_bias_m = value.max_bias_m + 0.01f;
    CHECK(vk_enhanced_lighting_validate_depth_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validDepth();
    value.slope_bias_scale =
        VK_ENHANCED_LIGHTING_MAX_SLOPE_BIAS_SCALE + 0.01f;
    CHECK(vk_enhanced_lighting_validate_depth_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validDepth();
    value.reserved[1] = 1;
    CHECK(vk_enhanced_lighting_validate_depth_v1(&value) ==
          VK_ENHANCED_LIGHTING_RESERVED_NONZERO);
    for (uint32_t i = 0; i < 5; ++i) {
        value = validDepth();
        setFloatAt(value, offsetof(VoodkaEnhancedLightingDepthV1, near_m) +
                              i * sizeof(float),
                   std::numeric_limits<float>::quiet_NaN());
        CHECK(vk_enhanced_lighting_validate_depth_v1(&value) ==
              VK_ENHANCED_LIGHTING_NON_FINITE);
        value = validDepth();
        setFloatAt(value, offsetof(VoodkaEnhancedLightingDepthV1, near_m) +
                              i * sizeof(float),
                   std::numeric_limits<float>::infinity());
        CHECK(vk_enhanced_lighting_validate_depth_v1(&value) ==
              VK_ENHANCED_LIGHTING_NON_FINITE);
    }
}

void testShadowSettingsValidation() {
    VoodkaEnhancedShadowSettingsV1 settings{};
    settings.struct_size = sizeof(settings);
    settings.version = VK_ENHANCED_SHADOW_SETTINGS_VERSION_1;
    settings.map_width = 512;
    settings.map_height = 256;
    settings.directional_padding_m = 5.0f;
    settings.spot_near_m = 0.1f;
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v1(&settings) ==
          VK_ENHANCED_LIGHTING_VALID);
    settings.map_width = VK_ENHANCED_SHADOW_MIN_MAP_DIMENSION - 1u;
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v1(&settings) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    settings.map_width = VK_ENHANCED_SHADOW_MAX_MAP_DIMENSION + 1u;
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v1(&settings) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    settings.map_width = 512;
    settings.directional_padding_m = 0.0f;
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v1(&settings) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    settings.directional_padding_m = 5.0f;
    settings.spot_near_m = std::numeric_limits<float>::quiet_NaN();
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v1(&settings) ==
          VK_ENHANCED_LIGHTING_NON_FINITE);
    settings.spot_near_m = 0.1f;
    settings.reserved[1] = 1;
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v1(&settings) ==
          VK_ENHANCED_LIGHTING_RESERVED_NONZERO);

    VoodkaEnhancedShadowSettingsV2 settingsV2{};
    settingsV2.struct_size = sizeof(settingsV2);
    settingsV2.version = VK_ENHANCED_SHADOW_SETTINGS_VERSION_2;
    settingsV2.map_width = 512;
    settingsV2.map_height = 256;
    settingsV2.directional_cascade_count = 3;
    settingsV2.pcf_radius_texels = 1;
    settingsV2.cascade_split_lambda = 0.65f;
    settingsV2.cascade_overlap_fraction = 0.1f;
    settingsV2.directional_padding_m = 5.0f;
    settingsV2.spot_near_m = 0.1f;
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v2(&settingsV2) ==
          VK_ENHANCED_LIGHTING_VALID);
    settingsV2.directional_cascade_count = 0;
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v2(&settingsV2) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    settingsV2.directional_cascade_count = 5;
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v2(&settingsV2) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    settingsV2.directional_cascade_count = 3;
    settingsV2.pcf_radius_texels = 2;
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v2(&settingsV2) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    settingsV2.pcf_radius_texels = 1;
    settingsV2.cascade_overlap_fraction = 0.3f;
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v2(&settingsV2) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    settingsV2.cascade_overlap_fraction = 0.1f;
    settingsV2.cascade_split_lambda =
        std::numeric_limits<float>::quiet_NaN();
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v2(&settingsV2) ==
          VK_ENHANCED_LIGHTING_NON_FINITE);
    settingsV2.cascade_split_lambda = 0.65f;
    settingsV2.reserved[0] = 1;
    CHECK(vk_enhanced_lighting_validate_shadow_settings_v2(&settingsV2) ==
          VK_ENHANCED_LIGHTING_RESERVED_NONZERO);

    VoodkaEnhancedRayShadowSettingsV1 raySettings{};
    raySettings.struct_size = sizeof(raySettings);
    raySettings.version = VK_ENHANCED_RAY_SHADOW_SETTINGS_VERSION_1;
    raySettings.maximum_area_samples = 4;
    CHECK(vk_enhanced_lighting_validate_ray_shadow_settings_v1(
              &raySettings) == VK_ENHANCED_LIGHTING_VALID);
    raySettings.enabled = 1;
    raySettings.maximum_area_samples = 16;
    raySettings.maximum_rays_per_tile =
        VK_ENHANCED_RAY_SHADOW_DEFAULT_RAYS_PER_TILE;
    CHECK(vk_enhanced_lighting_validate_ray_shadow_settings_v1(
              &raySettings) == VK_ENHANCED_LIGHTING_VALID);
    raySettings.maximum_area_samples = 12;
    CHECK(vk_enhanced_lighting_validate_ray_shadow_settings_v1(
              &raySettings) == VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    raySettings.maximum_area_samples = 16;
    raySettings.maximum_rays_per_tile = 0;
    CHECK(vk_enhanced_lighting_validate_ray_shadow_settings_v1(
              &raySettings) == VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    raySettings.maximum_rays_per_tile =
        VK_ENHANCED_RAY_SHADOW_MAX_RAYS_PER_TILE + 1u;
    CHECK(vk_enhanced_lighting_validate_ray_shadow_settings_v1(
              &raySettings) == VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    raySettings.maximum_rays_per_tile = 1024;
    raySettings.reserved[2] = 1;
    CHECK(vk_enhanced_lighting_validate_ray_shadow_settings_v1(
              &raySettings) == VK_ENHANCED_LIGHTING_RESERVED_NONZERO);
}

void testMaterialValidation() {
    VoodkaEnhancedLightingMaterialV1 value = validMaterial();
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_VALID);
    value = validMaterial();
    value.version += 1;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION);
    value = validMaterial();
    value.struct_size -= 4;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_INVALID_SIZE);
    value = validMaterial();
    value.flags = 1;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_RESERVED_NONZERO);
    value = validMaterial();
    value.base_color_linear_rgba[1] =
        std::numeric_limits<float>::quiet_NaN();
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_NON_FINITE);
    value = validMaterial();
    value.metallic_factor = 1.01f;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validMaterial();
    value.base_color_linear_rgba[3] = 0.5f;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    value = validMaterial();
    value.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_MASK;
    value.base_color_linear_rgba[3] = 0.5f;
    value.alpha_cutoff = 0.4f;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_VALID);
    value = validMaterial();
    value.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_BLEND;
    value.base_color_linear_rgba[3] = 0.5f;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_VALID);
    for (uint32_t i = 0; i < 11; ++i) {
        value = validMaterial();
        setFloatAt(value,
                   offsetof(VoodkaEnhancedLightingMaterialV1,
                            base_color_linear_rgba) +
                       i * sizeof(float),
                   std::numeric_limits<float>::quiet_NaN());
        CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
              VK_ENHANCED_LIGHTING_NON_FINITE);
        value = validMaterial();
        setFloatAt(value,
                   offsetof(VoodkaEnhancedLightingMaterialV1,
                            base_color_linear_rgba) +
                       i * sizeof(float),
                   std::numeric_limits<float>::infinity());
        CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
              VK_ENHANCED_LIGHTING_NON_FINITE);
    }
    value = validMaterial();
    value.emissive_linear_rgb[0] =
        VK_ENHANCED_LIGHTING_MAX_EMISSIVE_FACTOR * 2.0f;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validMaterial();
    value.roughness_factor = -0.01f;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validMaterial();
    value.index_of_refraction = 3.01f;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validMaterial();
    value.index_of_refraction = 0.99f;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validMaterial();
    value.base_color_linear_rgba[0] = 1.01f;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validMaterial();
    value.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_MASK;
    value.alpha_cutoff = 1.01f;
    CHECK(vk_enhanced_lighting_validate_material_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
}

void testLightValidation() {
    for (uint32_t type = VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE;
         type <= VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE; ++type) {
        VoodkaEnhancedLightingLightV1 value = validLight(type);
        CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
              VK_ENHANCED_LIGHTING_VALID);
    }
    VoodkaEnhancedLightingLightV1 value =
        validLight(VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL);
    value.direction_world[0] = std::numeric_limits<float>::infinity();
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_NON_FINITE);
    value = validLight(VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL);
    value.color_linear_rgb[0] = 1.1f;
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validLight(VK_ENHANCED_LIGHTING_LIGHT_POINT);
    value.source_radius_m = 0.0f;
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    value = validLight(VK_ENHANCED_LIGHTING_LIGHT_SPOT);
    value.outer_cone_cos = value.inner_cone_cos;
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    value = validLight(VK_ENHANCED_LIGHTING_LIGHT_SPOT);
    value.inner_cone_cos = 1.01f;
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validLight(VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE);
    value.axis_v_world[2] = 0.1f;
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    value = validLight(VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE);
    value.area_size_m[0] = VK_ENHANCED_LIGHTING_MAX_WORLD_METERS * 2.0f;
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validLight(VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE);
    value.radiometric_value = std::numeric_limits<float>::max();
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validLight(VK_ENHANCED_LIGHTING_LIGHT_POINT);
    value.position_world_m[0] =
        VK_ENHANCED_LIGHTING_MAX_WORLD_METERS * 2.0f;
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validLight(VK_ENHANCED_LIGHTING_LIGHT_POINT);
    value.range_m = VK_ENHANCED_LIGHTING_MAX_WORLD_METERS * 2.0f;
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validLight(VK_ENHANCED_LIGHTING_LIGHT_POINT);
    value.source_radius_m = VK_ENHANCED_LIGHTING_MAX_WORLD_METERS * 2.0f;
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    value = validLight(VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL);
    value.mobility = VK_ENHANCED_LIGHTING_MOBILITY_DYNAMIC;
    CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
          VK_ENHANCED_LIGHTING_VALID);
    for (uint32_t type = VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE;
         type <= VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE; ++type) {
        for (uint32_t i = 0; i < 22; ++i) {
            value = validLight(type);
            setFloatAt(value,
                       offsetof(VoodkaEnhancedLightingLightV1,
                                position_world_m) +
                           i * sizeof(float),
                       std::numeric_limits<float>::quiet_NaN());
            CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
                  VK_ENHANCED_LIGHTING_NON_FINITE);
            value = validLight(type);
            setFloatAt(value,
                       offsetof(VoodkaEnhancedLightingLightV1,
                                position_world_m) +
                           i * sizeof(float),
                       std::numeric_limits<float>::infinity());
            CHECK(vk_enhanced_lighting_validate_light_v1(&value) ==
                  VK_ENHANCED_LIGHTING_NON_FINITE);
        }
    }
}

void testGeometryValidation() {
    VoodkaEnhancedLightingVertexV1 vertex = validVertex();
    CHECK(vk_enhanced_lighting_validate_vertex_v1(&vertex) ==
          VK_ENHANCED_LIGHTING_VALID);
    vertex = validVertex();
    vertex.position_world_m[0] = std::numeric_limits<float>::quiet_NaN();
    CHECK(vk_enhanced_lighting_validate_vertex_v1(&vertex) ==
          VK_ENHANCED_LIGHTING_NON_FINITE);
    vertex = validVertex();
    vertex.normal_world[1] = 2.0f;
    CHECK(vk_enhanced_lighting_validate_vertex_v1(&vertex) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    vertex = validVertex();
    vertex.tangent_world_handedness[1] = 1.0f;
    vertex.tangent_world_handedness[3] = 1.0f;
    CHECK(vk_enhanced_lighting_validate_vertex_v1(&vertex) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    vertex = validVertex();
    vertex.uv0[0] = VK_ENHANCED_LIGHTING_MAX_ABS_UV * 2.0f;
    CHECK(vk_enhanced_lighting_validate_vertex_v1(&vertex) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    vertex = validVertex();
    vertex.position_world_m[0] =
        VK_ENHANCED_LIGHTING_MAX_WORLD_METERS * 2.0f;
    CHECK(vk_enhanced_lighting_validate_vertex_v1(&vertex) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    for (uint32_t i = 0; i < 14; ++i) {
        vertex = validVertex();
        setFloatAt(vertex, i * sizeof(float),
                   std::numeric_limits<float>::quiet_NaN());
        CHECK(vk_enhanced_lighting_validate_vertex_v1(&vertex) ==
              VK_ENHANCED_LIGHTING_NON_FINITE);
        vertex = validVertex();
        setFloatAt(vertex, i * sizeof(float),
                   std::numeric_limits<float>::infinity());
        CHECK(vk_enhanced_lighting_validate_vertex_v1(&vertex) ==
              VK_ENHANCED_LIGHTING_NON_FINITE);
    }

    VoodkaEnhancedLightingTriangleV1 triangle{};
    triangle.struct_size = sizeof(triangle);
    triangle.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
    triangle.instance_id = 1;
    triangle.primitive_id = 2;
    triangle.geometry_revision = 1;
    for (VoodkaEnhancedLightingVertexV1& triangleVertex : triangle.vertex)
        triangleVertex = validVertex();
    CHECK(vk_enhanced_lighting_validate_triangle_v1(&triangle, 1) ==
          VK_ENHANCED_LIGHTING_VALID);
    triangle.material_index = 1;
    CHECK(vk_enhanced_lighting_validate_triangle_v1(&triangle, 1) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    triangle.material_index = 0;
    triangle.vertex[1].tangent_world_handedness[0] = 1.0f;
    triangle.vertex[1].tangent_world_handedness[3] = 1.0f;
    CHECK(vk_enhanced_lighting_validate_triangle_v1(&triangle, 1) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
}

void testFrameValidation() {
    VoodkaEnhancedLightingMaterialV1 material = validMaterial();
    VoodkaEnhancedLightingLightV1 lights[2] = {
        validLight(VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL),
        validLight(VK_ENHANCED_LIGHTING_LIGHT_POINT)};
    lights[1].stable_id = 2;
    VoodkaEnhancedLightingFrameV1 frame{};
    frame.struct_size = sizeof(frame);
    frame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    frame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    frame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    frame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    frame.material_count = 1;
    frame.light_count = 2;
    frame.frame_id = 1;
    frame.scene_revision = 1;
    frame.lighting_revision = 1;
    frame.materials = &material;
    frame.materials_byte_length = sizeof(material);
    frame.lights = lights;
    frame.lights_byte_length = sizeof(lights);
    frame.depth = validDepth();
    CHECK(vk_enhanced_lighting_validate_frame_v1(&frame) ==
          VK_ENHANCED_LIGHTING_VALID);

    frame.light_count = VK_ENHANCED_LIGHTING_MAX_FRAME_LIGHTS + 1u;
    CHECK(vk_enhanced_lighting_validate_frame_v1(&frame) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    frame.light_count = 2;

    frame.materials_byte_length = sizeof(material) - 1;
    CHECK(vk_enhanced_lighting_validate_frame_v1(&frame) ==
          VK_ENHANCED_LIGHTING_BUFFER_TOO_SMALL);
    frame.materials_byte_length = sizeof(material);
    frame.coordinate_system = 0;
    CHECK(vk_enhanced_lighting_validate_frame_v1(&frame) ==
          VK_ENHANCED_LIGHTING_INVALID_ENUM);
    frame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    frame.materials = nullptr;
    CHECK(vk_enhanced_lighting_validate_frame_v1(&frame) ==
          VK_ENHANCED_LIGHTING_INVALID_ARGUMENT);
    frame.materials = &material;
    frame.lighting_revision = 0;
    CHECK(vk_enhanced_lighting_validate_frame_v1(&frame) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    frame.lighting_revision = 1;
    frame.material_count = 0;
    CHECK(vk_enhanced_lighting_validate_frame_v1(&frame) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    frame.material_count = 1;
    frame.lights_byte_length = sizeof(lights[0]);
    CHECK(vk_enhanced_lighting_validate_frame_v1(&frame) ==
          VK_ENHANCED_LIGHTING_BUFFER_TOO_SMALL);
    frame.lights_byte_length = sizeof(lights);
    lights[1].stable_id = lights[0].stable_id;
    CHECK(vk_enhanced_lighting_validate_frame_v1(&frame) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    lights[0].stable_id = 2;
    lights[1].stable_id = 1;
    CHECK(vk_enhanced_lighting_validate_frame_v1(&frame) ==
          VK_ENHANCED_LIGHTING_INCONSISTENT);
    alignas(VoodkaEnhancedLightingMaterialV1)
        unsigned char misalignedStorage[sizeof(material) + 1]{};
    frame.material_count = 1;
    frame.materials = reinterpret_cast<const VoodkaEnhancedLightingMaterialV1*>(
        misalignedStorage + 1);
    frame.materials_byte_length = sizeof(material);
    CHECK(vk_enhanced_lighting_validate_frame_v1(&frame) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
}

void testResolveValidation() {
    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.exposure_scale = 1.0f;
    CHECK(vk_enhanced_lighting_validate_resolve_v1(&resolve) ==
          VK_ENHANCED_LIGHTING_VALID);

    resolve.struct_size--;
    CHECK(vk_enhanced_lighting_validate_resolve_v1(&resolve) ==
          VK_ENHANCED_LIGHTING_INVALID_SIZE);
    resolve.struct_size = sizeof(resolve);
    resolve.version++;
    CHECK(vk_enhanced_lighting_validate_resolve_v1(&resolve) ==
          VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = 0;
    CHECK(vk_enhanced_lighting_validate_resolve_v1(&resolve) ==
          VK_ENHANCED_LIGHTING_INVALID_ENUM);
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_REINHARD;
    resolve.exposure_scale = 0.0f;
    CHECK(vk_enhanced_lighting_validate_resolve_v1(&resolve) ==
          VK_ENHANCED_LIGHTING_OUT_OF_RANGE);
    resolve.exposure_scale = 1.0f;
    resolve.camera_position_world_m[2] =
        std::numeric_limits<float>::infinity();
    CHECK(vk_enhanced_lighting_validate_resolve_v1(&resolve) ==
          VK_ENHANCED_LIGHTING_NON_FINITE);
    resolve.camera_position_world_m[2] = 0.0f;
    resolve.reserved[1] = 1;
    CHECK(vk_enhanced_lighting_validate_resolve_v1(&resolve) ==
          VK_ENHANCED_LIGHTING_RESERVED_NONZERO);
}

void testTileLightListBuilder() {
    using namespace voodka::enhanced::lights;
    constexpr uint32_t tilePrimitiveOffsets[4] = {0, 2, 3, 3};
    constexpr uint32_t tilePrimitiveReferences[3] = {0, 1, 2};
    const WorldAabb primitiveBounds[3] = {
        {{-2.0, -1.0, 9.0}, {2.0, 1.0, 11.0}},
        {{18.0, -1.0, 9.0}, {22.0, 1.0, 11.0}},
        {{48.0, -1.0, 9.0}, {52.0, 1.0, 11.0}},
    };
    const InfluenceSphere lightSpheres[4] = {
        {{0.0, 0.0, 0.0}, 1.0},
        {{0.0, 0.0, 10.0}, 3.0},
        {{50.0, 0.0, 10.0}, 3.0},
        {{0.0, 0.0, 0.0}, 1.0},
    };
    const auto boundsAt = [&primitiveBounds](uint32_t primitive,
                                              WorldAabb& output) {
        if (primitive >= 3) return PrimitiveBoundsResult::Invalid;
        output = primitiveBounds[primitive];
        return PrimitiveBoundsResult::Valid;
    };
    const auto isGlobalAt = [](size_t light) {
        return light == 0 || light == 3;
    };
    const auto sphereAt = [&lightSpheres](size_t light) {
        return lightSpheres[light];
    };

    uint32_t counts[3]{};
    uint64_t referenceCount = 0;
    uint64_t intersectionTests = 0;
    CHECK(countReferences(
              3, tilePrimitiveOffsets, 4, tilePrimitiveReferences, 3, 4,
              100, 32, boundsAt, isGlobalAt, sphereAt,
              counts, 3, referenceCount, intersectionTests) ==
          ListBuildResult::Ready);
    CHECK(counts[0] == 3 && counts[1] == 3 && counts[2] == 0);
    CHECK(referenceCount == 6 && intersectionTests == 5);

    uint32_t lightOffsets[4]{};
    uint32_t lightReferences[6]{};
    CHECK(buildOffsets(counts, 3, lightOffsets, 4, referenceCount));
    CHECK(scatterReferences(
        3, tilePrimitiveOffsets, 4, tilePrimitiveReferences, 3, 4,
        lightOffsets, 4, lightReferences, 6,
        boundsAt, isGlobalAt, sphereAt));
    CHECK(lightOffsets[0] == 0 && lightOffsets[1] == 3 &&
          lightOffsets[2] == 6 && lightOffsets[3] == 6);
    CHECK(lightReferences[0] == 0 && lightReferences[1] == 1 &&
          lightReferences[2] == 3 && lightReferences[3] == 0 &&
          lightReferences[4] == 2 && lightReferences[5] == 3);

    for (size_t tile = 0; tile < 3; ++tile) {
        bool listed[4]{};
        for (uint32_t i = lightOffsets[tile]; i < lightOffsets[tile + 1]; ++i)
            listed[lightReferences[i]] = true;
        for (size_t light = 0; light < 4; ++light) {
            bool bruteForceHit = false;
            if (isGlobalAt(light)) {
                bruteForceHit = tilePrimitiveOffsets[tile] !=
                                tilePrimitiveOffsets[tile + 1];
            } else {
                for (uint32_t reference = tilePrimitiveOffsets[tile];
                     reference < tilePrimitiveOffsets[tile + 1]; ++reference)
                    bruteForceHit |= intersects(
                        primitiveBounds[tilePrimitiveReferences[reference]],
                        lightSpheres[light]);
            }
            CHECK(!bruteForceHit || listed[light]);
        }
    }

    CHECK(countReferences(
              3, tilePrimitiveOffsets, 4, tilePrimitiveReferences, 3, 4,
              100, 2, boundsAt, isGlobalAt, sphereAt,
              counts, 3, referenceCount, intersectionTests) ==
          ListBuildResult::ReferenceBudgetExceeded);
    CHECK(countReferences(
              3, tilePrimitiveOffsets, 4, tilePrimitiveReferences, 3, 4,
              0, 32, boundsAt, isGlobalAt, sphereAt,
              counts, 3, referenceCount, intersectionTests) ==
          ListBuildResult::WorkBudgetExceeded);
    const auto invalidSphereAt = [](size_t) {
        return InfluenceSphere{{0.0, 0.0, 0.0}, -1.0};
    };
    CHECK(countReferences(
              3, tilePrimitiveOffsets, 4, tilePrimitiveReferences, 3, 4,
              100, 32, boundsAt, isGlobalAt, invalidSphereAt,
              counts, 3, referenceCount, intersectionTests) ==
          ListBuildResult::InvalidInput);

    const TileReceiverBounds receiverBounds[3] = {
        {primitiveBounds[0], true},
        {primitiveBounds[2], true},
        {{}, false},
    };
    CHECK(countTileBounds(
              receiverBounds, 3, 4, 16, 32, isGlobalAt, sphereAt,
              counts, 3, referenceCount, intersectionTests) ==
          ListBuildResult::Ready);
    CHECK(counts[0] == 3 && counts[1] == 3 && counts[2] == 0);
    CHECK(referenceCount == 6 && intersectionTests == 4);
    CHECK(buildOffsets(counts, 3, lightOffsets, 4, referenceCount));
    CHECK(scatterTileBounds(
        receiverBounds, 3, 4, lightOffsets, 4, lightReferences, 6,
        isGlobalAt, sphereAt));
    CHECK(lightReferences[0] == 0 && lightReferences[1] == 1 &&
          lightReferences[2] == 3 && lightReferences[3] == 0 &&
          lightReferences[4] == 2 && lightReferences[5] == 3);
    CHECK(countTileBounds(
              receiverBounds, 3, 4, 16, 2, isGlobalAt, sphereAt,
              counts, 3, referenceCount, intersectionTests) ==
          ListBuildResult::ReferenceBudgetExceeded);
    CHECK(countTileBounds(
              receiverBounds, 3, 4, 0, 32, isGlobalAt, sphereAt,
              counts, 3, referenceCount, intersectionTests) ==
          ListBuildResult::WorkBudgetExceeded);
}

}  // namespace

int main() {
    testDepthValidation();
    testShadowSettingsValidation();
    testEnvironmentValidation();
    testOcclusionAndGtaoValidation();
    testMaterialValidation();
    testSurfaceMapValidation();
    testLightValidation();
    testGeometryValidation();
    testFrameValidation();
    testResolveValidation();
    testTileLightListBuilder();
    if (failures != 0)
        return 1;
    std::puts("enhanced lighting contract: validation and ABI checks passed");
    return 0;
}
