#include "../../platform/enhanced_lighting_contract.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

static_assert(sizeof(VoodkaEnhancedLightingDepthV1) ==
              VK_ENHANCED_LIGHTING_DEPTH_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingDepthV1, near_m) == 16);
static_assert(offsetof(VoodkaEnhancedLightingDepthV1, reserved) == 40);
static_assert(sizeof(VoodkaEnhancedLightingMaterialV1) ==
              VK_ENHANCED_LIGHTING_MATERIAL_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedLightingMaterialV1, stable_id) == 32);
static_assert(offsetof(VoodkaEnhancedLightingMaterialV1,
                       base_color_linear_rgba) == 48);
static_assert(offsetof(VoodkaEnhancedLightingMaterialV1,
                       emissive_linear_rgb) == 64);
static_assert(offsetof(VoodkaEnhancedLightingMaterialV1, reserved) == 92);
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

}  // namespace

int main() {
    testDepthValidation();
    testMaterialValidation();
    testLightValidation();
    testGeometryValidation();
    testFrameValidation();
    testResolveValidation();
    if (failures != 0)
        return 1;
    std::puts("enhanced lighting contract: validation and ABI checks passed");
    return 0;
}
