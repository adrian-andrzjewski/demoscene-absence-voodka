#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void vk_p7_mix(uint8_t* dst, const uint8_t* overlay,
               const uint8_t* base, uint32_t count);
void vk_p7_mix_scalar(uint8_t* dst, const uint8_t* overlay,
                      const uint8_t* base, uint32_t count);
void vk_p7_mix_avx2(uint8_t* dst, const uint8_t* overlay,
                    const uint8_t* base, uint32_t count);

#ifdef __cplusplus
}  // extern "C"
#endif
