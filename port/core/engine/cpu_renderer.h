#pragma once

#include <stdint.h>

enum VkCpuRendererRequest {
    VK_CPU_RENDERER_AUTO = 0,
    VK_CPU_RENDERER_SCALAR = 1,
    VK_CPU_RENDERER_AVX2 = 2,
};

enum VkCpuRendererStatus {
    VK_CPU_RENDERER_OK = 0,
    VK_CPU_RENDERER_INVALID_REQUEST = 1,
    VK_CPU_RENDERER_UNAVAILABLE = 2,
};

#ifdef __cplusplus
extern "C" {
#endif

// Feature record consumed by the pure dispatch selector:
// [0] max CPUID leaf, [1] CPUID.1:ECX, [2] CPUID.7.0:EBX, [3] XCR0 low dword.
int vk_simd_supports_avx2(const uint32_t features[4]);
int vk_simd_choose_backend(int request, const uint32_t features[4], int* selected);

// Runtime entry used once before scene rendering. Returns selected backend
// (0 scalar, 1 AVX2), or -1 for an invalid request / -2 when AVX2 is unavailable.
int vk_simd_init(int request);

// Validation and benchmark entry points. Production dispatch uses vk_simd_init.
void vk_simd_set_backend_for_test(int backend);
extern uint32_t vk_simd_selected;

void vk_transform(int32_t* vecs, int count);
void vk_transform_scalar(int32_t* vecs, int count);
void vk_transform_avx2(int32_t* vecs, int count);
void vk_calc_visibility(const int32_t* worldXYZ, int count,
                        int32_t* zetOut, uint8_t* visOut);
void vk_calc_visibility_scalar(const int32_t* worldXYZ, int count,
                               int32_t* zetOut, uint8_t* visOut);
void vk_calc_visibility_avx2(const int32_t* worldXYZ, int count,
                             int32_t* zetOut, uint8_t* visOut);
void vk_p7_mix(uint8_t* dst, const uint8_t* overlay,
               const uint8_t* base, uint32_t count);
void vk_p7_mix_scalar(uint8_t* dst, const uint8_t* overlay,
                      const uint8_t* base, uint32_t count);
void vk_p7_mix_avx2(uint8_t* dst, const uint8_t* overlay,
                    const uint8_t* base, uint32_t count);

#ifdef __cplusplus
}  // extern "C"
#endif
