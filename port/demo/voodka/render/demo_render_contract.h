#ifndef VOODKA_DEMO_RENDER_CONTRACT_H
#define VOODKA_DEMO_RENDER_CONTRACT_H

#include "../../../engine/core/render/render_state.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_VR_WORLD_PROFILE_VERSION_1 = 1,
    VK_VR_WORLD_PROFILE_V1_SIZE = 80,
    VK_VR_WORLD_SORT_NEAR_TO_FAR = -1,
    VK_VR_WORLD_SORT_FAR_TO_NEAR = 1,
    VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY = 10,
};

// Demo-owned descriptions for scene passes, the composite P4/P8 meshes, and
// the indexed compatibility effects already produced by the exact scenes.
// These records are adapter/diagnostic metadata; scene code remains the owner
// of execution order, transforms, and effect state.
enum {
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
    VK_DEMO_P6_STATE_OFFSET = sizeof(VoodkaRenderEffect),
    VK_DEMO_P6_STATE_SIZE = 16,
    VK_DEMO_P7_STATE_OFFSET = sizeof(VoodkaRenderEffect),
    VK_DEMO_P7_STATE_SIZE = 6,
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

// Worker-local storage used by the shared P2/P5 object adapter. P2D offsets
// are relative to `worker->scratch + RWS_P2DRAW`; the outcode array aliases
// the TXTR region only while enhanced commands copy the per-vertex masks.
enum {
    VK_ENHANCED_P2_OUTCODE_CAPACITY = 1024,
    VK_ENHANCED_VR_WORLD_VERTEX_CAPACITY = 512,
    VK_ENHANCED_P2_WORLD_VERTEX_CAPACITY =
        VK_ENHANCED_VR_WORLD_VERTEX_CAPACITY,
    VK_ENHANCED_VR_WORLD_SOURCE_UNITS_PER_METER = 16,
    VK_ENHANCED_P2_SOURCE_UNITS_PER_METER =
        VK_ENHANCED_VR_WORLD_SOURCE_UNITS_PER_METER,
    RWS_P2DRAW = 122880,
    RWS_P2_OUTCODES = 123648,
    RWS_VR_WORLD_NORMALS = 106496,
    RWS_VR_WORLD_POSITIONS = 124672,
    RWS_P2_WORLD_NORMALS = RWS_VR_WORLD_NORMALS,
    RWS_P2_WORLD_POSITIONS = RWS_VR_WORLD_POSITIONS,
    VRW_COUNT = 0,
    VRW_STATUS = 4,
    VRW_POSITIONS = 8,
    P2W_COUNT = VRW_COUNT,
    P2W_STATUS = VRW_STATUS,
    P2W_POSITIONS = VRW_POSITIONS,
    P2D_BASE = 0,
    P2D_REC = 8,
    P2D_TEX = 16,
    P2D_COPY = 24,
    P2D_WSP = 32,
    P2D_MODE = 40,
    P2D_SKIP = 44,
    P2D_VIS = 45,
    P2D_COUNT = 48,
    P2D_AFACE = 56,
    P2D_ORDER = 64,
    P2D_WORKER = 72,
    P2D_MATERIAL = 80,
    P2D_FRAME = 88,
    P2D_SORT_ADDRS = 96,
    P2D_TRIANGLE = 128,
    P2D_BUCKET_COUNTS = 192,
    P2D_MATERIAL_RECORD = 256,
    P2D_RENDER_MODE = 304,
    P2D_EXACT_FALLBACK = 308,
    P2D_ENHANCED_INPUT = 320,
    P2D_TEXTURE_SLOT = 400,
    P2D_OUTCODES = 408,
    P2D_OUTCODES_READY = 416,
    P2D_INSTANCE_OUTCODE = 420,
    P2D_INSTANCE_ID = 424,
    P2D_VR_WORLD_LIGHTING_ENABLED = 432,
    P2D_LIGHTING_ENABLED = P2D_VR_WORLD_LIGHTING_ENABLED,
    P2D_CURRENT_FACE = 440,
    P2D_FACE_VERTEX_INDICES = 448,
    P2D_VR_WORLD_LIGHTING_TRIANGLE = 464,
    P2D_LIGHTING_TRIANGLE = P2D_VR_WORLD_LIGHTING_TRIANGLE,
    P2D_STATE_BYTES = 512,
    VRLT_SIZE = 0,
    VRLT_VERSION = 4,
    VRLT_VERTEX_INDEX = 8,
    VRLT_RESERVED = 20,
    VRLT_INSTANCE_ID = 24,
    VRLT_PRIMITIVE_ID = 32,
    VRLT_GEOMETRY_REVISION = 40,
    VRLT_BYTES = 48,
    P2LT_SIZE = VRLT_SIZE,
    P2LT_VERSION = VRLT_VERSION,
    P2LT_VERTEX_INDEX = VRLT_VERTEX_INDEX,
    P2LT_RESERVED = VRLT_RESERVED,
    P2LT_INSTANCE_ID = VRLT_INSTANCE_ID,
    P2LT_PRIMITIVE_ID = VRLT_PRIMITIVE_ID,
    P2LT_GEOMETRY_REVISION = VRLT_GEOMETRY_REVISION,
    P2LT_BYTES = VRLT_BYTES,
};

/* Static, source-ordered scene pass metadata. These records describe the
 * existing scene-owned sequence for adapters and diagnostics; they do not
 * schedule work or advance scene state. */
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

typedef struct VoodkaRenderPassPlanV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t scene_id;
    uint32_t step_count;
    const VoodkaRenderPassStepV1* steps;
} VoodkaRenderPassPlanV1;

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

// Scene-owned worker scratch appended after the generic effect descriptor.
// These records remain private Demo data even though the worker allocation is
// supplied by Engine.
typedef struct VoodkaDemoP6ScratchState {
    int32_t bump_x;
    int32_t bump_y;
    int32_t bump_x_base;
    int32_t bump_y_base;
} VoodkaDemoP6ScratchState;

typedef struct VoodkaDemoP7ScratchState {
    uint16_t water_x;
    uint16_t water_y;
    uint8_t inner_water;
} VoodkaDemoP7ScratchState;

// Demo-owned contract for the shared P2/P5 world walk. Offsets are byte
// offsets in world records and object/texture tables. Version 1 occupies
// 80 bytes; the renderer reads only fields covered by `size`.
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

// The legacy entry retains its original ten-argument ABI. New P2/P5 scene
// code supplies the immutable, sized profile so layout and sort policy remain
// owned by Demo while frame/worker storage remains Engine-owned.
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

const VoodkaRenderSceneMeshPlanV1* vk_render_get_scene_mesh_plan_v1(
    uint32_t scene_id);
const VoodkaRenderIndexedCompatibilityProfileV1*
vk_render_get_indexed_compatibility_profile_v1(uint32_t scene_id);

extern const VoodkaVrWorldProfileV1 vk_vr_world_profile_p2;
extern const VoodkaVrWorldProfileV1 vk_vr_world_profile_p5;

#ifdef __cplusplus
}

static_assert(sizeof(VoodkaVrWorldProfileV1) == VK_VR_WORLD_PROFILE_V1_SIZE);
static_assert(VK_DEMO_P6_STATE_OFFSET == sizeof(VoodkaRenderEffect));
static_assert(VK_DEMO_P7_STATE_OFFSET == sizeof(VoodkaRenderEffect));
static_assert(sizeof(VoodkaDemoP6ScratchState) == VK_DEMO_P6_STATE_SIZE);
static_assert(offsetof(VoodkaDemoP6ScratchState, bump_y) == 4);
static_assert(offsetof(VoodkaDemoP6ScratchState, bump_x_base) == 8);
static_assert(offsetof(VoodkaDemoP6ScratchState, bump_y_base) == 12);
static_assert(sizeof(VoodkaDemoP7ScratchState) == VK_DEMO_P7_STATE_SIZE);
static_assert(offsetof(VoodkaDemoP7ScratchState, water_y) == 2);
static_assert(offsetof(VoodkaDemoP7ScratchState, inner_water) == 4);
static_assert(offsetof(VoodkaVrWorldProfileV1, size) == 0);
static_assert(offsetof(VoodkaVrWorldProfileV1, version) == 4);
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

static_assert(sizeof(VoodkaRenderPassStepV1) == VK_RENDER_PASS_STEP_V1_SIZE);
static_assert(offsetof(VoodkaRenderPassStepV1, flags) == 28);
static_assert(sizeof(VoodkaRenderPassPlanV1) == VK_RENDER_PASS_PLAN_V1_SIZE);
static_assert(offsetof(VoodkaRenderPassPlanV1, steps) == 16);
static_assert(sizeof(VoodkaRenderPassDepthPolicyV1) ==
              VK_RENDER_PASS_DEPTH_POLICY_V1_SIZE);
static_assert(offsetof(VoodkaRenderPassDepthPolicyV1, flags) == 44);
static_assert(sizeof(VoodkaRenderMeshGroupV1) == VK_RENDER_MESH_GROUP_V1_SIZE);
static_assert(offsetof(VoodkaRenderMeshGroupV1, reserved) == 44);
static_assert(sizeof(VoodkaRenderMeshMaterialV1) ==
              VK_RENDER_MESH_MATERIAL_V1_SIZE);
static_assert(offsetof(VoodkaRenderMeshMaterialV1, reserved) == 40);
static_assert(sizeof(VoodkaRenderSceneMeshPlanV1) ==
              VK_RENDER_SCENE_MESH_PLAN_V1_SIZE);
static_assert(offsetof(VoodkaRenderSceneMeshPlanV1, materials) == 40);
static_assert(sizeof(VoodkaRenderIndexedCompatibilityProfileV1) ==
              VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE);
static_assert(offsetof(VoodkaRenderIndexedCompatibilityProfileV1,
                       reserved) == 32);
static_assert(RWS_P2DRAW + P2D_STATE_BYTES <= RWS_P2_OUTCODES);
static_assert(RWS_P2_OUTCODES + VK_ENHANCED_P2_OUTCODE_CAPACITY <=
              VK_RENDER_WORKER_SCRATCH_BYTES);
static_assert(RWS_VR_WORLD_POSITIONS + 8u +
                  VK_ENHANCED_VR_WORLD_VERTEX_CAPACITY * 3u * sizeof(int32_t) <=
              VK_RENDER_WORKER_SCRATCH_BYTES);
static_assert(RWS_VR_WORLD_NORMALS +
                  VK_ENHANCED_VR_WORLD_VERTEX_CAPACITY * 3u * sizeof(double) <=
              RWS_P2DRAW);
static_assert(VK_ENHANCED_P2_SOURCE_UNITS_PER_METER > 0);
#endif

#endif
