#include "enhanced_filter_dispatch.h"
#include "enhanced_renderer.h"

#if defined(_MSC_VER)
#include <intrin.h>
#define VOODKA_FORCEINLINE __forceinline
#else
#include <cpuid.h>
#define VOODKA_FORCEINLINE inline
#endif
#include <emmintrin.h>

#include <atomic>
#include <cmath>
#include <cstddef>

namespace voodka {
namespace enhanced {
namespace dispatch {

namespace {

std::atomic<uint32_t> g_filterBackendRequest{
    VK_ENHANCED_SIMD_BACKEND_AUTO};
std::atomic<uint32_t> g_perspectiveBackendRequest{
    VK_ENHANCED_SIMD_BACKEND_AUTO};

VOODKA_FORCEINLINE void bilinearColorSse2(
    const double taps[4][4], double fx, double fy, double output[4]) {
    const __m128d x = _mm_set1_pd(fx);
    const __m128d y = _mm_set1_pd(fy);
    for (int channel = 0; channel < 4; channel += 2) {
        const __m128d top0 = _mm_loadu_pd(taps[0] + channel);
        const __m128d top1 = _mm_loadu_pd(taps[1] + channel);
        const __m128d bottom0 = _mm_loadu_pd(taps[2] + channel);
        const __m128d bottom1 = _mm_loadu_pd(taps[3] + channel);
        const __m128d top = _mm_add_pd(
            top0, _mm_mul_pd(_mm_sub_pd(top1, top0), x));
        const __m128d bottom = _mm_add_pd(
            bottom0, _mm_mul_pd(_mm_sub_pd(bottom1, bottom0), x));
        _mm_storeu_pd(output + channel, _mm_add_pd(
            top, _mm_mul_pd(_mm_sub_pd(bottom, top), y)));
    }
}

VOODKA_FORCEINLINE void trilinearColorSse2(
    const double lower[4], const double upper[4], double lowerWeight,
    double upperWeight, double inverseWeightScale, double output[4]) {
    const __m128d lowerWeightVector = _mm_set1_pd(lowerWeight);
    const __m128d upperWeightVector = _mm_set1_pd(upperWeight);
    const __m128d inverseScaleVector = _mm_set1_pd(inverseWeightScale);
    for (int channel = 0; channel < 4; channel += 2) {
        const __m128d lowerColor = _mm_loadu_pd(lower + channel);
        const __m128d upperColor = _mm_loadu_pd(upper + channel);
        const __m128d lowerPart = _mm_mul_pd(lowerColor, lowerWeightVector);
        const __m128d upperPart = _mm_mul_pd(upperColor, upperWeightVector);
        _mm_storeu_pd(output + channel, _mm_mul_pd(
            _mm_add_pd(lowerPart, upperPart), inverseScaleVector));
    }
}

VOODKA_FORCEINLINE void scaleColorSse2(double color[4], double scale) {
    const __m128d factor = _mm_set1_pd(scale);
    for (int channel = 0; channel < 4; channel += 2)
        _mm_storeu_pd(color + channel,
                      _mm_mul_pd(_mm_loadu_pd(color + channel), factor));
}

bool perspectivePairSse2(
    double q, double uOverQ, double vOverQ,
    double dqdx, double dqdy,
    double duOverQdx, double duOverQdy,
    double dvOverQdx, double dvOverQdy,
    voodka::PerspectiveUvPair& output) {
    const __m128d qValues = _mm_set_pd(q + dqdx, q);
    const __m128d uOverQValues = _mm_set_pd(uOverQ + duOverQdx, uOverQ);
    const __m128d vOverQValues = _mm_set_pd(vOverQ + dvOverQdx, vOverQ);
    const __m128d inverseQ = _mm_div_pd(_mm_set1_pd(1.0), qValues);
    const __m128d u = _mm_mul_pd(uOverQValues, inverseQ);
    const __m128d v = _mm_mul_pd(vOverQValues, inverseQ);
    const __m128d dqdxValues = _mm_set1_pd(dqdx);
    const __m128d dqdyValues = _mm_set1_pd(dqdy);
    const __m128d dudx = _mm_mul_pd(
        _mm_sub_pd(_mm_set1_pd(duOverQdx), _mm_mul_pd(u, dqdxValues)),
        inverseQ);
    const __m128d dvdx = _mm_mul_pd(
        _mm_sub_pd(_mm_set1_pd(dvOverQdx), _mm_mul_pd(v, dqdxValues)),
        inverseQ);
    const __m128d dudy = _mm_mul_pd(
        _mm_sub_pd(_mm_set1_pd(duOverQdy), _mm_mul_pd(u, dqdyValues)),
        inverseQ);
    const __m128d dvdy = _mm_mul_pd(
        _mm_sub_pd(_mm_set1_pd(dvOverQdy), _mm_mul_pd(v, dqdyValues)),
        inverseQ);
    _mm_storeu_pd(output.q, qValues);
    _mm_storeu_pd(output.uOverQ, uOverQValues);
    _mm_storeu_pd(output.vOverQ, vOverQValues);
    _mm_storeu_pd(output.u, u);
    _mm_storeu_pd(output.v, v);
    _mm_storeu_pd(output.dudx, dudx);
    _mm_storeu_pd(output.dvdx, dvdx);
    _mm_storeu_pd(output.dudy, dudy);
    _mm_storeu_pd(output.dvdy, dvdy);
    _mm_storeu_pd(output.inverseQ, inverseQ);
    for (size_t lane = 0; lane < 2; ++lane) {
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

uint64_t readXcr0() {
#if defined(_MSC_VER)
    return _xgetbv(0);
#elif defined(__GNUC__) || defined(__clang__)
    uint32_t eax = 0, edx = 0;
    __asm__ volatile("xgetbv" : "=a"(eax), "=d"(edx) : "c"(0));
    return (static_cast<uint64_t>(edx) << 32) | eax;
#else
    return 0;
#endif
}

bool cpuSupportsSse2() {
#if defined(_M_X64) || defined(__x86_64__)
    return true;
#elif defined(_MSC_VER)
    int registers[4]{};
    __cpuid(registers, 1);
    return (registers[3] & (1 << 26)) != 0;
#elif defined(__GNUC__) || defined(__clang__)
    unsigned int eax = 0, ebx = 0, ecx = 0, edx = 0;
    return __get_cpuid(1, &eax, &ebx, &ecx, &edx) &&
           (edx & bit_SSE2) != 0;
#else
    return false;
#endif
}

bool cpuSupportsAvx2() {
#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || \
    defined(__i386__)
    static const bool supported = [] {
#if defined(_MSC_VER)
        int registers[4]{};
        __cpuid(registers, 0);
        if (registers[0] < 7) return false;
        __cpuid(registers, 1);
        constexpr int osxsave = 1 << 27;
        constexpr int avx = 1 << 28;
        if ((registers[2] & (osxsave | avx)) != (osxsave | avx))
            return false;
        if ((readXcr0() & 0x6u) != 0x6u) return false;
        __cpuidex(registers, 7, 0);
        return (registers[1] & (1 << 5)) != 0;
#elif defined(__GNUC__) || defined(__clang__)
        unsigned int eax = 0, ebx = 0, ecx = 0, edx = 0;
        if (__get_cpuid_max(0, nullptr) < 7 ||
            !__get_cpuid(1, &eax, &ebx, &ecx, &edx))
            return false;
        constexpr unsigned int osxsave = 1u << 27;
        constexpr unsigned int avx = 1u << 28;
        if ((ecx & (osxsave | avx)) != (osxsave | avx) ||
            (readXcr0() & 0x6u) != 0x6u)
            return false;
        __cpuid_count(7, 0, eax, ebx, ecx, edx);
        return (ebx & bit_AVX2) != 0;
#else
        return false;
#endif
    }();
    return supported;
#else
    return false;
#endif
}

const voodka::EnhancedFilterKernels& scalarFilterKernels() {
    static const voodka::EnhancedFilterKernels kernels{
        VK_ENHANCED_SIMD_BACKEND_SCALAR, nullptr, nullptr, nullptr, nullptr};
    return kernels;
}

const voodka::EnhancedFilterKernels& sse2FilterKernels() {
    static const voodka::EnhancedFilterKernels kernels{
        VK_ENHANCED_SIMD_BACKEND_SSE2, nullptr, nullptr, nullptr,
        perspectivePairSse2};
    return kernels;
}

const voodka::EnhancedFilterKernels& avx2FilterKernels() {
    static const voodka::EnhancedFilterKernels kernels{
        VK_ENHANCED_SIMD_BACKEND_AVX2,
        voodka::enhancedBilinearAvx2,
        voodka::enhancedTrilinearAvx2,
        voodka::enhancedScaleAvx2,
        voodka::enhancedPerspectivePairAvx2};
    return kernels;
}

}  // namespace

bool filterBackendAvailable(uint32_t backend) {
    switch (backend) {
    case VK_ENHANCED_SIMD_BACKEND_AUTO:
    case VK_ENHANCED_SIMD_BACKEND_SCALAR:
        return true;
    case VK_ENHANCED_SIMD_BACKEND_SSE2:
        return cpuSupportsSse2();
    case VK_ENHANCED_SIMD_BACKEND_AVX2:
        return cpuSupportsAvx2();
    default:
        return false;
    }
}

const voodka::EnhancedFilterKernels* selectFilterKernels(uint32_t backend) {
    if (backend == VK_ENHANCED_SIMD_BACKEND_AUTO)
        backend = VK_ENHANCED_SIMD_BACKEND_SCALAR;
    if (!filterBackendAvailable(backend)) return nullptr;
    switch (backend) {
    case VK_ENHANCED_SIMD_BACKEND_SCALAR: return &scalarFilterKernels();
    case VK_ENHANCED_SIMD_BACKEND_SSE2: return &sse2FilterKernels();
    case VK_ENHANCED_SIMD_BACKEND_AVX2: return &avx2FilterKernels();
    default: return nullptr;
    }
}

void filterBilinear(const voodka::EnhancedFilterKernels* kernels,
                    const double taps[4][4], double fx, double fy,
                    double output[4]) {
    if (kernels->backend == VK_ENHANCED_SIMD_BACKEND_AVX2)
        kernels->bilinear(taps, fx, fy, output);
    else
        bilinearColorSse2(taps, fx, fy, output);
}

void filterTrilinear(const voodka::EnhancedFilterKernels* kernels,
                     const double lower[4], const double upper[4],
                     double lowerWeight, double upperWeight,
                     double inverseWeightScale, double output[4]) {
    if (kernels->backend == VK_ENHANCED_SIMD_BACKEND_AVX2)
        kernels->trilinear(lower, upper, lowerWeight, upperWeight,
                           inverseWeightScale, output);
    else
        trilinearColorSse2(lower, upper, lowerWeight, upperWeight,
                           inverseWeightScale, output);
}

void filterScale(const voodka::EnhancedFilterKernels* kernels,
                 double color[4], double scale) {
    if (kernels->backend == VK_ENHANCED_SIMD_BACKEND_AVX2)
        kernels->scale(color, scale);
    else
        scaleColorSse2(color, scale);
}

uint32_t requestedFilterBackend() {
    return g_filterBackendRequest.load(std::memory_order_acquire);
}

uint32_t requestedPerspectiveBackend() {
    return g_perspectiveBackendRequest.load(std::memory_order_acquire);
}

void setFilterBackendRequest(uint32_t backend) {
    g_filterBackendRequest.store(backend, std::memory_order_release);
}

void setPerspectiveBackendRequest(uint32_t backend) {
    g_perspectiveBackendRequest.store(backend, std::memory_order_release);
}

}  // namespace dispatch
}  // namespace enhanced
}  // namespace voodka
