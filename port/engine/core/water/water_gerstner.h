#ifndef VOODKA_WATER_GERSTNER_H
#define VOODKA_WATER_GERSTNER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_GERSTNER_CONFIG_VERSION_1 = 1,
    VK_WATER_GERSTNER_CONFIG_V1_SIZE = 20,
    VK_WATER_GERSTNER_COMPONENT_V1_SIZE = 32,
    VK_WATER_GERSTNER_SAMPLE_V1_SIZE = 52,
    VK_WATER_GERSTNER_MAX_COMPONENTS = 8
};

typedef struct VoodkaWaterWaveComponentV1 {
    float direction_x;
    float direction_z;
    float wavenumber;
    float angular_frequency;
    float amplitude;
    float steepness;
    float phase;
    uint32_t reserved0;
} VoodkaWaterWaveComponentV1;

typedef struct VoodkaWaterGerstnerConfigV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t component_count;
    uint16_t reserved0;
    float steepness_limit;
    float gravity;
    uint32_t reserved1;
} VoodkaWaterGerstnerConfigV1;

typedef struct VoodkaWaterGerstnerSampleV1 {
    float height;
    float displacement_x;
    float displacement_z;
    float d_height_dx;
    float d_height_dz;
    float d_displacement_x_dx;
    float d_displacement_x_dz;
    float d_displacement_z_dx;
    float d_displacement_z_dz;
    float jacobian;
    float reserved0;
    float reserved1;
    float reserved2;
} VoodkaWaterGerstnerSampleV1;

typedef struct VoodkaWaterGerstnerState VoodkaWaterGerstnerState;

VoodkaWaterGerstnerState* vk_water_gerstner_create(
    const VoodkaWaterGerstnerConfigV1* config,
    const VoodkaWaterWaveComponentV1* components);
void vk_water_gerstner_destroy(VoodkaWaterGerstnerState* state);
uint32_t vk_water_gerstner_valid(const VoodkaWaterGerstnerConfigV1* config);
void vk_water_gerstner_prepare(VoodkaWaterGerstnerState* state, double time_seconds);
void vk_water_gerstner_evaluate(const VoodkaWaterGerstnerState* state,
                                double x, double z,
                                VoodkaWaterGerstnerSampleV1* sample);
double vk_water_gerstner_steepness_sum(const VoodkaWaterGerstnerState* state);
uint32_t vk_water_gerstner_component_count(const VoodkaWaterGerstnerState* state);
uint64_t vk_water_gerstner_hash(const VoodkaWaterGerstnerState* state);

#if defined(__cplusplus)
static_assert(sizeof(VoodkaWaterWaveComponentV1) == VK_WATER_GERSTNER_COMPONENT_V1_SIZE,
              "water wave component size");
static_assert(sizeof(VoodkaWaterGerstnerConfigV1) == VK_WATER_GERSTNER_CONFIG_V1_SIZE,
              "water gerstner config size");
static_assert(sizeof(VoodkaWaterGerstnerSampleV1) == VK_WATER_GERSTNER_SAMPLE_V1_SIZE,
              "water gerstner sample size");
#endif

#ifdef __cplusplus
}
#endif

#endif
