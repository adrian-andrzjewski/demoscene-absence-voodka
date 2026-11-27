#ifndef VOODKA_WATER_UNDERWATER_H
#define VOODKA_WATER_UNDERWATER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_UNDERWATER_CONFIG_VERSION_1 = 1,
    VK_WATER_UNDERWATER_CONFIG_V1_SIZE = 16
};

typedef struct VoodkaWaterUnderwaterConfigV1 {
    uint16_t version;
    uint16_t struct_size;
    float hysteresis;
    float transition_band;
    uint32_t reserved0;
} VoodkaWaterUnderwaterConfigV1;

float vk_water_underwater_factor(
    const VoodkaWaterUnderwaterConfigV1* config, float camera_height,
    float surface_height, float previous_factor);

#ifdef __cplusplus
static_assert(sizeof(VoodkaWaterUnderwaterConfigV1) ==
                  VK_WATER_UNDERWATER_CONFIG_V1_SIZE,
              "water underwater config size");
#endif

#ifdef __cplusplus
}
#endif

#endif
