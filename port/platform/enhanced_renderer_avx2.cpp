// This object is the only enhanced-renderer source compiled for AVX2. The
// baseline renderer checks both CPU support and OS XMM/YMM state before call.
#include "enhanced_renderer_simd.h"

#include <immintrin.h>

namespace voodka {

__declspec(noinline) void enhancedBilinearAvx2(
    const double taps[4][4], double fx, double fy, double output[4]) {
    const __m256d x = _mm256_set1_pd(fx);
    const __m256d y = _mm256_set1_pd(fy);
    const __m256d top0 = _mm256_loadu_pd(taps[0]);
    const __m256d top1 = _mm256_loadu_pd(taps[1]);
    const __m256d bottom0 = _mm256_loadu_pd(taps[2]);
    const __m256d bottom1 = _mm256_loadu_pd(taps[3]);
    const __m256d top = _mm256_add_pd(
        top0, _mm256_mul_pd(_mm256_sub_pd(top1, top0), x));
    const __m256d bottom = _mm256_add_pd(
        bottom0, _mm256_mul_pd(_mm256_sub_pd(bottom1, bottom0), x));
    _mm256_storeu_pd(output, _mm256_add_pd(
        top, _mm256_mul_pd(_mm256_sub_pd(bottom, top), y)));
}

__declspec(noinline) void enhancedTrilinearAvx2(
    const double lower[4], const double upper[4], double lowerWeight,
    double upperWeight, double inverseWeightScale, double output[4]) {
    const __m256d lowerColor = _mm256_loadu_pd(lower);
    const __m256d upperColor = _mm256_loadu_pd(upper);
    const __m256d lowerPart = _mm256_mul_pd(
        lowerColor, _mm256_set1_pd(lowerWeight));
    const __m256d upperPart = _mm256_mul_pd(
        upperColor, _mm256_set1_pd(upperWeight));
    const __m256d mixed = _mm256_add_pd(lowerPart, upperPart);
    _mm256_storeu_pd(output,
        _mm256_mul_pd(mixed, _mm256_set1_pd(inverseWeightScale)));
}

__declspec(noinline) void enhancedScaleAvx2(double color[4], double scale) {
    _mm256_storeu_pd(color, _mm256_mul_pd(
        _mm256_loadu_pd(color), _mm256_set1_pd(scale)));
}

} // namespace voodka
