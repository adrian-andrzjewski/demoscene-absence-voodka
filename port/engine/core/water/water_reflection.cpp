#include "water_reflection.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

extern "C" uint32_t vk_water_reflection_valid(
    const VoodkaWaterReflectionConfigV1* config) {
    if (!config || config->version != VK_WATER_REFLECTION_CONFIG_VERSION_1 ||
        config->struct_size != VK_WATER_REFLECTION_CONFIG_V1_SIZE)
        return 0;
    if (config->source_width == 0 || config->source_height == 0 ||
        config->source_width % VK_WATER_REFLECTION_TARGET_WIDTH != 0 ||
        config->source_height % VK_WATER_REFLECTION_TARGET_HEIGHT != 0)
        return 0;
    if (config->source_stride < config->source_width ||
        config->horizon_row >= config->source_height)
        return 0;
    const std::uint64_t needed =
        static_cast<std::uint64_t>(config->source_height - 1u) *
            config->source_stride +
        config->source_width;
    return needed <= config->source_allocation ? 1u : 0u;
}

extern "C" uint32_t vk_water_reflection_generate(
    const VoodkaWaterReflectionConfigV1* config,
    const uint8_t* source_index8, uint8_t* target_index8) {
    if (!vk_water_reflection_valid(config) || !source_index8 || !target_index8)
        return 0;
    const uint32_t scaleX =
        config->source_width / VK_WATER_REFLECTION_TARGET_WIDTH;
    const uint32_t scaleY =
        config->source_height / VK_WATER_REFLECTION_TARGET_HEIGHT;
    for (uint32_t y = 0; y < VK_WATER_REFLECTION_TARGET_HEIGHT; ++y) {
        const int32_t mirrored =
            static_cast<int32_t>(config->horizon_row) -
            (static_cast<int32_t>(y) * static_cast<int32_t>(scaleY) -
             static_cast<int32_t>(config->horizon_row));
        const uint32_t sourceY = static_cast<uint32_t>(std::clamp<int32_t>(
            mirrored, 0, static_cast<int32_t>(config->source_height) - 1));
        for (uint32_t x = 0; x < VK_WATER_REFLECTION_TARGET_WIDTH; ++x) {
            const uint32_t sourceX = x * scaleX;
            target_index8[y * VK_WATER_REFLECTION_TARGET_WIDTH + x] =
                source_index8[static_cast<std::size_t>(sourceY) *
                                  config->source_stride +
                              sourceX];
        }
    }
    return 1;
}
