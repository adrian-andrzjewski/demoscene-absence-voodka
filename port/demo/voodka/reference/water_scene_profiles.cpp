#include "water_scene_profiles.h"

#include <stddef.h>

namespace {

const VoodkaWaterEffectProfileV1 kP2Profile = {
    1, 80, VK_WATER_SCENE_P2, VK_WATER_DOMAIN_SCREEN_RECT,
    VK_WATER_FIELD_FORMAT_I16, VK_WATER_BORDER_LEGACY_WRAP16,
    VK_WATER_PIXEL_FORMAT_INDEX8, VK_WATER_BORDER_WRAP_MODULO_ASSET,
    VK_WATER_TICK_FRAME, VK_WATER_SHADING_EXACT_INDEX, 6, VK_WATER_DROP_MAP_P2,
    320, 200, 320, 200, 640, 128000, 320, 64000,
    320, 200, VK_WATER_DEPTH_NONE, 0, 320, 64000, 8, 8, 0};

const VoodkaWaterEffectProfileV1 kP5Profile = {
    1, 80, VK_WATER_SCENE_P5, VK_WATER_DOMAIN_WORLD_PATCH,
    VK_WATER_FIELD_FORMAT_I16, VK_WATER_BORDER_LEGACY_WRAP16,
    VK_WATER_PIXEL_FORMAT_INDEX8, VK_WATER_BORDER_WRAP_MODULO_ASSET,
    VK_WATER_TICK_FRAME, VK_WATER_SHADING_EXACT_INDEX, 6, VK_WATER_DROP_MAP_P5,
    128, 128, 128, 128, 256, 33024, 128, 16384,
    256, 256, VK_WATER_DEPTH_NONE, 0, 256, 65536, 8, 8, 0};

const VoodkaWaterEffectProfileV1 kP7Profile = {
    1, 80, VK_WATER_SCENE_P7, VK_WATER_DOMAIN_SCREEN_RECT,
    VK_WATER_FIELD_FORMAT_I16, VK_WATER_BORDER_LEGACY_WRAP16,
    VK_WATER_PIXEL_FORMAT_INDEX8, VK_WATER_BORDER_WRAP_MODULO_ASSET,
    VK_WATER_TICK_FRAME, VK_WATER_SHADING_EXACT_INDEX, 4, VK_WATER_DROP_MAP_P7,
    160, 100, 160, 100, 320, 32640, 160, 16000,
    320, 200, VK_WATER_DEPTH_NONE, 0, 320, 64000, 8, 8, 0};

const VoodkaWaterDropProfileV1 kP2Drop = {
    1, 32, VK_WATER_SCENE_P2, VK_WATER_DROP_MAP_P2, VK_WATER_DROP_CURSOR_MASK,
    VK_WATER_DROP_ADVANCE_HALF_RETRACE_DELTA, VK_WATER_DROP_PATTERN_P2_SIX_BYTES, 0,
    VK_WATER_DROP_TABLE_ENTRIES, VK_WATER_DROP_ENTRY_STRIDE_BYTES, 43400, 0};

const VoodkaWaterDropProfileV1 kP5Drop = {
    1, 32, VK_WATER_SCENE_P5, VK_WATER_DROP_MAP_P5, VK_WATER_DROP_CURSOR_MASK,
    VK_WATER_DROP_ADVANCE_ONE, VK_WATER_DROP_PATTERN_P5_FOUR_POKE, 0,
    VK_WATER_DROP_TABLE_ENTRIES, VK_WATER_DROP_ENTRY_STRIDE_BYTES, 22208, 0};

const VoodkaWaterDropProfileV1 kP7Drop = {
    1, 32, VK_WATER_SCENE_P7, VK_WATER_DROP_MAP_P7, VK_WATER_DROP_CURSOR_MASK,
    VK_WATER_DROP_ADVANCE_RETRACE_DELTA, VK_WATER_DROP_PATTERN_P7_ONE_BYTE, 0,
    VK_WATER_DROP_TABLE_ENTRIES, VK_WATER_DROP_ENTRY_STRIDE_BYTES, 24196, 0};

}  // namespace

extern "C" const VoodkaWaterEffectProfileV1* vk_water_scene_profile(uint16_t scene_id) {
    switch (scene_id) {
        case VK_WATER_SCENE_P2: return &kP2Profile;
        case VK_WATER_SCENE_P5: return &kP5Profile;
        case VK_WATER_SCENE_P7: return &kP7Profile;
        default: return nullptr;
    }
}

extern "C" const VoodkaWaterDropProfileV1* vk_water_drop_profile(uint16_t scene_id) {
    switch (scene_id) {
        case VK_WATER_SCENE_P2: return &kP2Drop;
        case VK_WATER_SCENE_P5: return &kP5Drop;
        case VK_WATER_SCENE_P7: return &kP7Drop;
        default: return nullptr;
    }
}

extern "C" const char* vk_water_scene_profile_name(uint16_t scene_id) {
    switch (scene_id) {
        case VK_WATER_SCENE_P2: return "swiatynia-city";
        case VK_WATER_SCENE_P5: return "torus-ustep-village";
        case VK_WATER_SCENE_P7: return "gratki-woda";
        default: return nullptr;
    }
}

extern "C" uint16_t vk_water_drop_cursor_next(const VoodkaWaterDropProfileV1* profile,
                                              uint16_t cursor,
                                              uint16_t retrace_delta) {
    if (!profile || profile->version != VK_WATER_TYPES_VERSION_1 ||
        profile->struct_size != 32u)
        return cursor;
    uint32_t step = 0;
    switch (profile->advance_mode) {
        case VK_WATER_DROP_ADVANCE_ONE: step = 1; break;
        case VK_WATER_DROP_ADVANCE_RETRACE_DELTA: step = retrace_delta; break;
        case VK_WATER_DROP_ADVANCE_HALF_RETRACE_DELTA:
            step = retrace_delta < 2u ? 1u : (retrace_delta >> 1);
            break;
        default: return cursor;
    }
    return static_cast<uint16_t>((static_cast<uint32_t>(cursor) + step) &
                                 profile->cursor_mask);
}
