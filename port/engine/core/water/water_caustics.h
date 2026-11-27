#ifndef VOODKA_WATER_CAUSTICS_H
#define VOODKA_WATER_CAUSTICS_H

#include "water_types.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_CAUSTICS_CONFIG_VERSION_1 = 1,
    VK_WATER_CAUSTICS_CONFIG_V1_SIZE = 16,
    VK_WATER_CAUSTICS_WIDTH = 64,
    VK_WATER_CAUSTICS_HEIGHT = 40,
    VK_WATER_CAUSTICS_ENTRIES = 2560
};

typedef struct VoodkaWaterCausticsConfigV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t field_width;
    uint16_t field_height;
    uint32_t update_period;
    float gain;
} VoodkaWaterCausticsConfigV1;

typedef struct VoodkaWaterCausticsState VoodkaWaterCausticsState;

VoodkaWaterCausticsState* vk_water_caustics_create(
    const VoodkaWaterCausticsConfigV1* config);
void vk_water_caustics_destroy(VoodkaWaterCausticsState* state);
uint32_t vk_water_caustics_valid(const VoodkaWaterCausticsConfigV1* config);
uint32_t vk_water_caustics_update(VoodkaWaterCausticsState* state,
                                  const float* heights, uint32_t tick);
float vk_water_caustics_sample(const VoodkaWaterCausticsState* state,
                               double u, double v);
uint64_t vk_water_caustics_hash(const VoodkaWaterCausticsState* state);

#if defined(__cplusplus)
static_assert(sizeof(VoodkaWaterCausticsConfigV1) ==
                  VK_WATER_CAUSTICS_CONFIG_V1_SIZE,
              "water caustics config size");
#endif

#ifdef __cplusplus
}
#endif

#endif
