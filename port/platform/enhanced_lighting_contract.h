#ifndef VOODKA_ENHANCED_LIGHTING_CONTRACT_H
#define VOODKA_ENHANCED_LIGHTING_CONTRACT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_ENHANCED_LIGHTING_FRAME_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_FRAME_V1_SIZE = 144,
    VK_ENHANCED_LIGHTING_MAX_FRAME_LIGHTS = 4096,
    VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_RESOLVE_V1_SIZE = 40,
    VK_ENHANCED_LIGHTING_DEPTH_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_DEPTH_V1_SIZE = 48,
    VK_ENHANCED_SHADOW_SETTINGS_VERSION_1 = 1,
    VK_ENHANCED_SHADOW_SETTINGS_V1_SIZE = 32,
    VK_ENHANCED_SHADOW_SETTINGS_VERSION_2 = 2,
    VK_ENHANCED_SHADOW_SETTINGS_V2_SIZE = 48,
    VK_ENHANCED_RAY_SHADOW_SETTINGS_VERSION_1 = 1,
    VK_ENHANCED_RAY_SHADOW_SETTINGS_V1_SIZE = 32,
    VK_ENHANCED_LIGHTING_ENVIRONMENT_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_ENVIRONMENT_V1_SIZE = 152,
    VK_ENHANCED_LIGHTING_ENVIRONMENT_MIP_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_ENVIRONMENT_MIP_V1_SIZE = 48,
    VK_ENHANCED_LIGHTING_ENVIRONMENT_MAX_MIPS = 15,
    VK_ENHANCED_LIGHTING_OCCLUSION_MAP_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_OCCLUSION_MAP_V1_SIZE = 96,
    VK_ENHANCED_LIGHTING_GTAO_SETTINGS_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_GTAO_SETTINGS_V1_SIZE = 48,
    VK_ENHANCED_TEMPORAL_LIGHTING_SETTINGS_VERSION_1 = 1,
    VK_ENHANCED_TEMPORAL_LIGHTING_SETTINGS_V1_SIZE = 40,
    VK_ENHANCED_TEMPORAL_MOTION_VERSION_1 = 1,
    VK_ENHANCED_TEMPORAL_MOTION_V1_SIZE = 8,
    VK_ENHANCED_TEMPORAL_MOTION_MAP_VERSION_1 = 1,
    VK_ENHANCED_TEMPORAL_MOTION_MAP_V1_SIZE = 56,
    VK_ENHANCED_TEMPORAL_LIGHTING_STATS_VERSION_1 = 1,
    VK_ENHANCED_TEMPORAL_LIGHTING_STATS_V1_SIZE = 96,
    VK_ENHANCED_TEMPORAL_HISTORY_PAIR_BYTES_PER_PIXEL = 128,
    VK_ENHANCED_TEMPORAL_MAX_HISTORY_LENGTH = 64,
    VK_ENHANCED_TEMPORAL_MAX_MOTION_PIXELS = 4096,
    VK_ENHANCED_DATA_TEXTURE_VERSION_1 = 1,
    VK_ENHANCED_DATA_TEXTURE_V1_SIZE = 64,
    VK_ENHANCED_SURFACE_MAPS_VERSION_1 = 1,
    VK_ENHANCED_SURFACE_MAPS_V1_SIZE = 160,
    VK_ENHANCED_DATA_TEXTURE_MAX_DIMENSION = 16384,
    VK_ENHANCED_SURFACE_MAP_STRENGTH_MAX = 16,
    VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_MATERIAL_V1_SIZE = 104,
    VK_ENHANCED_LIGHTING_LIGHT_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_LIGHT_V1_SIZE = 144,
    VK_ENHANCED_LIGHTING_VERTEX_V1_SIZE = 56,
    VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_TRIANGLE_V1_SIZE = 224,

    VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD = 1,
    VK_ENHANCED_LIGHTING_WORLD_UNIT_METER = 1,
    VK_ENHANCED_LIGHTING_RADIOMETRY_SI = 1,

    VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS = 1,
    VK_ENHANCED_LIGHTING_DEPTH_LIGHT_VIEW_METERS = 2,
    VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID = 1,

    VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS = 1,
    VK_ENHANCED_LIGHTING_MODEL_UNLIT = 2,
    VK_ENHANCED_LIGHTING_ALPHA_OPAQUE = 1,
    VK_ENHANCED_LIGHTING_ALPHA_MASK = 2,
    VK_ENHANCED_LIGHTING_ALPHA_BLEND = 3,
    VK_ENHANCED_LIGHTING_CULL_NONE = 0,
    VK_ENHANCED_LIGHTING_CULL_BACK = 1,
    VK_ENHANCED_LIGHTING_CULL_FRONT = 2,

    VK_ENHANCED_LIGHTING_TONE_MAP_LINEAR_CLAMP = 1,
    VK_ENHANCED_LIGHTING_TONE_MAP_REINHARD = 2,
    VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED = 3,

    VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE = 1,
    VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL = 2,
    VK_ENHANCED_LIGHTING_LIGHT_POINT = 3,
    VK_ENHANCED_LIGHTING_LIGHT_SPOT = 4,
    VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE = 5,
    VK_ENHANCED_DATA_TEXTURE_R8 = 1,
    VK_ENHANCED_DATA_TEXTURE_RGB8 = 3,
    VK_ENHANCED_DATA_TEXTURE_NEAREST = 0,
    VK_ENHANCED_DATA_TEXTURE_BILINEAR = 1,
    VK_ENHANCED_DATA_TEXTURE_REPEAT = 0,
    VK_ENHANCED_DATA_TEXTURE_CLAMP = 1,
    VK_ENHANCED_LIGHTING_MOBILITY_STATIC = 1,
    VK_ENHANCED_LIGHTING_MOBILITY_DYNAMIC = 2,

    VK_ENHANCED_LIGHTING_VALID = 0,
    VK_ENHANCED_LIGHTING_INVALID_ARGUMENT = 1,
    VK_ENHANCED_LIGHTING_INVALID_SIZE = 2,
    VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION = 3,
    VK_ENHANCED_LIGHTING_RESERVED_NONZERO = 4,
    VK_ENHANCED_LIGHTING_INVALID_ENUM = 5,
    VK_ENHANCED_LIGHTING_NON_FINITE = 6,
    VK_ENHANCED_LIGHTING_OUT_OF_RANGE = 7,
    VK_ENHANCED_LIGHTING_INCONSISTENT = 8,
    VK_ENHANCED_LIGHTING_BUFFER_TOO_SMALL = 9
};

/* Numeric limits are part of the V1 contract. Positions and ranges use meters;
 * UVs are normalized, unwrapped texture coordinates. */
#define VK_ENHANCED_LIGHTING_MAX_WORLD_METERS 10000000.0f
#define VK_ENHANCED_LIGHTING_MAX_RADIOMETRIC_VALUE 1000000000.0f
#define VK_ENHANCED_LIGHTING_MAX_EMISSIVE_FACTOR 1000000.0f
#define VK_ENHANCED_LIGHTING_MAX_ABS_UV 1048576.0f
#define VK_ENHANCED_LIGHTING_UNIT_VECTOR_TOLERANCE 0.001f
#define VK_ENHANCED_LIGHTING_MAX_SLOPE_BIAS_SCALE 16.0f
#define VK_ENHANCED_LIGHTING_MIN_IOR 1.0f
#define VK_ENHANCED_LIGHTING_MAX_IOR 3.0f
#define VK_ENHANCED_LIGHTING_MIN_EXPOSURE_SCALE 0.000001f
#define VK_ENHANCED_LIGHTING_MAX_EXPOSURE_SCALE 1000000.0f
#define VK_ENHANCED_SHADOW_MIN_MAP_DIMENSION 64u
#define VK_ENHANCED_SHADOW_MAX_MAP_DIMENSION 2048u
#define VK_ENHANCED_RAY_SHADOW_MAX_AREA_SAMPLES 16u
#define VK_ENHANCED_RAY_SHADOW_MAX_RAYS_PER_TILE 65536u
#define VK_ENHANCED_RAY_SHADOW_DEFAULT_RAYS_PER_TILE 16384u
#define VK_ENHANCED_LIGHTING_GTAO_MIN_RADIUS_M 0.01f
#define VK_ENHANCED_LIGHTING_GTAO_MAX_RADIUS_M 100.0f
#define VK_ENHANCED_LIGHTING_GTAO_MAX_INTENSITY 2.0f
#define VK_ENHANCED_LIGHTING_GTAO_MAX_SAMPLE_COUNT 64u

enum {
    VK_ENHANCED_LIGHTING_ENVIRONMENT_DIFFUSE_SH9 = 1,
    VK_ENHANCED_LIGHTING_ENVIRONMENT_SPECULAR_GGX = 2,
    VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_16 = 16,
    VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_32 = 32,
    VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_64 = 64,
};

typedef struct VoodkaEnhancedLightingDepthV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t space;
    uint32_t compare;
    float near_m;
    float far_m;
    float constant_bias_m;
    float slope_bias_scale;
    float max_bias_m;
    uint32_t flags;
    uint32_t reserved[2];
} VoodkaEnhancedLightingDepthV1;

/* Enhanced shadow-map allocation and fitting controls. The directional
 * padding also extends the derived far plane for unbounded spot lights. */
typedef struct VoodkaEnhancedShadowSettingsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t map_width;
    uint32_t map_height;
    float directional_padding_m;
    float spot_near_m;
    uint32_t reserved[2];
} VoodkaEnhancedShadowSettingsV1;

/* V2 adds a bounded directional cascade count and deterministic comparison
 * filtering. A radius of zero is a hard comparison; one selects a fixed 3x3
 * PCF kernel. Cascade blend width is a fraction of the smaller adjacent split
 * interval, centered on each practical split. */
typedef struct VoodkaEnhancedShadowSettingsV2 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t map_width;
    uint32_t map_height;
    uint32_t directional_cascade_count;
    uint32_t pcf_radius_texels;
    float cascade_split_lambda;
    float cascade_overlap_fraction;
    float directional_padding_m;
    float spot_near_m;
    uint32_t reserved[2];
} VoodkaEnhancedShadowSettingsV2;

/* BVH ray visibility is opt-in. Area emitters always start with a four-point
 * stratified estimate and add samples only when observed visibility is mixed,
 * up to maximum_area_samples. The ray ceiling is shared by all samples in a
 * tile and enforced by its single raster owner. */
typedef struct VoodkaEnhancedRayShadowSettingsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t enabled;
    uint32_t maximum_area_samples;
    uint32_t maximum_rays_per_tile;
    uint32_t reserved[3];
} VoodkaEnhancedRayShadowSettingsV1;

/* Factors are linear. emissive_factor is expressed in the renderer's declared
 * SI radiometric scale. A triangle has either a tangent frame at all vertices
 * or no tangent frame at any vertex (all-zero tangent vec4s). */
typedef struct VoodkaEnhancedLightingMaterialV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t shading_model;
    uint32_t alpha_mode;
    uint32_t cull_mode;
    uint32_t flags;
    uint32_t reserved0;
    uint32_t reserved1;
    uint64_t stable_id;
    uint64_t revision;
    float base_color_linear_rgba[4];
    float emissive_linear_rgb[3];
    float metallic_factor;
    float roughness_factor;
    float index_of_refraction;
    float alpha_cutoff;
    uint32_t reserved[3];
} VoodkaEnhancedLightingMaterialV1;

/* Linear data textures for enhanced surface shading. RGB8 normal texels encode
 * tangent-space XYZ in [0,255]; R8 height texels are linear scalar data. The
 * view memory is immutable and must remain valid until frame completion. */
typedef struct VoodkaEnhancedDataTextureViewV1 {
    uint32_t struct_size;
    uint32_t version;
    const uint8_t* pixels;
    uint64_t byte_length;
    uint32_t width;
    uint32_t height;
    uint32_t row_stride_bytes;
    uint32_t format;
    uint32_t wrap_u;
    uint32_t wrap_v;
    uint32_t filter;
    uint32_t reserved[2];
} VoodkaEnhancedDataTextureViewV1;

/* One optional binding per stable material ID. normal_strength scales the
 * decoded tangent-space XY components. height_strength scales finite-difference
 * slopes per normalized UV; maps are bilinear or nearest and repeat or clamp. */
typedef struct VoodkaEnhancedLightingSurfaceMapsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t material_stable_id;
    float normal_strength;
    float height_strength;
    uint32_t flags;
    uint32_t reserved;
    VoodkaEnhancedDataTextureViewV1 normal_map;
    VoodkaEnhancedDataTextureViewV1 height_map;
} VoodkaEnhancedLightingSurfaceMapsV1;

/* Linear RGB32F equirectangular radiance prefiltered for the listed perceptual
 * roughness. Pixel data is caller-owned and immutable through frame end. */
typedef struct VoodkaEnhancedLightingEnvironmentMipV1 {
    uint32_t struct_size;
    uint32_t version;
    const float* pixels;
    uint64_t byte_length;
    uint32_t width;
    uint32_t height;
    uint32_t row_stride_bytes;
    float perceptual_roughness;
    uint32_t reserved[2];
} VoodkaEnhancedLightingEnvironmentMipV1;

/* Diffuse SH coefficients contain incident linear radiance in the basis order
 * documented by lighting_math.h. Specular levels are caller-prefiltered GGX
 * convolutions ordered from roughness zero through one. */
typedef struct VoodkaEnhancedLightingEnvironmentV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t flags;
    uint32_t specular_mip_count;
    float diffuse_radiance_sh9_rgb[9][3];
    uint32_t reserved0;
    const VoodkaEnhancedLightingEnvironmentMipV1* specular_mips;
    uint64_t specular_mips_byte_length;
    uint32_t reserved[2];
} VoodkaEnhancedLightingEnvironmentV1;

/* R8 baked/probe occlusion is sampled in normalized material UV and multiplies
 * diffuse indirect light only. Strength blends the sampled factor with one. */
typedef struct VoodkaEnhancedLightingOcclusionMapV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t material_stable_id;
    float strength;
    uint32_t reserved[3];
    VoodkaEnhancedDataTextureViewV1 texture;
} VoodkaEnhancedLightingOcclusionMapV1;

/* Half-resolution GTAO requires the single-sample opaque visibility buffer.
 * Baked maps remain independently usable in forward-plus. */
typedef struct VoodkaEnhancedLightingGtaoSettingsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t enabled;
    uint32_t sample_count;
    float radius_m;
    float intensity;
    float bias_m;
    float depth_sigma_m;
    float normal_power;
    uint32_t reserved[3];
} VoodkaEnhancedLightingGtaoSettingsV1;

/* Temporal history is optional and applies only to linear lighting output
 * from a depth-tested visibility frame. The maximum history weight remains
 * strictly below one, so a valid current sample always contributes. */
typedef struct VoodkaEnhancedTemporalLightingSettingsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t enabled;
    uint32_t maximum_history_length;
    float maximum_history_weight;
    float absolute_depth_tolerance_m;
    float relative_depth_tolerance;
    float minimum_normal_dot;
    float maximum_motion_pixels;
    uint32_t reserved;
} VoodkaEnhancedTemporalLightingSettingsV1;

/* Motion points from a current output-pixel center to the matching previous
 * frame pixel center. The caller keeps this immutable through frame end. */
typedef struct VoodkaEnhancedTemporalMotionV1 {
    float motion_to_previous_pixels[2];
} VoodkaEnhancedTemporalMotionV1;

typedef struct VoodkaEnhancedTemporalMotionMapV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t width;
    uint32_t height;
    uint32_t row_stride_bytes;
    uint32_t reserved;
    const VoodkaEnhancedTemporalMotionV1* pixels;
    uint64_t byte_length;
    uint64_t environment_revision;
    uint64_t caller_epoch;
} VoodkaEnhancedTemporalMotionMapV1;

typedef struct VoodkaEnhancedTemporalLightingStatsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t enabled;
    uint32_t history_valid;
    uint64_t samples;
    uint64_t reused;
    uint64_t invalid_current;
    uint64_t frame_key_reset;
    uint64_t motion_rejected;
    uint64_t out_of_bounds;
    uint64_t identity_rejected;
    uint64_t depth_rejected;
    uint64_t normal_rejected;
    uint64_t history_bytes;
} VoodkaEnhancedTemporalLightingStatsV1;

/* Light color is linear RGB chromaticity. direction_world points along emitted
 * light travel (surface-to-light is its negative). A rectangle's normal is
 * cross(axis_u_world, axis_v_world); its axes are unit/orthogonal, and
 * area_size_m contains full side lengths. source_radius_m is a finite emitter
 * radius and the named minimum-distance regularizer for point/spot attenuation:
 * outside it attenuation remains inverse-square; inside it uses the radius
 * squared denominator. range_m zero means no finite cutoff; otherwise apply
 * w = max(1 - (d/range)^4, 0)^2 as a smooth range window. radiometric_value
 * units are W/m^2 for ambient irradiance and directional delta-light
 * irradiance, W/(m^2 sr) for rectangle radiance, and W/sr for point/spot
 * radiant intensity. Directional radiometric_value is integrated over its
 * delta solid angle; it is not finite-angle radiance. A local source radius
 * is in meters. */
typedef struct VoodkaEnhancedLightingLightV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t type;
    uint32_t mobility;
    uint32_t casts_shadow;
    uint32_t flags;
    uint32_t reserved0;
    uint32_t reserved1;
    uint64_t stable_id;
    uint64_t revision;
    float position_world_m[3];
    float direction_world[3];
    float color_linear_rgb[3];
    float radiometric_value;
    float range_m;
    float source_radius_m;
    float inner_cone_cos;
    float outer_cone_cos;
    float axis_u_world[3];
    float axis_v_world[3];
    float area_size_m[2];
    uint32_t reserved[2];
} VoodkaEnhancedLightingLightV1;

typedef struct VoodkaEnhancedLightingVertexV1 {
    float position_world_m[3];
    float normal_world[3];
    float tangent_world_handedness[4];
    float uv0[2];
    float uv1[2];
} VoodkaEnhancedLightingVertexV1;

/* IDs are stable across frames. geometry_revision changes when deformation or
 * topology changes; material_index is an index into the immutable frame array. */
typedef struct VoodkaEnhancedLightingTriangleV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t material_index;
    uint32_t flags;
    VoodkaEnhancedLightingVertexV1 vertex[3];
    uint64_t instance_id;
    uint64_t primitive_id;
    uint64_t geometry_revision;
    uint32_t reserved[4];
} VoodkaEnhancedLightingTriangleV1;

/* Arrays and the embedded depth contract are immutable through frame completion.
 * byte_length must cover count * element-size; pointer validity and lifetime are
 * the caller's responsibility. A failed frame validation rejects the whole
 * enhanced lighting frame before any lighting output is written. */
typedef struct VoodkaEnhancedLightingFrameV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t coordinate_system;
    uint32_t world_unit;
    uint32_t radiometry;
    uint32_t flags;
    uint32_t material_count;
    uint32_t light_count;
    uint32_t reserved0;
    uint32_t reserved1;
    uint64_t frame_id;
    uint64_t scene_revision;
    uint64_t lighting_revision;
    const VoodkaEnhancedLightingMaterialV1* materials;
    uint64_t materials_byte_length;
    const VoodkaEnhancedLightingLightV1* lights;
    uint64_t lights_byte_length;
    VoodkaEnhancedLightingDepthV1 depth;
} VoodkaEnhancedLightingFrameV1;

/* Per-view resolve controls are copied at the frame boundary. Camera position
 * is in the same world-space meters as lighting vertices. exposure_scale is a
 * positive linear multiplier applied before the selected tone curve. */
typedef struct VoodkaEnhancedLightingResolveV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t tone_map;
    uint32_t reserved0;
    float camera_position_world_m[3];
    float exposure_scale;
    uint32_t reserved[2];
} VoodkaEnhancedLightingResolveV1;

uint32_t vk_enhanced_lighting_validate_depth_v1(
    const VoodkaEnhancedLightingDepthV1* depth);
uint32_t vk_enhanced_lighting_validate_shadow_settings_v1(
    const VoodkaEnhancedShadowSettingsV1* settings);
uint32_t vk_enhanced_lighting_validate_shadow_settings_v2(
    const VoodkaEnhancedShadowSettingsV2* settings);
uint32_t vk_enhanced_lighting_validate_ray_shadow_settings_v1(
    const VoodkaEnhancedRayShadowSettingsV1* settings);
uint32_t vk_enhanced_lighting_validate_environment_v1(
    const VoodkaEnhancedLightingEnvironmentV1* environment);
uint32_t vk_enhanced_lighting_validate_occlusion_map_v1(
    const VoodkaEnhancedLightingOcclusionMapV1* map);
uint32_t vk_enhanced_lighting_validate_gtao_settings_v1(
    const VoodkaEnhancedLightingGtaoSettingsV1* settings);
uint32_t vk_enhanced_lighting_validate_temporal_settings_v1(
    const VoodkaEnhancedTemporalLightingSettingsV1* settings);
uint32_t vk_enhanced_lighting_validate_temporal_motion_map_v1(
    const VoodkaEnhancedTemporalMotionMapV1* motion_map);
uint32_t vk_enhanced_lighting_validate_data_texture_v1(
    const VoodkaEnhancedDataTextureViewV1* texture,
    uint32_t expected_format);
uint32_t vk_enhanced_lighting_validate_surface_maps_v1(
    const VoodkaEnhancedLightingSurfaceMapsV1* maps);
uint32_t vk_enhanced_lighting_validate_material_v1(
    const VoodkaEnhancedLightingMaterialV1* material);
uint32_t vk_enhanced_lighting_validate_light_v1(
    const VoodkaEnhancedLightingLightV1* light);
uint32_t vk_enhanced_lighting_validate_vertex_v1(
    const VoodkaEnhancedLightingVertexV1* vertex);
uint32_t vk_enhanced_lighting_validate_triangle_v1(
    const VoodkaEnhancedLightingTriangleV1* triangle,
    uint32_t material_count);
uint32_t vk_enhanced_lighting_validate_frame_v1(
    const VoodkaEnhancedLightingFrameV1* frame);
uint32_t vk_enhanced_lighting_validate_resolve_v1(
    const VoodkaEnhancedLightingResolveV1* resolve);

#ifdef __cplusplus
}

static_assert(sizeof(VoodkaEnhancedDataTextureViewV1) ==
              VK_ENHANCED_DATA_TEXTURE_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedLightingSurfaceMapsV1) ==
              VK_ENHANCED_SURFACE_MAPS_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedLightingResolveV1) ==
              VK_ENHANCED_LIGHTING_RESOLVE_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedRayShadowSettingsV1) ==
              VK_ENHANCED_RAY_SHADOW_SETTINGS_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedLightingEnvironmentMipV1) ==
              VK_ENHANCED_LIGHTING_ENVIRONMENT_MIP_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedLightingEnvironmentV1) ==
              VK_ENHANCED_LIGHTING_ENVIRONMENT_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedLightingOcclusionMapV1) ==
              VK_ENHANCED_LIGHTING_OCCLUSION_MAP_V1_SIZE);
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
static_assert(offsetof(VoodkaEnhancedLightingResolveV1,
                       camera_position_world_m) == 16);
static_assert(offsetof(VoodkaEnhancedLightingResolveV1,
                       exposure_scale) == 28);
#endif

#endif
