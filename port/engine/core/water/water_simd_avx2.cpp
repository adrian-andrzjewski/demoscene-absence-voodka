#include "water_simd.h"

#include <immintrin.h>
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

extern "C" void vk_water_ripple_i16_avx2(const int16_t* source,
                                         int16_t* destination, uint32_t count,
                                         uint32_t strideWords,
                                         uint32_t shift) {
    uint32_t i = 0;
    for (; i + 16u <= count; i += 16u) {
        const __m256i north =
            _mm256_loadu_si256(reinterpret_cast<const __m256i*>(source + i - strideWords));
        const __m256i south =
            _mm256_loadu_si256(reinterpret_cast<const __m256i*>(source + static_cast<int64_t>(i) + strideWords));
        const __m256i east =
            _mm256_loadu_si256(reinterpret_cast<const __m256i*>(source + static_cast<int64_t>(i) + 1));
        const __m256i west =
            _mm256_loadu_si256(reinterpret_cast<const __m256i*>(source + static_cast<int64_t>(i) - 1));
        const __m256i sum = _mm256_add_epi16(
            _mm256_add_epi16(north, south), _mm256_add_epi16(east, west));
        const __m256i average = _mm256_srai_epi16(sum, 1);
        const __m256i old =
            _mm256_loadu_si256(reinterpret_cast<const __m256i*>(destination + i));
        const __m256i delta = _mm256_sub_epi16(average, old);
        const __m256i damped = _mm256_srai_epi16(delta, shift);
        const __m256i next = _mm256_sub_epi16(delta, damped);
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(destination + i), next);
    }
    for (; i < count; ++i)
        destination[i] = tailStep(source[static_cast<int64_t>(i) - strideWords], source[static_cast<int64_t>(i) + strideWords],
                                  source[static_cast<int64_t>(i) + 1], source[static_cast<int64_t>(i) - 1], destination[i], shift);
}

extern "C" void vk_water_shade_float_avx2(const float* left, const float* right,
                                          float* output, uint32_t count) {
    const __m256 one = _mm256_set1_ps(1.0f);
    uint32_t i = 0;
    for (; i + 8u <= count; i += 8u) {
        const __m256 a = _mm256_loadu_ps(left + i);
        const __m256 b = _mm256_loadu_ps(right + i);
        _mm256_storeu_ps(output + i, _mm256_add_ps(_mm256_mul_ps(a, b), one));
    }
    for (; i < count; ++i) output[i] = left[i] * right[i] + 1.0f;
}
