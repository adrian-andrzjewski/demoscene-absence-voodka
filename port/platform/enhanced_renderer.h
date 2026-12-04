#ifndef VOODKA_ENHANCED_RENDERER_H
#define VOODKA_ENHANCED_RENDERER_H

#include <stdint.h>

#include "../engine/core/render/texture_triangle_rasterizer.h"
#include "../engine/core/render/software_sprite_compositor.h"
#include "../demo/voodka/render/demo_render_contract.h"
#include "../demo/voodka/render/demo_scene_ids.h"
#include "../engine/core/water/water_types.h"
#include "enhanced_lighting_contract.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_ENHANCED_RENDERER_EXACT = 0,
    VK_ENHANCED_RENDERER_TILED = 1,
    VK_ENHANCED_FILTER_NEAREST = 0,
    VK_ENHANCED_FILTER_BILINEAR = 1,
    VK_ENHANCED_MAX_SCALE = 4,
    VK_ENHANCED_MAX_WORKERS = 8,
    VK_ENHANCED_TEXTURE_VIEW_VERSION_1 = 1,
    VK_ENHANCED_SAMPLER_STATE_VERSION_1 = 1,
    VK_ENHANCED_SAMPLER_STATE_VERSION_2 = 2,
    VK_ENHANCED_FRAME_QUALITY_VERSION_1 = 1,
    VK_ENHANCED_AA_CONFIG_VERSION_1 = 1,
    VK_ENHANCED_AA_STATS_VERSION_1 = 1,
    VK_ENHANCED_GEOMETRY_PROFILE_VERSION_1 = 1,
    VK_ENHANCED_TRIANGLE_INPUT_VERSION_2 = 2,
    VK_ENHANCED_TRIANGLE_INPUT_V2_SIZE = 80,
    VK_ENHANCED_TRIANGLE_INPUT_FLAG_CLIP_OUTCODES = 1,
    VK_ENHANCED_VR_WORLD_LIGHTING_TRIANGLE_VERSION_1 = 1,
    VK_ENHANCED_VR_WORLD_LIGHTING_TRIANGLE_V1_SIZE = 48,
    VK_ENHANCED_P2_LIGHTING_TRIANGLE_VERSION_1 =
        VK_ENHANCED_VR_WORLD_LIGHTING_TRIANGLE_VERSION_1,
    VK_ENHANCED_P2_LIGHTING_TRIANGLE_V1_SIZE =
        VK_ENHANCED_VR_WORLD_LIGHTING_TRIANGLE_V1_SIZE,
    VK_ENHANCED_SCENE_INPUT_MODE_PROJECTED = 0,
    VK_ENHANCED_SCENE_INPUT_MODE_CAMERA = 1,
    VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED = 0,
    VK_ENHANCED_SCENE_LIGHTING_PROFILE_P2_DAYLIGHT_PREVIEW = 1,
    VK_ENHANCED_SCENE_LIGHTING_PROFILE_P5_CAMERA_PREVIEW = 2,
    VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW = 3,
    VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW = 4,
    VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW = 5,
    VK_ENHANCED_CAMERA_PROJECTION_VERSION_1 = 1,
    VK_ENHANCED_CAMERA_PROJECTION_V1_SIZE = 80,
    VK_ENHANCED_CAMERA_TRIANGLE_VERSION_1 = 1,
    VK_ENHANCED_CAMERA_TRIANGLE_V1_SIZE = 76,
    VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2 = 2,
    VK_ENHANCED_CAMERA_TRIANGLE_V2_SIZE = 184,
    VK_ENHANCED_CAMERA_TRIANGLE_VERSION_3 = 3,
    VK_ENHANCED_CAMERA_TRIANGLE_V3_SIZE = 256,
    VK_ENHANCED_CAMERA_SPRITE_QUAD_VERSION_1 = 1,
    VK_ENHANCED_CAMERA_SPRITE_QUAD_V1_SIZE = 176,
    VK_ENHANCED_DEPTH_STATS_VERSION_1 = 1,
    VK_ENHANCED_DEPTH_STATS_VERSION_2 = 2,
    VK_ENHANCED_DEPTH_STATUS_DISABLED = 0,
    VK_ENHANCED_DEPTH_STATUS_CONFIGURED_UNUSED = 1,
    VK_ENHANCED_DEPTH_STATUS_ACTIVE = 2,
    VK_ENHANCED_DEPTH_STATUS_FALLBACK = 3,
    VK_ENHANCED_SCENE_TRANSFORM_VERSION_1 = 1,
    VK_ENHANCED_SCENE_TRANSFORM_V1_SIZE = 120,
    VK_ENHANCED_SCENE_TRANSFORM_VERSION_2 = 2,
    VK_ENHANCED_SCENE_TRANSFORM_V2_SIZE = 128,
    VK_ENHANCED_SCENE_TRANSFORM_MODE_LEGACY = 0,
    VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING = 1,
    VK_ENHANCED_SCENE_TRANSFORM_MODE_SCENE_AWARE = 2,
    VK_ENHANCED_SCENE_TRANSFORM_FLAG_NORMAL_UV0 = 1,
    VK_ENHANCED_SCENE_TRANSFORM_FLAG_CAMERA_NORMALS = 2,
    VK_ENHANCED_VISIBILITY_STATS_VERSION_1 = 1,
    VK_ENHANCED_VISIBILITY_FALLBACK_NONE = 0,
    VK_ENHANCED_VISIBILITY_FALLBACK_UNSUPPORTED = 1,
    VK_ENHANCED_VISIBILITY_FALLBACK_STORAGE = 2,
    VK_ENHANCED_VISIBILITY_FALLBACK_QUALITY = 3,
    VK_ENHANCED_PROFILE_STAGE_TRANSFORM = 1,
    VK_ENHANCED_PROFILE_STAGE_SORT = 2,
    VK_ENHANCED_PROFILE_STAGE_PROJECTION = 3,
    VK_ENHANCED_PROFILE_STAGE_TRANSFORM_PROJECT = 4,
    VK_ENHANCED_PROFILE_STAGE_P4_SCENE_SUBMIT = 5,
    VK_ENHANCED_PROFILE_STAGE_P3_INITIALIZATION = 6,
    VK_ENHANCED_PROFILE_STAGE_P3_FIRST_PRESENT = 7,
    VK_ENHANCED_PROFILE_STAGE_P3_ASSET_LOAD = 8,
    VK_ENHANCED_PROFILE_STAGE_P3_TEXTURE_ADJUST = 9,
    VK_ENHANCED_PROFILE_STAGE_P3_GEOMETRY_PREP = 10,
    VK_ENHANCED_AA_NONE = 0,
    VK_ENHANCED_AA_COVERAGE4 = 1,
    VK_ENHANCED_AA_ADAPTIVE = 2,
    VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES = 1,
    VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS = 2,
    VK_ENHANCED_POST_FILTER_CONFIG_VERSION_1 = 1,
    VK_ENHANCED_POST_FILTER_NONE = 0,
    VK_ENHANCED_POST_FILTER_FXAA = 1,
    VK_ENHANCED_AA_FALLBACK_NONE = 0,
    VK_ENHANCED_AA_FALLBACK_STORAGE_BUDGET = 1,
    VK_ENHANCED_AA_FALLBACK_ALLOCATION = 2,
    VK_ENHANCED_AA_FALLBACK_RENDER = 3,
    VK_ENHANCED_QUALITY_CONTROLLER_SETTINGS_VERSION_1 = 1,
    VK_ENHANCED_QUALITY_CONTROLLER_STATS_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_RATE_STATS_VERSION_1 = 1,
    VK_ENHANCED_QUALITY_ACTION_HARD_SHADOWS = 1,
    VK_ENHANCED_QUALITY_ACTION_REDUCED_GTAO = 2,
    VK_ENHANCED_QUALITY_ACTION_FORWARD_PLUS = 4,
    VK_ENHANCED_QUALITY_ACTION_LOWER_RASTER_SCALE = 8,
    VK_ENHANCED_QUALITY_ACTION_LOWER_LIGHTING_RATE = 16,
    VK_ENHANCED_QUALITY_MEMORY_DISABLE_TEMPORAL = 1,
    VK_ENHANCED_QUALITY_MEMORY_DISABLE_GTAO = 2,
    VK_ENHANCED_QUALITY_MEMORY_FORWARD_PLUS = 4,
    VK_ENHANCED_QUALITY_MEMORY_DISABLE_AA = 8,
    VK_ENHANCED_QUALITY_MEMORY_LOWER_RASTER_SCALE = 16,
    VK_ENHANCED_QUALITY_MEMORY_DISABLE_LIGHTING_RATE = 32,
    VK_ENHANCED_QUALITY_FALLBACK_NONE = 0,
    VK_ENHANCED_QUALITY_FALLBACK_TEMPORAL_HISTORY = 1,
    VK_ENHANCED_QUALITY_FALLBACK_GTAO = 2,
    VK_ENHANCED_QUALITY_FALLBACK_VISIBILITY_BUFFER = 3,
    VK_ENHANCED_QUALITY_FALLBACK_MANDATORY_STORAGE = 4,
    VK_ENHANCED_QUALITY_FALLBACK_OPTIONAL_STORAGE = 5,
    VK_ENHANCED_QUALITY_FALLBACK_ALLOCATION = 6,
    VK_ENHANCED_QUALITY_FALLBACK_LIGHTING_RATE_STORAGE = 7,
    VK_ENHANCED_TEXEL_INDEX8 = 1,
    VK_ENHANCED_TEXEL_RGB8 = 2,
    VK_ENHANCED_SAMPLER_FILTER_INHERIT = 0,
    VK_ENHANCED_SAMPLER_FILTER_NEAREST = 1,
    VK_ENHANCED_SAMPLER_FILTER_BILINEAR = 2,
    VK_ENHANCED_SAMPLER_FILTER_TRILINEAR = 3,
    VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC = 4,
    VK_ENHANCED_SAMPLER_FILTER_EWA = 5,
    VK_ENHANCED_EWA_MAX_TAPS = 64,
    VK_ENHANCED_OUTPUT_INDEXED = 0,
    VK_ENHANCED_OUTPUT_ORDERED_DITHER = 1,
    VK_ENHANCED_OUTPUT_RGBA8 = 2,
    VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB = 1,
    VK_ENHANCED_PRESENTATION_UNAVAILABLE = 0,
    VK_ENHANCED_PRESENTATION_GEOMETRY = 1,
    VK_ENHANCED_PRESENTATION_COMPATIBILITY = 2,
    VK_ENHANCED_PRESENTATION_FALLBACK = 3,
    VK_ENHANCED_PRESENTATION_ENHANCED_WATER = 4,
    /* Quality allocation order when a finite frame budget is active. */
    VK_ENHANCED_MATERIAL_HINT_ORDINARY_COLOR = 0,
    VK_ENHANCED_MATERIAL_HINT_PIXEL_ART = 1,
    VK_ENHANCED_MATERIAL_HINT_LOOKUP_LIGHTMAP = 2,
    VK_ENHANCED_WRAP_REPEAT = 0,
    VK_ENHANCED_WRAP_CLAMP = 1,
    VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET = 1,
    VK_ENHANCED_PROJECTED_SCENE_PROFILE_VERSION_1 = 1,
    VK_ENHANCED_PROJECTED_MATERIAL_PROFILE_VERSION_1 = 1,
    VK_ENHANCED_PROJECTED_UV_ATTR0 = 0,
    VK_ENHANCED_PROJECTED_UV_ATTR1 = 1,
    /* Bit 1 transposes U/V after selecting the source lane in bit 0. */
    VK_ENHANCED_PROJECTED_UV_ATTR0_TRANSPOSED = 2,
    VK_ENHANCED_PROJECTED_UV_ATTR1_TRANSPOSED = 3,
    VK_ENHANCED_PROJECTED_MATERIAL_INDEXED = 0,
    VK_ENHANCED_PROJECTED_MATERIAL_INDEX_OFFSET = 1,
    VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD = 2,
    VK_ENHANCED_PROJECTED_FILTER_INHERIT = 0,
    VK_ENHANCED_PROJECTED_FILTER_NEAREST = 1,
    VK_ENHANCED_PROJECTED_FILTER_BILINEAR = 2,
    VK_ENHANCED_PROJECTED_SCENE_PROFILE_V1_SIZE = 40,
    VK_ENHANCED_PROJECTED_MATERIAL_PROFILE_V1_SIZE = 64,
    VK_ENHANCED_PROJECTED_MATERIAL_CAPACITY = 8,
    VK_ENHANCED_MAX_MIP_LEVELS = 16,
    /* Compatibility preserves the pre-contract enhanced color mapping. */
    VK_ENHANCED_COLOR_SPACE_COMPATIBILITY = 0,
    /* VGA DAC values expanded to 8-bit display-encoded RGB. */
    VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB = 1,
    /* sRGB-decoded Q16 values for interpolation and nearest-palette search. */
    VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT = 2,
    /* Reference-renderer filter arithmetic backend controls for validation. */
    VK_ENHANCED_SIMD_BACKEND_AUTO = 0,
    VK_ENHANCED_SIMD_BACKEND_SCALAR = 1,
    VK_ENHANCED_SIMD_BACKEND_SSE2 = 2,
    VK_ENHANCED_SIMD_BACKEND_AVX2 = 3,
    VK_RENDER_FLAG_ENHANCED_ACTIVE = 0x80000000u,
};

typedef struct VoodkaEnhancedRendererOptions {
    uint32_t renderer;
    uint32_t scale;
    uint32_t zbuffer;
    uint32_t filter;
    uint32_t workers; /* 0 = automatic, 1 = serial */
    uint32_t color_space; /* compatibility, display RGB, or linear light */
} VoodkaEnhancedRendererOptions;

/* Enhanced geometry AA is configured separately so the existing renderer
 * options ABI and its scale semantics remain stable for assembly callers. */
typedef struct VoodkaEnhancedAAConfigV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t mode;
    uint32_t sample_shading;
    uint32_t refinement_budget; /* adaptive sample/primitive work units */
    uint32_t reserved;
} VoodkaEnhancedAAConfigV1;

/* Truecolor image filtering is independent from geometry AA. FXAA requires
 * RGBA8 output and runs after linear-light sample resolve. */
typedef struct VoodkaEnhancedPostFilterConfigV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t mode;
    uint32_t reserved;
} VoodkaEnhancedPostFilterConfigV1;

typedef struct VoodkaEnhancedAAStatsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t requested_mode;
    uint32_t active_mode;
    uint64_t frame_id;
    uint64_t coverage_tests;
    uint64_t covered_samples;
    uint64_t covered_pixels;
    uint64_t shaded_samples;
    uint64_t shaded_pixels;
    uint64_t resolved_edge_pixels;
    uint64_t refinement_requested;
    uint64_t refinement_granted;
    uint64_t allocation_high_water;
    uint32_t fallback_reason;
    uint32_t fallback;
    uint64_t reserved[2];
} VoodkaEnhancedAAStatsV1;

/* Optional stage timings for one completed enhanced frame. raster_wall_ns
 * includes coverage/depth work. material_shading_worker_ns is the sum of
 * per-worker material time and can exceed raster_wall_ns under parallelism. */
typedef struct VoodkaEnhancedTimingStatsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t frame_id;
    uint64_t setup_wall_ns;
    uint64_t raster_wall_ns;
    uint64_t material_shading_worker_ns;
    uint64_t resolve_wall_ns;
    /* Post-filter component; may overlap presentation_wall_ns for indexed
     * compatibility scenes that filter during the presentation handoff. */
    uint64_t post_filter_wall_ns;
} VoodkaEnhancedTimingStatsV1;

/* Adaptive refinement budget is charged in estimated sample/primitive tests.
 * A pixel is selected only when its deterministic estimated work fits. */
typedef struct VoodkaEnhancedRefinementStatsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t frame_id;
    uint64_t requested_work;
    uint64_t granted_work;
    uint64_t work_budget;
    uint64_t selected_pixels;
    uint64_t edge_candidate_pixels;
    uint64_t high_variance_candidate_pixels;
    uint32_t budget_saturated;
    uint32_t reserved;
} VoodkaEnhancedRefinementStatsV1;

typedef struct VoodkaEnhancedVertexInput {
    int32_t camera_x;
    int32_t camera_y;
    int32_t camera_z; /* frame adapter maps this source Z to positive view depth */
    uint32_t uv_8_8; /* low/high words are unsigned 8.8 U/V */
} VoodkaEnhancedVertexInput;

typedef struct VoodkaEnhancedTriangleInput {
    VoodkaEnhancedVertexInput vertex[3];
} VoodkaEnhancedTriangleInput;

/* Versioned camera-space triangle input carrying clip-plane classification
 * prepared once per transformed mesh vertex. Outcodes use the six canonical
 * enhanced clip planes; zero means inside all planes. `instance_outcode` is
 * the AND of every vertex outcode in the current mesh instance, allowing a
 * conservative whole-instance rejection while the exact triangle remains
 * queued for bounded fallback. */
typedef struct VoodkaEnhancedTriangleInputV2 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t flags;
    uint32_t instance_outcode;
    VoodkaEnhancedVertexInput vertex[3];
    uint32_t vertex_outcodes[3];
    uint32_t reserved;
} VoodkaEnhancedTriangleInputV2;

/* The P2/P5 world adapter pairs a camera-space V2 triangle with source mesh
 * indices and stable identity. World positions and smooth normals are read
 * from bounded worker scratch during this synchronous call; no pointer
 * escapes into the frame command list. */
typedef struct VoodkaEnhancedVrWorldLightingTriangleV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t vertex_index[3];
    uint32_t reserved;
    uint64_t instance_id;
    uint64_t primitive_id;
    uint64_t geometry_revision;
} VoodkaEnhancedVrWorldLightingTriangleV1;
typedef VoodkaEnhancedVrWorldLightingTriangleV1
    VoodkaEnhancedP2LightingTriangleV1;

/* Camera-space contract for scenes that currently narrow projected XY to
 * integer screen coordinates before enhanced submission. camera_z remains in
 * the scene's source camera coordinate system; the frame projection profile
 * converts it to positive view depth. UV lanes retain the source 8.8 payload
 * used by the scene's existing material adapter. */
typedef struct VoodkaEnhancedCameraVertexInputV1 {
    int32_t camera_x;
    int32_t camera_y;
    int32_t camera_z;
    uint32_t uv0_8_8;
    uint32_t uv1_8_8;
} VoodkaEnhancedCameraVertexInputV1;

typedef struct VoodkaEnhancedCameraTriangleInputV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t flags;
    uint32_t reserved;
    VoodkaEnhancedCameraVertexInputV1 vertex[3];
} VoodkaEnhancedCameraTriangleInputV1;

/* Camera-space V2 carries transformed positions and texture coordinates as
 * doubles. It avoids narrowing after the common scene-pose transform and
 * preserves fractional normal-derived UVs through perspective interpolation. */
typedef struct VoodkaEnhancedCameraVertexInputV2 {
    double camera_x;
    double camera_y;
    double camera_z;
    double uv0_u;
    double uv0_v;
    double uv1_u;
    double uv1_v;
} VoodkaEnhancedCameraVertexInputV2;

typedef struct VoodkaEnhancedCameraTriangleInputV2 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t flags;
    uint32_t reserved;
    VoodkaEnhancedCameraVertexInputV2 vertex[3];
} VoodkaEnhancedCameraTriangleInputV2;

/* Camera-space V3 adds a per-vertex camera-space shading normal. The
 * positions, UVs and normal directions are perspective-correctly interpolated
 * by the lighting attribute path; the raster input remains V2-compatible. */
typedef struct VoodkaEnhancedCameraVertexInputV3 {
    double camera_x;
    double camera_y;
    double camera_z;
    double uv0_u;
    double uv0_v;
    double uv1_u;
    double uv1_v;
    double normal_camera_x;
    double normal_camera_y;
    double normal_camera_z;
} VoodkaEnhancedCameraVertexInputV3;

typedef struct VoodkaEnhancedCameraTriangleInputV3 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t flags;
    uint32_t reserved;
    VoodkaEnhancedCameraVertexInputV3 vertex[3];
} VoodkaEnhancedCameraTriangleInputV3;

/* Camera-space quad adapter for projective RGBA/indexed sprites. UV values
 * are local texel-edge coordinates within the command's source rectangle.
 * The renderer clips the convex quad against its active camera frustum, then
 * submits perspective-correct q/uq/vq values to the shared sprite compositor. */
typedef struct VoodkaEnhancedCameraSpriteVertexV1 {
    double camera_x;
    double camera_y;
    double camera_z;
    double u;
    double v;
} VoodkaEnhancedCameraSpriteVertexV1;

typedef struct VoodkaEnhancedCameraSpriteQuadV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t flags;
    uint32_t reserved;
    VoodkaEnhancedCameraSpriteVertexV1 vertex[4];
} VoodkaEnhancedCameraSpriteQuadV1;

/* Frame-scoped scene transform request. Source positions and normals are
 * signed 16-bit XYZ triples with the supplied byte stride. Output positions
 * are tightly packed double XYZ triples; optional normal_uv0 is a tightly
 * packed double UV pair per vertex. Scene id selects the existing Euler
 * matrix convention (including P4's prep_rot1/2 coefficient sign); matrix
 * composition and vertex math use double precision. */
typedef struct VoodkaEnhancedSceneTransformInputV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t scene_id;
    uint32_t vertex_count;
    uint32_t source_stride_bytes;
    uint32_t flags;
    const int16_t* source_positions;
    double* camera_positions;
    const int16_t* source_normals;
    double* normal_uv0;
    int32_t object_angle[3];
    int32_t camera_angle[3];
    double translation_x;
    double translation_y;
    double translation_z;
    double normal_uv_bias_u;
    double normal_uv_bias_v;
} VoodkaEnhancedSceneTransformInputV1;

/* V2 preserves the V1 transform request layout and adds a tightly packed
 * double XYZ output for source normals rotated into camera space. */
typedef struct VoodkaEnhancedSceneTransformInputV2 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t scene_id;
    uint32_t vertex_count;
    uint32_t source_stride_bytes;
    uint32_t flags;
    const int16_t* source_positions;
    double* camera_positions;
    const int16_t* source_normals;
    double* normal_uv0;
    int32_t object_angle[3];
    int32_t camera_angle[3];
    double translation_x;
    double translation_y;
    double translation_z;
    double normal_uv_bias_u;
    double normal_uv_bias_v;
    double* camera_normals;
} VoodkaEnhancedSceneTransformInputV2;

/* Per-frame perspective adapter for scene camera coordinates. focal and center
 * values follow the scene's screen-space convention; camera_depth_scale and
 * offset map source camera_z to positive view depth. Once adapted, every
 * enhanced path clips and projects the same positive view-depth coordinate;
 * q = 1 / view_depth, with larger q always nearer. Painter submission order
 * only resolves exact depth ties and preserves separate pass composition.
 * The common clipper applies near, far, left, right, top, and bottom planes in
 * double precision. */
typedef struct VoodkaEnhancedCameraProjectionV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t scene_id;
    uint32_t flags;
    double focal_x;
    double focal_y;
    double center_x;
    double center_y;
    double camera_depth_scale;
    double camera_depth_offset;
    double near_depth;
    double far_depth;
} VoodkaEnhancedCameraProjectionV1;

/* Opt-in counters for the P2/P5 camera-space path. V1 renderer geometry
 * profiles remain ABI-stable; these supplemental counters report the
 * frame-scoped vertex/outcode reuse and conservative visibility decisions. */
typedef struct VoodkaEnhancedVisibilityStatsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t frame_id;
    uint64_t transformed_vertices;
    uint64_t outcode_vertices;
    uint64_t instances_tested;
    uint64_t instances_common_outside;
    uint64_t triangles_instance_rejected;
    uint64_t triangles_trivially_rejected;
    uint64_t triangles_inside_fast_path;
    uint64_t clip_planes_evaluated;
    uint64_t outcode_wall_ns;
} VoodkaEnhancedVisibilityStatsV1;

/* Scene-owned contract for projected meshes whose legacy scene code already
 * owns transforms, clipping, visibility, and painter order. Material profiles
 * describe the texture layout and palette-index operation after those scene
 * decisions. The exact callback is used only if enhanced frame collection or
 * rasterization fails, and must draw into frame->current_target. */
typedef void (*VoodkaEnhancedExactTriangleFallbackV1)(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* triangle,
    const VoodkaRenderMaterial* material);

typedef struct VoodkaEnhancedProjectedMaterialProfileV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t texture0_width;
    uint32_t texture0_height;
    uint32_t texture0_row_stride;
    uint32_t texture1_width;
    uint32_t texture1_height;
    uint32_t texture1_row_stride;
    uint32_t uv0_source;
    uint32_t uv1_source;
    uint32_t material_operation;
    uint32_t filter;
    uint32_t wrap_u;
    uint32_t wrap_v;
    uint32_t reserved[2];
} VoodkaEnhancedProjectedMaterialProfileV1;

typedef struct VoodkaEnhancedProjectedSceneProfileV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t scene_id;
    uint32_t material_count;
    uint32_t flags;
    uint32_t reserved;
    const VoodkaEnhancedProjectedMaterialProfileV1* materials;
    VoodkaEnhancedExactTriangleFallbackV1 exact_fallback;
} VoodkaEnhancedProjectedSceneProfileV1;

#if defined(__cplusplus)
static_assert(sizeof(VoodkaEnhancedProjectedMaterialProfileV1) ==
              VK_ENHANCED_PROJECTED_MATERIAL_PROFILE_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedProjectedSceneProfileV1) ==
              VK_ENHANCED_PROJECTED_SCENE_PROFILE_V1_SIZE);
#endif

const VoodkaEnhancedProjectedSceneProfileV1*
vk_render_get_enhanced_projected_scene_profile_v1(uint32_t scene_id);

/* Optional caller-provided mip metadata is validated and retained by the
 * enhanced command. RGB8 levels use display-encoded RGB byte components. */
typedef struct VoodkaEnhancedMipLevelV1 {
    const uint8_t* pixels;
    uint64_t byte_length;
    uint32_t width;
    uint32_t height;
    uint32_t row_stride;
    uint32_t format;
} VoodkaEnhancedMipLevelV1;

/* Versioned enhanced-only texture view. All pointers and backing bytes must
 * remain valid and immutable through vk_enhanced_end_frame. row_stride and
 * byte_length are measured in bytes. A nonzero palette_identity is a stable,
 * unique cache identity for this texture content version and must change when
 * its pixel bytes are replaced; zero disables generated mip caching.
 * palette_epoch identifies producer palette-dependent texture data;
 * vk_enhanced_get_palette_epoch() reports the captured VGA palette epoch.
 * index_offset adds modulo 256 when its transform flag is set. */
typedef struct VoodkaEnhancedTextureViewV1 {
    uint32_t struct_size;
    uint32_t version;
    const uint8_t* pixels;
    uint64_t byte_length;
    uint32_t width;
    uint32_t height;
    uint32_t row_stride;
    uint32_t format;
    uint64_t palette_identity;
    uint64_t palette_epoch;
    int32_t index_offset;
    uint32_t transform_flags;
    const VoodkaEnhancedMipLevelV1* mip_levels;
    uint32_t mip_level_count;
    uint32_t reserved;
} VoodkaEnhancedTextureViewV1;

/* INHERIT uses the renderer-wide nearest/bilinear filter selected in
 * VoodkaEnhancedRendererOptions. TRILINEAR, ANISOTROPIC, and EWA are V1-only
 * opt-ins and require a generated or caller-provided mip chain; without one
 * they fall back to base-level bilinear. ANISOTROPIC adaptively uses at most
 * four probes. EWA uses at most VK_ENHANCED_EWA_MAX_TAPS source texels per
 * pixel and falls back to trilinear when its bounded ellipse does not fit. */
typedef struct VoodkaEnhancedSamplerStateV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t filter;
    uint32_t wrap_u;
    uint32_t wrap_v;
} VoodkaEnhancedSamplerStateV1;

/* V2 adds a scheduling hint. It preserves V1 filtering semantics and remains
 * opt-in through vk_enhanced_submit_triangle_v2. Lower hint values receive
 * deterministic budget priority first; the hint never changes texture color
 * interpretation or the caller-selected filter. */
typedef struct VoodkaEnhancedSamplerStateV2 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t filter;
    uint32_t wrap_u;
    uint32_t wrap_v;
    uint32_t material_hint;
} VoodkaEnhancedSamplerStateV2;

/* Optional deterministic work budget for one frame. The budget counts extra
 * anisotropic probes above the first probe, estimated conservatively from
 * each prepared primitive's screen-space bounding box. UINT64_MAX means no
 * cap; zero reduces anisotropic requests to trilinear. */
typedef struct VoodkaEnhancedFrameQualityV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t additional_probe_pixel_budget;
} VoodkaEnhancedFrameQualityV1;

/* Adaptive quality uses fixed windows and a discrete ordered action ladder.
 * Ratios are parts per million of target_frame_time_ns. Recovery must be
 * strictly below the overload threshold to provide hysteresis. */
typedef struct VoodkaEnhancedQualityControllerSettingsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t target_frame_time_ns;
    uint32_t window_frames;
    uint32_t overload_windows_to_degrade;
    uint32_t recovery_windows_to_restore;
    uint32_t over_budget_threshold_ppm;
    uint32_t recovery_threshold_ppm;
    uint32_t enabled_actions;
    uint32_t reserved[2];
} VoodkaEnhancedQualityControllerSettingsV1;

typedef struct VoodkaEnhancedQualityControllerStatsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t enabled;
    uint32_t applied_quality_level;
    uint32_t next_quality_level;
    uint32_t quality_level_count;
    uint32_t applied_actions;
    uint32_t memory_actions;
    uint32_t fallback_reason;
    uint32_t active_raster_scale;
    uint64_t frame_id;
    uint64_t target_frame_time_ns;
    uint64_t observed_frame_time_ns;
    uint64_t window_p95_ns;
    uint64_t memory_budget_bytes;
    uint64_t required_storage_bytes;
    uint64_t mandatory_storage_bytes;
    uint64_t transition_count;
    uint64_t reserved[2];
} VoodkaEnhancedQualityControllerStatsV1;

/* Diagnostic counts for one completed frame. They are collected only while
 * renderer statistics are enabled. A coarse representative costs two
 * lighting evaluations; reused samples cost none. */
typedef struct VoodkaEnhancedLightingRateStatsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t active;
    uint32_t reserved;
    uint64_t frame_id;
    uint64_t lighting_evaluations;
    uint64_t reused_samples;
} VoodkaEnhancedLightingRateStatsV1;

/* Optional output for the enhanced renderer. RGBA8 is sRGB-encoded and uses
 * a logical 320x200 extent; presentation enlarges it with point sampling.
 * Pixels remain valid until the next successful enhanced begin-frame or
 * output-mode change. */
typedef struct VoodkaEnhancedRgbaFrameV1 {
    uint32_t struct_size;
    uint32_t version;
    const uint8_t* pixels;
    uint32_t width;
    uint32_t height;
    uint32_t row_stride;
    uint32_t format;
    /* Appended so existing V1 frame field offsets remain stable. */
    uint64_t byte_length;
} VoodkaEnhancedRgbaFrameV1;

/* Optional diagnostics for one completed enhanced frame. Counters stay off
 * unless explicitly enabled so normal rendering has no per-pixel accounting. */
typedef struct VoodkaEnhancedRendererStats {
    uint64_t frame_id;
    uint64_t worker_count;
    uint64_t primitive_count;
    uint64_t tile_count;
    uint64_t covered_samples;
    uint64_t shaded_samples;
    uint64_t nearest_samples;
    uint64_t bilinear_samples;
    uint64_t indexed_texel_reads;
    uint64_t fallback;
} VoodkaEnhancedRendererStats;

/* Describes the effective per-frame software depth path. zbuffer_configured
 * reports the renderer-wide option; prepared_depth_test_primitives reports
 * commands whose prepared primitive policy enables a depth comparison;
 * effective_depth_test_primitives is zero when the option is off or the
 * frame falls back to exact rendering. depth_buffer_bytes reports the
 * logically sized surface, which may be retained for reuse after a frame
 * that does not need depth. This separates allocated storage from scenes
 * that actually submit depth-tested geometry. */
typedef struct VoodkaEnhancedDepthStatsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t frame_id;
    uint32_t zbuffer_configured;
    uint32_t status;
    uint64_t prepared_depth_test_primitives;
    uint64_t effective_depth_test_primitives;
    uint64_t depth_buffer_bytes;
    uint64_t reserved[2];
} VoodkaEnhancedDepthStatsV1;

/* V2 adds opt-in wall time for resizing the depth surface and clearing the
 * main per-sample depth array. The clear value excludes sparse per-pixel
 * adaptive-refinement sample resets. Both times are zero when the frame has
 * no depth-tested primitives or when statistics are disabled. */
typedef struct VoodkaEnhancedDepthStatsV2 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t frame_id;
    uint32_t zbuffer_configured;
    uint32_t status;
    uint64_t prepared_depth_test_primitives;
    uint64_t effective_depth_test_primitives;
    uint64_t depth_buffer_bytes;
    uint64_t depth_storage_wall_ns;
    uint64_t depth_clear_wall_ns;
    uint64_t reserved[2];
} VoodkaEnhancedDepthStatsV2;

/* Opt-in workload and pipeline profile. Worker timings are summed across
 * workers; wall timings measure the serial stage or complete dispatch. */
typedef struct VoodkaEnhancedGeometryProfileV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t frame_id;
    uint64_t input_triangles;
    uint64_t input_vertex_references;
    uint64_t input_points;
    uint64_t clipped_triangles;
    uint64_t rejected_triangles;
    uint64_t prepared_triangles;
    uint64_t tile_references;
    uint64_t scene_transform_wall_ns;
    uint64_t scene_sort_wall_ns;
    uint64_t scene_projection_wall_ns;
    uint64_t scene_transform_project_wall_ns;
    uint64_t clip_projection_wall_ns;
    uint64_t triangle_setup_wall_ns;
    uint64_t binning_wall_ns;
    uint64_t raster_non_sampling_worker_ns;
    uint64_t sampling_worker_ns;
    uint64_t upload_wall_ns;
    uint64_t draw_wall_ns;
    uint64_t present_call_wall_ns;
} VoodkaEnhancedGeometryProfileV1;

/* Validation/profile-only tile distribution and coarse edge-classification
 * data. Kept separate from the stable renderer/profile records. */
typedef struct VoodkaEnhancedTileWorkProfileV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t frame_id;
    uint32_t tile_size;
    uint32_t tiles_x;
    uint32_t tiles_y;
    uint32_t reserved;
    uint64_t tile_count;
    uint64_t empty_tile_count;
    uint64_t occupied_tile_count;
    uint64_t tile_references;
    uint64_t triangle_references;
    uint64_t maximum_references_per_tile;
    uint64_t maximum_triangles_per_tile;
    uint64_t edge_outside_references;
    uint64_t edge_intersecting_references;
    uint64_t edge_inside_references;
    uint64_t coarse_rejected_references;
    uint64_t coarse_rejected_coverage_samples;
} VoodkaEnhancedTileWorkProfileV1;

/* Optional per-frame distribution summary of tile raster cost. This is
 * populated only by explicit Reference benchmark profiling or tests. Times
 * sum each tile's worker elapsed interval; they are not stage wall time. */
typedef struct VoodkaEnhancedTileRasterProfileV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t frame_id;
    uint32_t tiles_x;
    uint32_t tiles_y;
    uint64_t tile_count;
    uint64_t raster_ns_sum;
    uint64_t raster_ns_min;
    uint64_t raster_ns_mean;
    uint64_t raster_ns_stddev;
    uint64_t raster_ns_max;
    uint64_t shaded_samples_mean;
    uint64_t shaded_samples_stddev;
    uint64_t shaded_samples_max;
    int32_t raster_time_sample_correlation_milli;
    uint32_t reserved;
} VoodkaEnhancedTileRasterProfileV1;

#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
typedef struct VoodkaEnhancedEwaStatsV1 {
    uint64_t ewa_samples;
    uint64_t source_texel_taps;
    uint64_t fallback_samples;
    uint32_t max_taps_per_sample;
    uint32_t reserved;
} VoodkaEnhancedEwaStatsV1;
void vk_enhanced_get_last_ewa_stats(VoodkaEnhancedEwaStatsV1* stats);

typedef struct VoodkaEnhancedMipCacheStats {
    uint64_t entries;
    uint64_t bytes;
    uint64_t builds;
    uint64_t hits;
} VoodkaEnhancedMipCacheStats;
void vk_enhanced_get_mip_cache_stats(VoodkaEnhancedMipCacheStats* stats);
#endif

int vk_enhanced_configure(const VoodkaEnhancedRendererOptions* options);
uint32_t vk_enhanced_renderer_tiled(void);

enum {
    VK_WATER_RUNTIME_REFLECTION = 1u << 0,
    VK_WATER_RUNTIME_CAUSTICS = 1u << 1,
    VK_WATER_RUNTIME_UNDERWATER = 1u << 2,
    VK_WATER_RUNTIME_CONFIG_V1_SIZE = 12,
    VK_WATER_RUNTIME_CONFIG_VERSION_1 = 1
};

typedef struct VoodkaWaterRuntimeConfigV1 {
    uint16_t struct_size;
    uint16_t version;
    uint16_t flags;
    uint16_t fft_resolution;
    uint32_t reserved0;
} VoodkaWaterRuntimeConfigV1;

int vk_enhanced_configure_water_v1(const VoodkaWaterRuntimeConfigV1* config);
uint32_t vk_enhanced_water_config_v1(VoodkaWaterRuntimeConfigV1* config);
int vk_enhanced_configure_aa_v1(const VoodkaEnhancedAAConfigV1* config);
int vk_enhanced_configure_post_filter_v1(
    const VoodkaEnhancedPostFilterConfigV1* config);
uint32_t vk_enhanced_get_last_aa_stats_v1(VoodkaEnhancedAAStatsV1* stats);
uint32_t vk_enhanced_get_last_timing_stats_v1(
    VoodkaEnhancedTimingStatsV1* stats);
uint32_t vk_enhanced_get_last_refinement_stats_v1(
    VoodkaEnhancedRefinementStatsV1* stats);
/* Output mode is global, opt-in, and must be selected outside a frame. */
int vk_enhanced_set_output_mode(uint32_t mode);
/* Consumes the completed RGBA output frame; returns zero when unavailable. */
uint32_t vk_enhanced_take_rgba_frame(VoodkaEnhancedRgbaFrameV1* frame);
/* Completes the enhanced presentation handoff for one logical frame. Frames
 * already rendered through the enhanced geometry API are reported as GEOMETRY.
 * Other scenes enter through their unchanged indexed framebuffer and palette;
 * RGBA mode expands that source losslessly. FALLBACK means the enhanced output
 * could not be prepared and the presenter should keep using indexed output. */
uint32_t vk_enhanced_prepare_present_frame(
    const uint8_t* indexed_frame, uint32_t row_stride,
    const uint8_t palette_rgb6[768]);
/* Scene-aware compatibility entry point. A valid indexed-effect profile keeps
 * the exact indexed source on the compatibility path, even if an enhanced
 * geometry frame is pending from an earlier scene. Invalid metadata returns
 * FALLBACK so the caller retains indexed presentation. */
uint32_t vk_enhanced_prepare_present_frame_v1(
    const uint8_t* indexed_frame, uint32_t row_stride,
    const uint8_t palette_rgb6[768],
    const VoodkaRenderIndexedCompatibilityProfileV1* profile);
/* Starts at zero; increments once when a new raw 6-bit palette is captured. */
uint64_t vk_enhanced_get_palette_epoch(void);
void vk_enhanced_set_stats_enabled(int enabled);
uint32_t vk_enhanced_get_last_stats(VoodkaEnhancedRendererStats* stats);
/* Available when renderer statistics are enabled, after an enhanced frame. */
uint32_t vk_enhanced_get_last_depth_stats_v1(
    VoodkaEnhancedDepthStatsV1* stats);
uint32_t vk_enhanced_get_last_depth_stats_v2(
    VoodkaEnhancedDepthStatsV2* stats);
/* Called by optional assembly markers and the presenter only when profile
 * collection is enabled. Stage values use VK_ENHANCED_PROFILE_STAGE_*. */
extern uint32_t vk_enhanced_profile_enabled;
void vk_enhanced_profile_stage_v1(uint32_t stage, uint32_t begin);
void vk_enhanced_profile_presentation_v1(uint64_t upload_wall_ns,
                                         uint64_t draw_wall_ns,
                                         uint64_t present_call_wall_ns);
uint32_t vk_enhanced_get_last_geometry_profile_v1(
    VoodkaEnhancedGeometryProfileV1* profile);
/* Consumes the optional P4 face-submission timing accumulated since the last
 * presenter read. This remains separate from the versioned geometry record. */
uint64_t vk_enhanced_take_p4_scene_submit_wall_ns_v1(void);
uint32_t vk_enhanced_get_last_visibility_stats_v1(
    VoodkaEnhancedVisibilityStatsV1* stats);
#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
uint32_t vk_enhanced_get_last_tile_work_profile_v1(
    VoodkaEnhancedTileWorkProfileV1* profile);
#endif
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
uint32_t vk_enhanced_active_workers(void);
/* Manual benchmark/test controls. These are absent from the shipped demo. */
int vk_enhanced_set_tile_size_for_benchmark(uint32_t tile_size);
int vk_enhanced_set_coarse_tile_rejection_for_benchmark(int enabled);
int vk_enhanced_set_tile_work_profile_for_benchmark(int enabled);
int vk_enhanced_set_filter_backend(uint32_t backend);
uint32_t vk_enhanced_get_filter_backend(void);
int vk_enhanced_set_perspective_backend(uint32_t backend);
uint32_t vk_enhanced_filter_backend_available(uint32_t backend);
#endif
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
/* Per-thread scheduler diagnostics for manual Reference profiling. Thread CPU
 * and elapsed time use Windows 100 ns units; cpu_cycles is the per-thread
 * cycle counter. Task counts include tile jobs; elapsed time sums each
 * worker's active dispatch spans. */
void vk_enhanced_set_scalar_lighting_pairs_for_benchmark(int scalar);
int vk_enhanced_set_tile_batch_for_benchmark(uint32_t batch_size);
int vk_enhanced_set_worker_diagnostics_for_benchmark(int enabled);
void vk_enhanced_reset_worker_diagnostics_for_benchmark(void);
uint32_t vk_enhanced_get_worker_diagnostics_for_benchmark(
    uint64_t* task_counts, uint64_t* cpu_time_100ns,
    uint64_t* wall_time_100ns, uint64_t* cpu_cycles, uint32_t capacity);
#endif
#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
uint32_t vk_enhanced_get_last_tile_raster_profile_v1(
    VoodkaEnhancedTileRasterProfileV1* profile);
#endif
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
int vk_enhanced_set_tile_raster_profile_for_benchmark(int enabled);
#endif
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
void vk_enhanced_test_fail_next_worker_start(void);
void vk_enhanced_test_fail_next_aa_allocation(void);
void vk_enhanced_test_fail_next_water_v1(void);
void vk_enhanced_test_set_quality_frame_time_ns(uint64_t frame_time_ns);
/* Test-only override for the renderer-owned dynamic frame-storage limit.
 * Zero restores the production limit. Must be set between frames. */
int vk_enhanced_test_set_frame_memory_budget(uint64_t bytes);
int vk_enhanced_test_set_lighting_tile_list_budgets(
    uint64_t maximum_work, uint64_t maximum_references);
uint32_t vk_enhanced_test_verify_tone_map_resolve_table_v1(
    uint32_t tone_map, uint32_t* maximum_srgb_byte_delta);
uint32_t vk_enhanced_test_active_tasks(void);
void vk_enhanced_test_set_scalar_uv_oracle(int enabled);
void vk_enhanced_test_set_scalar_lighting_pair_oracle(int enabled);
uint64_t vk_enhanced_test_lighting_pair_batches(void);
uint64_t vk_enhanced_test_perspective_pair_batches(void);
void vk_enhanced_test_get_palette_entry(uint32_t index, uint8_t display_rgb[3],
                                        uint16_t linear_rgb[3]);
uint32_t vk_enhanced_test_get_mip_level(uint64_t texture_identity,
                                        uint32_t level_index,
                                        uint32_t* width, uint32_t* height,
                                        uint32_t* component_bytes,
                                        const void** data,
                                        uint64_t* byte_length);
uint32_t vk_enhanced_test_verify_palette_quantizer(void);
uint32_t vk_enhanced_test_verify_perspective_math(void);
uint32_t vk_enhanced_test_verify_triangle_edge_bounds(void);
const VoodkaRenderFrameDescV1* vk_enhanced_test_scene_frame_desc_v1(void);
const VoodkaEnhancedTextureViewV1*
vk_enhanced_test_scene_texture_view_v1(uint32_t slot);
#endif
int vk_enhanced_begin_frame(VoodkaRenderFrameContext* frame,
                            VoodkaRenderWorkerContext* worker);
/* Versioned frame entry point. A null quality policy is unlimited. */
int vk_enhanced_begin_frame_v1(
    VoodkaRenderFrameContext* frame, VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedFrameQualityV1* quality);
uint32_t vk_enhanced_configure_quality_controller_v1(
    const VoodkaEnhancedQualityControllerSettingsV1* settings);
uint32_t vk_enhanced_reset_quality_controller_v1(void);
/* Reads the latest completed frame or rejected storage preflight. A rejected
 * preflight reports observed_frame_time_ns as zero. */
uint32_t vk_enhanced_get_quality_controller_stats_v1(
    VoodkaEnhancedQualityControllerStatsV1* stats);
uint32_t vk_enhanced_get_lighting_rate_stats_v1(
    VoodkaEnhancedLightingRateStatsV1* stats);
/* Projected-mesh adapter. Scene assembly retains transforms, culling, face
 * order, and timing; the renderer owns high-resolution rasterization,
 * filtering, palette conversion, and bounded exact replay. */
int vk_enhanced_begin_projected_scene_frame_v1(
    VoodkaRenderFrameContext* frame, VoodkaRenderWorkerContext* worker,
    uint32_t scene_id);
/* Selects the per-frame scene input adapter. The API-level default remains
 * PROJECTED for compatibility; VOODKA_REFERENCE selects CAMERA by default.
 * CAMERA uses shared clip/project for P1/P3/P4/P8; transform policy is
 * selected separately per scene. */
int vk_enhanced_set_scene_input_mode_v1(uint32_t mode);
/* VOODKA_REFERENCE selects SCENE_AWARE by default (P1/P8 legacy; P3/P4
 * floating). LEGACY retains the integer/fixed-point transform and V1 attrs. */
int vk_enhanced_set_scene_transform_mode_v1(uint32_t mode);
/* Transforms one scene's source vertices into double camera-space output.
 * Returns 1 when applied, 0 when the selected route uses legacy transforms. */
int vk_enhanced_transform_scene_vertices_v1(
    const VoodkaEnhancedSceneTransformInputV1* input);
int vk_enhanced_transform_scene_vertices_v2(
    const VoodkaEnhancedSceneTransformInputV2* input);
/* Returns 1 for the legacy projected adapter, 2 for the camera-space adapter,
 * and 0 if frame setup fails. */
int vk_enhanced_begin_scene_input_frame_v1(
    VoodkaRenderFrameContext* frame, VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedCameraProjectionV1* projection);
void vk_enhanced_submit_projected_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exact_triangle,
    const VoodkaRenderMaterial* material);
void vk_enhanced_submit_camera_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exact_triangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedCameraTriangleInputV1* input);
void vk_enhanced_submit_camera_triangle_v2(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exact_triangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedCameraTriangleInputV2* input);
void vk_enhanced_submit_camera_triangle_v3(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exact_triangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedCameraTriangleInputV3* input);
/* P2/P5 scene adapter entry. texture_bases contains selector-resolved arena
 * pointers indexed by the scene profile's texture slots. The renderer builds
 * its frame-lifetime V1 target, palette, texture, material, and scene views
 * before collecting geometry. */
int vk_enhanced_begin_scene_frame_v1(
    VoodkaRenderFrameContext* frame, VoodkaRenderWorkerContext* worker,
    uint32_t scene_id, uint32_t mod_pos, uint32_t retrace_delta,
    const uint64_t* texture_bases, uint32_t texture_count,
    const VoodkaVrWorldProfileV1* world_profile);
/* Select a reference-renderer scene lighting profile before frame startup.
 * P2_DAYLIGHT_PREVIEW requires tiled rendering, linear-light color, and RGBA
 * output. It is an opt-in preview; exact output and default profiles are kept. */
uint32_t vk_enhanced_set_scene_lighting_profile_v1(uint32_t profile);
/* Pre-allocates bounded P3 screen-roll history before timeline playback.
 * Returns 1 when the history is ready; 0 when unsupported or unavailable.
 * Failure leaves camera-source rendering available with history disabled. */
uint32_t vk_enhanced_prepare_scene_v1(uint32_t scene_id);
/* Reports whether the most recent P2 scene-frame profile activation failed.
 * A failed activation leaves the frame on the existing enhanced path. */
uint32_t vk_enhanced_scene_lighting_profile_activation_failed_v1(void);
/* P2.4: typed water surface command. P5 WORLD_PATCH is the first supported
 * domain. Returns 1 when collected, 0 for exact mode or invalid commands. */
uint32_t vk_enhanced_submit_water_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaWaterSurfaceCommandV1* command);
void vk_enhanced_submit_triangle(VoodkaRenderWorkerContext* worker,
                                 const VoodkaRenderTriangle* exact_triangle,
                                 const VoodkaRenderMaterial* material,
                                 const VoodkaEnhancedTriangleInput* input);
/* Explicit descriptor entry point. Invalid descriptors cause the same exact
 * fallback used for enhanced resource failures; sampler_state may be null to
 * inherit the configured filter and repeat wrapping. */
void vk_enhanced_submit_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exact_triangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInput* input,
    const VoodkaEnhancedTextureViewV1* texture_view,
    const VoodkaEnhancedSamplerStateV1* sampler_state);
void vk_enhanced_submit_triangle_v2(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exact_triangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInput* input,
    const VoodkaEnhancedTextureViewV1* texture_view,
    const VoodkaEnhancedSamplerStateV2* sampler_state);
/* P2/P5 mesh path. The outcode array is frame-local and valid only until the
 * current object draw completes. Capacity and the common instance mask are
 * checked before the triangle is copied into the frame command stream. */
uint32_t vk_enhanced_prepare_mesh_clip_outcodes_v1(
    VoodkaRenderWorkerContext* worker, const int32_t* camera_xyz,
    uint32_t vertex_count, uint8_t* outcodes, uint32_t outcode_capacity,
    uint32_t* instance_outcode);
void vk_enhanced_submit_triangle_v3(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exact_triangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInputV2* input);
/* Generic camera-space geometry plus validated world-space lighting data.
 * V1 lighting attributes are copied synchronously and clipped/interpolated
 * with the camera triangle. */
void vk_enhanced_submit_lighting_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exact_triangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInputV2* camera_input,
    const VoodkaEnhancedLightingTriangleV1* lighting_input);
enum {
    VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS = 0,
    VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER = 1,
};
/* Selects the opaque lighting path for the current frame before its lighting
 * snapshot or geometry is submitted. Forward-plus is the default. The
 * visibility mode is accepted only for depth-tested, single-sample opaque
 * lighting triangles; unsupported frames safely use forward-plus. */
uint32_t vk_enhanced_set_lighting_opaque_mode_v1(
    VoodkaRenderWorkerContext* worker, uint32_t mode);
/* Configure the opt-in one-map directional/spot shadow path. Settings persist
 * across frames and must be changed outside an active frame. */
uint32_t vk_enhanced_configure_lighting_shadows_v1(
    const VoodkaEnhancedShadowSettingsV1* settings);
/* Configure texel-stable directional cascades and deterministic hard/3x3 PCF
 * shadows. The profile persists across frames and changes only between them. */
uint32_t vk_enhanced_configure_lighting_shadows_v2(
    const VoodkaEnhancedShadowSettingsV2* settings);
/* Opt-in BVH visibility for point and rectangle lights. Area-light rays begin
 * at four deterministic stratified samples and refine partial visibility up
 * to the configured per-surface limit and per-tile ray budget. */
uint32_t vk_enhanced_configure_lighting_ray_shadows_v1(
    const VoodkaEnhancedRayShadowSettingsV1* settings);
/* Precompute the fixed split-sum DFG lookup outside frame playback. The
 * environment setter remains safe if this is omitted, but its first use can
 * otherwise perform one-time CPU work on the frame owner. */
uint32_t vk_enhanced_preload_lighting_environment_tables_v1(void);
/* Select an optional diffuse SH9 and caller-prefiltered GGX environment for
 * the current lighting frame. The pixel payloads remain caller-owned and must
 * stay immutable until frame completion. */
uint32_t vk_enhanced_set_lighting_environment_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedLightingEnvironmentV1* environment);
/* Bind R8 baked/probe AO by material stable ID. The factor multiplies diffuse
 * indirect illumination only; direct lights and specular IBL are unaffected. */
uint32_t vk_enhanced_set_lighting_occlusion_maps_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedLightingOcclusionMapV1* maps,
    uint32_t map_count);
/* Configure half-resolution GTAO. Enabled profiles require the single-sample
 * depth-tested visibility-buffer mode for the current frame. */
uint32_t vk_enhanced_configure_lighting_gtao_v1(
    const VoodkaEnhancedLightingGtaoSettingsV1* settings);
/* Temporal history is opt-in. It adds two preflighted history buffers and
 * requires a visibility frame plus a caller-owned motion map. Settings change
 * only outside an active frame; disabling or explicit reset drops history. */
uint32_t vk_enhanced_configure_temporal_lighting_v1(
    const VoodkaEnhancedTemporalLightingSettingsV1* settings);
uint32_t vk_enhanced_set_temporal_motion_map_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedTemporalMotionMapV1* motion_map);
uint32_t vk_enhanced_reset_temporal_lighting_v1(void);
uint32_t vk_enhanced_get_last_temporal_lighting_stats_v1(
    VoodkaEnhancedTemporalLightingStatsV1* stats);
/* Opt-in linear HDR material resolve. The renderer validates and copies the
 * frame arrays and resolve controls before any geometry is submitted. Opaque
 * frames support one directional or spot shadow map. */
/* Query on the frame owner before geometry submission. Scene adapters use this
 * to avoid preparing lighting-only world attributes when lighting is off. */
uint32_t vk_enhanced_lighting_frame_active_v1(
    VoodkaRenderWorkerContext* worker);
/* Read the P2 scene camera from its source-unit frame context as meters.
 * Requires the active P2 scene frame and does not modify output on failure. */
uint32_t vk_enhanced_get_p2_camera_position_world_m_v1(
    VoodkaRenderWorkerContext* worker, float world_position_m[3]);
/* Read the shared P2/P5 world-adapter camera in source-unit meters. Requires
 * an active P2 or P5 scene frame and preserves output on failure. */
uint32_t vk_enhanced_get_vr_world_camera_position_world_m_v1(
    VoodkaRenderWorkerContext* worker, float world_position_m[3]);
uint32_t vk_enhanced_set_lighting_frame_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedLightingFrameV1* frame,
    const VoodkaEnhancedLightingResolveV1* resolve);
/* Bind immutable normal/height textures by material stable ID after the
 * lighting frame snapshot and before any geometry is submitted. Pixel memory
 * must remain valid until frame completion. Passing count zero removes maps. */
uint32_t vk_enhanced_set_lighting_surface_maps_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedLightingSurfaceMapsV1* maps,
    uint32_t map_count);
/* P2/P5 VR-world mesh adapter. prepare_vr_world_normals computes area-weighted
 * smooth normals into worker scratch from the already captured per-vertex world
 * positions and the object's indexed face table. Vertices used only by
 * degenerate faces carry a zero sentinel; submit_vr_world_lighting accepts that
 * sentinel only when the corresponding camera-space triangle is also
 * degenerate, then submits geometry without lighting attributes. */
uint32_t vk_enhanced_prepare_vr_world_normals_v1(
    VoodkaRenderWorkerContext* worker, const uint8_t* arena_base,
    uint32_t object_offset);
void vk_enhanced_submit_vr_world_lighting_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exact_triangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInputV2* camera_input,
    const VoodkaEnhancedVrWorldLightingTriangleV1* lighting_input);
void vk_enhanced_vr_world_attribute_failure_v1(
    VoodkaRenderWorkerContext* worker);
/* P2 compatibility entry points retain the original internal ABI. */
uint32_t vk_enhanced_prepare_p2_world_normals_v1(
    VoodkaRenderWorkerContext* worker, const uint8_t* arena_base,
    uint32_t object_offset);
void vk_enhanced_submit_p2_lighting_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exact_triangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInputV2* camera_input,
    const VoodkaEnhancedP2LightingTriangleV1* lighting_input);
void vk_enhanced_p2_attribute_failure_v1(
    VoodkaRenderWorkerContext* worker);
void vk_enhanced_submit_point(VoodkaRenderWorkerContext* worker,
                              const int32_t camera_xyz[3],
                              const int32_t screen_xy[2], uint32_t color);
void vk_enhanced_end_frame(VoodkaRenderFrameContext* frame,
                           VoodkaRenderWorkerContext* worker);
/* P3's optional palettized screen-roll response history is implemented by
 * the Reference renderer. The exact product supplies inert assembly stubs. */
uint32_t vk_enhanced_p3_history_begin_copy_v1(uint32_t slot_count);
uint32_t vk_enhanced_p3_history_record_row_v1(
    uint32_t destination_y, uint32_t logical_slot,
    const uint8_t* source_segment, uint64_t packed_span);
void vk_enhanced_p3_history_rotate_v1(void);

#ifdef __cplusplus
}

static_assert(sizeof(VoodkaEnhancedVrWorldLightingTriangleV1) ==
              VK_ENHANCED_VR_WORLD_LIGHTING_TRIANGLE_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedVrWorldLightingTriangleV1,
                       vertex_index) == 8);
static_assert(offsetof(VoodkaEnhancedVrWorldLightingTriangleV1,
                       instance_id) == 24);
static_assert(offsetof(VoodkaEnhancedVrWorldLightingTriangleV1,
                       primitive_id) == 32);
static_assert(offsetof(VoodkaEnhancedVrWorldLightingTriangleV1,
                       geometry_revision) == 40);

#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
enum {
    VK_ENHANCED_LIGHTING_TILE_LIST_STATS_TEST_VERSION_1 = 1,
    VK_ENHANCED_LIGHTING_TILE_LIST_MODE_BINNED_TEST = 1,
    VK_ENHANCED_LIGHTING_TILE_LIST_MODE_BRUTE_FORCE_TEST = 2,
};

typedef struct VoodkaEnhancedLightingTileListStatsTestV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t tile_size;
    uint32_t tiles_x;
    uint32_t tiles_y;
    uint32_t mode;
    uint64_t light_references;
    uint64_t candidate_intersection_tests;
    uint32_t maximum_lights_per_tile;
    uint32_t reserved;
} VoodkaEnhancedLightingTileListStatsTestV1;
enum {
    VK_ENHANCED_VISIBILITY_STATS_TEST_VERSION_1 = 1,
    VK_ENHANCED_VISIBILITY_FALLBACK_NONE_TEST = 0,
    VK_ENHANCED_VISIBILITY_FALLBACK_UNSUPPORTED_TEST = 1,
    VK_ENHANCED_VISIBILITY_FALLBACK_STORAGE_TEST = 2,
};
typedef struct VoodkaEnhancedVisibilityBufferStatsTestV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t requested_mode;
    uint32_t active_mode;
    uint32_t fallback_reason;
    uint32_t reserved;
    uint64_t covered_fragments;
    uint64_t visible_fragments;
    uint64_t visibility_bytes;
} VoodkaEnhancedVisibilityBufferStatsTestV1;
enum {
    VK_ENHANCED_SHADOW_MAP_STATS_TEST_VERSION_1 = 1,
    VK_ENHANCED_SHADOW_CACHE_INVALID_TEST = 1,
    VK_ENHANCED_SHADOW_CACHE_LIGHT_TEST = 2,
    VK_ENHANCED_SHADOW_CACHE_SCENE_TEST = 3,
    VK_ENHANCED_SHADOW_CACHE_CASTER_TEST = 4,
    VK_ENHANCED_SHADOW_CACHE_SETTINGS_TEST = 5,
    VK_ENHANCED_SHADOW_CACHE_DYNAMIC_TEST = 6,
    VK_ENHANCED_SHADOW_CACHE_CAMERA_TEST = 7,
};
typedef struct VoodkaEnhancedShadowMapStatsTestV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t map_width;
    uint32_t map_height;
    uint32_t shadow_enabled;
    uint32_t cache_hit;
    uint32_t invalidation_reason;
    uint32_t reserved;
    uint64_t source_triangles;
    uint64_t clipped_triangles;
    uint64_t rasterized_triangles;
    uint64_t depth_writes;
    uint64_t map_bytes;
    uint64_t build_wall_ns;
} VoodkaEnhancedShadowMapStatsTestV1;
enum {
    VK_ENHANCED_SHADOW_MAP_STATS_TEST_VERSION_2 = 2,
};
typedef struct VoodkaEnhancedShadowMapStatsTestV2 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t map_width;
    uint32_t map_height;
    uint32_t shadow_enabled;
    uint32_t cache_hit;
    uint32_t invalidation_reason;
    uint32_t cascade_count;
    uint32_t pcf_radius_texels;
    uint32_t reserved;
    uint64_t source_triangles;
    uint64_t clipped_triangles;
    uint64_t rasterized_triangles;
    uint64_t depth_writes;
    uint64_t map_bytes;
    uint64_t build_wall_ns;
    uint64_t pcf_taps;
    uint64_t cascade_blends;
} VoodkaEnhancedShadowMapStatsTestV2;
typedef struct VoodkaEnhancedRayShadowStatsTestV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t enabled;
    uint32_t maximum_rays_per_tile;
    uint32_t tile_count;
    uint32_t maximum_rays_in_tile;
    uint32_t budget_exhausted_tiles;
    uint32_t reserved;
    uint64_t rays;
    uint64_t samples;
    uint64_t node_tests;
    uint64_t triangle_tests;
    uint64_t bvh_rebuilds;
    uint64_t bvh_refits;
    uint64_t bvh_reuses;
    uint64_t bvh_bytes;
    uint64_t bvh_update_wall_ns;
} VoodkaEnhancedRayShadowStatsTestV1;
enum {
    VK_ENHANCED_RAY_SHADOW_STATS_TEST_VERSION_1 = 1,
};
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
extern "C" {
uint32_t vk_enhanced_benchmark_get_lighting_tile_list_stats(
    VoodkaEnhancedLightingTileListStatsTestV1* stats);
uint32_t vk_enhanced_benchmark_get_visibility_buffer_stats(
    VoodkaEnhancedVisibilityBufferStatsTestV1* stats);
uint32_t vk_enhanced_benchmark_get_shadow_map_stats(
    VoodkaEnhancedShadowMapStatsTestV1* stats);
uint32_t vk_enhanced_benchmark_get_shadow_map_stats_v2(
    VoodkaEnhancedShadowMapStatsTestV2* stats);
uint32_t vk_enhanced_benchmark_get_ray_shadow_stats_v1(
    VoodkaEnhancedRayShadowStatsTestV1* stats);
int vk_enhanced_set_lighting_brute_force_for_benchmark(int enabled);
}
#endif
#endif

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
typedef struct VoodkaEnhancedLightingSampleTestV1 {
    uint32_t valid;
    uint32_t reserved;
    float position_world_m[3];
    float normal_world[3];
    float view_depth_m;
    uint32_t reserved2;
    uint64_t primitive_id;
} VoodkaEnhancedLightingSampleTestV1;

typedef struct VoodkaEnhancedLightingRadianceTestV1 {
    uint32_t valid;
    uint32_t reserved;
    float radiance_linear_rgb[3];
} VoodkaEnhancedLightingRadianceTestV1;

extern "C" {
int vk_enhanced_test_capture_lighting_samples(int enabled);
uint32_t vk_enhanced_test_get_lighting_tile_list_stats(
    VoodkaEnhancedLightingTileListStatsTestV1* stats);
uint32_t vk_enhanced_test_get_visibility_buffer_stats(
    VoodkaEnhancedVisibilityBufferStatsTestV1* stats);
uint32_t vk_enhanced_test_get_shadow_map_stats(
    VoodkaEnhancedShadowMapStatsTestV1* stats);
uint32_t vk_enhanced_test_get_shadow_map_stats_v2(
    VoodkaEnhancedShadowMapStatsTestV2* stats);
uint32_t vk_enhanced_test_get_ray_shadow_stats_v1(
    VoodkaEnhancedRayShadowStatsTestV1* stats);
uint32_t vk_enhanced_test_get_lighting_tile_list_for_pixel(
    uint32_t x, uint32_t y, uint32_t* light_indices,
    uint32_t light_index_capacity, uint32_t* light_count);
uint32_t vk_enhanced_test_get_lighting_sample(
    uint32_t x, uint32_t y, VoodkaEnhancedLightingSampleTestV1* sample);
uint32_t vk_enhanced_test_get_lighting_radiance(
    uint32_t x, uint32_t y,
    VoodkaEnhancedLightingRadianceTestV1* radiance);
}
static_assert(offsetof(VoodkaEnhancedLightingSampleTestV1,
                       position_world_m) == 8);
static_assert(sizeof(VoodkaEnhancedLightingTileListStatsTestV1) == 48);
static_assert(sizeof(VoodkaEnhancedVisibilityBufferStatsTestV1) == 48);
static_assert(sizeof(VoodkaEnhancedShadowMapStatsTestV1) == 80);
static_assert(sizeof(VoodkaEnhancedShadowMapStatsTestV2) == 104);
static_assert(sizeof(VoodkaEnhancedRayShadowStatsTestV1) == 104);
static_assert(offsetof(VoodkaEnhancedLightingSampleTestV1,
                       normal_world) == 20);
static_assert(offsetof(VoodkaEnhancedLightingSampleTestV1,
                       view_depth_m) == 32);
static_assert(offsetof(VoodkaEnhancedLightingSampleTestV1,
                       primitive_id) == 40);
static_assert(sizeof(VoodkaEnhancedLightingSampleTestV1) == 48);
static_assert(sizeof(VoodkaEnhancedLightingRadianceTestV1) == 20);
#endif

static_assert(sizeof(VoodkaEnhancedRendererOptions) == 24);
static_assert(sizeof(VoodkaWaterRuntimeConfigV1) == VK_WATER_RUNTIME_CONFIG_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedAAConfigV1) == 24);
static_assert(sizeof(VoodkaEnhancedPostFilterConfigV1) == 16);
static_assert(sizeof(VoodkaEnhancedAAStatsV1) == 120);
static_assert(sizeof(VoodkaEnhancedTimingStatsV1) == 56);
static_assert(sizeof(VoodkaEnhancedRefinementStatsV1) == 72);
static_assert(sizeof(VoodkaEnhancedDepthStatsV2) == 80);
static_assert(offsetof(VoodkaEnhancedDepthStatsV2, depth_storage_wall_ns) == 48);
static_assert(offsetof(VoodkaEnhancedDepthStatsV2, depth_clear_wall_ns) == 56);
static_assert(sizeof(VoodkaEnhancedVertexInput) == 16);
static_assert(sizeof(VoodkaEnhancedTriangleInput) == 48);
static_assert(sizeof(VoodkaEnhancedTriangleInputV2) ==
              VK_ENHANCED_TRIANGLE_INPUT_V2_SIZE);
static_assert(offsetof(VoodkaEnhancedTriangleInputV2, vertex) == 16);
static_assert(offsetof(VoodkaEnhancedTriangleInputV2, vertex_outcodes) == 64);
static_assert(offsetof(VoodkaEnhancedTriangleInputV2, reserved) == 76);
static_assert(sizeof(VoodkaEnhancedCameraVertexInputV1) == 20);
static_assert(sizeof(VoodkaEnhancedCameraTriangleInputV1) ==
              VK_ENHANCED_CAMERA_TRIANGLE_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedCameraTriangleInputV1, vertex) == 16);
static_assert(sizeof(VoodkaEnhancedCameraProjectionV1) ==
              VK_ENHANCED_CAMERA_PROJECTION_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedCameraProjectionV1, focal_x) == 16);
static_assert(offsetof(VoodkaEnhancedCameraProjectionV1, camera_depth_scale) ==
              48);
static_assert(offsetof(VoodkaEnhancedCameraProjectionV1, far_depth) == 72);
static_assert(sizeof(VoodkaEnhancedCameraVertexInputV2) == 56);
static_assert(sizeof(VoodkaEnhancedCameraTriangleInputV2) ==
              VK_ENHANCED_CAMERA_TRIANGLE_V2_SIZE);
static_assert(offsetof(VoodkaEnhancedCameraTriangleInputV2, vertex) == 16);
static_assert(sizeof(VoodkaEnhancedCameraVertexInputV3) == 80);
static_assert(sizeof(VoodkaEnhancedCameraTriangleInputV3) ==
              VK_ENHANCED_CAMERA_TRIANGLE_V3_SIZE);
static_assert(offsetof(VoodkaEnhancedCameraTriangleInputV3, vertex) == 16);
static_assert(offsetof(VoodkaEnhancedCameraVertexInputV3, normal_camera_x) ==
              56);
static_assert(sizeof(VoodkaEnhancedCameraSpriteVertexV1) == 40);
static_assert(sizeof(VoodkaEnhancedCameraSpriteQuadV1) ==
              VK_ENHANCED_CAMERA_SPRITE_QUAD_V1_SIZE);
static_assert(offsetof(VoodkaEnhancedCameraSpriteQuadV1, vertex) == 16);
static_assert(sizeof(VoodkaEnhancedSceneTransformInputV1) ==
              VK_ENHANCED_SCENE_TRANSFORM_V1_SIZE);
static_assert(sizeof(VoodkaEnhancedSceneTransformInputV2) ==
              VK_ENHANCED_SCENE_TRANSFORM_V2_SIZE);
static_assert(offsetof(VoodkaEnhancedSceneTransformInputV2, camera_normals) ==
              120);
static_assert(offsetof(VoodkaEnhancedSceneTransformInputV1, source_positions) ==
              24);
static_assert(offsetof(VoodkaEnhancedSceneTransformInputV1, object_angle) ==
              56);
static_assert(offsetof(VoodkaEnhancedSceneTransformInputV1, translation_x) ==
              80);
static_assert(offsetof(VoodkaEnhancedSceneTransformInputV1,
                       normal_uv_bias_v) == 112);
static_assert(sizeof(VoodkaEnhancedVisibilityStatsV1) == 88);
static_assert(sizeof(VoodkaEnhancedMipLevelV1) == 32);
static_assert(sizeof(VoodkaEnhancedTextureViewV1) == 80);
static_assert(sizeof(VoodkaEnhancedSamplerStateV1) == 20);
static_assert(sizeof(VoodkaEnhancedSamplerStateV2) == 24);
static_assert(sizeof(VoodkaEnhancedFrameQualityV1) == 16);
static_assert(sizeof(VoodkaEnhancedQualityControllerSettingsV1) == 48);
static_assert(sizeof(VoodkaEnhancedQualityControllerStatsV1) == 120);
static_assert(sizeof(VoodkaEnhancedLightingRateStatsV1) == 40);
static_assert(sizeof(VoodkaEnhancedRgbaFrameV1) == 40);
static_assert(offsetof(VoodkaEnhancedRgbaFrameV1, pixels) == 8);
static_assert(offsetof(VoodkaEnhancedRgbaFrameV1, width) == 16);
static_assert(offsetof(VoodkaEnhancedRgbaFrameV1, height) == 20);
static_assert(offsetof(VoodkaEnhancedRgbaFrameV1, row_stride) == 24);
static_assert(offsetof(VoodkaEnhancedRgbaFrameV1, format) == 28);
static_assert(offsetof(VoodkaEnhancedRgbaFrameV1, byte_length) == 32);
static_assert(sizeof(VoodkaEnhancedRendererStats) == 80);
static_assert(sizeof(VoodkaEnhancedDepthStatsV1) == 64);
static_assert(sizeof(VoodkaEnhancedGeometryProfileV1) == 168);
static_assert(sizeof(VoodkaEnhancedTileWorkProfileV1) == 128);
static_assert(sizeof(VoodkaEnhancedTileRasterProfileV1) == 104);
#endif

#endif
