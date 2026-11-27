#ifndef VOODKA_WATER_SCENE_PROFILES_H
#define VOODKA_WATER_SCENE_PROFILES_H

#include "water_types.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_DROP_MAP_P2 = 1,
    VK_WATER_DROP_MAP_P5 = 2,
    VK_WATER_DROP_MAP_P7 = 3,
    VK_WATER_DROP_TABLE_ENTRIES = 129,
    VK_WATER_DROP_ENTRY_STRIDE_BYTES = 4,
    VK_WATER_DROP_CURSOR_MASK = 127,
    VK_WATER_DROP_ADVANCE_ONE = 1,
    VK_WATER_DROP_ADVANCE_RETRACE_DELTA = 2,
    VK_WATER_DROP_ADVANCE_HALF_RETRACE_DELTA = 3,
    VK_WATER_DROP_PATTERN_P2_SIX_BYTES = 1,
    VK_WATER_DROP_PATTERN_P5_FOUR_POKE = 2,
    VK_WATER_DROP_PATTERN_P7_ONE_BYTE = 3,
    VK_WATER_DROP_P2_PATTERN_MAX_BYTES = 6
};

typedef struct VoodkaWaterDropProfileV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t scene_id;
    uint16_t drop_map_id;
    uint16_t cursor_mask;
    uint16_t advance_mode;
    uint16_t write_pattern;
    uint16_t reserved0;
    uint32_t entry_count;
    uint32_t entry_stride_bytes;
    uint32_t max_offset_bytes;
    uint32_t reserved1;
} VoodkaWaterDropProfileV1;

#if defined(__cplusplus)
static_assert(sizeof(VoodkaWaterDropProfileV1) == 32, "water drop profile size");
#endif

const VoodkaWaterEffectProfileV1* vk_water_scene_profile(uint16_t scene_id);
const VoodkaWaterDropProfileV1* vk_water_drop_profile(uint16_t scene_id);
const char* vk_water_scene_profile_name(uint16_t scene_id);
uint16_t vk_water_drop_cursor_next(const VoodkaWaterDropProfileV1* profile,
                                   uint16_t cursor, uint16_t retrace_delta);

#ifdef __cplusplus
}
#endif

#endif
