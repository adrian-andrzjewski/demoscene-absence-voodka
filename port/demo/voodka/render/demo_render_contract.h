#ifndef VOODKA_DEMO_RENDER_CONTRACT_H
#define VOODKA_DEMO_RENDER_CONTRACT_H

#include "../../../core/engine/render_state.h"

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

extern const VoodkaVrWorldProfileV1 vk_vr_world_profile_p2;
extern const VoodkaVrWorldProfileV1 vk_vr_world_profile_p5;

#ifdef __cplusplus
}

static_assert(sizeof(VoodkaVrWorldProfileV1) == VK_VR_WORLD_PROFILE_V1_SIZE);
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
#endif

#endif
