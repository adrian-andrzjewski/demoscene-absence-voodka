// Controlled QPC benchmark for the optional tiled renderer. This is a manual
// Release tool; timing results are host-specific and do not gate CTest.
#include "enhanced_renderer.h"

#include <Windows.h>
#include <intrin.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr uint32_t kWidth = VK_RENDER_WIDTH;
constexpr uint32_t kHeight = VK_RENDER_HEIGHT;
constexpr uint32_t kDepthOffset = 185u * 16u;
constexpr uint32_t kTriangleCount = 128;
constexpr uint32_t kPairs = 9;
constexpr uint32_t kWarmupFrames = 4;
constexpr uint32_t kBatchMilliseconds = 75;
constexpr int64_t kFixedSeed = 0x564f4f444b41ll;

std::array<uint8_t, 768> g_palette{};
LARGE_INTEGER g_qpcFrequency{};

struct TriangleJob {
    VoodkaEnhancedTriangleInput input{};
    VoodkaRenderTriangle exact{};
    VoodkaRenderMaterial material{};
};

struct Workload {
    std::string name;
    std::vector<uint8_t> texture;
    std::vector<TriangleJob> triangles;
};

struct Surface {
    Surface() : initial(static_cast<size_t>(kWidth) * kHeight),
                pixels(initial.size()),
                worker(std::make_unique<VoodkaRenderWorkerContext>()) {
        for (uint32_t y = 0; y < kHeight; ++y) {
            for (uint32_t x = 0; x < kWidth; ++x) {
                initial[static_cast<size_t>(y) * kWidth + x] =
                    static_cast<uint8_t>((x * 13u + y * 29u + (x ^ y)) & 0xffu);
            }
        }
        frame.backbuffer = static_cast<uint64_t>(
            reinterpret_cast<uintptr_t>(pixels.data()));
        frame.palette = static_cast<uint64_t>(
            reinterpret_cast<uintptr_t>(g_palette.data()));
        frame.width = kWidth;
        frame.height = kHeight;
        frame.pitch = kWidth;
        worker->frame = &frame;
        worker->scratch_bytes = VK_RENDER_WORKER_SCRATCH_BYTES;
        reset();
    }

    void reset() {
        std::copy(initial.begin(), initial.end(), pixels.begin());
    }

    std::vector<uint8_t> initial;
    std::vector<uint8_t> pixels;
    VoodkaRenderFrameContext frame{};
    std::unique_ptr<VoodkaRenderWorkerContext> worker;
};

struct BatchResult {
    double nanosecondsPerFrame = 0.0;
    double configureMilliseconds = 0.0;
    uint32_t effectiveWorkers = 0;
    uint32_t frames = 0;
    uint64_t checksum = 0;
    VoodkaEnhancedRendererStats stats{};
};

class FixedRandom {
public:
    explicit FixedRandom(uint32_t seed) : state_(seed) {}

    uint32_t next() {
        state_ = state_ * 1664525u + 1013904223u;
        return state_;
    }

    uint32_t between(uint32_t minimum, uint32_t maximum) {
        return minimum + next() % (maximum - minimum + 1);
    }

private:
    uint32_t state_;
};

void makePalette() {
    for (uint32_t i = 0; i < 256; ++i) {
        g_palette[i * 3 + 0] = static_cast<uint8_t>(((i >> 5) & 7u) * 255u / 7u);
        g_palette[i * 3 + 1] = static_cast<uint8_t>(((i >> 2) & 7u) * 255u / 7u);
        g_palette[i * 3 + 2] = static_cast<uint8_t>((i & 3u) * 85u);
    }
}

uint32_t packUv(uint32_t u, uint32_t v) {
    const uint32_t uFixed = (u & 0xffu) << 8;
    const uint32_t vFixed = (v & 0xffu) << 8;
    return uFixed | (vFixed << 16);
}

VoodkaEnhancedVertexInput makeVertex(int32_t screenX, int32_t screenY,
                                     int32_t depth, uint32_t u, uint32_t v) {
    const int32_t cameraX = static_cast<int32_t>(std::lround(
        (screenX - 160.0) * depth / 185.0));
    const int32_t cameraY = static_cast<int32_t>(std::lround(
        (screenY - 100.0) * depth / 185.0));
    return {cameraX, cameraY, depth - static_cast<int32_t>(kDepthOffset),
            packUv(u, v)};
}

Workload makeWorkload() {
    Workload workload;
    workload.name = "mixed-128";
    workload.texture.resize(256u * 256u);
    for (uint32_t y = 0; y < 256; ++y) {
        for (uint32_t x = 0; x < 256; ++x) {
            workload.texture[y * 256u + x] =
                static_cast<uint8_t>((x * 13u + y * 29u + (x ^ y)) & 0xffu);
        }
    }

    FixedRandom random(static_cast<uint32_t>(kFixedSeed));
    workload.triangles.reserve(kTriangleCount);
    for (uint32_t i = 0; i < kTriangleCount; ++i) {
        const int32_t centerX = static_cast<int32_t>(random.between(8, 312));
        const int32_t centerY = static_cast<int32_t>(random.between(8, 192));
        const bool large = (i % 4u) == 0;
        const int32_t radiusX = static_cast<int32_t>(
            random.between(large ? 28u : 5u, large ? 76u : 22u));
        const int32_t radiusY = static_cast<int32_t>(
            random.between(large ? 18u : 4u, large ? 52u : 16u));
        const int32_t depth = static_cast<int32_t>(random.between(3400, 16000));
        const uint32_t u = random.between(0, 255);
        const uint32_t v = random.between(0, 255);

        TriangleJob job{};
        job.input.vertex[0] = makeVertex(centerX - radiusX,
                                         centerY - radiusY / 2,
                                         depth, u, v);
        job.input.vertex[1] = makeVertex(centerX + radiusX,
                                         centerY - radiusY,
                                         depth, u + 93u, v + 31u);
        job.input.vertex[2] = makeVertex(centerX,
                                         centerY + radiusY,
                                         depth, u + 47u, v + 157u);
        job.exact.flags = 1;
        job.material.texture0 = workload.texture.data();
        workload.triangles.push_back(job);
    }
    return workload;
}

uint64_t checksum(const std::vector<uint8_t>& bytes) {
    uint64_t hash = 1469598103934665603ull;
    for (uint8_t byte : bytes) {
        hash ^= byte;
        hash *= 1099511628211ull;
    }
    return hash;
}

bool renderFrame(Surface& surface, const Workload& workload) {
    if (!vk_enhanced_begin_frame(&surface.frame, surface.worker.get()))
        return false;
    for (const TriangleJob& job : workload.triangles) {
        vk_enhanced_submit_triangle(surface.worker.get(), &job.exact,
                                    &job.material, &job.input);
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    return true;
}

bool configure(uint32_t scale, uint32_t workers, double& setupMilliseconds,
               uint32_t& effectiveWorkers) {
    const VoodkaEnhancedRendererOptions options{
        VK_ENHANCED_RENDERER_TILED,
        scale,
        1,
        VK_ENHANCED_FILTER_BILINEAR,
        workers,
    };
    LARGE_INTEGER start{}, stop{};
    QueryPerformanceCounter(&start);
    if (!vk_enhanced_configure(&options)) return false;
    QueryPerformanceCounter(&stop);
    setupMilliseconds = static_cast<double>(stop.QuadPart - start.QuadPart) *
                        1000.0 / static_cast<double>(g_qpcFrequency.QuadPart);
    effectiveWorkers = vk_enhanced_active_workers();
    return effectiveWorkers >= 1 && effectiveWorkers <= VK_ENHANCED_MAX_WORKERS;
}

bool measureBatch(const Workload& workload, uint32_t scale, uint32_t workers,
                  Surface& surface, BatchResult& result) {
    if (!configure(scale, workers, result.configureMilliseconds,
                   result.effectiveWorkers))
        return false;
    for (uint32_t i = 0; i < kWarmupFrames; ++i) {
        surface.reset();
        if (!renderFrame(surface, workload)) return false;
    }

    const int64_t targetTicks = static_cast<int64_t>(g_qpcFrequency.QuadPart) *
                                kBatchMilliseconds / 1000;
    int64_t elapsedTicks = 0;
    int64_t totalFrameTicks = 0;
    do {
        surface.reset();
        LARGE_INTEGER start{}, stop{};
        QueryPerformanceCounter(&start);
        if (!renderFrame(surface, workload)) return false;
        QueryPerformanceCounter(&stop);
        const int64_t frameTicks = stop.QuadPart - start.QuadPart;
        elapsedTicks += frameTicks;
        totalFrameTicks += frameTicks;
        ++result.frames;
    } while (elapsedTicks < targetTicks || result.frames < 3);

    result.nanosecondsPerFrame =
        static_cast<double>(totalFrameTicks) * 1.0e9 /
        static_cast<double>(g_qpcFrequency.QuadPart) / result.frames;
    result.checksum = checksum(surface.pixels);
    // Collect counters on one unmeasured pass. Diagnostic accounting is
    // opt-in and therefore does not contaminate the reported render timings.
    vk_enhanced_set_stats_enabled(1);
    surface.reset();
    const bool statsFrameRendered = renderFrame(surface, workload);
    const bool statsAvailable = statsFrameRendered &&
        vk_enhanced_get_last_stats(&result.stats) != 0;
    vk_enhanced_set_stats_enabled(0);
    if (!statsAvailable) return false;
    return true;
}

bool sameRenderCounts(const VoodkaEnhancedRendererStats& a,
                      const VoodkaEnhancedRendererStats& b) {
    return a.primitive_count == b.primitive_count &&
           a.tile_count == b.tile_count &&
           a.covered_samples == b.covered_samples &&
           a.shaded_samples == b.shaded_samples &&
           a.nearest_samples == b.nearest_samples &&
           a.bilinear_samples == b.bilinear_samples &&
           a.indexed_texel_reads == b.indexed_texel_reads &&
           a.fallback == b.fallback;
}

double median(std::vector<double> values) {
    if (values.empty()) return 0.0;
    std::sort(values.begin(), values.end());
    const size_t middle = values.size() / 2;
    if ((values.size() & 1u) != 0) return values[middle];
    return (values[middle - 1] + values[middle]) * 0.5;
}

double medianAbsoluteDeviation(const std::vector<double>& values, double center) {
    std::vector<double> deviations;
    deviations.reserve(values.size());
    for (double value : values) deviations.push_back(std::abs(value - center));
    return median(std::move(deviations));
}

void cpuBrand(char* output, size_t capacity) {
    output[0] = '\0';
    int registers[4]{};
    __cpuid(registers, 0x80000000);
    const uint32_t maxExtended = static_cast<uint32_t>(registers[0]);
    if (maxExtended < 0x80000004u) {
        std::snprintf(output, capacity, "unknown-x64-cpu");
        return;
    }
    char brand[49]{};
    for (uint32_t leaf = 0; leaf < 3; ++leaf) {
        __cpuid(registers, static_cast<int>(0x80000002u + leaf));
        std::memcpy(brand + leaf * 16u, registers, 16);
    }
    brand[48] = '\0';
    std::snprintf(output, capacity, "%s", brand);
    while (output[0] == ' ') std::memmove(output, output + 1, std::strlen(output));
    size_t length = std::strlen(output);
    while (length > 0 && output[length - 1] == ' ') output[--length] = '\0';
}

void printCsvRow(const char* cpu, uint32_t logicalProcessors,
                 uint32_t scale, const char* workload,
                 const char* requestedWorkers, uint32_t effectiveWorkers,
                 double medianNs, double madNs, double medianSpeedup,
                 double madSpeedup, double configureMs, uint64_t hash,
                 const VoodkaEnhancedRendererStats& stats) {
    std::printf("\"%s\",%u,%u,%u,%u,%s,%s,%u,%.4f,%.4f,%.4f,%.4f,%.4f,%016llx,"
                "%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",
        cpu, logicalProcessors, scale, kWidth * scale, kHeight * scale,
        workload, requestedWorkers, effectiveWorkers,
        medianNs / 1.0e6, madNs / 1.0e6, medianSpeedup, madSpeedup,
        configureMs,
        static_cast<unsigned long long>(hash),
        static_cast<unsigned long long>(stats.primitive_count),
        static_cast<unsigned long long>(stats.tile_count),
        static_cast<unsigned long long>(stats.covered_samples),
        static_cast<unsigned long long>(stats.shaded_samples),
        static_cast<unsigned long long>(stats.nearest_samples),
        static_cast<unsigned long long>(stats.bilinear_samples),
        static_cast<unsigned long long>(stats.indexed_texel_reads));
}

bool runScale(const char* cpu, uint32_t logicalProcessors, uint32_t scale,
              const Workload& workload) {
    constexpr std::array<uint32_t, 4> kCandidates{2, 4, 8, 0};
    std::vector<double> allSerialTimes;
    std::vector<double> allSerialSetup;
    uint64_t expectedChecksum = 0;
    bool haveChecksum = false;
    bool haveSerialStats = false;
    VoodkaEnhancedRendererStats serialStats{};

    struct CandidateSummary {
        uint32_t requested = 0;
        uint32_t effective = 0;
        std::vector<double> times;
        std::vector<double> speedups;
        std::vector<double> setup;
        VoodkaEnhancedRendererStats stats{};
    };
    std::array<CandidateSummary, kCandidates.size()> summaries{};

    for (size_t candidateIndex = 0; candidateIndex < kCandidates.size();
         ++candidateIndex) {
        const uint32_t requested = kCandidates[candidateIndex];
        CandidateSummary& summary = summaries[candidateIndex];
        summary.requested = requested;
        summary.times.reserve(kPairs);
        summary.speedups.reserve(kPairs);
        summary.setup.reserve(kPairs);

        for (uint32_t pair = 0; pair < kPairs; ++pair) {
            Surface serialSurface;
            Surface candidateSurface;
            BatchResult serialResult{};
            BatchResult candidateResult{};
            const bool candidateFirst = (pair & 1u) != 0;
            const bool ok = candidateFirst
                ? measureBatch(workload, scale, requested,
                               candidateSurface, candidateResult) &&
                  measureBatch(workload, scale, 1, serialSurface, serialResult)
                : measureBatch(workload, scale, 1,
                               serialSurface, serialResult) &&
                  measureBatch(workload, scale, requested,
                               candidateSurface, candidateResult);
            if (!ok) {
                std::fprintf(stderr,
                    "benchmark setup/render failed: scale=%u workers=%u\n",
                    scale, requested);
                return false;
            }
            if (serialResult.checksum != candidateResult.checksum) {
                std::fprintf(stderr,
                    "parallel checksum mismatch: scale=%u workers=%u serial=%016llx parallel=%016llx\n",
                    scale, requested,
                    static_cast<unsigned long long>(serialResult.checksum),
                    static_cast<unsigned long long>(candidateResult.checksum));
                return false;
            }
            if (!sameRenderCounts(serialResult.stats, candidateResult.stats)) {
                std::fprintf(stderr,
                    "benchmark counter mismatch: scale=%u workers=%u\n",
                    scale, requested);
                return false;
            }
            if (haveChecksum && expectedChecksum != serialResult.checksum) {
                std::fprintf(stderr,
                    "serial output changed between batches: scale=%u\n", scale);
                return false;
            }
            expectedChecksum = serialResult.checksum;
            haveChecksum = true;
            if (!haveSerialStats) {
                serialStats = serialResult.stats;
                haveSerialStats = true;
            }
            summary.effective = candidateResult.effectiveWorkers;
            summary.stats = candidateResult.stats;
            summary.times.push_back(candidateResult.nanosecondsPerFrame);
            summary.speedups.push_back(serialResult.nanosecondsPerFrame /
                                      candidateResult.nanosecondsPerFrame);
            summary.setup.push_back(candidateResult.configureMilliseconds);
            allSerialTimes.push_back(serialResult.nanosecondsPerFrame);
            allSerialSetup.push_back(serialResult.configureMilliseconds);
        }
    }

    const double serialMedian = median(allSerialTimes);
    const double serialMad = medianAbsoluteDeviation(allSerialTimes, serialMedian);
    const double serialSetupMedian = median(allSerialSetup);
    printCsvRow(cpu, logicalProcessors, scale, workload.name.c_str(), "1",
                1, serialMedian, serialMad, 1.0, 0.0,
                serialSetupMedian, expectedChecksum, serialStats);

    for (const CandidateSummary& summary : summaries) {
        const double timeMedian = median(summary.times);
        const double speedupMedian = median(summary.speedups);
        printCsvRow(cpu, logicalProcessors, scale, workload.name.c_str(),
                    summary.requested == 0 ? "auto" :
                    summary.requested == 2 ? "2" :
                    summary.requested == 4 ? "4" : "8",
                    summary.effective, timeMedian,
                    medianAbsoluteDeviation(summary.times, timeMedian),
                    speedupMedian,
                    medianAbsoluteDeviation(summary.speedups, speedupMedian),
                    median(summary.setup), expectedChecksum,
                    summary.stats);
    }
    return true;
}

} // namespace

extern "C" void vk_get_palette(uint8_t* rgb768) {
    std::memcpy(rgb768, g_palette.data(), g_palette.size());
}

extern "C" void vk_tm_face(VoodkaRenderWorkerContext*,
                            const VoodkaRenderTriangle*,
                            const VoodkaRenderMaterial*) {
    // The deterministic benchmark input stays on the enhanced path.
}

int main() {
    if (!QueryPerformanceFrequency(&g_qpcFrequency)) return 2;
    makePalette();
    Workload workload = makeWorkload();
    for (TriangleJob& job : workload.triangles)
        job.material.texture0 = workload.texture.data();
    SYSTEM_INFO systemInfo{};
    GetSystemInfo(&systemInfo);
    const uint32_t logicalProcessors = systemInfo.dwNumberOfProcessors;
    char cpu[128]{};
    cpuBrand(cpu, sizeof(cpu));

    std::fprintf(stderr,
        "Enhanced renderer benchmark: CPU=%s logical=%u build=%s QPC=%lldHz\n",
        cpu, logicalProcessors,
#if defined(NDEBUG)
        "Release",
#else
        "non-Release",
#endif
        static_cast<long long>(g_qpcFrequency.QuadPart));
    std::puts("cpu,logical_processors,scale,width,height,workload,requested_workers,effective_workers,median_ms_per_frame,mad_ms_per_frame,median_speedup,mad_speedup,configure_ms,checksum,primitive_count,tile_count,covered_samples,shaded_samples,nearest_samples,bilinear_samples,indexed_texel_reads");

    bool ok = true;
    for (const uint32_t scale : {1u, 2u, 4u})
        ok = runScale(cpu, logicalProcessors, scale, workload) && ok;
    return ok ? 0 : 1;
}
