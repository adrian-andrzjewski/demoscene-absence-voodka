#ifndef VOODKA_WATER_REFLECTION_H
#define VOODKA_WATER_REFLECTION_H

#include "water_types.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_REFLECTION_CONFIG_VERSION_1 = 1,
    VK_WATER_REFLECTION_CONFIG_V1_SIZE = 24,
    VK_WATER_REFLECTION_TARGET_WIDTH = 160,
    VK_WATER_REFLECTION_TARGET_HEIGHT = 100,
    VK_WATER_REFLECTION_TARGET_BYTES = 16000
};

typedef struct VoodkaWaterReflectionConfigV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t source_width;
    uint16_t source_height;
    uint32_t source_stride;
    uint32_t source_allocation;
    uint32_t horizon_row;
    uint32_t reserved0;
} VoodkaWaterReflectionConfigV1;

uint32_t vk_water_reflection_valid(const VoodkaWaterReflectionConfigV1* config);
uint32_t vk_water_reflection_generate(
    const VoodkaWaterReflectionConfigV1* config,
    const uint8_t* source_index8, uint8_t* target_index8);

#if defined(__cplusplus)
static_assert(sizeof(VoodkaWaterReflectionConfigV1) ==
                  VK_WATER_REFLECTION_CONFIG_V1_SIZE,
              "water reflection config size");
#endif

#ifdef __cplusplus
}
#endif

#endif
