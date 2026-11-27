#ifndef VOODKA_WATER_SPECTRUM_H
#define VOODKA_WATER_SPECTRUM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_SPECTRUM_CONFIG_VERSION_1 = 1,
    VK_WATER_SPECTRUM_CONFIG_V1_SIZE = 16,
    VK_WATER_SPECTRUM_MIN_SIZE = 32,
    VK_WATER_SPECTRUM_MAX_SIZE = 128
};

typedef struct VoodkaWaterSpectrumConfigV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t resolution;
    uint16_t reserved0;
    uint32_t seed;
    float gravity;
} VoodkaWaterSpectrumConfigV1;

typedef struct VoodkaWaterSpectrumState VoodkaWaterSpectrumState;

uint32_t vk_water_spectrum_valid(const VoodkaWaterSpectrumConfigV1* config);
VoodkaWaterSpectrumState* vk_water_spectrum_create(
    const VoodkaWaterSpectrumConfigV1* config);
void vk_water_spectrum_destroy(VoodkaWaterSpectrumState* state);
void vk_water_spectrum_evolve(VoodkaWaterSpectrumState* state,
                              double time_seconds);
const float* vk_water_spectrum_height(const VoodkaWaterSpectrumState* state);
const float* vk_water_spectrum_slope_x(const VoodkaWaterSpectrumState* state);
const float* vk_water_spectrum_slope_z(const VoodkaWaterSpectrumState* state);
double vk_water_spectrum_energy(const VoodkaWaterSpectrumState* state);
uint32_t vk_water_spectrum_roundtrip(const VoodkaWaterSpectrumConfigV1* config,
                                     const float* input_real,
                                     const float* input_imag,
                                     float* output_real,
                                     float* output_imag);

#ifdef __cplusplus
static_assert(sizeof(VoodkaWaterSpectrumConfigV1) ==
                  VK_WATER_SPECTRUM_CONFIG_V1_SIZE,
              "water spectrum config size");
#endif

#ifdef __cplusplus
}
#endif

#endif
