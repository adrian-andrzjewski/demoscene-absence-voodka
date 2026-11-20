// This object is the only enhanced-renderer source compiled for AVX2. The
// baseline renderer checks both CPU support and OS XMM/YMM state before call.
#include "enhanced_renderer_simd.h"

#include <cmath>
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

__declspec(noinline) bool enhancedPerspectivePairAvx2(
    double q, double uOverQ, double vOverQ,
    double dqdx, double dqdy,
    double duOverQdx, double duOverQdy,
    double dvOverQdx, double dvOverQdy,
    PerspectiveUvPair& output) {
    const __m256d xStep = _mm256_set_pd(dqdx, 0.0, dqdx, 0.0);
    const __m256d uStep = _mm256_set_pd(duOverQdx, 0.0,
                                       duOverQdx, 0.0);
    const __m256d vStep = _mm256_set_pd(dvOverQdx, 0.0,
                                       dvOverQdx, 0.0);
    const __m256d qValues = _mm256_add_pd(_mm256_set1_pd(q), xStep);
    const __m256d uOverQValues =
        _mm256_add_pd(_mm256_set1_pd(uOverQ), uStep);
    const __m256d vOverQValues =
        _mm256_add_pd(_mm256_set1_pd(vOverQ), vStep);
    const __m256d inverseQValues = _mm256_div_pd(
        _mm256_set1_pd(1.0), qValues);
    const __m256d uValues = _mm256_mul_pd(uOverQValues, inverseQValues);
    const __m256d vValues = _mm256_mul_pd(vOverQValues, inverseQValues);

    // Interleave U/V and inverse-Q values into [sample0, sample1] pairs so
    // one AVX2 operation evaluates the same quotient-rule expression for
    // both pixels without changing the scalar operation order.
    const __m256d uvPacked = _mm256_permute2f128_pd(
        _mm256_unpacklo_pd(uValues, vValues),
        _mm256_unpackhi_pd(uValues, vValues), 0x20);
    const __m256d inversePacked = _mm256_permute2f128_pd(
        _mm256_unpacklo_pd(inverseQValues, inverseQValues),
        _mm256_unpackhi_pd(inverseQValues, inverseQValues), 0x20);
    const __m256d derivativeStep = _mm256_set_pd(
        dvOverQdx, duOverQdx, dvOverQdx, duOverQdx);
    const __m256d derivativeStepY = _mm256_set_pd(
        dvOverQdy, duOverQdy, dvOverQdy, duOverQdy);
    const __m256d dudxPacked = _mm256_mul_pd(
        _mm256_sub_pd(derivativeStep,
                      _mm256_mul_pd(uvPacked, _mm256_set1_pd(dqdx))),
        inversePacked);
    const __m256d dudyPacked = _mm256_mul_pd(
        _mm256_sub_pd(derivativeStepY,
                      _mm256_mul_pd(uvPacked, _mm256_set1_pd(dqdy))),
        inversePacked);

    double u[4]{};
    double v[4]{};
    double inverseQ[4]{};
    double dudx[4]{};
    double dudy[4]{};
    _mm_storeu_pd(output.q, _mm256_castpd256_pd128(qValues));
    _mm_storeu_pd(output.uOverQ,
                  _mm256_castpd256_pd128(uOverQValues));
    _mm_storeu_pd(output.vOverQ,
                  _mm256_castpd256_pd128(vOverQValues));
    _mm256_storeu_pd(u, uValues);
    _mm256_storeu_pd(v, vValues);
    _mm_storeu_pd(inverseQ, _mm256_castpd256_pd128(inverseQValues));
    _mm256_storeu_pd(dudx, dudxPacked);
    _mm256_storeu_pd(dudy, dudyPacked);
    for (size_t lane = 0; lane < 2; ++lane) {
        output.u[lane] = u[lane];
        output.v[lane] = v[lane];
        output.inverseQ[lane] = inverseQ[lane];
        output.dudx[lane] = dudx[lane * 2];
        output.dvdx[lane] = dudx[lane * 2 + 1];
        output.dudy[lane] = dudy[lane * 2];
        output.dvdy[lane] = dudy[lane * 2 + 1];
        if (!(output.q[lane] > 0.0) || !std::isfinite(output.q[lane]) ||
            !std::isfinite(output.u[lane]) ||
            !std::isfinite(output.v[lane]) ||
            !std::isfinite(output.dudx[lane]) ||
            !std::isfinite(output.dvdx[lane]) ||
            !std::isfinite(output.dudy[lane]) ||
            !std::isfinite(output.dvdy[lane]))
            return false;
    }
    return true;
}

} // namespace voodka
