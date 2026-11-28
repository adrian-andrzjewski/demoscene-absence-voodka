#ifndef VOODKA_WATER_TYPES_H
#define VOODKA_WATER_TYPES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_TYPES_VERSION_1 = 1,
    VK_WATER_FIELD_VIEW_V1_SIZE = 48,
    VK_WATER_SOURCE_VIEW_V1_SIZE = 48,
    VK_WATER_TARGET_VIEW_V1_SIZE = 40,
    VK_WATER_PROFILE_V1_SIZE = 80,
    VK_WATER_COMMAND_V1_SIZE = 112,
    VK_WATER_SCENE_STATE_V1_SIZE = 24,
    VK_WATER_ORACLE_ARGS_V1_SIZE = 32,

    VK_WATER_FIELD_FORMAT_I16 = 1,
    VK_WATER_FIELD_FORMAT_F32 = 2,
    VK_WATER_PIXEL_FORMAT_INDEX8 = 1,
    VK_WATER_PIXEL_FORMAT_RGB8 = 2,
    VK_WATER_PIXEL_FORMAT_RGBA8_SRGB = 3,

    VK_WATER_BORDER_ZERO = 1,
    VK_WATER_BORDER_CLAMP = 2,
    VK_WATER_BORDER_WRAP = 3,
    VK_WATER_BORDER_MIRROR = 4,
    VK_WATER_BORDER_LEGACY_WRAP16 = 5,
    VK_WATER_BORDER_WRAP_MODULO_ASSET = 6,

    VK_WATER_DOMAIN_SCREEN_RECT = 1,
    VK_WATER_DOMAIN_WORLD_PATCH = 2,
    VK_WATER_DOMAIN_INDEXED_TEXTURE = 3,

    VK_WATER_TICK_FRAME = 1,
    VK_WATER_TICK_FIXED_RETRACE = 2,

    VK_WATER_SHADING_EXACT_INDEX = 1,
    VK_WATER_SHADING_CORE = 2,
    VK_WATER_SHADING_HIGH = 3,
    VK_WATER_SHADING_ULTRA = 4,

    VK_WATER_DEPTH_NONE = 1,
    VK_WATER_DEPTH_TEST_NO_WRITE = 2,
    VK_WATER_DEPTH_TEST_WRITE = 3,

    VK_WATER_REFLECTION_NONE = 1,
    VK_WATER_REFLECTION_PLANAR_HALF = 2,

    VK_WATER_SCENE_P2 = 2,
    VK_WATER_SCENE_P5 = 5,
    VK_WATER_SCENE_P7 = 7,

    VK_WATER_COMMAND_FLAG_REFLECTION = 1u << 0,
    VK_WATER_COMMAND_FLAG_UNDERWATER = 1u << 1,
    VK_WATER_COMMAND_FLAG_CAUSTICS = 1u << 2
};

typedef struct VoodkaWaterRippleOracleArgsV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t profile_id;
    uint16_t damping_shift;
    uint32_t source_stride_bytes;
    uint32_t reserved0;
    void* source_center;
    void* destination;
} VoodkaWaterRippleOracleArgsV1;

typedef struct VoodkaWaterSceneStateV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t scene_id;
    uint16_t flags;
    uint32_t page;
    uint32_t drop_cursor;
    uint32_t retrace_delta;
    uint32_t reserved0;
} VoodkaWaterSceneStateV1;

typedef struct VoodkaWaterFieldViewV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t format;
    uint16_t border_mode;
    uint16_t width;
    uint16_t height;
    uint32_t row_stride_bytes;
    uint32_t allocation_bytes;
    uint16_t halo_cells;
    uint16_t reserved0;
    uint32_t identity;
    uint32_t reserved1;
    void* samples[2];
} VoodkaWaterFieldViewV1;

typedef struct VoodkaWaterSourceViewV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t pixel_format;
    uint16_t address_mode;
    uint16_t width;
    uint16_t height;
    uint32_t row_stride_bytes;
    uint32_t allocation_bytes;
    void* pixels;
    uint64_t palette_identity;
    uint32_t palette_epoch;
    uint32_t reserved0;
} VoodkaWaterSourceViewV1;

typedef struct VoodkaWaterTargetViewV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t format;
    uint16_t depth_policy;
    uint16_t width;
    uint16_t height;
    uint32_t row_stride_bytes;
    uint32_t allocation_bytes;
    void* pixels;
    uint32_t reserved0;
    uint32_t reserved1;
} VoodkaWaterTargetViewV1;

typedef struct VoodkaWaterEffectProfileV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t scene_id;
    uint16_t domain_kind;
    uint16_t field_format;
    uint16_t field_border;
    uint16_t source_format;
    uint16_t source_address;
    uint16_t tick_policy;
    uint16_t shading_tier;
    uint16_t damping_shift;
    uint16_t drop_map_id;
    uint16_t field_width;
    uint16_t field_height;
    uint16_t source_width;
    uint16_t source_height;
    uint32_t field_stride_bytes;
    uint32_t field_allocation_bytes;
    uint32_t source_stride_bytes;
    uint32_t source_allocation_bytes;
    uint16_t target_width;
    uint16_t target_height;
    uint16_t target_depth_policy;
    uint16_t flags;
    uint32_t target_stride_bytes;
    uint32_t target_allocation_bytes;
    int32_t displacement_scale;
    int32_t gradient_scale;
    uint64_t reserved0;
} VoodkaWaterEffectProfileV1;

typedef struct VoodkaWaterSurfaceCommandV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t scene_id;
    uint16_t profile_id;
    uint16_t phase;
    uint16_t domain_kind;
    uint16_t tick_policy;
    uint16_t shading_tier;
    uint16_t depth_policy;
    uint16_t reflection_mode;
    uint16_t field_count;
    uint16_t wave_count;
    uint32_t flags;
    uint32_t tick_delta;
    uint32_t palette_epoch;
    uint16_t clip_left;
    uint16_t clip_top;
    uint16_t clip_right;
    uint16_t clip_bottom;
    uint32_t reserved0;
    void* field;
    void* source;
    void* target;
    void* depth;
    void* reflection;
    void* refraction;
    void* palette;
    uint64_t reserved1;
} VoodkaWaterSurfaceCommandV1;

#if defined(__cplusplus)
static_assert(sizeof(VoodkaWaterRippleOracleArgsV1) == VK_WATER_ORACLE_ARGS_V1_SIZE, "water oracle args size");
static_assert(offsetof(VoodkaWaterRippleOracleArgsV1, source_center) == 16, "water oracle source offset");
static_assert(sizeof(VoodkaWaterSceneStateV1) == VK_WATER_SCENE_STATE_V1_SIZE, "water scene state size");
static_assert(offsetof(VoodkaWaterSceneStateV1, page) == 8, "water state page offset");
static_assert(offsetof(VoodkaWaterSceneStateV1, drop_cursor) == 12, "water state cursor offset");
static_assert(sizeof(VoodkaWaterFieldViewV1) == VK_WATER_FIELD_VIEW_V1_SIZE, "water field view size");
static_assert(sizeof(VoodkaWaterSourceViewV1) == VK_WATER_SOURCE_VIEW_V1_SIZE, "water source view size");
static_assert(sizeof(VoodkaWaterTargetViewV1) == VK_WATER_TARGET_VIEW_V1_SIZE, "water target view size");
static_assert(sizeof(VoodkaWaterEffectProfileV1) == VK_WATER_PROFILE_V1_SIZE, "water profile size");
static_assert(sizeof(VoodkaWaterSurfaceCommandV1) == VK_WATER_COMMAND_V1_SIZE, "water command size");
static_assert(offsetof(VoodkaWaterFieldViewV1, samples) == 32, "water field samples offset");
static_assert(offsetof(VoodkaWaterSourceViewV1, pixels) == 24, "water source pixels offset");
static_assert(offsetof(VoodkaWaterTargetViewV1, pixels) == 24, "water target pixels offset");
static_assert(offsetof(VoodkaWaterEffectProfileV1, reserved0) == 72, "water profile reserved offset");
static_assert(offsetof(VoodkaWaterSurfaceCommandV1, field) == 48, "water command field offset");
#endif

#ifdef __cplusplus
}
#endif

#endif
