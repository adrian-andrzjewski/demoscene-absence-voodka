#include "water_scene_profiles.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

struct SceneExpectation {
    uint16_t scene;
    uint16_t domain;
    uint16_t damping;
    uint16_t drop_map;
    uint16_t advance;
    uint16_t pattern;
    uint16_t field_width;
    uint16_t field_height;
    uint32_t field_stride;
    uint32_t field_allocation;
    uint32_t source_allocation;
    uint32_t target_allocation;
    uint32_t max_drop_offset;
    const char* name;
    std::vector<uint16_t> cursors;
};

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.scene_profiles: %s\n", message);
    return condition;
}

uint32_t hashBytes(const void* data, std::size_t size) {
    const auto* bytes = static_cast<const uint8_t*>(data);
    uint32_t hash = 0x811c9dc5u;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 0x01000193u;
    }
    return hash;
}

}  // namespace

int main() {
    const SceneExpectation expected[] = {
        {VK_WATER_SCENE_P2, VK_WATER_DOMAIN_SCREEN_RECT, 6, VK_WATER_DROP_MAP_P2,
         VK_WATER_DROP_ADVANCE_HALF_RETRACE_DELTA, VK_WATER_DROP_PATTERN_P2_SIX_BYTES,
         320, 200, 640, 128000, 64000, 64000, 43400, "swiatynia-city",
         {1, 2, 3, 4, 6, 8}},
        {VK_WATER_SCENE_P5, VK_WATER_DOMAIN_WORLD_PATCH, 6, VK_WATER_DROP_MAP_P5,
         VK_WATER_DROP_ADVANCE_ONE, VK_WATER_DROP_PATTERN_P5_FOUR_POKE,
         128, 128, 256, 33024, 16384, 65536, 22208, "torus-ustep-village",
         {1, 2, 3, 4, 5, 6}},
        {VK_WATER_SCENE_P7, VK_WATER_DOMAIN_SCREEN_RECT, 4, VK_WATER_DROP_MAP_P7,
         VK_WATER_DROP_ADVANCE_RETRACE_DELTA, VK_WATER_DROP_PATTERN_P7_ONE_BYTE,
         160, 100, 320, 32640, 16000, 64000, 24196, "gratki-woda",
         {0, 1, 3, 6, 10, 15}},
    };

    for (const SceneExpectation& item : expected) {
        const VoodkaWaterEffectProfileV1* profile = vk_water_scene_profile(item.scene);
        const VoodkaWaterDropProfileV1* drop = vk_water_drop_profile(item.scene);
        if (!expect(profile != nullptr && drop != nullptr, "missing scene profile"))
            return 1;
        if (!expect(profile == vk_water_scene_profile(item.scene) &&
                        drop == vk_water_drop_profile(item.scene),
                    "profile accessor is not immutable"))
            return 1;
        if (!expect(profile->version == VK_WATER_TYPES_VERSION_1 &&
                        profile->struct_size == VK_WATER_PROFILE_V1_SIZE &&
                        drop->version == VK_WATER_TYPES_VERSION_1 &&
                        drop->struct_size == 32u,
                    "profile version or size is wrong"))
            return 1;
        if (!expect(profile->scene_id == item.scene && drop->scene_id == item.scene,
                    "profile scene ID is wrong"))
            return 1;
        if (!expect(profile->domain_kind == item.domain &&
                        profile->damping_shift == item.damping &&
                        profile->drop_map_id == item.drop_map &&
                        profile->tick_policy == VK_WATER_TICK_FRAME &&
                        profile->shading_tier == VK_WATER_SHADING_EXACT_INDEX,
                    "profile policy does not match the current effect"))
            return 1;
        if (!expect(profile->field_width == item.field_width &&
                        profile->field_height == item.field_height &&
                        profile->field_stride_bytes == item.field_stride &&
                        profile->field_allocation_bytes == item.field_allocation &&
                        profile->source_allocation_bytes == item.source_allocation &&
                        profile->target_allocation_bytes == item.target_allocation,
                    "profile extents do not match the current effect"))
            return 1;
        if (!expect(drop->entry_count == VK_WATER_DROP_TABLE_ENTRIES &&
                        drop->entry_stride_bytes == VK_WATER_DROP_ENTRY_STRIDE_BYTES &&
                        drop->cursor_mask == VK_WATER_DROP_CURSOR_MASK &&
                        drop->advance_mode == item.advance &&
                        drop->write_pattern == item.pattern &&
                        drop->max_offset_bytes == item.max_drop_offset,
                    "drop profile does not match the current table"))
            return 1;
        if (!expect(drop->max_offset_bytes + VK_WATER_DROP_P2_PATTERN_MAX_BYTES <=
                        profile->field_allocation_bytes,
                    "drop address leaves the declared field"))
            return 1;
        if (!expect(vk_water_scene_profile_name(item.scene) != nullptr &&
                        std::string(vk_water_scene_profile_name(item.scene)) == item.name,
                    "profile name is wrong"))
            return 1;

        uint16_t cursor = 0;
        for (std::size_t step = 0; step < item.cursors.size(); ++step) {
            const uint16_t retrace = static_cast<uint16_t>(step);
            cursor = vk_water_drop_cursor_next(drop, cursor, retrace);
            if (!expect(cursor == item.cursors[step], "drop cursor sequence differs"))
                return 1;
        }
        if (!expect(cursor == item.cursors.back(), "drop cursor wrapped unexpectedly"))
            return 1;

        const uint32_t hash = hashBytes(profile, sizeof(*profile)) ^
                              hashBytes(drop, sizeof(*drop));
        std::printf("water.scene_profiles: %s domain=%u damping=%u "
                    "field=%ux%u stride=%u drop_map=%u entries=%u max_offset=%u "
                    "cursor_end=%u hash=%08x\n",
                    item.name, profile->domain_kind, profile->damping_shift,
                    profile->field_width, profile->field_height,
                    profile->field_stride_bytes, profile->drop_map_id,
                    drop->entry_count, drop->max_offset_bytes, cursor, hash);
    }

    if (!expect(vk_water_scene_profile(0) == nullptr &&
                    vk_water_drop_profile(0) == nullptr &&
                    vk_water_scene_profile_name(0) == nullptr,
                "unknown scene returned a profile"))
        return 1;
    return 0;
}
