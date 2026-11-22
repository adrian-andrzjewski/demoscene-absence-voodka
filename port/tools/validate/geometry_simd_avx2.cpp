#include "geometry_simd_probe.h"

#include <immintrin.h>

#include <algorithm>

namespace voodka::geometry_probe {
namespace {

inline __m256i transformAxis(__m256i x, __m256i y, __m256i z,
                             int32_t mx, int32_t my, int32_t mz) {
    const __m256i px = _mm256_srai_epi32(
        _mm256_mullo_epi32(x, _mm256_set1_epi32(mx)), 15);
    const __m256i py = _mm256_srai_epi32(
        _mm256_mullo_epi32(y, _mm256_set1_epi32(my)), 15);
    const __m256i pz = _mm256_srai_epi32(
        _mm256_mullo_epi32(z, _mm256_set1_epi32(mz)), 15);
    return _mm256_add_epi32(_mm256_add_epi32(px, py), pz);
}

void transformOne(Vertex3i& vertex, const int32_t* matrix) {
    const int32_t x = vertex.x;
    const int32_t y = vertex.y;
    const int32_t z = vertex.z;
    const auto productShift = [](int32_t value, int32_t coefficient) {
        const uint32_t low = static_cast<uint32_t>(
            static_cast<int64_t>(value) * coefficient);
        const int64_t signedLow = (low & 0x80000000u)
            ? static_cast<int64_t>(low) - 0x100000000ll
            : static_cast<int64_t>(low);
        return static_cast<int32_t>(signedLow >> 15);
    };
    const auto wrapSum = [](int32_t a, int32_t b, int32_t c) {
        const uint32_t sum = static_cast<uint32_t>(a) +
                             static_cast<uint32_t>(b) +
                             static_cast<uint32_t>(c);
        return (sum & 0x80000000u)
            ? static_cast<int32_t>(static_cast<int64_t>(sum) - 0x100000000ll)
            : static_cast<int32_t>(sum);
    };
    vertex.x = wrapSum(productShift(x, matrix[0]),
                       productShift(y, matrix[4]),
                       productShift(z, matrix[8]));
    vertex.y = wrapSum(productShift(x, matrix[1]),
                       productShift(y, matrix[5]),
                       productShift(z, matrix[9]));
    vertex.z = wrapSum(productShift(x, matrix[2]),
                       productShift(y, matrix[6]),
                       productShift(z, matrix[10]));
}

}  // namespace

void transformSoAAvx2(int32_t* x, int32_t* y, int32_t* z,
                      uint32_t count, const int32_t* matrix) {
    uint32_t index = 0;
    for (; index + 8u <= count; index += 8u) {
        const __m256i vx = _mm256_loadu_si256(
            reinterpret_cast<const __m256i*>(x + index));
        const __m256i vy = _mm256_loadu_si256(
            reinterpret_cast<const __m256i*>(y + index));
        const __m256i vz = _mm256_loadu_si256(
            reinterpret_cast<const __m256i*>(z + index));
        const __m256i rx = transformAxis(
            vx, vy, vz, matrix[0], matrix[4], matrix[8]);
        const __m256i ry = transformAxis(
            vx, vy, vz, matrix[1], matrix[5], matrix[9]);
        const __m256i rz = transformAxis(
            vx, vy, vz, matrix[2], matrix[6], matrix[10]);
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(x + index), rx);
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(y + index), ry);
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(z + index), rz);
    }
    for (; index < count; ++index) {
        Vertex3i vertex{x[index], y[index], z[index]};
        transformOne(vertex, matrix);
        x[index] = vertex.x;
        y[index] = vertex.y;
        z[index] = vertex.z;
    }
    _mm256_zeroupper();
}

void transformAoSoAAvx2(AoSoABlock8* blocks, uint32_t count,
                        const int32_t* matrix) {
    uint32_t index = 0;
    while (index + 8u <= count) {
        AoSoABlock8& block = blocks[index / 8u];
        const __m256i x = _mm256_load_si256(
            reinterpret_cast<const __m256i*>(block.x));
        const __m256i y = _mm256_load_si256(
            reinterpret_cast<const __m256i*>(block.y));
        const __m256i z = _mm256_load_si256(
            reinterpret_cast<const __m256i*>(block.z));
        _mm256_store_si256(reinterpret_cast<__m256i*>(block.x),
            transformAxis(x, y, z, matrix[0], matrix[4], matrix[8]));
        _mm256_store_si256(reinterpret_cast<__m256i*>(block.y),
            transformAxis(x, y, z, matrix[1], matrix[5], matrix[9]));
        _mm256_store_si256(reinterpret_cast<__m256i*>(block.z),
            transformAxis(x, y, z, matrix[2], matrix[6], matrix[10]));
        index += 8u;
    }
    for (; index < count; ++index) {
        AoSoABlock8& block = blocks[index / 8u];
        const uint32_t lane = index & 7u;
        Vertex3i vertex{block.x[lane], block.y[lane], block.z[lane]};
        transformOne(vertex, matrix);
        block.x[lane] = vertex.x;
        block.y[lane] = vertex.y;
        block.z[lane] = vertex.z;
    }
    _mm256_zeroupper();
}

static uint32_t coverageMaskAvx2Impl(const CoverageRow& row) {
    uint32_t mask = 0;
    __m256i edges[3];
    __m256i advances[3];
    __m256i topLeft[3];
    for (uint32_t edge = 0; edge < 3; ++edge) {
        const int64_t step = row.stepX[edge];
        edges[edge] = _mm256_set_epi64x(
            row.edge[edge] + 3 * step,
            row.edge[edge] + 2 * step,
            row.edge[edge] + step, row.edge[edge]);
        advances[edge] = _mm256_set1_epi64x(4 * step);
        const int64_t includeZero =
            (row.topLeftMask & (1u << edge)) ? -1ll : 0ll;
        topLeft[edge] = _mm256_set1_epi64x(includeZero);
    }
    for (uint32_t base = 0; base < row.count; base += 4u) {
        const uint32_t active = (std::min)(4u, row.count - base);
        __m256i covered = _mm256_set1_epi64x(-1ll);
        for (uint32_t edge = 0; edge < 3; ++edge) {
            const __m256i greater = _mm256_cmpgt_epi64(
                edges[edge], _mm256_setzero_si256());
            const __m256i equal = _mm256_cmpeq_epi64(
                edges[edge], _mm256_setzero_si256());
            covered = _mm256_and_si256(covered,
                _mm256_or_si256(greater,
                    _mm256_and_si256(equal, topLeft[edge])));
        }
        alignas(32) uint64_t laneFlags[4];
        _mm256_store_si256(reinterpret_cast<__m256i*>(laneFlags), covered);
        for (uint32_t lane = 0; lane < active; ++lane)
            if (laneFlags[lane] != 0)
                mask |= 1u << (base + lane);
        for (uint32_t edge = 0; edge < 3; ++edge)
            edges[edge] = _mm256_add_epi64(edges[edge], advances[edge]);
    }
    return mask;
}

uint32_t coverageMaskAvx2(const CoverageRow& row) {
    const uint32_t mask = coverageMaskAvx2Impl(row);
    _mm256_zeroupper();
    return mask;
}

void coverageMasksAvx2(const CoverageRow* rows, uint32_t rowCount,
                       uint32_t* masks) {
    if (!rows || !masks) return;
    for (uint32_t i = 0; i < rowCount; ++i)
        masks[i] = coverageMaskAvx2Impl(rows[i]);
    _mm256_zeroupper();
}

}  // namespace voodka::geometry_probe
