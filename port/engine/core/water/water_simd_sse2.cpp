#include "water_simd.h"

#include <emmintrin.h>
#include <cstdint>

namespace {

int16_t tailStep(int16_t north, int16_t south, int16_t east, int16_t west,
                 int16_t old, uint32_t shift) {
    const int32_t sum = static_cast<uint16_t>(
        static_cast<uint16_t>(north + south) +
        static_cast<uint16_t>(east + west));
    const int16_t signedSum = static_cast<int16_t>(static_cast<uint16_t>(sum));
    const int32_t average = signedSum >= 0 ? signedSum >> 1 : -((-signedSum + 1) >> 1);
    const int32_t delta = static_cast<int16_t>(
        static_cast<uint16_t>(average) - static_cast<uint16_t>(old));
    const int32_t damped = delta >= 0 ? delta >> shift : -(((-delta) + (1 << shift) - 1) >> shift);
    return static_cast<int16_t>(static_cast<uint16_t>(delta) -
                                static_cast<uint16_t>(damped));
}

}  // namespace

extern "C" void vk_water_ripple_i16_sse2(const int16_t* source,
                                         int16_t* destination, uint32_t count,
                                         uint32_t strideWords,
                                         uint32_t shift) {
    const __m128i shiftVector = _mm_cvtsi32_si128(static_cast<int>(shift));
    uint32_t i = 0;
    for (; i + 8u <= count; i += 8u) {
        const __m128i north =
            _mm_loadu_si128(reinterpret_cast<const __m128i*>(source + static_cast<int64_t>(i) - strideWords));
        const __m128i south =
            _mm_loadu_si128(reinterpret_cast<const __m128i*>(source + static_cast<int64_t>(i) + strideWords));
        const __m128i east =
            _mm_loadu_si128(reinterpret_cast<const __m128i*>(source + static_cast<int64_t>(i) + 1));
        const __m128i west =
            _mm_loadu_si128(reinterpret_cast<const __m128i*>(source + static_cast<int64_t>(i) - 1));
        const __m128i sum = _mm_add_epi16(
            _mm_add_epi16(north, south), _mm_add_epi16(east, west));
        const __m128i average = _mm_srai_epi16(sum, 1);
        const __m128i old =
            _mm_loadu_si128(reinterpret_cast<const __m128i*>(destination + i));
        const __m128i delta = _mm_sub_epi16(average, old);
        const __m128i damped = _mm_srai_epi16(delta, shift);
        const __m128i next = _mm_sub_epi16(delta, damped);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(destination + i), next);
        (void)shiftVector;
    }
    for (; i < count; ++i)
        destination[i] = tailStep(source[static_cast<int64_t>(i) - strideWords], source[static_cast<int64_t>(i) + strideWords],
                                  source[static_cast<int64_t>(i) + 1], source[static_cast<int64_t>(i) - 1], destination[i], shift);
}

extern "C" void vk_water_shade_float_sse2(const float* left, const float* right,
                                          float* output, uint32_t count) {
    const __m128 one = _mm_set1_ps(1.0f);
    uint32_t i = 0;
    for (; i + 4u <= count; i += 4u) {
        const __m128 a = _mm_loadu_ps(left + i);
        const __m128 b = _mm_loadu_ps(right + i);
        _mm_storeu_ps(output + i, _mm_add_ps(_mm_mul_ps(a, b), one));
    }
    for (; i < count; ++i) output[i] = left[i] * right[i] + 1.0f;
}
