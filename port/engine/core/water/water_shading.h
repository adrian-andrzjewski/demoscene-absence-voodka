#ifndef VOODKA_WATER_SHADING_H
#define VOODKA_WATER_SHADING_H

#include "water_sampler.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_SHADING_CONFIG_VERSION_1 = 1,
    VK_WATER_SHADING_CONFIG_V1_SIZE = 44,
    VK_WATER_SHADING_INPUT_V1_SIZE = 64,
    VK_WATER_ABSORPTION_LUT_ENTRIES = 256
};

typedef struct VoodkaWaterShadingConfigV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t color_space;
    uint16_t foam_enabled;
    float fresnel_f0;
    float absorption_r;
    float absorption_g;
    float absorption_b;
    float scatter;
    float foam_threshold;
    float foam_gain;
    float specular_power;
    float max_depth;
} VoodkaWaterShadingConfigV1;

typedef struct VoodkaWaterShadingInputV1 {
    float normal_x;
    float normal_y;
    float normal_z;
    float view_x;
    float view_y;
    float view_z;
    float scene_r;
    float scene_g;
    float scene_b;
    float reflection_r;
    float reflection_g;
    float reflection_b;
    float depth;
    float jacobian;
    float slope;
    float reserved0;
} VoodkaWaterShadingInputV1;

uint32_t vk_water_shading_valid(const VoodkaWaterShadingConfigV1* config);
void vk_water_build_absorption_lut(const VoodkaWaterShadingConfigV1* config,
                                   float* red, float* green, float* blue,
                                   uint32_t count);
float vk_water_fresnel_schlick(const VoodkaWaterShadingConfigV1* config,
                               double cos_theta);
uint32_t vk_water_shade_pixel(const VoodkaWaterShadingConfigV1* config,
                              const VoodkaWaterShadingInputV1* input,
                              VoodkaWaterColorV1* output);
uint32_t vk_water_shade_pixel_lut(const VoodkaWaterShadingConfigV1* config,
                                  const VoodkaWaterShadingInputV1* input,
                                  const float* absorption_red,
                                  const float* absorption_green,
                                  const float* absorption_blue,
                                  uint32_t lut_entries,
                                  VoodkaWaterColorV1* output);

#if defined(__cplusplus)
static_assert(sizeof(VoodkaWaterShadingConfigV1) == VK_WATER_SHADING_CONFIG_V1_SIZE,
              "water shading config size");
static_assert(sizeof(VoodkaWaterShadingInputV1) == VK_WATER_SHADING_INPUT_V1_SIZE,
              "water shading input size");
#endif

#ifdef __cplusplus
}
#endif

#endif
