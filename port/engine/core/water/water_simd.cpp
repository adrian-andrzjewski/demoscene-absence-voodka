#include "water_simd.h"

#include <intrin.h>
#include <cstdint>

namespace {

bool shiftInvalid(uint32_t shift) { return shift > 15u; }

void rippleScalar(const int16_t* source, int16_t* destination, uint32_t count,
                  uint32_t strideWords, uint32_t shift) {
    for (uint32_t i = 0; i < count; ++i) {
        const int64_t index = static_cast<int64_t>(i);
        const int32_t sum = static_cast<uint16_t>(
            static_cast<uint16_t>(source[index - strideWords] +
                                  source[index + strideWords]) +
            static_cast<uint16_t>(source[index - 1] + source[index + 1]));
        const int16_t signedSum = static_cast<int16_t>(static_cast<uint16_t>(sum));
        const int32_t average = signedSum >= 0
                                    ? signedSum >> 1
                                    : -((-signedSum + 1) >> 1);
        const int32_t delta = static_cast<int16_t>(
            static_cast<uint16_t>(average) -
            static_cast<uint16_t>(destination[i]));
        const int32_t damped =
            shift >= 31 ? 0
                        : (delta >= 0 ? delta >> shift
                                      : -(((-delta) + (1u << shift) - 1) >> shift));
        destination[i] = static_cast<int16_t>(
            static_cast<uint16_t>(delta) - static_cast<uint16_t>(damped));
    }
}

void shadeScalar(const float* left, const float* right, float* output,
                 uint32_t count) {
    for (uint32_t i = 0; i < count; ++i)
        output[i] = left[i] * right[i] + 1.0f;
}

}  // namespace

extern "C" uint32_t vk_water_simd_available(uint32_t backend) {
    int registers[4] = {0, 0, 0, 0};
    __cpuid(registers, 0);
    if (static_cast<uint32_t>(registers[0]) < 1u) return backend == VK_WATER_SIMD_SCALAR ? 1u : 0u;
    __cpuid(registers, 1);
    const bool sse2 = (static_cast<uint32_t>(registers[3]) & (1u << 26)) != 0;
    if (backend == VK_WATER_SIMD_SCALAR) return 1;
    if (backend == VK_WATER_SIMD_SSE2) return sse2 ? 1u : 0u;
    const bool osxsave = (static_cast<uint32_t>(registers[2]) & (1u << 27)) != 0;
    __cpuid(registers, 0);
    if (static_cast<uint32_t>(registers[0]) < 7u) return 0;
    __cpuid(registers, 7);
    const bool avx2 = (static_cast<uint32_t>(registers[1]) & (1u << 5)) != 0;
    if (!osxsave || !avx2) return 0;
    const uint64_t xcr0 = _xgetbv(0);
    return (xcr0 & 0x6ull) == 0x6ull ? 1u : 0u;
}

extern "C" void vk_water_ripple_i16_sse2(const int16_t*, int16_t*, uint32_t, uint32_t, uint32_t);
extern "C" void vk_water_ripple_i16_avx2(const int16_t*, int16_t*, uint32_t, uint32_t, uint32_t);
extern "C" void vk_water_shade_float_sse2(const float*, const float*, float*, uint32_t);
extern "C" void vk_water_shade_float_avx2(const float*, const float*, float*, uint32_t);

extern "C" void vk_water_ripple_i16_row(uint32_t backend, const int16_t* source,
                                        int16_t* destination, uint32_t count,
                                        uint32_t strideWords,
                                        uint32_t dampingShift) {
    if (!source || !destination || shiftInvalid(dampingShift)) return;
    switch (backend) {
        case VK_WATER_SIMD_SSE2:
            if (vk_water_simd_available(VK_WATER_SIMD_SSE2))
                vk_water_ripple_i16_sse2(source, destination, count, strideWords, dampingShift);
            return;
        case VK_WATER_SIMD_AVX2:
            if (vk_water_simd_available(VK_WATER_SIMD_AVX2))
                vk_water_ripple_i16_avx2(source, destination, count, strideWords, dampingShift);
            return;
        default:
            rippleScalar(source, destination, count, strideWords, dampingShift);
    }
}

extern "C" void vk_water_shade_float_row(uint32_t backend, const float* left,
                                         const float* right, float* output,
                                         uint32_t count) {
    if (!left || !right || !output) return;
    switch (backend) {
        case VK_WATER_SIMD_SSE2:
            if (vk_water_simd_available(VK_WATER_SIMD_SSE2))
                vk_water_shade_float_sse2(left, right, output, count);
            return;
        case VK_WATER_SIMD_AVX2:
            if (vk_water_simd_available(VK_WATER_SIMD_AVX2))
                vk_water_shade_float_avx2(left, right, output, count);
            return;
        default:
            shadeScalar(left, right, output, count);
    }
}
