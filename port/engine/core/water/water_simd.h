#ifndef VOODKA_WATER_SIMD_H
#define VOODKA_WATER_SIMD_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_SIMD_SCALAR = 0,
    VK_WATER_SIMD_SSE2 = 1,
    VK_WATER_SIMD_AVX2 = 2
};

uint32_t vk_water_simd_available(uint32_t backend);
void vk_water_ripple_i16_row(uint32_t backend, const int16_t* source,
                             int16_t* destination, uint32_t count,
                             uint32_t stride_words, uint32_t damping_shift);
void vk_water_shade_float_row(uint32_t backend, const float* left,
                              const float* right, float* output,
                              uint32_t count);

#ifdef __cplusplus
}
#endif

#endif
