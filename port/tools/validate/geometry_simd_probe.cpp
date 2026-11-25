#include "geometry_simd_probe.h"

#include "cpu_renderer.h"
#include "geometry_pipeline.h"
#include "vr_math_compat.h"

#include <emmintrin.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <numeric>
#include <vector>

#if !defined(_M_X64)
#error This benchmark targets the native Windows x64 renderer.
#endif

namespace {

namespace geometry = voodka::engine::render;

constexpr geometry::ProjectionParameters kProbeProjection{
    320, 200, 185.0, 185.0, 160.0, 100.0, 2961.0, 262144.0,
    {{1.0, 0.0, 160.0 / 185.0, 0.0},
     {-1.0, 0.0, 160.0 / 185.0, 0.0},
     {0.0, 1.0, 100.0 / 185.0, 0.0},
     {0.0, -1.0, 100.0 / 185.0, 0.0}}};

using voodka::geometry_probe::AoSoABlock8;
using voodka::geometry_probe::CoverageRow;
using voodka::geometry_probe::Vertex3i;

struct Face {
    uint16_t index[3];
};

struct MeshWorkload {
    uint32_t vertexCount = 0;
    std::vector<Vertex3i> input;
    std::vector<Vertex3i> output;
    std::vector<uint8_t> outcodes;
    std::vector<Face> faces;
};

struct Buffers {
    std::vector<int32_t> x;
    std::vector<int32_t> y;
    std::vector<int32_t> z;
    std::vector<AoSoABlock8> blocks;
};

enum class Layout { SoA, AoSoA };
enum class Backend { Scalar, SSE2, AVX2 };

volatile uint64_t g_sink = 0;
constexpr double kT95Df6 = 2.447;

int32_t signedFromBits(uint32_t bits) {
    const int64_t value = (bits & 0x80000000u)
        ? static_cast<int64_t>(bits) - 0x100000000ll
        : static_cast<int64_t>(bits);
    return static_cast<int32_t>(value);
}

int32_t productShift15(int32_t value, int32_t coefficient) {
    const uint32_t low = static_cast<uint32_t>(
        static_cast<int64_t>(value) * coefficient);
    const int64_t signedLow = (low & 0x80000000u)
        ? static_cast<int64_t>(low) - 0x100000000ll
        : static_cast<int64_t>(low);
    return static_cast<int32_t>(signedLow >> 15);
}

int32_t wrapSum3(int32_t a, int32_t b, int32_t c) {
    return signedFromBits(static_cast<uint32_t>(a) +
                          static_cast<uint32_t>(b) +
                          static_cast<uint32_t>(c));
}

Vertex3i transformOne(Vertex3i input, const int32_t* matrix) {
    const int32_t x = input.x;
    const int32_t y = input.y;
    const int32_t z = input.z;
    return {
        wrapSum3(productShift15(x, matrix[0]),
                 productShift15(y, matrix[4]),
                 productShift15(z, matrix[8])),
        wrapSum3(productShift15(x, matrix[1]),
                 productShift15(y, matrix[5]),
                 productShift15(z, matrix[9])),
        wrapSum3(productShift15(x, matrix[2]),
                 productShift15(y, matrix[6]),
                 productShift15(z, matrix[10])),
    };
}

__m128i mulLow32Sse2(__m128i a, __m128i b) {
    const __m128i evenWide = _mm_mul_epu32(a, b);
    const __m128i oddWide = _mm_mul_epu32(
        _mm_srli_si128(a, 4), _mm_srli_si128(b, 4));
    const __m128i evenLow = _mm_shuffle_epi32(
        evenWide, _MM_SHUFFLE(2, 0, 2, 0));
    const __m128i oddLow = _mm_shuffle_epi32(
        oddWide, _MM_SHUFFLE(2, 0, 2, 0));
    return _mm_unpacklo_epi32(evenLow, oddLow);
}

__m128i transformAxisSse2(__m128i x, __m128i y, __m128i z,
                          int32_t mx, int32_t my, int32_t mz) {
    const __m128i px = _mm_srai_epi32(
        mulLow32Sse2(x, _mm_set1_epi32(mx)), 15);
    const __m128i py = _mm_srai_epi32(
        mulLow32Sse2(y, _mm_set1_epi32(my)), 15);
    const __m128i pz = _mm_srai_epi32(
        mulLow32Sse2(z, _mm_set1_epi32(mz)), 15);
    return _mm_add_epi32(_mm_add_epi32(px, py), pz);
}

void transformSoAScalar(int32_t* x, int32_t* y, int32_t* z,
                        uint32_t count, const int32_t* matrix) {
    for (uint32_t i = 0; i < count; ++i) {
        const Vertex3i result = transformOne({x[i], y[i], z[i]}, matrix);
        x[i] = result.x;
        y[i] = result.y;
        z[i] = result.z;
    }
}

void transformSoASse2(int32_t* x, int32_t* y, int32_t* z,
                      uint32_t count, const int32_t* matrix) {
    uint32_t i = 0;
    for (; i + 4u <= count; i += 4u) {
        const __m128i vx = _mm_loadu_si128(
            reinterpret_cast<const __m128i*>(x + i));
        const __m128i vy = _mm_loadu_si128(
            reinterpret_cast<const __m128i*>(y + i));
        const __m128i vz = _mm_loadu_si128(
            reinterpret_cast<const __m128i*>(z + i));
        const __m128i rx = transformAxisSse2(
            vx, vy, vz, matrix[0], matrix[4], matrix[8]);
        const __m128i ry = transformAxisSse2(
            vx, vy, vz, matrix[1], matrix[5], matrix[9]);
        const __m128i rz = transformAxisSse2(
            vx, vy, vz, matrix[2], matrix[6], matrix[10]);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(x + i), rx);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(y + i), ry);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(z + i), rz);
    }
    for (; i < count; ++i) {
        const Vertex3i result = transformOne({x[i], y[i], z[i]}, matrix);
        x[i] = result.x;
        y[i] = result.y;
        z[i] = result.z;
    }
}

void transformAoSoAScalar(AoSoABlock8* blocks, uint32_t count,
                          const int32_t* matrix) {
    for (uint32_t i = 0; i < count; ++i) {
        AoSoABlock8& block = blocks[i / 8u];
        const uint32_t lane = i & 7u;
        const Vertex3i result = transformOne(
            {block.x[lane], block.y[lane], block.z[lane]}, matrix);
        block.x[lane] = result.x;
        block.y[lane] = result.y;
        block.z[lane] = result.z;
    }
}

void transformAoSoASse2(AoSoABlock8* blocks, uint32_t count,
                        const int32_t* matrix) {
    uint32_t i = 0;
    for (; i + 4u <= count; i += 4u) {
        AoSoABlock8& block = blocks[i / 8u];
        const uint32_t lane = i & 7u;
        const __m128i x = _mm_loadu_si128(
            reinterpret_cast<const __m128i*>(block.x + lane));
        const __m128i y = _mm_loadu_si128(
            reinterpret_cast<const __m128i*>(block.y + lane));
        const __m128i z = _mm_loadu_si128(
            reinterpret_cast<const __m128i*>(block.z + lane));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(block.x + lane),
            transformAxisSse2(x, y, z, matrix[0], matrix[4], matrix[8]));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(block.y + lane),
            transformAxisSse2(x, y, z, matrix[1], matrix[5], matrix[9]));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(block.z + lane),
            transformAxisSse2(x, y, z, matrix[2], matrix[6], matrix[10]));
    }
    for (; i < count; ++i) {
        AoSoABlock8& block = blocks[i / 8u];
        const uint32_t lane = i & 7u;
        const Vertex3i result = transformOne(
            {block.x[lane], block.y[lane], block.z[lane]}, matrix);
        block.x[lane] = result.x;
        block.y[lane] = result.y;
        block.z[lane] = result.z;
    }
}

__m128i compareCoverageSse2(__m128i value, bool includeZero) {
    const __m128i zero = _mm_setzero_si128();
    const __m128i high = _mm_shuffle_epi32(
        value, _MM_SHUFFLE(3, 3, 1, 1));
    const __m128i low = _mm_shuffle_epi32(
        value, _MM_SHUFFLE(2, 2, 0, 0));
    const __m128i highGreater = _mm_cmpgt_epi32(high, zero);
    const __m128i highEqual = _mm_cmpeq_epi32(high, zero);
    const __m128i sign = _mm_set1_epi32(static_cast<int32_t>(0x80000000u));
    const __m128i lowGreaterUnsigned = _mm_cmpgt_epi32(
        _mm_xor_si128(low, sign), sign);
    const __m128i positive = _mm_or_si128(
        highGreater, _mm_and_si128(highEqual, lowGreaterUnsigned));
    if (!includeZero) return positive;
    const __m128i equal32 = _mm_cmpeq_epi32(value, zero);
    const __m128i equal64 = _mm_and_si128(equal32,
        _mm_shuffle_epi32(equal32, _MM_SHUFFLE(2, 3, 0, 1)));
    return _mm_or_si128(positive, equal64);
}

uint32_t coverageMaskScalar(const CoverageRow& row) {
    uint32_t mask = 0;
    for (uint32_t x = 0; x < row.count; ++x) {
        bool covered = true;
        for (uint32_t edge = 0; edge < 3; ++edge) {
            const int64_t value = row.edge[edge] +
                static_cast<int64_t>(x) * row.stepX[edge];
            if (value < 0 || (value == 0 &&
                              !(row.topLeftMask & (1u << edge)))) {
                covered = false;
                break;
            }
        }
        if (covered) mask |= 1u << x;
    }
    return mask;
}

uint32_t coverageMaskSse2(const CoverageRow& row) {
    uint32_t mask = 0;
    __m128i edges[3];
    __m128i advances[3];
    for (uint32_t edge = 0; edge < 3; ++edge) {
        const int64_t step = row.stepX[edge];
        edges[edge] = _mm_set_epi64x(row.edge[edge] + step,
                                     row.edge[edge]);
        advances[edge] = _mm_set1_epi64x(2 * step);
    }
    for (uint32_t base = 0; base < row.count; base += 2u) {
        const uint32_t active = (std::min)(2u, row.count - base);
        __m128i covered = _mm_set1_epi64x(-1ll);
        for (uint32_t edge = 0; edge < 3; ++edge) {
            covered = _mm_and_si128(covered,
                compareCoverageSse2(edges[edge],
                    (row.topLeftMask & (1u << edge)) != 0));
        }
        alignas(16) uint64_t laneFlags[2];
        _mm_store_si128(reinterpret_cast<__m128i*>(laneFlags), covered);
        for (uint32_t lane = 0; lane < active; ++lane)
            if (laneFlags[lane] != 0) mask |= 1u << (base + lane);
        for (uint32_t edge = 0; edge < 3; ++edge)
            edges[edge] = _mm_add_epi64(edges[edge], advances[edge]);
    }
    return mask;
}

uint64_t hashMix(uint64_t hash, uint32_t value) {
    hash ^= value;
    return hash * 1099511628211ull;
}

Vertex3i soaVertex(const Buffers& buffers, uint32_t index);
Vertex3i aosoaVertex(const Buffers& buffers, uint32_t index);

uint64_t consumeFaces(const MeshWorkload& workload) {
    uint64_t hash = 1469598103934665603ull;
    for (uint8_t outcode : workload.outcodes) hash = hashMix(hash, outcode);
    for (const Face& face : workload.faces) {
        for (uint16_t index : face.index) {
            const Vertex3i& vertex = workload.output[index];
            hash = hashMix(hash, static_cast<uint32_t>(vertex.x));
            hash = hashMix(hash, static_cast<uint32_t>(vertex.y));
            hash = hashMix(hash, static_cast<uint32_t>(vertex.z));
            hash = hashMix(hash, workload.outcodes[index]);
        }
    }
    return hash;
}

uint64_t consumeFacesCandidate(const MeshWorkload& workload,
                               const Buffers& buffers, Layout layout) {
    uint64_t hash = 1469598103934665603ull;
    for (uint8_t outcodeValue : workload.outcodes)
        hash = hashMix(hash, outcodeValue);
    for (const Face& face : workload.faces) {
        for (uint16_t index : face.index) {
            const Vertex3i vertex = layout == Layout::SoA
                ? soaVertex(buffers, index) : aosoaVertex(buffers, index);
            hash = hashMix(hash, static_cast<uint32_t>(vertex.x));
            hash = hashMix(hash, static_cast<uint32_t>(vertex.y));
            hash = hashMix(hash, static_cast<uint32_t>(vertex.z));
            hash = hashMix(hash, workload.outcodes[index]);
        }
    }
    return hash;
}

uint8_t outcode(int32_t x, int32_t y, int32_t z) {
    const geometry::ClipVertex vertex{
        static_cast<double>(x), static_cast<double>(y),
        static_cast<double>(z)};
    return static_cast<uint8_t>(
        geometry::clipOutcode(vertex, kProbeProjection));
}

uint64_t runProductionScalar(MeshWorkload& workload) {
    std::copy(workload.input.begin(), workload.input.end(),
              workload.output.begin());
    vk_transform_scalar(reinterpret_cast<int32_t*>(workload.output.data()),
                        static_cast<int32_t>(workload.vertexCount));
    for (uint32_t i = 0; i < workload.vertexCount; ++i) {
        const Vertex3i& vertex = workload.output[i];
        workload.outcodes[i] = outcode(vertex.x, vertex.y, vertex.z);
    }
    return consumeFaces(workload);
}

void packSoA(const MeshWorkload& workload, Buffers& buffers) {
    for (uint32_t i = 0; i < workload.vertexCount; ++i) {
        buffers.x[i] = workload.input[i].x;
        buffers.y[i] = workload.input[i].y;
        buffers.z[i] = workload.input[i].z;
    }
}

void packAoSoA(const MeshWorkload& workload, Buffers& buffers) {
    for (uint32_t i = 0; i < workload.vertexCount; ++i) {
        AoSoABlock8& block = buffers.blocks[i / 8u];
        const uint32_t lane = i & 7u;
        block.x[lane] = workload.input[i].x;
        block.y[lane] = workload.input[i].y;
        block.z[lane] = workload.input[i].z;
    }
}

Vertex3i soaVertex(const Buffers& buffers, uint32_t index) {
    return {buffers.x[index], buffers.y[index], buffers.z[index]};
}

Vertex3i aosoaVertex(const Buffers& buffers, uint32_t index) {
    const AoSoABlock8& block = buffers.blocks[index / 8u];
    const uint32_t lane = index & 7u;
    return {block.x[lane], block.y[lane], block.z[lane]};
}

uint64_t runCandidate(MeshWorkload& workload, Buffers& buffers,
                      Layout layout, Backend backend,
                      const int32_t* matrix) {
    if (layout == Layout::SoA) {
        packSoA(workload, buffers);
        if (backend == Backend::Scalar)
            transformSoAScalar(buffers.x.data(), buffers.y.data(),
                               buffers.z.data(), workload.vertexCount, matrix);
        else if (backend == Backend::SSE2)
            transformSoASse2(buffers.x.data(), buffers.y.data(),
                             buffers.z.data(), workload.vertexCount, matrix);
        else
            voodka::geometry_probe::transformSoAAvx2(
                buffers.x.data(), buffers.y.data(), buffers.z.data(),
                workload.vertexCount, matrix);
    } else {
        packAoSoA(workload, buffers);
        if (backend == Backend::Scalar)
            transformAoSoAScalar(buffers.blocks.data(), workload.vertexCount,
                                 matrix);
        else if (backend == Backend::SSE2)
            transformAoSoASse2(buffers.blocks.data(), workload.vertexCount,
                               matrix);
        else
            voodka::geometry_probe::transformAoSoAAvx2(
                buffers.blocks.data(), workload.vertexCount, matrix);
    }

    for (uint32_t i = 0; i < workload.vertexCount; ++i) {
        const Vertex3i vertex = layout == Layout::SoA
            ? soaVertex(buffers, i) : aosoaVertex(buffers, i);
        workload.outcodes[i] = outcode(vertex.x, vertex.y, vertex.z);
    }
    return consumeFacesCandidate(workload, buffers, layout);
}

uint32_t nextRandom(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return state;
}

MeshWorkload makeWorkload(uint32_t vertexCount, uint32_t faceCount,
                          uint32_t seed) {
    MeshWorkload result;
    result.vertexCount = vertexCount;
    result.input.resize(vertexCount);
    result.output.resize(vertexCount);
    result.outcodes.resize(vertexCount);
    result.faces.resize(faceCount);
    uint32_t state = seed;
    for (Vertex3i& vertex : result.input) {
        const auto component = [&]() {
            return static_cast<int32_t>(nextRandom(state) % 400001u) - 200000;
        };
        vertex = {component(), component(), component()};
    }
    for (Face& face : result.faces) {
        for (uint16_t& index : face.index)
            index = static_cast<uint16_t>(nextRandom(state) % vertexCount);
    }
    return result;
}

bool equalCandidate(const char* label, MeshWorkload& workload,
                    Buffers& buffers, Layout layout, Backend backend,
                    const int32_t* matrix, uint64_t referenceHash) {
    const uint64_t actualHash = runCandidate(
        workload, buffers, layout, backend, matrix);
    if (actualHash == referenceHash) return true;
    std::fprintf(stderr,
        "geometry SIMD mismatch backend=%s layout=%s n=%u expected=%016llx actual=%016llx\n",
        label, layout == Layout::SoA ? "SoA" : "AoSoA",
        workload.vertexCount,
        static_cast<unsigned long long>(referenceHash),
        static_cast<unsigned long long>(actualHash));
    return false;
}

void coverageBatchScalar(const CoverageRow* rows, uint32_t rowCount,
                         uint32_t* masks) {
    for (uint32_t i = 0; i < rowCount; ++i)
        masks[i] = coverageMaskScalar(rows[i]);
}

void coverageBatchSse2(const CoverageRow* rows, uint32_t rowCount,
                       uint32_t* masks) {
    for (uint32_t i = 0; i < rowCount; ++i)
        masks[i] = coverageMaskSse2(rows[i]);
}

std::vector<CoverageRow> makeCoverageRows(uint32_t width,
                                          uint32_t count,
                                          uint32_t seed) {
    std::vector<CoverageRow> rows;
    rows.reserve(count);
    uint32_t state = seed;
    using geometry::ScreenVertex;
    using geometry::TriangleRasterSetup;
    for (uint32_t i = 0; i < count; ++i) {
        ScreenVertex vertices[3]{};
        for (ScreenVertex& vertex : vertices) {
            vertex.x = (static_cast<int32_t>(nextRandom(state) % 360u) - 20) * 256;
            vertex.y = (static_cast<int32_t>(nextRandom(state) % 240u) - 20) * 256;
        }
        int64_t area = geometry::edgeFunction(
            vertices[0], vertices[1], vertices[2].x, vertices[2].y);
        if (area < 0) {
            std::swap(vertices[1], vertices[2]);
            area = -area;
        }
        if (area == 0) {
            vertices[2].x += 256;
            area = geometry::edgeFunction(
                vertices[0], vertices[1], vertices[2].x, vertices[2].y);
            if (area < 0) {
                std::swap(vertices[1], vertices[2]);
                area = -area;
            }
            if (area == 0) continue;
        }
        TriangleRasterSetup setup{};
        geometry::initializeTriangleRasterSetup(
            setup, vertices, area, false, 256, 256);
        const uint32_t x = nextRandom(state) % (320u - width + 1u);
        const uint32_t y = nextRandom(state) % 200u;
        CoverageRow row{};
        row.count = width;
        row.topLeftMask = setup.topLeftMask;
        for (uint32_t edge = 0; edge < 3; ++edge) {
            row.edge[edge] =
                geometry::preparedEdgeAtFixedPoint(
                    vertices, setup, edge,
                    static_cast<int64_t>(x) * 256 + 128,
                    static_cast<int64_t>(y) * 256 + 128);
            row.stepX[edge] = setup.edgeStepX[edge];
        }
        rows.push_back(row);
    }
    return rows;
}

template <typename Fn>
double measureNs(Fn&& fn) {
    const auto begin = std::chrono::steady_clock::now();
    const uint64_t value = fn();
    const auto end = std::chrono::steady_clock::now();
    g_sink = g_sink + value;
    return std::chrono::duration<double, std::nano>(end - begin).count();
}

template <size_t N>
double median(std::array<double, N> values) {
    std::sort(values.begin(), values.end());
    return values[N / 2];
}

template <size_t N>
void summarizeChanges(const char* name, const std::array<double, N>& changes,
                      const char* suffix) {
    const double mean = std::accumulate(changes.begin(), changes.end(), 0.0) /
                        static_cast<double>(N);
    double sumSquares = 0.0;
    for (double value : changes) sumSquares += (value - mean) * (value - mean);
    const double standardDeviation = std::sqrt(
        sumSquares / static_cast<double>(N - 1));
    const double halfWidth = kT95Df6 * standardDeviation /
                             std::sqrt(static_cast<double>(N));
    std::printf("%s paired median=%+.2f%%%s 95%% CI=[%+.2f%%, %+.2f%%]\n",
                name, median(changes), suffix, mean - halfWidth,
                mean + halfWidth);
}

template <typename Fn>
std::array<double, 7> pairedCoverageBatch(
    const std::vector<CoverageRow>& rows, uint32_t repetitions, Fn&& simd) {
    std::array<double, 7> pairedSpeedup{};
    std::vector<uint32_t> masks(rows.size());
    const auto run = [&](auto&& function) {
        return measureNs([&]() {
            uint64_t checksum = 0;
            for (uint32_t rep = 0; rep < repetitions; ++rep) {
                function(rows.data(), static_cast<uint32_t>(rows.size()),
                         masks.data());
                for (uint32_t mask : masks) checksum += mask;
            }
            return checksum;
        });
    };
    for (size_t sample = 0; sample < pairedSpeedup.size(); ++sample) {
        double scalarNs;
        double simdNs;
        if ((sample & 1u) == 0) {
            scalarNs = run(coverageBatchScalar);
            simdNs = run(simd);
        } else {
            simdNs = run(simd);
            scalarNs = run(coverageBatchScalar);
        }
        pairedSpeedup[sample] = scalarNs / simdNs;
    }
    return pairedSpeedup;
}

bool testCoverageCandidates(bool avx2Available, bool runBench) {
    for (const uint32_t width : {8u, 16u, 32u}) {
        std::vector<CoverageRow> rows = makeCoverageRows(
            width, 1024, 0x71b2e39du + width);
        CoverageRow boundary{};
        boundary.count = width;
        boundary.edge[0] = 0;
        boundary.edge[1] = -1;
        boundary.edge[2] = 1;
        boundary.stepX[0] = 0;
        boundary.stepX[1] = 1;
        boundary.stepX[2] = -1;
        boundary.topLeftMask = 0x01;
        rows.push_back(boundary);
        boundary.edge[0] = (1ll << 40) - 1;
        boundary.stepX[0] = -1;
        boundary.edge[1] = -((1ll << 40) - 1);
        boundary.stepX[1] = 1;
        boundary.edge[2] = 0;
        boundary.stepX[2] = 0;
        boundary.topLeftMask = 0x06;
        rows.push_back(boundary);
        std::vector<uint32_t> expected(rows.size());
        for (size_t i = 0; i < rows.size(); ++i)
            expected[i] = coverageMaskScalar(rows[i]);
        for (size_t i = 0; i < rows.size(); ++i) {
            if (coverageMaskSse2(rows[i]) != expected[i] ||
                (avx2Available &&
                 voodka::geometry_probe::coverageMaskAvx2(rows[i]) !=
                     expected[i])) {
                std::fprintf(stderr,
                    "coverage SIMD mismatch width=%u case=%zu scalar=%08x\n",
                    width, i, expected[i]);
                return false;
            }
        }
        std::vector<uint32_t> candidateMasks(rows.size());
        coverageBatchSse2(rows.data(), static_cast<uint32_t>(rows.size()),
                          candidateMasks.data());
        if (candidateMasks != expected) return false;
        if (avx2Available) {
            voodka::geometry_probe::coverageMasksAvx2(
                rows.data(), static_cast<uint32_t>(rows.size()),
                candidateMasks.data());
            if (candidateMasks != expected) return false;
        }
        if (!runBench) continue;
        const uint32_t repetitions = (std::max)(1u, 1048576u /
                                                     (width * static_cast<uint32_t>(rows.size())));
        const auto sse2 = pairedCoverageBatch(rows, repetitions,
                                               coverageBatchSse2);
        std::array<double, 7> sse2Changes{};
        for (size_t i = 0; i < sse2.size(); ++i)
            sse2Changes[i] = 100.0 * (sse2[i] - 1.0);
        char name[64]{};
        std::snprintf(name, sizeof(name), "coverage width=%u SSE2", width);
        summarizeChanges(name, sse2Changes, "");
        if (avx2Available) {
            const auto avx2 = pairedCoverageBatch(rows, repetitions,
                voodka::geometry_probe::coverageMasksAvx2);
            std::array<double, 7> avx2Changes{};
            for (size_t i = 0; i < avx2.size(); ++i)
                avx2Changes[i] = 100.0 * (avx2[i] - 1.0);
            std::snprintf(name, sizeof(name), "coverage width=%u AVX2", width);
            summarizeChanges(name, avx2Changes, "");
        }
    }
    return true;
}

struct PipelineSamples {
    std::array<double, 7> baseline{};
    std::array<double, 7> candidate{};
};

void printPipelineResult(const MeshWorkload& workload, const char* name,
                         const PipelineSamples& samples,
                         uint32_t repetitions) {
    const double base = median(samples.baseline);
    const double candidate = median(samples.candidate);
    std::array<double, 7> changes{};
    for (size_t i = 0; i < changes.size(); ++i)
        changes[i] = 100.0 *
            (samples.candidate[i] / samples.baseline[i] - 1.0);
    std::printf("pipeline n=%3u faces=%3zu %-13s scalar=%8.3f candidate=%8.3f ns/vertex ",
        workload.vertexCount, workload.faces.size(), name,
        base / (repetitions * workload.vertexCount),
        candidate / (repetitions * workload.vertexCount));
    summarizeChanges("candidate", changes, "");
}

bool runPipelineCase(uint32_t vertexCount, uint32_t faceCount,
                     uint32_t seed, const int32_t* matrix,
                     bool avx2Available, bool runBench) {
    MeshWorkload workload = makeWorkload(vertexCount, faceCount, seed);
    Buffers buffers;
    buffers.x.resize(vertexCount);
    buffers.y.resize(vertexCount);
    buffers.z.resize(vertexCount);
    buffers.blocks.resize((vertexCount + 7u) / 8u);

    const uint64_t reference = runProductionScalar(workload);
    const std::vector<Vertex3i> expectedVertices = workload.output;
    const std::vector<uint8_t> expectedOutcodes = workload.outcodes;
    const auto verify = [&](Layout layout, Backend backend, const char* name) {
        const uint64_t hash = runCandidate(
            workload, buffers, layout, backend, matrix);
        bool verticesMatch = true;
        for (uint32_t i = 0; i < workload.vertexCount; ++i) {
            const Vertex3i actual = layout == Layout::SoA
                ? soaVertex(buffers, i) : aosoaVertex(buffers, i);
            if (!(actual == expectedVertices[i])) {
                verticesMatch = false;
                break;
            }
        }
        if (hash != reference || !verticesMatch ||
            workload.outcodes != expectedOutcodes) {
            std::fprintf(stderr,
                "geometry SIMD exactness failure n=%u %s %s\n",
                vertexCount, layout == Layout::SoA ? "SoA" : "AoSoA", name);
            return false;
        }
        return true;
    };
    if (!verify(Layout::SoA, Backend::Scalar, "scalar") ||
        !verify(Layout::SoA, Backend::SSE2, "SSE2") ||
        !verify(Layout::AoSoA, Backend::Scalar, "scalar") ||
        !verify(Layout::AoSoA, Backend::SSE2, "SSE2"))
        return false;
    if (avx2Available &&
        (!verify(Layout::SoA, Backend::AVX2, "AVX2") ||
         !verify(Layout::AoSoA, Backend::AVX2, "AVX2")))
        return false;

    if (!runBench) return true;
    const uint32_t repetitions = (std::max)(32u, 1048576u / vertexCount);
    const auto run = [&](Layout layout, Backend backend, const char* name) {
        PipelineSamples samples;
        for (size_t sample = 0; sample < samples.baseline.size(); ++sample) {
            auto baseline = [&]() {
                return measureNs([&]() {
                    uint64_t checksum = 0;
                    for (uint32_t rep = 0; rep < repetitions; ++rep)
                        checksum += runProductionScalar(workload);
                    return checksum;
                });
            };
            auto candidate = [&]() {
                return measureNs([&]() {
                    uint64_t checksum = 0;
                    for (uint32_t rep = 0; rep < repetitions; ++rep)
                        checksum += runCandidate(
                            workload, buffers, layout, backend, matrix);
                    return checksum;
                });
            };
            if ((sample & 1u) == 0) {
                samples.baseline[sample] = baseline();
                samples.candidate[sample] = candidate();
            } else {
                samples.candidate[sample] = candidate();
                samples.baseline[sample] = baseline();
            }
        }
        printPipelineResult(workload, name, samples, repetitions);
    };
    run(Layout::SoA, Backend::Scalar, "SoA scalar");
    run(Layout::SoA, Backend::SSE2, "SoA SSE2");
    run(Layout::AoSoA, Backend::Scalar, "AoSoA scalar");
    run(Layout::AoSoA, Backend::SSE2, "AoSoA SSE2");
    if (avx2Available) {
        run(Layout::SoA, Backend::AVX2, "SoA AVX2");
        run(Layout::AoSoA, Backend::AVX2, "AoSoA AVX2");
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    const bool runBench = argc == 2 && std::strcmp(argv[1], "--bench") == 0;
    if (argc > 2 || (argc == 2 && !runBench)) {
        std::fprintf(stderr, "usage: geometry_simd_probe [--bench]\n");
        return 2;
    }

    vk_make_camera_matrix(121, 371, 818);
    const int avx2Status = vk_simd_init(VK_CPU_RENDERER_AVX2);
    const bool avx2Available = avx2Status == 1;
    std::puts(avx2Available
        ? "AVX2 candidate enabled after CPUID and OS YMM-state validation"
        : "AVX2 unavailable; scalar and SSE2 candidates remain enabled");
    if (!runPipelineCase(4, 2, 0x10u, cam_matrix,
                        avx2Available, runBench) ||
        !runPipelineCase(128, 256, 0x20u, cam_matrix,
                         avx2Available, runBench) ||
        !runPipelineCase(346, 688, 0x30u, cam_matrix,
                         avx2Available, runBench) ||
        !runPipelineCase(347, 688, 0x40u, cam_matrix,
                         avx2Available, false))
        return 1;
    std::puts("SoA/AoSoA transform, exact clip outcodes, and face-indexed SoA downstream hashes match production scalar");
    if (!testCoverageCandidates(avx2Available, runBench)) return 1;
    if (runBench)
        std::printf("benchmark sink=%016llx\n",
                    static_cast<unsigned long long>(g_sink));
    return 0;
}
