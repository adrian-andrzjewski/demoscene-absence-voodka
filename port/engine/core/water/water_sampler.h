#ifndef VOODKA_WATER_SAMPLER_H
#define VOODKA_WATER_SAMPLER_H

#include "water_types.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_SAMPLER_CONFIG_VERSION_1 = 1,
    VK_WATER_SAMPLER_CONFIG_V1_SIZE = 28,
    VK_WATER_FILTER_NEAREST = 1,
    VK_WATER_FILTER_BILINEAR = 2,
    VK_WATER_COLOR_SPACE_DISPLAY_RGB = 1,
    VK_WATER_COLOR_SPACE_LINEAR_SRGB = 2
};

typedef struct VoodkaWaterSamplerConfigV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t filter;
    uint16_t color_space;
    uint16_t u_address;
    uint16_t v_address;
    uint32_t flags;
    float border_r;
    float border_g;
    float border_b;
} VoodkaWaterSamplerConfigV1;

typedef struct VoodkaWaterColorV1 {
    float r;
    float g;
    float b;
} VoodkaWaterColorV1;

uint32_t vk_water_sampler_valid(const VoodkaWaterSamplerConfigV1* config);
uint32_t vk_water_sample_index8(const VoodkaWaterSourceViewV1* source,
                                const uint8_t* palette_rgb6,
                                const VoodkaWaterSamplerConfigV1* config,
                                double u, double v,
                                VoodkaWaterColorV1* output);

#if defined(__cplusplus)
static_assert(sizeof(VoodkaWaterSamplerConfigV1) == VK_WATER_SAMPLER_CONFIG_V1_SIZE,
              "water sampler config size");
static_assert(sizeof(VoodkaWaterColorV1) == 12, "water color size");
#endif

#ifdef __cplusplus
}
#endif

#endif
