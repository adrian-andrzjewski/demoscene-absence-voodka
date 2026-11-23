#ifndef VOODKA_RENDER_STATE_H
#define VOODKA_RENDER_STATE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_RENDER_WIDTH = 320,
    VK_RENDER_HEIGHT = 200,
    VK_RENDER_PITCH = 320,
    VK_RENDER_DAC_RGB6_ENTRY_COUNT = 256,
    VK_RENDER_DAC_RGB6_PALETTE_BYTES = 768,
    VK_RENDER_WORKER_SCRATCH_BYTES = 131072,
    VK_RENDER_SCRATCH_SORT_ADDRS = 16384,
    VK_RENDER_SCRATCH_SORT_BUCKETS = 16512,
    VK_RENDER_SCRATCH_SORT_BUCKET_BYTES = 4800,
    VK_VR_WORLD_PROFILE_VERSION_1 = 1,
    VK_VR_WORLD_PROFILE_V1_SIZE = 80,
    VK_VR_WORLD_SORT_NEAR_TO_FAR = -1,
    VK_VR_WORLD_SORT_FAR_TO_NEAR = 1,
    VK_RENDER_FRAME_DESC_VERSION_1 = 1,
    VK_RENDER_FRAME_DESC_V1_SIZE = 96,
    VK_RENDER_SCENE_PROFILE_VERSION_1 = 1,
    VK_RENDER_SCENE_PROFILE_V1_SIZE = 120,
    VK_RENDER_TARGET_VIEW_VERSION_1 = 1,
    VK_RENDER_TARGET_VIEW_V1_SIZE = 48,
    VK_RENDER_PALETTE_VIEW_VERSION_1 = 1,
    VK_RENDER_PALETTE_VIEW_V1_SIZE = 48,
    VK_RENDER_TEXTURE_VIEW_VERSION_1 = 1,
    VK_RENDER_TEXTURE_VIEW_V1_SIZE = 64,
    VK_RENDER_MATERIAL_VIEW_VERSION_1 = 1,
    VK_RENDER_MATERIAL_VIEW_V1_SIZE = 88,
    VK_RENDER_SCENE_TEXTURE_SLOT_CAPACITY = 10,
    VK_RENDER_BACKEND_EXACT = 0,
    VK_RENDER_BACKEND_ENHANCED_GEOMETRY = 1,
    VK_RENDER_BACKEND_COMPATIBILITY_PRESENTATION = 2,
    VK_RENDER_BACKEND_CAP_EXACT = 1u << 0,
    VK_RENDER_BACKEND_CAP_ENHANCED_GEOMETRY = 1u << 1,
    VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION = 1u << 2,
    VK_RENDER_OUTPUT_INDEXED = 0,
    VK_RENDER_OUTPUT_ORDERED_DITHER = 1,
    VK_RENDER_OUTPUT_RGBA8_SRGB = 2,
    VK_RENDER_OUTPUT_CAP_INDEXED = 1u << VK_RENDER_OUTPUT_INDEXED,
    VK_RENDER_OUTPUT_CAP_ORDERED_DITHER = 1u << VK_RENDER_OUTPUT_ORDERED_DITHER,
    VK_RENDER_OUTPUT_CAP_RGBA8_SRGB = 1u << VK_RENDER_OUTPUT_RGBA8_SRGB,
    VK_RENDER_PIXEL_FORMAT_INDEX8 = 1,
    VK_RENDER_PIXEL_FORMAT_RGB8 = 2,
    VK_RENDER_PIXEL_FORMAT_RGBA8_SRGB = 3,
    VK_RENDER_PALETTE_FORMAT_DAC_RGB6 = 1,
    VK_RENDER_PALETTE_FORMAT_RGB8 = 2,
    VK_RENDER_PROFILE_POLICY_SCENE_SPECIFIC = 0,
    VK_RENDER_SORT_DIRECTION_NEAR_TO_FAR = -1,
    VK_RENDER_SORT_DIRECTION_FAR_TO_NEAR = 1,
    VK_RENDER_SORT_TIE_STABLE_INPUT = 0,
    VK_RENDER_MATERIAL_OP_SCENE_LEGACY = 0,
    VK_RENDER_MATERIAL_OP_INDEX_LOOKUP = 1,
    VK_RENDER_MATERIAL_OP_INDEX_OFFSET = 2,
    VK_RENDER_MATERIAL_OP_RGB_SAMPLE = 3,
    VK_RENDER_SAMPLER_FILTER_INHERIT = 0,
    VK_RENDER_SAMPLER_FILTER_NEAREST = 1,
    VK_RENDER_SAMPLER_FILTER_BILINEAR = 2,
    VK_RENDER_SAMPLER_FILTER_TRILINEAR = 3,
    VK_RENDER_SAMPLER_FILTER_ANISOTROPIC = 4,
    VK_RENDER_SAMPLER_FILTER_EWA = 5,
    VK_RENDER_WRAP_REPEAT = 0,
    VK_RENDER_WRAP_CLAMP = 1,
    VK_RENDER_VIEW_FLAG_PALETTE_DEPENDENT = 1u << 0,
    VK_RENDER_TARGET_FLAG_WRITABLE = 1u << 0,
    VK_RENDER_SCENE_P1 = 1,
    VK_RENDER_SCENE_P2 = 2,
    VK_RENDER_SCENE_P3 = 3,
    VK_RENDER_SCENE_P4 = 4,
    VK_RENDER_SCENE_P5 = 5,
    VK_RENDER_SCENE_P6 = 6,
    VK_RENDER_SCENE_P7 = 7,
    VK_RENDER_SCENE_P8 = 8,
    VK_RENDER_PASS_PLAN_VERSION_1 = 1,
    VK_RENDER_PASS_PLAN_V1_SIZE = 24,
    VK_RENDER_PASS_STEP_VERSION_1 = 1,
    VK_RENDER_PASS_STEP_V1_SIZE = 32,
    VK_RENDER_PASS_DEPTH_POLICY_VERSION_1 = 1,
    VK_RENDER_PASS_DEPTH_POLICY_V1_SIZE = 48,
    VK_RENDER_SCENE_MESH_PLAN_VERSION_1 = 1,
    VK_RENDER_SCENE_MESH_PLAN_V1_SIZE = 48,
    VK_RENDER_MESH_GROUP_VERSION_1 = 1,
    VK_RENDER_MESH_GROUP_V1_SIZE = 48,
    VK_RENDER_MESH_MATERIAL_VERSION_1 = 1,
    VK_RENDER_MESH_MATERIAL_V1_SIZE = 44,
    VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1 = 1,
    VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE = 36,
    VK_RENDER_PASS_PHASE_SETUP = 0,
    VK_RENDER_PASS_PHASE_INTRO = 1,
    VK_RENDER_PASS_PHASE_FRAME = 2,
    VK_RENDER_PASS_PHASE_TRANSITION = 3,
    VK_RENDER_PASS_PHASE_SECONDARY = 4,
    VK_RENDER_PASS_PHASE_OUTRO = 5,
    VK_RENDER_PASS_KIND_SCENE_SETUP = 1,
    VK_RENDER_PASS_KIND_STATE_UPDATE = 2,
    VK_RENDER_PASS_KIND_GEOMETRY = 3,
    VK_RENDER_PASS_KIND_EFFECT = 4,
    VK_RENDER_PASS_KIND_PALETTE_COMMIT = 5,
    VK_RENDER_PASS_KIND_WAIT_RETRACE = 6,
    VK_RENDER_PASS_KIND_PRESENT = 7,
    VK_RENDER_PASS_CADENCE_ONCE = 0,
    VK_RENDER_PASS_CADENCE_PER_FRAME = 1,
    VK_RENDER_PASS_CADENCE_CONDITIONAL = 2,
    VK_RENDER_PASS_OP_SCENE_SETUP = 1,
    VK_RENDER_PASS_OP_STATE_UPDATE = 2,
    VK_RENDER_PASS_OP_CAMERA_MORPH_UPDATE = 3,
    VK_RENDER_PASS_OP_WORLD_DRAW = 4,
    VK_RENDER_PASS_OP_OBJECT_DRAW = 5,
    VK_RENDER_PASS_OP_INDEXED_DRAW = 6,
    VK_RENDER_PASS_OP_TUNNEL_DRAW = 7,
    VK_RENDER_PASS_OP_BUMP_DRAW = 8,
    VK_RENDER_PASS_OP_WATER_DRAW = 9,
    VK_RENDER_PASS_OP_MIRROR_BAKE = 10,
    VK_RENDER_PASS_OP_RIPPLE_UPDATE = 11,
    VK_RENDER_PASS_OP_SUN_DRAW = 12,
    VK_RENDER_PASS_OP_LOGO_DRAW = 13,
    VK_RENDER_PASS_OP_SPRITE_DRAW = 14,
    VK_RENDER_PASS_OP_IMAGE_DRAW = 15,
    VK_RENDER_PASS_OP_SCREEN_ROLL = 16,
    VK_RENDER_PASS_OP_PHASE_MIX = 17,
    VK_RENDER_PASS_OP_PALETTE_LOAD = 18,
    VK_RENDER_PASS_OP_PALETTE_FADE = 19,
    VK_RENDER_PASS_OP_PALETTE_FLASH = 20,
    VK_RENDER_PASS_OP_PALETTE_RESTORE = 21,
    VK_RENDER_PASS_OP_WAIT_RETRACE = 22,
    VK_RENDER_PASS_OP_FRAME_PRESENT = 23,
    VK_RENDER_PASS_OP_SCENE_OUTRO = 24,
    VK_RENDER_PASS_OP_PAGE_ADVANCE = 25,
    VK_RENDER_PASS_CONTENT_OPAQUE = 1,
    VK_RENDER_PASS_CONTENT_CUTOUT = 2,
    VK_RENDER_PASS_CONTENT_BLENDED = 3,
    VK_RENDER_PASS_CONTENT_OVERLAY = 4,
    VK_RENDER_PASS_CONTENT_CONTROL = 5,
    VK_RENDER_PASS_TARGET_NONE = 0,
    VK_RENDER_PASS_TARGET_MAIN_COLOR = 1,
    VK_RENDER_PASS_TARGET_AUXILIARY_COLOR = 2,
    VK_RENDER_PASS_TARGET_PALETTE = 3,
    VK_RENDER_PASS_TARGET_PRESENTATION = 4,
    VK_RENDER_PASS_COVERAGE_FULL = 0,
    VK_RENDER_PASS_COVERAGE_ZERO_INDEX_KEY = 1,
    VK_RENDER_PASS_COVERAGE_SOURCE_DEFINED = 2,
    VK_RENDER_PASS_ORDER_NONE = 0,
    VK_RENDER_PASS_ORDER_SOURCE = 1,
    VK_RENDER_PASS_ORDER_LEGACY_PAINTER = 2,
    VK_RENDER_PASS_ORDER_PER_PIXEL_NEAREST = 3,
    VK_RENDER_PASS_ORDER_BACK_TO_FRONT = 4,
    VK_RENDER_PASS_ORDER_PALETTE_STATE = 5,
    VK_RENDER_PASS_ORDER_PRESENTATION = 6,
    VK_RENDER_PASS_DEPTH_POLICY_FLAG_NOT_ENABLED = 1u << 0,
    VK_RENDER_MESH_UV_KIND_CON2_POSITION = 0,
    VK_RENDER_MESH_UV_KIND_PROJECTED_PLANE = 1,
    VK_RENDER_MESH_UV_KIND_NORMAL_DERIVED = 2,
    VK_RENDER_MESH_TRANSFORM_GROUP_STATIC = 0,
    VK_RENDER_MESH_TRANSFORM_GROUP_P4_ANIMATED = 1,
    VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_1 = 1,
    VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_2 = 2,
    VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_3 = 3,
    VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL = 1u << 0,
    VK_RENDER_MESH_GROUP_P4_BASE_SHAPE = 1,
    VK_RENDER_MESH_GROUP_P4_AUXILIARY_PLATE = 2,
    VK_RENDER_MESH_GROUP_P4_PLANE = 3,
    VK_RENDER_MESH_GROUP_P4_CPU_DETAIL = 4,
    VK_RENDER_MESH_GROUP_P4_CHROME = 5,
    VK_RENDER_MESH_GROUP_P8_UPPER_RING = 1,
    VK_RENDER_MESH_GROUP_P8_CAP_PLANE = 2,
    VK_RENDER_MESH_GROUP_P8_CAP_TRANSITION = 3,
    VK_RENDER_MESH_GROUP_P8_HERO_1 = 4,
    VK_RENDER_MESH_GROUP_P8_HERO_2 = 5,
    VK_RENDER_MESH_GROUP_P8_HERO_3 = 6,
    VK_RENDER_MESH_GROUP_P8_LOWER_CLOSURE = 7,
    VK_RENDER_MESH_MATERIAL_P4_SW_BASE = 1,
    VK_RENDER_MESH_MATERIAL_P4_V_TXR1 = 2,
    VK_RENDER_MESH_MATERIAL_P4_SW_PLANE = 3,
    VK_RENDER_MESH_MATERIAL_P4_PROC = 4,
    VK_RENDER_MESH_MATERIAL_P4_METAL = 5,
    VK_RENDER_MESH_MATERIAL_P8_SW_BASE = 1,
    VK_RENDER_MESH_MATERIAL_P8_SW_PLANE = 2,
    VK_RENDER_MESH_MATERIAL_P8_SW_CAP = 3,
    VK_RENDER_MESH_MATERIAL_P8_METAL = 4,
    VK_RENDER_INDEXED_EFFECT_MASK_FADE = 1u << 0,
    VK_RENDER_INDEXED_EFFECT_LOGO_OVERLAY = 1u << 1,
    VK_RENDER_INDEXED_EFFECT_TUNNEL_LOOKUP = 1u << 2,
    VK_RENDER_INDEXED_EFFECT_CUSTOM_DUAL_TEXTURE_RASTER = 1u << 3,
    VK_RENDER_INDEXED_EFFECT_SUN_SPRITE = 1u << 4,
    VK_RENDER_INDEXED_EFFECT_SCREEN_ROLL = 1u << 5,
    VK_RENDER_INDEXED_EFFECT_BUMP_MAP = 1u << 6,
    VK_RENDER_INDEXED_EFFECT_PHASE_IMAGE_MIX = 1u << 7,
    VK_RENDER_INDEXED_EFFECT_WATER_SIMULATION = 1u << 8,
    VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS = 1u << 9,
    VK_RENDER_INDEXED_EFFECT_KNOWN_MASK = (1u << 10) - 1u,
};

// Scene-owned contract for the shared P2/P5 world walk. Offsets are byte
// offsets in the world record and object/texture tables. The renderer reads
// only the fields covered by `size`; version 1 occupies 80 bytes.
typedef struct VoodkaVrWorldProfileV1 {
    uint32_t size;
    uint32_t version;
    uint32_t world_record_stride_bytes;
    uint32_t visible_offset_bytes;
    uint32_t position_offset_bytes[3];
    uint32_t object_slot_offset_bytes;
    uint32_t texture_slot_offset_bytes;
    int32_t minimum_visible_depth;
    uint32_t sort_depth_shift;
    int32_t sort_direction;
    uint32_t object_table_stride_bytes;
    int32_t object_slot_bias;
    uint32_t object_slot_count;
    uint32_t texture_table_stride_bytes;
    int32_t texture_slot_bias;
    uint32_t texture_slot_count;
    uint32_t max_world_records;
    uint32_t angles_offset_bytes;
} VoodkaVrWorldProfileV1;

typedef struct VoodkaRenderMaterial {
    const uint8_t* texture0;
    const uint8_t* texture1;
    const uint8_t* lookup;
    uint32_t kind;
    uint32_t flags;
    uint32_t shade_offset;
    uint32_t color_offset;
    uint32_t reserved;
} VoodkaRenderMaterial;

typedef struct VoodkaRenderEffect {
    uint32_t kind;
    uint32_t flags;
    const uint8_t* resource0;
    const uint8_t* resource1;
    const uint8_t* resource2;
    const uint8_t* resource3;
    int32_t param[12];
} VoodkaRenderEffect;

typedef struct VoodkaRenderTriangle {
    int32_t xy[6];
    uint32_t attr0[3];
    uint32_t attr1[3];
    uint32_t material_index;
    uint32_t raster_kind;
    uint32_t draw_sequence;
    uint32_t flags;
} VoodkaRenderTriangle;

typedef struct VoodkaRenderFrameContext {
    uint64_t arena_base;
    uint64_t backbuffer;
    uint64_t framebuffer;
    uint64_t palette;
    uint64_t materials;
    uint64_t effects;
    uint32_t material_count;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    int32_t camera_position[3];
    uint32_t flags;
    int32_t camera_matrix[16];
    uint64_t trace_buffer;
    uint32_t trace_capacity;
    uint32_t reserved;
    uint64_t current_target;
} VoodkaRenderFrameContext;

typedef struct VoodkaRenderWorkerContext {
    VoodkaRenderFrameContext* frame;
    uint32_t worker_index;
    uint32_t scratch_bytes;
    uint8_t reserved[48];
    uint8_t scratch[VK_RENDER_WORKER_SCRATCH_BYTES];
} VoodkaRenderWorkerContext;

/* V1 render views and descriptors are sidecars to the established frame,
 * material, triangle, and worker records above. They do not change those
 * records' ABI. Descriptor storage is immutable while submitted. Target bytes
 * are writable only when VK_RENDER_TARGET_FLAG_WRITABLE is set; texture,
 * palette, lookup, and profile constant bytes remain immutable through the
 * submitted frame. Reserved fields and reserved flag bits are zero in V1.
 * Frame timing values are supplied by the scene/platform boundary; renderer
 * code must not sample audio or advance scene state. */
/* Only VK_RENDER_TARGET_FLAG_WRITABLE is defined for target flags in V1. */
typedef struct VoodkaRenderTargetViewV1 {
    uint32_t struct_size;
    uint32_t version;
    uint8_t* pixels;
    uint64_t byte_length;
    uint32_t width;
    uint32_t height;
    uint32_t row_stride_bytes;
    uint32_t format;
    uint32_t flags;
    uint32_t reserved;
} VoodkaRenderTargetViewV1;

/* Palette flags are reserved and zero in V1. A zero content_identity means
 * the consumer must treat the view as uncached; nonzero identities remain
 * stable for the same bytes and change when those bytes change. Palette epoch
 * is frame-owned.
 * The compatibility display palette has 256 interleaved DAC_RGB6 entries
 * (768 bytes total), with each channel in [0, 63]. */
typedef struct VoodkaRenderPaletteViewV1 {
    uint32_t struct_size;
    uint32_t version;
    const uint8_t* entries;
    uint64_t byte_length;
    uint64_t content_identity;
    uint32_t entry_count;
    uint32_t format;
    uint32_t flags;
    uint32_t reserved;
} VoodkaRenderPaletteViewV1;

/* Only VK_RENDER_VIEW_FLAG_PALETTE_DEPENDENT is defined for texture flags.
 * content_identity is stable for texture bytes and changes when they change;
 * palette_epoch identifies palette-dependent texel data. */
typedef struct VoodkaRenderTextureViewV1 {
    uint32_t struct_size;
    uint32_t version;
    const uint8_t* pixels;
    uint64_t byte_length;
    uint32_t width;
    uint32_t height;
    uint32_t row_stride_bytes;
    uint32_t format;
    uint32_t flags;
    uint32_t reserved;
    uint64_t content_identity;
    uint64_t palette_epoch;
} VoodkaRenderTextureViewV1;

/* Integer IDs in the scene profile select policies once at a scene/pass
 * boundary. V1 defines zero as scene-specific: retain that scene's existing
 * transform, projection, cull, sort, raster, UV, or material behavior. The
 * typed constant arrays carry immutable fixed-point coefficients for policy
 * IDs assigned by later adapter versions. Capability fields are bitmasks;
 * clip bounds are half-open logical coordinates, and sort direction uses
 * VK_RENDER_SORT_DIRECTION_NEAR_TO_FAR / FAR_TO_NEAR. */
typedef struct VoodkaRenderSceneProfileV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t scene_id;
    uint32_t profile_id;
    uint32_t backend_capabilities;
    uint32_t output_capabilities;
    uint32_t transform_kind;
    uint32_t projection_kind;
    uint32_t cull_kind;
    uint32_t world_sort_kind;
    uint32_t face_sort_kind;
    uint32_t raster_coverage_kind;
    uint32_t uv_kind;
    uint32_t material_operation;
    uint32_t sort_depth_shift;
    int32_t sort_direction;
    uint32_t sort_tie_policy;
    int32_t clip_left;
    int32_t clip_top;
    int32_t clip_right;
    int32_t clip_bottom;
    uint32_t reserved0;
    const int32_t* transform_constants;
    uint32_t transform_constant_count;
    uint32_t reserved1;
    const int32_t* projection_constants;
    uint32_t projection_constant_count;
    uint32_t reserved2;
} VoodkaRenderSceneProfileV1;

/* Material shading IDs are stable V1 operations: SCENE_LEGACY delegates to
 * the existing scene adapter, INDEX_LOOKUP maps an indexed texel through
 * lookup, INDEX_OFFSET adds index_offset modulo 256, and RGB_SAMPLE reads a
 * display-encoded RGB8 texel. Sampler IDs match the enhanced sampler contract;
 * material flags are reserved and zero in V1. */
typedef struct VoodkaRenderMaterialViewV1 {
    uint32_t struct_size;
    uint32_t version;
    const VoodkaRenderTextureViewV1* texture0;
    const VoodkaRenderTextureViewV1* texture1;
    const VoodkaRenderPaletteViewV1* palette;
    const uint8_t* lookup;
    uint64_t lookup_byte_length;
    uint32_t shading_operation;
    uint32_t sampler_filter;
    uint32_t wrap_u;
    uint32_t wrap_v;
    uint32_t flags;
    int32_t shade_offset;
    int32_t color_offset;
    int32_t index_offset;
    uint32_t reserved;
} VoodkaRenderMaterialViewV1;

/* Per-frame metadata sidecar. Logical dimensions describe the renderer's
 * indexed scene space; target metadata describes the backing view. The
 * palette epoch is the scene/platform-provided version of palette contents.
 * Backend and output fields use VK_RENDER_BACKEND_* and VK_RENDER_OUTPUT_*;
 * materials is a frame-lifetime array of immutable V1 material views. Frame
 * flags are reserved and zero in V1. */
typedef struct VoodkaRenderFrameDescV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t frame_id;
    uint64_t palette_epoch;
    uint32_t mod_pos;
    uint32_t retrace_delta;
    uint32_t logical_width;
    uint32_t logical_height;
    uint32_t logical_pitch_bytes;
    uint32_t backend;
    uint32_t output_mode;
    uint32_t flags;
    const VoodkaRenderTargetViewV1* target;
    const VoodkaRenderPaletteViewV1* palette;
    const VoodkaRenderSceneProfileV1* profile;
    const VoodkaRenderMaterialViewV1* materials;
    uint32_t material_count;
    uint32_t reserved;
} VoodkaRenderFrameDescV1;

/* Static, source-ordered scene pass metadata. These records describe the
 * existing scene-owned sequence for adapters and diagnostics; they do not
 * schedule work or advance scene state. `phase` labels setup/intro/frame/
 * transition/secondary/outro blocks. A scene may revisit a phase between
 * loops; `ordinal` preserves source order within each contiguous phase block.
 * Conditional cadence marks ModPos- or scene-state-gated passes. Flags and
 * reserved fields are zero in V1. */
typedef struct VoodkaRenderPassStepV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t phase;
    uint32_t ordinal;
    uint32_t kind;
    uint32_t operation;
    uint32_t cadence;
    uint32_t flags;
} VoodkaRenderPassStepV1;

/* A plan and its immutable step array have process lifetime. Step order is
 * descriptive: scene assembly retains execution ownership and may interleave
 * conditional events according to its original timeline. */
typedef struct VoodkaRenderPassPlanV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t scene_id;
    uint32_t step_count;
    const VoodkaRenderPassStepV1* steps;
} VoodkaRenderPassPlanV1;

/* Read-only visibility contract for one scene pass. It describes the current
 * renderer behavior; it does not schedule or execute a pass. Opaque scene
 * geometry uses the scene's painter order in exact mode and per-sample depth
 * test/write in the enhanced path. A future blended 3D pass must use
 * back-to-front ordering, depth test enabled, and depth writes disabled.
 * Zero-index coverage is reserved for explicitly keyed 2D cutouts. */
typedef struct VoodkaRenderPassDepthPolicyV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t content_class;
    uint32_t target;
    uint32_t coverage;
    uint32_t exact_ordering;
    uint32_t enhanced_ordering;
    uint32_t exact_depth_test;
    uint32_t exact_depth_write;
    uint32_t enhanced_depth_test;
    uint32_t enhanced_depth_write;
    uint32_t flags;
} VoodkaRenderPassDepthPolicyV1;

/* Immutable adapter metadata for composite P4/P8 meshes. Face ranges refer to
 * source-order con1 records; the renderer's existing painter traversal still
 * selects their execution order. vertex ranges refer to each scene's prepared
 * combined mesh. transform_group_id names the scene-owned vertex-animation
 * group (zero means static source geometry); it is not a matrix instruction.
 * Scene-local material IDs select the corresponding record below. These
 * records describe legacy shading/UV choices without advancing transforms or
 * replacing the scene's exact draw path. */
typedef struct VoodkaRenderMeshGroupV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t group_id;
    uint32_t transform_group_id;
    uint32_t first_face;
    uint32_t face_count;
    uint32_t first_vertex;
    uint32_t vertex_count;
    uint32_t material_id;
    uint32_t uv_kind;
    uint32_t flags;
    uint32_t reserved;
} VoodkaRenderMeshGroupV1;

/* Scene-local material semantics before selector resolution. texture_slot is
 * the index of the scene's existing selector table; no selector handle or
 * decoded resource pointer escapes the scene. V1 models the current nearest,
 * wrapping indexed lookup followed by its palette-index offset. */
typedef struct VoodkaRenderMeshMaterialV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t material_id;
    uint32_t texture_slot;
    uint32_t shading_operation;
    uint32_t sampler_filter;
    uint32_t wrap_u;
    uint32_t wrap_v;
    uint32_t flags;
    int32_t index_offset;
    uint32_t reserved;
} VoodkaRenderMeshMaterialV1;

/* P4/P8 static mesh adapter. The group/material arrays have process lifetime;
 * unsupported scenes return no plan. This data is descriptive and is queried
 * at adapter/setup boundaries, never from triangle or pixel loops. */
typedef struct VoodkaRenderSceneMeshPlanV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t scene_id;
    uint32_t group_count;
    uint32_t material_count;
    uint32_t face_count;
    uint32_t vertex_count;
    uint32_t reserved;
    const VoodkaRenderMeshGroupV1* groups;
    const VoodkaRenderMeshMaterialV1* materials;
} VoodkaRenderSceneMeshPlanV1;

/* Reference-output adapter for scenes whose exact indexed frame already
 * contains custom effect work. This profile labels the source-owned kernels
 * and the formats they produced; it does not expose mesh commands or rerun
 * the effects. The profile and effect mask are immutable process-lifetime
 * metadata, selected by the central scene dispatcher at scene boundaries. */
typedef struct VoodkaRenderIndexedCompatibilityProfileV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t scene_id;
    uint32_t backend_capabilities;
    uint32_t output_capabilities;
    uint32_t target_format;
    uint32_t palette_format;
    uint32_t indexed_effect_mask;
    uint32_t reserved;
} VoodkaRenderIndexedCompatibilityProfileV1;

// Shared P2/P5 world-loop entry points. The legacy entry retains its original
// ten-argument ABI; new scene code supplies an immutable, sized profile.
void vk_vr_world_render_frame(
    uint8_t* base, int32_t* world, int32_t count, int32_t* world_zet,
    int32_t* world_kol, const uint32_t* objects, const uint16_t* textures,
    int32_t* trace, VoodkaRenderFrameContext* frame,
    VoodkaRenderWorkerContext* worker);
int32_t vk_vr_world_render_frame_profiled(
    uint8_t* base, int32_t* world, int32_t count, int32_t* world_zet,
    int32_t* world_kol, const uint32_t* objects, const uint16_t* textures,
    int32_t* trace, VoodkaRenderFrameContext* frame,
    VoodkaRenderWorkerContext* worker,
    const VoodkaVrWorldProfileV1* profile);
int32_t vk_vr_world_render_frame_scene_v1(
    uint8_t* base, int32_t* world, int32_t count, int32_t* world_zet,
    int32_t* world_kol, const uint32_t* objects, const uint16_t* textures,
    int32_t* trace, VoodkaRenderFrameContext* frame,
    VoodkaRenderWorkerContext* worker,
    const VoodkaVrWorldProfileV1* profile, uint32_t scene_id,
    uint32_t mod_pos, uint32_t retrace_delta);
extern const VoodkaVrWorldProfileV1 vk_vr_world_profile_p2;
extern const VoodkaVrWorldProfileV1 vk_vr_world_profile_p5;
/* Decode one packed object from `base + file_offset` and publish it in the
 * selector-backed loader table. The loader owns its scratch allocations. */
void vk_load_object(uint8_t* base, uint32_t file_offset, uint16_t selector);
const VoodkaRenderSceneMeshPlanV1* vk_render_get_scene_mesh_plan_v1(
    uint32_t scene_id);
const VoodkaRenderIndexedCompatibilityProfileV1*
vk_render_get_indexed_compatibility_profile_v1(uint32_t scene_id);

#ifdef __cplusplus
}

static_assert(sizeof(VoodkaRenderMaterial) == 48);
static_assert(offsetof(VoodkaRenderMaterial, texture0) == 0);
static_assert(offsetof(VoodkaRenderMaterial, texture1) == 8);
static_assert(offsetof(VoodkaRenderMaterial, lookup) == 16);
static_assert(offsetof(VoodkaRenderMaterial, kind) == 24);
static_assert(offsetof(VoodkaRenderMaterial, color_offset) == 36);

static_assert(sizeof(VoodkaRenderEffect) == 88);
static_assert(offsetof(VoodkaRenderEffect, resource0) == 8);
static_assert(offsetof(VoodkaRenderEffect, param) == 40);

static_assert(sizeof(VoodkaRenderTriangle) == 64);
static_assert(offsetof(VoodkaRenderTriangle, attr0) == 24);
static_assert(offsetof(VoodkaRenderTriangle, attr1) == 36);
static_assert(offsetof(VoodkaRenderTriangle, material_index) == 48);
static_assert(offsetof(VoodkaRenderTriangle, flags) == 60);

static_assert(sizeof(VoodkaRenderFrameContext) == 168);
static_assert(offsetof(VoodkaRenderFrameContext, backbuffer) == 8);
static_assert(offsetof(VoodkaRenderFrameContext, materials) == 32);
static_assert(offsetof(VoodkaRenderFrameContext, camera_position) == 64);
static_assert(offsetof(VoodkaRenderFrameContext, camera_matrix) == 80);
static_assert(offsetof(VoodkaRenderFrameContext, trace_buffer) == 144);
static_assert(offsetof(VoodkaRenderFrameContext, current_target) == 160);

static_assert(offsetof(VoodkaRenderWorkerContext, frame) == 0);
static_assert(offsetof(VoodkaRenderWorkerContext, worker_index) == 8);
static_assert(offsetof(VoodkaRenderWorkerContext, scratch_bytes) == 12);
static_assert(offsetof(VoodkaRenderWorkerContext, scratch) == 64);
static_assert(sizeof(VoodkaRenderWorkerContext) == 131136);

static_assert(sizeof(VoodkaVrWorldProfileV1) == VK_VR_WORLD_PROFILE_V1_SIZE);
static_assert(offsetof(VoodkaVrWorldProfileV1, world_record_stride_bytes) == 8);
static_assert(offsetof(VoodkaVrWorldProfileV1, visible_offset_bytes) == 12);
static_assert(offsetof(VoodkaVrWorldProfileV1, position_offset_bytes) == 16);
static_assert(offsetof(VoodkaVrWorldProfileV1, object_slot_offset_bytes) == 28);
static_assert(offsetof(VoodkaVrWorldProfileV1, texture_slot_offset_bytes) == 32);
static_assert(offsetof(VoodkaVrWorldProfileV1, minimum_visible_depth) == 36);
static_assert(offsetof(VoodkaVrWorldProfileV1, sort_depth_shift) == 40);
static_assert(offsetof(VoodkaVrWorldProfileV1, sort_direction) == 44);
static_assert(offsetof(VoodkaVrWorldProfileV1, object_table_stride_bytes) == 48);
static_assert(offsetof(VoodkaVrWorldProfileV1, object_slot_bias) == 52);
static_assert(offsetof(VoodkaVrWorldProfileV1, object_slot_count) == 56);
static_assert(offsetof(VoodkaVrWorldProfileV1, texture_table_stride_bytes) == 60);
static_assert(offsetof(VoodkaVrWorldProfileV1, texture_slot_bias) == 64);
static_assert(offsetof(VoodkaVrWorldProfileV1, texture_slot_count) == 68);
static_assert(offsetof(VoodkaVrWorldProfileV1, max_world_records) == 72);
static_assert(offsetof(VoodkaVrWorldProfileV1, angles_offset_bytes) == 76);

static_assert(sizeof(VoodkaRenderTargetViewV1) == VK_RENDER_TARGET_VIEW_V1_SIZE);
static_assert(offsetof(VoodkaRenderTargetViewV1, pixels) == 8);
static_assert(offsetof(VoodkaRenderTargetViewV1, byte_length) == 16);
static_assert(offsetof(VoodkaRenderTargetViewV1, width) == 24);
static_assert(offsetof(VoodkaRenderTargetViewV1, row_stride_bytes) == 32);
static_assert(offsetof(VoodkaRenderTargetViewV1, format) == 36);
static_assert(offsetof(VoodkaRenderTargetViewV1, flags) == 40);
static_assert(offsetof(VoodkaRenderTargetViewV1, reserved) == 44);

static_assert(sizeof(VoodkaRenderPaletteViewV1) == VK_RENDER_PALETTE_VIEW_V1_SIZE);
static_assert(offsetof(VoodkaRenderPaletteViewV1, entries) == 8);
static_assert(offsetof(VoodkaRenderPaletteViewV1, byte_length) == 16);
static_assert(offsetof(VoodkaRenderPaletteViewV1, content_identity) == 24);
static_assert(offsetof(VoodkaRenderPaletteViewV1, entry_count) == 32);
static_assert(offsetof(VoodkaRenderPaletteViewV1, format) == 36);
static_assert(offsetof(VoodkaRenderPaletteViewV1, flags) == 40);
static_assert(offsetof(VoodkaRenderPaletteViewV1, reserved) == 44);

static_assert(sizeof(VoodkaRenderTextureViewV1) == VK_RENDER_TEXTURE_VIEW_V1_SIZE);
static_assert(offsetof(VoodkaRenderTextureViewV1, pixels) == 8);
static_assert(offsetof(VoodkaRenderTextureViewV1, byte_length) == 16);
static_assert(offsetof(VoodkaRenderTextureViewV1, width) == 24);
static_assert(offsetof(VoodkaRenderTextureViewV1, row_stride_bytes) == 32);
static_assert(offsetof(VoodkaRenderTextureViewV1, format) == 36);
static_assert(offsetof(VoodkaRenderTextureViewV1, flags) == 40);
static_assert(offsetof(VoodkaRenderTextureViewV1, content_identity) == 48);
static_assert(offsetof(VoodkaRenderTextureViewV1, palette_epoch) == 56);

static_assert(sizeof(VoodkaRenderSceneProfileV1) == VK_RENDER_SCENE_PROFILE_V1_SIZE);
static_assert(offsetof(VoodkaRenderSceneProfileV1, scene_id) == 8);
static_assert(offsetof(VoodkaRenderSceneProfileV1, backend_capabilities) == 16);
static_assert(offsetof(VoodkaRenderSceneProfileV1, transform_kind) == 24);
static_assert(offsetof(VoodkaRenderSceneProfileV1, material_operation) == 52);
static_assert(offsetof(VoodkaRenderSceneProfileV1, sort_depth_shift) == 56);
static_assert(offsetof(VoodkaRenderSceneProfileV1, sort_direction) == 60);
static_assert(offsetof(VoodkaRenderSceneProfileV1, clip_left) == 68);
static_assert(offsetof(VoodkaRenderSceneProfileV1, reserved0) == 84);
static_assert(offsetof(VoodkaRenderSceneProfileV1, transform_constants) == 88);
static_assert(offsetof(VoodkaRenderSceneProfileV1, transform_constant_count) == 96);
static_assert(offsetof(VoodkaRenderSceneProfileV1, projection_constants) == 104);
static_assert(offsetof(VoodkaRenderSceneProfileV1, projection_constant_count) == 112);

static_assert(sizeof(VoodkaRenderMaterialViewV1) == VK_RENDER_MATERIAL_VIEW_V1_SIZE);
static_assert(offsetof(VoodkaRenderMaterialViewV1, texture0) == 8);
static_assert(offsetof(VoodkaRenderMaterialViewV1, texture1) == 16);
static_assert(offsetof(VoodkaRenderMaterialViewV1, palette) == 24);
static_assert(offsetof(VoodkaRenderMaterialViewV1, lookup) == 32);
static_assert(offsetof(VoodkaRenderMaterialViewV1, lookup_byte_length) == 40);
static_assert(offsetof(VoodkaRenderMaterialViewV1, shading_operation) == 48);
static_assert(offsetof(VoodkaRenderMaterialViewV1, sampler_filter) == 52);
static_assert(offsetof(VoodkaRenderMaterialViewV1, shade_offset) == 68);
static_assert(offsetof(VoodkaRenderMaterialViewV1, reserved) == 80);

static_assert(sizeof(VoodkaRenderFrameDescV1) == VK_RENDER_FRAME_DESC_V1_SIZE);
static_assert(offsetof(VoodkaRenderFrameDescV1, frame_id) == 8);
static_assert(offsetof(VoodkaRenderFrameDescV1, palette_epoch) == 16);
static_assert(offsetof(VoodkaRenderFrameDescV1, mod_pos) == 24);
static_assert(offsetof(VoodkaRenderFrameDescV1, logical_width) == 32);
static_assert(offsetof(VoodkaRenderFrameDescV1, backend) == 44);
static_assert(offsetof(VoodkaRenderFrameDescV1, flags) == 52);
static_assert(offsetof(VoodkaRenderFrameDescV1, target) == 56);
static_assert(offsetof(VoodkaRenderFrameDescV1, palette) == 64);
static_assert(offsetof(VoodkaRenderFrameDescV1, profile) == 72);
static_assert(offsetof(VoodkaRenderFrameDescV1, materials) == 80);
static_assert(offsetof(VoodkaRenderFrameDescV1, material_count) == 88);
static_assert(offsetof(VoodkaRenderFrameDescV1, reserved) == 92);

static_assert(sizeof(VoodkaRenderPassStepV1) == VK_RENDER_PASS_STEP_V1_SIZE);
static_assert(offsetof(VoodkaRenderPassStepV1, phase) == 8);
static_assert(offsetof(VoodkaRenderPassStepV1, ordinal) == 12);
static_assert(offsetof(VoodkaRenderPassStepV1, kind) == 16);
static_assert(offsetof(VoodkaRenderPassStepV1, operation) == 20);
static_assert(offsetof(VoodkaRenderPassStepV1, cadence) == 24);
static_assert(offsetof(VoodkaRenderPassStepV1, flags) == 28);

static_assert(sizeof(VoodkaRenderPassPlanV1) == VK_RENDER_PASS_PLAN_V1_SIZE);
static_assert(offsetof(VoodkaRenderPassPlanV1, scene_id) == 8);
static_assert(offsetof(VoodkaRenderPassPlanV1, step_count) == 12);
static_assert(offsetof(VoodkaRenderPassPlanV1, steps) == 16);

static_assert(sizeof(VoodkaRenderPassDepthPolicyV1) ==
              VK_RENDER_PASS_DEPTH_POLICY_V1_SIZE);
static_assert(offsetof(VoodkaRenderPassDepthPolicyV1, content_class) == 8);
static_assert(offsetof(VoodkaRenderPassDepthPolicyV1, exact_ordering) == 20);
static_assert(offsetof(VoodkaRenderPassDepthPolicyV1, exact_depth_test) == 28);
static_assert(offsetof(VoodkaRenderPassDepthPolicyV1, enhanced_depth_write) ==
              40);

static_assert(sizeof(VoodkaRenderMeshGroupV1) == VK_RENDER_MESH_GROUP_V1_SIZE);
static_assert(offsetof(VoodkaRenderMeshGroupV1, group_id) == 8);
static_assert(offsetof(VoodkaRenderMeshGroupV1, transform_group_id) == 12);
static_assert(offsetof(VoodkaRenderMeshGroupV1, first_face) == 16);
static_assert(offsetof(VoodkaRenderMeshGroupV1, face_count) == 20);
static_assert(offsetof(VoodkaRenderMeshGroupV1, first_vertex) == 24);
static_assert(offsetof(VoodkaRenderMeshGroupV1, material_id) == 32);
static_assert(offsetof(VoodkaRenderMeshGroupV1, uv_kind) == 36);
static_assert(offsetof(VoodkaRenderMeshGroupV1, reserved) == 44);

static_assert(sizeof(VoodkaRenderMeshMaterialV1) ==
              VK_RENDER_MESH_MATERIAL_V1_SIZE);
static_assert(offsetof(VoodkaRenderMeshMaterialV1, material_id) == 8);
static_assert(offsetof(VoodkaRenderMeshMaterialV1, texture_slot) == 12);
static_assert(offsetof(VoodkaRenderMeshMaterialV1, shading_operation) == 16);
static_assert(offsetof(VoodkaRenderMeshMaterialV1, sampler_filter) == 20);
static_assert(offsetof(VoodkaRenderMeshMaterialV1, wrap_u) == 24);
static_assert(offsetof(VoodkaRenderMeshMaterialV1, flags) == 32);
static_assert(offsetof(VoodkaRenderMeshMaterialV1, index_offset) == 36);
static_assert(offsetof(VoodkaRenderMeshMaterialV1, reserved) == 40);

static_assert(sizeof(VoodkaRenderSceneMeshPlanV1) ==
              VK_RENDER_SCENE_MESH_PLAN_V1_SIZE);
static_assert(offsetof(VoodkaRenderSceneMeshPlanV1, scene_id) == 8);
static_assert(offsetof(VoodkaRenderSceneMeshPlanV1, face_count) == 20);
static_assert(offsetof(VoodkaRenderSceneMeshPlanV1, vertex_count) == 24);
static_assert(offsetof(VoodkaRenderSceneMeshPlanV1, groups) == 32);
static_assert(offsetof(VoodkaRenderSceneMeshPlanV1, materials) == 40);

static_assert(sizeof(VoodkaRenderIndexedCompatibilityProfileV1) ==
              VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE);
static_assert(offsetof(VoodkaRenderIndexedCompatibilityProfileV1, scene_id) == 8);
static_assert(offsetof(VoodkaRenderIndexedCompatibilityProfileV1,
                       backend_capabilities) == 12);
static_assert(offsetof(VoodkaRenderIndexedCompatibilityProfileV1,
                       output_capabilities) == 16);
static_assert(offsetof(VoodkaRenderIndexedCompatibilityProfileV1,
                       target_format) == 20);
static_assert(offsetof(VoodkaRenderIndexedCompatibilityProfileV1,
                       palette_format) == 24);
static_assert(offsetof(VoodkaRenderIndexedCompatibilityProfileV1,
                       indexed_effect_mask) == 28);
static_assert(offsetof(VoodkaRenderIndexedCompatibilityProfileV1,
                       reserved) == 32);
#endif

#endif
