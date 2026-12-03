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
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr uint32_t kWidth = VK_RENDER_WIDTH;
constexpr uint32_t kHeight = VK_RENDER_HEIGHT;
constexpr size_t kVisibilityBytesPerSample = sizeof(float) +
    sizeof(uint32_t) + 2u * sizeof(uint16_t);
constexpr uint32_t kDepthOffset = 185u * 16u;
constexpr uint32_t kTriangleCount = 128;
constexpr uint32_t kPairs = 9;
constexpr uint32_t kOutputModeSamples = 5;
constexpr uint32_t kWarmupFrames = 4;
constexpr uint32_t kBatchMilliseconds = 75;
constexpr uint32_t kAAModePairs = 3;
constexpr int64_t kFixedSeed = 0x564f4f444b41ll;
constexpr uint32_t kTileSweepPairs = 5;

std::array<uint8_t, 768> g_palette{};
LARGE_INTEGER g_qpcFrequency{};
uint32_t g_colorSpace = VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB;
uint32_t g_tileSize = 16;
uint32_t g_tileBatch = 0;
uint32_t g_tileSweepScale = 0;
uint32_t g_tileSweepWorkers = 0;
volatile uint64_t g_cacheFlushSink = 0;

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
    uint64_t rgbaChecksum = 0;
};

struct BatchResult {
    double nanosecondsPerFrame = 0.0;
    double configureMilliseconds = 0.0;
    double processCpuMillisecondsPerFrame = 0.0;
    uint32_t effectiveWorkers = 0;
    uint32_t frames = 0;
    uint32_t diagnosticWorkerCount = 0;
    uint64_t checksum = 0;
    std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> workerTaskCounts{};
    std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> workerCpuTime100ns{};
    std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> workerWallTime100ns{};
    std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> workerCpuCycles{};
    VoodkaEnhancedRendererStats stats{};
    VoodkaEnhancedAAStatsV1 aaStats{};
    VoodkaEnhancedTimingStatsV1 timingStats{};
    VoodkaEnhancedRefinementStatsV1 refinementStats{};
    std::vector<double> frameMilliseconds;
};

double median(std::vector<double> values);
double percentile(std::vector<double> values, double fraction);
double medianAbsoluteDeviation(const std::vector<double>& values, double center);
bool measureBatch(const Workload& workload, uint32_t scale, uint32_t workers,
                  Surface& surface, BatchResult& result,
                  uint32_t aaMode = VK_ENHANCED_AA_NONE,
                  uint32_t refinementBudget = 0);
bool configure(uint32_t scale, uint32_t workers,
               double& setupMilliseconds, uint32_t& effectiveWorkers,
               uint32_t aaMode, uint32_t refinementBudget);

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
        g_palette[i * 3 + 0] = static_cast<uint8_t>((((i >> 5) & 7u) * 63u + 3u) / 7u);
        g_palette[i * 3 + 1] = static_cast<uint8_t>((((i >> 2) & 7u) * 63u + 3u) / 7u);
        g_palette[i * 3 + 2] = static_cast<uint8_t>(((i & 3u) * 63u + 1u) / 3u);
    }
}

const char* colorSpaceName(uint32_t colorSpace) {
    switch (colorSpace) {
    case VK_ENHANCED_COLOR_SPACE_COMPATIBILITY: return "compatibility";
    case VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB: return "display";
    case VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT: return "linear";
    default: return "invalid";
    }
}

const char* buildConfigurationName() {
#if defined(NDEBUG)
    return "Release";
#elif defined(_DEBUG)
    return "Debug";
#else
    return "non-Release";
#endif
}

const char* filterBackendName(uint32_t backend) {
    switch (backend) {
    case VK_ENHANCED_SIMD_BACKEND_SCALAR: return "scalar";
    case VK_ENHANCED_SIMD_BACKEND_SSE2: return "sse2";
    case VK_ENHANCED_SIMD_BACKEND_AVX2: return "avx2";
    default: return "unknown";
    }
}

const char* filterName(uint32_t filter) {
    switch (filter) {
    case VK_ENHANCED_SAMPLER_FILTER_NEAREST: return "nearest";
    case VK_ENHANCED_SAMPLER_FILTER_BILINEAR: return "bilinear";
    case VK_ENHANCED_SAMPLER_FILTER_TRILINEAR: return "trilinear";
    case VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC: return "anisotropic";
    case VK_ENHANCED_SAMPLER_FILTER_EWA: return "ewa";
    default: return "unknown";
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

uint64_t checksum(const uint8_t* bytes, size_t length) {
    uint64_t hash = 1469598103934665603ull;
    for (size_t i = 0; i < length; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

uint64_t fileTimeValue(const FILETIME& value) {
    ULARGE_INTEGER ticks{};
    ticks.LowPart = value.dwLowDateTime;
    ticks.HighPart = value.dwHighDateTime;
    return ticks.QuadPart;
}

bool processCpuTime100ns(uint64_t& time100ns) {
    FILETIME creation{};
    FILETIME exit{};
    FILETIME kernel{};
    FILETIME user{};
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel,
                         &user))
        return false;
    time100ns = fileTimeValue(kernel) + fileTimeValue(user);
    return true;
}

const char* outputModeName(uint32_t mode) {
    switch (mode) {
    case VK_ENHANCED_OUTPUT_INDEXED: return "indexed";
    case VK_ENHANCED_OUTPUT_ORDERED_DITHER: return "ordered-dither";
    case VK_ENHANCED_OUTPUT_RGBA8: return "rgba8";
    default: return "invalid";
    }
}

bool measureOutputModes(const char* cpu, uint32_t logicalProcessors,
                        const Workload& workload) {
    constexpr std::array<uint32_t, 3> kScales{1, 2, 4};
    constexpr std::array<uint32_t, 3> kModes{
        VK_ENHANCED_OUTPUT_INDEXED,
        VK_ENHANCED_OUTPUT_ORDERED_DITHER,
        VK_ENHANCED_OUTPUT_RGBA8,
    };
    std::puts("cpu,color_space,logical_processors,scale,width,height,output_mode,workers,samples,median_ms_per_frame,mad_ms_per_frame,p95_ms_per_frame,checksum,working_color_bytes,rgba_buffer_bytes,shaded_samples,indexed_texel_reads");

    for (const uint32_t scale : kScales) {
        for (const uint32_t mode : kModes) {
            std::vector<double> batchTimes;
            std::vector<double> frameTimes;
            batchTimes.reserve(kOutputModeSamples);
            uint64_t expectedChecksum = 0;
            bool haveChecksum = false;
            BatchResult lastResult{};

            for (uint32_t sample = 0; sample < kOutputModeSamples; ++sample) {
                if (!vk_enhanced_set_output_mode(mode)) {
                    std::fprintf(stderr, "could not select output mode %s\n",
                                 outputModeName(mode));
                    return false;
                }
                Surface surface;
                BatchResult result{};
                if (!measureBatch(workload, scale, 1, surface, result)) {
                    std::fprintf(stderr,
                        "output benchmark render failed: scale=%u mode=%s\n",
                        scale, outputModeName(mode));
                    return false;
                }

                uint64_t outputChecksum = result.checksum;
                if (mode == VK_ENHANCED_OUTPUT_RGBA8) {
                    VoodkaEnhancedRgbaFrameV1 rgba{};
                    if (!vk_enhanced_take_rgba_frame(&rgba) || !rgba.pixels ||
                        rgba.width != kWidth || rgba.height != kHeight ||
                        rgba.row_stride < kWidth * 4u ||
                        rgba.byte_length <
                            static_cast<uint64_t>(rgba.height - 1u) *
                                rgba.row_stride + kWidth * 4u ||
                        rgba.format != VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB) {
                        std::fprintf(stderr,
                            "RGBA benchmark frame contract failed at scale=%u\n",
                            scale);
                        return false;
                    }
                    outputChecksum = checksum(rgba.pixels,
                        static_cast<size_t>(rgba.row_stride) * rgba.height);
                }
                if (haveChecksum && outputChecksum != expectedChecksum) {
                    std::fprintf(stderr,
                        "output changed between samples: scale=%u mode=%s expected=%016llx actual=%016llx\n",
                        scale, outputModeName(mode),
                        static_cast<unsigned long long>(expectedChecksum),
                        static_cast<unsigned long long>(outputChecksum));
                    return false;
                }
                expectedChecksum = outputChecksum;
                haveChecksum = true;
                batchTimes.push_back(result.nanosecondsPerFrame / 1.0e6);
                frameTimes.insert(frameTimes.end(), result.frameMilliseconds.begin(),
                                  result.frameMilliseconds.end());
                lastResult = std::move(result);
            }

            const uint64_t scaledPixels = static_cast<uint64_t>(kWidth) * scale *
                                          kHeight * scale;
            const uint64_t workingColorBytes =
                mode == VK_ENHANCED_OUTPUT_INDEXED ? 0 : scaledPixels * 6u;
            const uint64_t rgbaBufferBytes =
                mode == VK_ENHANCED_OUTPUT_RGBA8
                    ? static_cast<uint64_t>(kWidth) * kHeight * 4u
                    : 0;
            const double batchMedian = median(batchTimes);
            std::printf("\"%s\",%s,%u,%u,%u,%u,%s,1,%u,%.4f,%.4f,%.4f,%016llx,%llu,%llu,%llu,%llu\n",
                cpu, colorSpaceName(g_colorSpace), logicalProcessors, scale,
                kWidth * scale, kHeight * scale, outputModeName(mode),
                kOutputModeSamples, batchMedian,
                medianAbsoluteDeviation(batchTimes, batchMedian),
                percentile(frameTimes, 0.95),
                static_cast<unsigned long long>(expectedChecksum),
                static_cast<unsigned long long>(workingColorBytes),
                static_cast<unsigned long long>(rgbaBufferBytes),
                static_cast<unsigned long long>(lastResult.stats.shaded_samples),
                static_cast<unsigned long long>(lastResult.stats.indexed_texel_reads));
        }
    }
    return vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0;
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

bool renderLightingFrame(
    Surface& surface, const uint8_t* texture, uint64_t frameId,
    const VoodkaEnhancedLightingMaterialV1& material,
    const std::vector<VoodkaEnhancedLightingLightV1>& lights,
    const VoodkaEnhancedLightingResolveV1& resolve,
    const std::array<std::array<int32_t, 3>, 4>& positions,
    VoodkaEnhancedLightingTileListStatsTestV1* tileListStats = nullptr,
    uint32_t opaqueMode = VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS,
    uint32_t overdrawLayers = 1,
    std::vector<uint8_t>* rgbaCapture = nullptr) {
    if (lights.empty()) return false;
    if (overdrawLayers == 0 ||
        overdrawLayers > std::numeric_limits<uint32_t>::max() / 2u)
        return false;
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1, 0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    const uint32_t beginStatus = vk_enhanced_begin_scene_input_frame_v1(
        &surface.frame, surface.worker.get(), &projection);
    if (beginStatus != 2) {
        std::fprintf(stderr, "lighting benchmark begin frame status=%u\n",
                     beginStatus);
        return false;
    }

    VoodkaEnhancedLightingFrameV1 frame{};
    frame.struct_size = sizeof(frame);
    frame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    frame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    frame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    frame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    frame.material_count = 1;
    frame.light_count = static_cast<uint32_t>(lights.size());
    frame.frame_id = frameId;
    frame.scene_revision = 1;
    frame.lighting_revision = 1;
    frame.materials = &material;
    frame.materials_byte_length = sizeof(material);
    frame.lights = lights.data();
    frame.lights_byte_length =
        lights.size() * sizeof(VoodkaEnhancedLightingLightV1);
    frame.depth.struct_size = sizeof(frame.depth);
    frame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    frame.depth.space = VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    frame.depth.compare = VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    frame.depth.near_m = 0.1f;
    frame.depth.far_m = 1000.0f;
    if (!vk_enhanced_set_lighting_opaque_mode_v1(
            surface.worker.get(), opaqueMode) ||
        !vk_enhanced_set_lighting_frame_v1(
            surface.worker.get(), &frame, &resolve)) {
        std::fprintf(stderr, "lighting benchmark frame contract rejected\n");
        return false;
    }

    constexpr std::array<std::array<uint32_t, 3>, 2> triangles{{
        {{0, 1, 2}}, {{0, 2, 3}},
    }};
    VoodkaRenderMaterial renderMaterial{};
    renderMaterial.texture0 = texture;
    VoodkaRenderTriangle exact{};
    exact.material_index = 0;
    exact.flags = 1;
    const int32_t baseDepth = positions[0][2];
    if (baseDepth <= 0) return false;
    constexpr int32_t kLayerDepthStep = 4;
    const int64_t maximumDepthOffset =
        static_cast<int64_t>(overdrawLayers - 1u) * kLayerDepthStep;
    for (const auto& position : positions) {
        if (position[2] <= 0 ||
            static_cast<int64_t>(position[2]) + maximumDepthOffset >
                std::numeric_limits<int32_t>::max())
            return false;
    }
    for (uint32_t layer = 0; layer < overdrawLayers; ++layer) {
        const int32_t depthOffset = static_cast<int32_t>(
            (overdrawLayers - layer - 1u) * kLayerDepthStep);
        for (uint32_t primitive = 0; primitive < triangles.size(); ++primitive) {
            VoodkaEnhancedTriangleInputV2 camera{};
            camera.struct_size = sizeof(camera);
            camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
            VoodkaEnhancedLightingTriangleV1 lighting{};
            lighting.struct_size = sizeof(lighting);
            lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
            lighting.material_index = 0;
            lighting.instance_id = 1;
            lighting.primitive_id = layer * 2u + primitive + 1u;
            lighting.geometry_revision = 1;
            for (size_t corner = 0; corner < 3; ++corner) {
                const uint32_t vertexIndex = triangles[primitive][corner];
                const int32_t depth = positions[vertexIndex][2] +
                    depthOffset;
                const int64_t scaledX =
                    static_cast<int64_t>(positions[vertexIndex][0]) * depth /
                    baseDepth;
                const int64_t scaledY =
                    static_cast<int64_t>(positions[vertexIndex][1]) * depth /
                    baseDepth;
                if (scaledX < std::numeric_limits<int32_t>::min() ||
                    scaledX > std::numeric_limits<int32_t>::max() ||
                    scaledY < std::numeric_limits<int32_t>::min() ||
                    scaledY > std::numeric_limits<int32_t>::max())
                    return false;
                const int32_t cameraX = static_cast<int32_t>(scaledX);
                const int32_t cameraY = static_cast<int32_t>(scaledY);
                camera.vertex[corner].camera_x = cameraX;
                camera.vertex[corner].camera_y = cameraY;
                camera.vertex[corner].camera_z = depth;
                lighting.vertex[corner].position_world_m[0] =
                    static_cast<float>(cameraX);
                lighting.vertex[corner].position_world_m[1] =
                    static_cast<float>(cameraY);
                lighting.vertex[corner].position_world_m[2] =
                    static_cast<float>(depth);
                lighting.vertex[corner].normal_world[2] = -1.0f;
            }
            vk_enhanced_submit_lighting_triangle_v1(
                surface.worker.get(), &exact, &renderMaterial, &camera,
                &lighting);
        }
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    VoodkaEnhancedRendererStats stats{};
    if (vk_enhanced_get_last_stats(&stats) && stats.fallback != 0)
        std::fprintf(stderr,
            "lighting benchmark renderer fallback after submission: primitives=%llu\n",
            static_cast<unsigned long long>(stats.primitive_count));
    VoodkaEnhancedRgbaFrameV1 rgba{};
    if (!vk_enhanced_take_rgba_frame(&rgba) || !rgba.pixels ||
        rgba.width != kWidth || rgba.height != kHeight ||
        rgba.format != VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB) {
        std::fprintf(stderr,
            "lighting benchmark RGBA resolve unavailable: pointer=%u width=%u height=%u format=%u\n",
            rgba.pixels != nullptr, rgba.width, rgba.height, rgba.format);
        return false;
    }
    surface.rgbaChecksum = checksum(
        rgba.pixels, static_cast<size_t>(rgba.row_stride) * rgba.height);
    if (rgbaCapture) {
        const size_t packedStride = static_cast<size_t>(rgba.width) * 4u;
        if (rgba.row_stride < packedStride) return false;
        rgbaCapture->resize(packedStride * rgba.height);
        for (uint32_t row = 0; row < rgba.height; ++row)
            std::memcpy(
                rgbaCapture->data() + static_cast<size_t>(row) * packedStride,
                rgba.pixels + static_cast<size_t>(row) * rgba.row_stride,
                packedStride);
    }
    if (tileListStats &&
        !vk_enhanced_benchmark_get_lighting_tile_list_stats(tileListStats))
        return false;
    return true;
}

bool renderShadowBenchmarkFrame(
    Surface& surface, uint64_t frameId,
    const VoodkaEnhancedLightingLightV1& light,
    uint64_t& rgbaChecksum,
    VoodkaEnhancedShadowMapStatsTestV2& shadowStats,
    double* elapsedMilliseconds) {
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1, 0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    LARGE_INTEGER start{}, stop{};
    if (elapsedMilliseconds) QueryPerformanceCounter(&start);
    if (vk_enhanced_begin_scene_input_frame_v1(
            &surface.frame, surface.worker.get(), &projection) != 2)
        return false;

    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model = VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
    material.stable_id = 1;
    material.revision = 1;
    material.base_color_linear_rgba[0] = 0.8f;
    material.base_color_linear_rgba[1] = 0.75f;
    material.base_color_linear_rgba[2] = 0.65f;
    material.base_color_linear_rgba[3] = 1.0f;
    material.roughness_factor = 0.45f;
    material.index_of_refraction = 1.5f;
    VoodkaEnhancedLightingFrameV1 lightingFrame{};
    lightingFrame.struct_size = sizeof(lightingFrame);
    lightingFrame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    lightingFrame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    lightingFrame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    lightingFrame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    lightingFrame.material_count = 1;
    lightingFrame.light_count = 1;
    lightingFrame.frame_id = frameId;
    lightingFrame.scene_revision = 1;
    lightingFrame.lighting_revision = 1;
    lightingFrame.materials = &material;
    lightingFrame.materials_byte_length = sizeof(material);
    lightingFrame.lights = &light;
    lightingFrame.lights_byte_length = sizeof(light);
    lightingFrame.depth.struct_size = sizeof(lightingFrame.depth);
    lightingFrame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    lightingFrame.depth.space = VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    lightingFrame.depth.compare =
        VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    lightingFrame.depth.near_m = 0.1f;
    lightingFrame.depth.far_m = 1000.0f;
    lightingFrame.depth.constant_bias_m = 0.02f;
    lightingFrame.depth.slope_bias_scale = 1.0f;
    lightingFrame.depth.max_bias_m = 0.1f;
    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.camera_position_world_m[2] = 1000.0f;
    resolve.exposure_scale = 1.0f;
    if (!vk_enhanced_set_lighting_frame_v1(
            surface.worker.get(), &lightingFrame, &resolve))
        return false;

    constexpr std::array<std::array<int32_t, 3>, 8> vertices{{
        {{-400, -240, 400}}, {{400, -240, 400}},
        {{400, 240, 400}}, {{-400, 240, 400}},
        {{-30, -30, 600}}, {{30, -30, 600}},
        {{30, 30, 600}}, {{-30, 30, 600}},
    }};
    constexpr uint32_t triangleIndices[4][3]{
        {0, 1, 2}, {0, 2, 3}, {4, 5, 6}, {4, 6, 7}};
    constexpr uint8_t kTextureIndex = 30;
    std::array<uint8_t, 256u * 256u> texture{};
    texture.fill(kTextureIndex);
    VoodkaRenderMaterial renderMaterial{};
    renderMaterial.texture0 = texture.data();
    VoodkaRenderTriangle exact{};
    exact.material_index = 0;
    exact.flags = 1;
    for (uint32_t triangleIndex = 0; triangleIndex < 4; ++triangleIndex) {
        VoodkaEnhancedTriangleInputV2 camera{};
        camera.struct_size = sizeof(camera);
        camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
        VoodkaEnhancedLightingTriangleV1 lighting{};
        lighting.struct_size = sizeof(lighting);
        lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
        lighting.material_index = 0;
        lighting.instance_id = triangleIndex < 2 ? 1u : 2u;
        lighting.primitive_id = triangleIndex + 1u;
        lighting.geometry_revision = 1;
        for (uint32_t corner = 0; corner < 3; ++corner) {
            const auto& position = vertices[triangleIndices[triangleIndex][corner]];
            camera.vertex[corner] = {
                position[0], position[1], position[2], 0};
            lighting.vertex[corner].position_world_m[0] =
                static_cast<float>(position[0]);
            lighting.vertex[corner].position_world_m[1] =
                static_cast<float>(position[1]);
            lighting.vertex[corner].position_world_m[2] =
                static_cast<float>(position[2]);
            lighting.vertex[corner].normal_world[2] = 1.0f;
        }
        vk_enhanced_submit_lighting_triangle_v1(
            surface.worker.get(), &exact, &renderMaterial, &camera, &lighting);
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    if (elapsedMilliseconds) {
        QueryPerformanceCounter(&stop);
        *elapsedMilliseconds = static_cast<double>(stop.QuadPart - start.QuadPart) *
            1000.0 / static_cast<double>(g_qpcFrequency.QuadPart);
    }
    VoodkaEnhancedRgbaFrameV1 rgba{};
    if (!vk_enhanced_take_rgba_frame(&rgba) || !rgba.pixels ||
        rgba.width != kWidth || rgba.height != kHeight ||
        rgba.format != VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB ||
        !vk_enhanced_benchmark_get_shadow_map_stats_v2(&shadowStats) ||
        shadowStats.shadow_enabled == 0 || shadowStats.map_bytes == 0)
        return false;
    rgbaChecksum = checksum(
        rgba.pixels, static_cast<size_t>(rgba.row_stride) * rgba.height);
    return true;
}

bool measureShadowCache(const char* cpu, uint32_t logicalProcessors) {
    constexpr uint32_t kWarmupPairs = 3;
    constexpr uint32_t kMeasuredPairs = 15;
    constexpr std::array<uint32_t, 2> kWorkerCounts{1, 4};
    const VoodkaEnhancedShadowSettingsV1 defaults{
        sizeof(VoodkaEnhancedShadowSettingsV1),
        VK_ENHANCED_SHADOW_SETTINGS_VERSION_1,
        512, 512, 5.0f, 0.1f, {0, 0}};
    const VoodkaEnhancedShadowSettingsV1 hardSettings{
        sizeof(VoodkaEnhancedShadowSettingsV1),
        VK_ENHANCED_SHADOW_SETTINGS_VERSION_1,
        256, 256, 5.0f, 0.1f, {0, 0}};
    const VoodkaEnhancedShadowSettingsV2 cascadeSettings{
        sizeof(VoodkaEnhancedShadowSettingsV2),
        VK_ENHANCED_SHADOW_SETTINGS_VERSION_2,
        256, 256, 3, 1, 0.5f, 0.1f, 5.0f, 0.1f, {0, 0}};
    struct StateReset {
        const VoodkaEnhancedShadowSettingsV1& settings;
        ~StateReset() {
            (void)vk_enhanced_configure_lighting_shadows_v1(&settings);
            (void)vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
        }
    } stateReset{defaults};
    g_colorSpace = VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT;
    makePalette();
    if (!vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) ||
        !vk_enhanced_set_scene_input_mode_v1(
            VK_ENHANCED_SCENE_INPUT_MODE_CAMERA))
        return false;

    VoodkaEnhancedLightingLightV1 staticLight{};
    staticLight.struct_size = sizeof(staticLight);
    staticLight.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    staticLight.type = VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
    staticLight.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    staticLight.casts_shadow = 1;
    staticLight.stable_id = 1;
    staticLight.revision = 1;
    staticLight.direction_world[2] = -1.0f;
    staticLight.color_linear_rgb[0] = 1.0f;
    staticLight.color_linear_rgb[1] = 0.95f;
    staticLight.color_linear_rgb[2] = 0.9f;
    staticLight.radiometric_value = 3.0f;
    VoodkaEnhancedLightingLightV1 dynamicLight = staticLight;
    dynamicLight.mobility = VK_ENHANCED_LIGHTING_MOBILITY_DYNAMIC;
    std::puts("profile,cpu,logical_processors,workers,warmup_pairs,measured_pairs,cascades,pcf_radius,map_width,map_height,map_bytes,source_triangles,depth_writes,pcf_taps,static_hit_p50_ms,static_hit_p95_ms,dynamic_rebuild_p50_ms,dynamic_rebuild_p95_ms,dynamic_shadow_build_p50_ms,static_checksum,dynamic_checksum");

    for (uint32_t profile = 0; profile < 2; ++profile) {
        const char* profileName = profile == 0 ? "L8-hard" : "L9-cascade-pcf";
        if (profile == 0) {
            if (!vk_enhanced_configure_lighting_shadows_v1(&hardSettings))
                return false;
        } else if (!vk_enhanced_configure_lighting_shadows_v2(
                       &cascadeSettings)) {
            return false;
        }
        const uint32_t expectedCascades = profile == 0
            ? 1u : cascadeSettings.directional_cascade_count;
        const uint32_t expectedPcfRadius = profile == 0
            ? 0u : cascadeSettings.pcf_radius_texels;
        const uint32_t mapWidth = profile == 0
            ? hardSettings.map_width : cascadeSettings.map_width;
        const uint32_t mapHeight = profile == 0
            ? hardSettings.map_height : cascadeSettings.map_height;

        for (const uint32_t requestedWorkers : kWorkerCounts) {
            double setupMilliseconds = 0.0;
            uint32_t effectiveWorkers = 0;
            if (!configure(1, requestedWorkers, setupMilliseconds,
                           effectiveWorkers, VK_ENHANCED_AA_NONE, 0))
                return false;
            Surface surface;
            uint64_t frameId = 1;
            std::vector<double> staticTimes;
            std::vector<double> dynamicTimes;
            std::vector<double> buildTimes;
            staticTimes.reserve(kMeasuredPairs);
            dynamicTimes.reserve(kMeasuredPairs);
            buildTimes.reserve(kMeasuredPairs);
            uint64_t expectedStaticChecksum = 0;
            uint64_t expectedDynamicChecksum = 0;
            uint64_t measuredDepthWrites = 0;
            uint64_t measuredPcfTaps = 0;
            bool haveStaticChecksum = false;
            bool haveDynamicChecksum = false;
            vk_enhanced_set_stats_enabled(0);
            const auto runSample = [&](bool dynamic, double* elapsed,
                                       uint64_t& outputChecksum,
                                       VoodkaEnhancedShadowMapStatsTestV2& stats) {
                if (!dynamic) {
                    // A preceding dynamic frame invalidates the cache. Prime
                    // it outside the timed interval so this sample measures a hit.
                    double ignored = 0.0;
                    uint64_t ignoredChecksum = 0;
                    VoodkaEnhancedShadowMapStatsTestV2 ignoredStats{};
                    if (!renderShadowBenchmarkFrame(
                            surface, frameId++, staticLight, ignoredChecksum,
                            ignoredStats, nullptr))
                        return false;
                }
                return renderShadowBenchmarkFrame(
                    surface, frameId++, dynamic ? dynamicLight : staticLight,
                    outputChecksum, stats, elapsed);
            };
            for (uint32_t pair = 0; pair < kWarmupPairs + kMeasuredPairs;
                 ++pair) {
                const bool dynamicFirst = (pair & 1u) != 0;
                for (uint32_t order = 0; order < 2; ++order) {
                    const bool dynamic =
                        order == 0 ? dynamicFirst : !dynamicFirst;
                    double elapsed = 0.0;
                    uint64_t outputChecksum = 0;
                    VoodkaEnhancedShadowMapStatsTestV2 stats{};
                    if (!runSample(dynamic, &elapsed, outputChecksum, stats)) {
                        std::fprintf(stderr,
                            "shadow benchmark render failed: profile=%s workers=%u pair=%u dynamic=%u\n",
                            profileName, requestedWorkers, pair, dynamic);
                        return false;
                    }
                    if (dynamic) {
                        if (stats.cache_hit != 0 || stats.build_wall_ns == 0 ||
                            stats.source_triangles != 4u * expectedCascades ||
                            stats.cascade_count != expectedCascades ||
                            stats.pcf_radius_texels != expectedPcfRadius)
                            return false;
                        if (pair >= kWarmupPairs) {
                            dynamicTimes.push_back(elapsed);
                            buildTimes.push_back(
                                static_cast<double>(stats.build_wall_ns) /
                                1.0e6);
                            measuredDepthWrites = stats.depth_writes;
                            if (haveDynamicChecksum &&
                                outputChecksum != expectedDynamicChecksum)
                                return false;
                            expectedDynamicChecksum = outputChecksum;
                            haveDynamicChecksum = true;
                        }
                    } else {
                        if (stats.cache_hit == 0 || stats.build_wall_ns != 0 ||
                            stats.map_width != mapWidth ||
                            stats.map_height != mapHeight ||
                            stats.cascade_count != expectedCascades)
                            return false;
                        if (pair >= kWarmupPairs) {
                            staticTimes.push_back(elapsed);
                            if (haveStaticChecksum &&
                                outputChecksum != expectedStaticChecksum)
                                return false;
                            expectedStaticChecksum = outputChecksum;
                            haveStaticChecksum = true;
                        }
                    }
                }
                if (pair >= kWarmupPairs && haveStaticChecksum &&
                    haveDynamicChecksum &&
                    expectedStaticChecksum != expectedDynamicChecksum) {
                    std::fprintf(stderr,
                        "static-cache and dynamic-rebuild output checksums differ for %s\n",
                        profileName);
                    return false;
                }
            }
            if (staticTimes.size() != kMeasuredPairs ||
                dynamicTimes.size() != kMeasuredPairs ||
                buildTimes.size() != kMeasuredPairs)
                return false;

            // Collect comparison counts in a separate instrumented frame so
            // atomics and stage counters do not contaminate timed samples.
            vk_enhanced_set_stats_enabled(1);
            uint64_t ignoredChecksum = 0;
            VoodkaEnhancedShadowMapStatsTestV2 countStats{};
            if (!runSample(false, nullptr, ignoredChecksum, countStats) ||
                countStats.cache_hit == 0 ||
                countStats.pcf_radius_texels != expectedPcfRadius ||
                (expectedPcfRadius != 0 && countStats.pcf_taps == 0))
                return false;
            measuredPcfTaps = countStats.pcf_taps;
            vk_enhanced_set_stats_enabled(0);

            const double staticMedian = median(staticTimes);
            const double dynamicMedian = median(dynamicTimes);
            std::printf("%s,\"%s\",%u,%u,%u,%u,%u,%u,%u,%u,%llu,%u,%llu,%llu,%.4f,%.4f,%.4f,%.4f,%.4f,%016llx,%016llx\n",
                profileName, cpu, logicalProcessors, requestedWorkers,
                kWarmupPairs, kMeasuredPairs, expectedCascades,
                expectedPcfRadius, mapWidth, mapHeight,
                static_cast<uint64_t>(mapWidth) * mapHeight *
                    expectedCascades * sizeof(float),
                4u * expectedCascades,
                static_cast<unsigned long long>(measuredDepthWrites),
                static_cast<unsigned long long>(measuredPcfTaps),
                staticMedian, percentile(staticTimes, 0.95), dynamicMedian,
                percentile(dynamicTimes, 0.95), median(buildTimes),
                static_cast<unsigned long long>(expectedStaticChecksum),
                static_cast<unsigned long long>(expectedDynamicChecksum));
        }
    }
    return true;
}

bool measureLightingRenderer(const char* cpu, uint32_t logicalProcessors) {
    constexpr uint32_t kWarmupFrames = 5;
    constexpr uint32_t kMeasuredFrames = 31;
    constexpr std::array<uint32_t, 3> kWorkerCounts{1, 2, 4};
    g_colorSpace = VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT;
    makePalette();
    if (!vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) ||
        !vk_enhanced_set_scene_input_mode_v1(
            VK_ENHANCED_SCENE_INPUT_MODE_CAMERA))
        return false;

    std::vector<uint8_t> texture(256u * 256u, 100);
    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model = VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
    material.stable_id = 1;
    material.revision = 1;
    material.base_color_linear_rgba[0] = 0.8f;
    material.base_color_linear_rgba[1] = 0.75f;
    material.base_color_linear_rgba[2] = 0.65f;
    material.base_color_linear_rgba[3] = 1.0f;
    material.roughness_factor = 0.45f;
    material.index_of_refraction = 1.5f;
    VoodkaEnhancedLightingLightV1 light{};
    light.struct_size = sizeof(light);
    light.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    light.type = VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
    light.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    light.stable_id = 1;
    light.revision = 1;
    light.direction_world[2] = 1.0f;
    light.color_linear_rgb[0] = 1.0f;
    light.color_linear_rgb[1] = 0.95f;
    light.color_linear_rgb[2] = 0.9f;
    light.radiometric_value = 3.0f;
    const std::vector<VoodkaEnhancedLightingLightV1> lights{light};
    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.exposure_scale = 1.0f;
    const std::array<std::array<int32_t, 3>, 4> positions{{
        {{-240, -160, 128}}, {{240, -160, 128}},
        {{240, 160, 128}}, {{-240, 160, 128}},
    }};

    std::puts("cpu,color_space,logical_processors,requested_workers,effective_workers,frames,p50_ms,p95_ms,mad_ms,shaded_samples,material_worker_ms,resolve_ms,checksum");
    for (const uint32_t requestedWorkers : kWorkerCounts) {
        double configureMilliseconds = 0.0;
        uint32_t effectiveWorkers = 0;
        if (!configure(1, requestedWorkers, configureMilliseconds,
                       effectiveWorkers, VK_ENHANCED_AA_NONE, 0)) {
            (void)vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
            return false;
        }
        Surface surface;
        uint64_t frameId = 1;
        uint64_t expectedChecksum = 0;
        const auto renderOne = [&](double* elapsedMs) {
            surface.reset();
            LARGE_INTEGER start{}, stop{};
            if (elapsedMs) QueryPerformanceCounter(&start);
            if (!renderLightingFrame(surface, texture.data(), frameId++,
                                     material, lights, resolve, positions))
                return false;
            if (elapsedMs) {
                QueryPerformanceCounter(&stop);
                *elapsedMs = static_cast<double>(stop.QuadPart - start.QuadPart) *
                    1000.0 / static_cast<double>(g_qpcFrequency.QuadPart);
            }
            return true;
        };
        bool warmupOk = true;
        for (uint32_t warmup = 0; warmup < kWarmupFrames; ++warmup)
            warmupOk &= renderOne(nullptr);
        if (!warmupOk) {
            std::fprintf(stderr, "lighting benchmark warmup failed for %u workers\n",
                         requestedWorkers);
            (void)vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
            return false;
        }

        std::vector<double> frameTimes;
        frameTimes.reserve(kMeasuredFrames);
        vk_enhanced_set_stats_enabled(0);
        for (uint32_t sample = 0; sample < kMeasuredFrames; ++sample) {
            double elapsed = 0.0;
            if (!renderOne(&elapsed)) {
                std::fprintf(stderr,
                    "lighting benchmark sample failed for %u workers at %u\n",
                    requestedWorkers, sample);
                (void)vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
                return false;
            }
            const uint64_t frameChecksum = surface.rgbaChecksum;
            if (sample == 0) expectedChecksum = frameChecksum;
            if (frameChecksum != expectedChecksum) {
                std::fprintf(stderr,
                    "lighting benchmark output changed for %u workers\n",
                    requestedWorkers);
                (void)vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
                return false;
            }
            frameTimes.push_back(elapsed);
        }

        vk_enhanced_set_stats_enabled(1);
        if (!renderOne(nullptr)) {
            (void)vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
            return false;
        }
        VoodkaEnhancedRendererStats stats{};
        VoodkaEnhancedTimingStatsV1 timing{};
        const bool statsValid = vk_enhanced_get_last_stats(&stats) &&
            vk_enhanced_get_last_timing_stats_v1(&timing) &&
            stats.fallback == 0 && stats.shaded_samples >= 50000;
        vk_enhanced_set_stats_enabled(0);
        if (!statsValid) {
            std::fprintf(stderr,
                "lighting benchmark stats/fallback gate failed for %u workers\n",
                requestedWorkers);
            (void)vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
            return false;
        }
        const double center = median(frameTimes);
        std::printf("\"%s\",linear,%u,%u,%u,%u,%.4f,%.4f,%.4f,%llu,%.4f,%.4f,%016llx\n",
            cpu, logicalProcessors, requestedWorkers, effectiveWorkers,
            kMeasuredFrames, center, percentile(frameTimes, 0.95),
            medianAbsoluteDeviation(frameTimes, center),
            static_cast<unsigned long long>(stats.shaded_samples),
            timing.material_shading_worker_ns / 1.0e6,
            timing.resolve_wall_ns / 1.0e6,
            static_cast<unsigned long long>(expectedChecksum));
    }
    vk_enhanced_set_stats_enabled(0);
    return vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0;
}

bool measureForwardPlusCrossover(const char* cpu,
                                 uint32_t logicalProcessors) {
    constexpr uint32_t kWarmupPairs = 3;
    constexpr uint32_t kMeasuredPairs = 15;
    constexpr std::array<uint32_t, 3> kLocalLightCounts{8, 32, 64};
    constexpr std::array<uint32_t, 2> kWorkerCounts{1, 4};
    g_colorSpace = VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT;
    makePalette();
    if (!vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) ||
        !vk_enhanced_set_scene_input_mode_v1(
            VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) ||
        !vk_enhanced_set_lighting_brute_force_for_benchmark(0))
        return false;
    struct StateReset {
        ~StateReset() {
            vk_enhanced_set_lighting_brute_force_for_benchmark(0);
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
        }
    } stateReset;

    std::vector<uint8_t> texture(256u * 256u, 100);
    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model = VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
    material.stable_id = 1;
    material.revision = 1;
    material.base_color_linear_rgba[0] = 0.8f;
    material.base_color_linear_rgba[1] = 0.75f;
    material.base_color_linear_rgba[2] = 0.65f;
    material.base_color_linear_rgba[3] = 1.0f;
    material.roughness_factor = 0.45f;
    material.index_of_refraction = 1.5f;
    VoodkaEnhancedLightingLightV1 directional{};
    directional.struct_size = sizeof(directional);
    directional.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    directional.type = VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
    directional.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    directional.stable_id = 1;
    directional.revision = 1;
    directional.direction_world[2] = 1.0f;
    directional.color_linear_rgb[0] = 1.0f;
    directional.color_linear_rgb[1] = 0.95f;
    directional.color_linear_rgb[2] = 0.9f;
    directional.radiometric_value = 3.0f;
    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.exposure_scale = 1.0f;
    const std::array<std::array<int32_t, 3>, 4> positions{{
        {{-240, -160, 128}}, {{240, -160, 128}},
        {{240, 160, 128}}, {{-240, 160, 128}},
    }};

    std::puts("cpu,local_lights,total_lights,requested_workers,effective_workers,mode,frames,p50_ms,p95_ms,mad_ms,avg_lights_per_tile,max_lights_per_tile,intersection_tests,checksum");
    for (const uint32_t localLightCount : kLocalLightCounts) {
        std::vector<VoodkaEnhancedLightingLightV1> lights;
        lights.reserve(static_cast<size_t>(localLightCount) + 1u);
        lights.push_back(directional);
        constexpr uint32_t kGridColumns = 8;
        for (uint32_t index = 0; index < localLightCount; ++index) {
            VoodkaEnhancedLightingLightV1 point{};
            point.struct_size = sizeof(point);
            point.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
            point.type = VK_ENHANCED_LIGHTING_LIGHT_POINT;
            point.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
            point.stable_id = static_cast<uint64_t>(index) + 2u;
            point.revision = 1;
            point.position_world_m[0] =
                -210.0f + static_cast<float>(index % kGridColumns) * 60.0f;
            point.position_world_m[1] =
                -140.0f + static_cast<float>(index / kGridColumns) * 40.0f;
            point.position_world_m[2] = 96.0f;
            point.color_linear_rgb[0] = 1.0f;
            point.color_linear_rgb[1] = 0.9f;
            point.color_linear_rgb[2] = 0.8f;
            point.radiometric_value = 2400.0f;
            point.range_m = 64.0f;
            point.source_radius_m = 0.25f;
            lights.push_back(point);
        }

        uint64_t workerInvariantChecksum = 0;
        bool hasWorkerInvariantChecksum = false;
        for (const uint32_t requestedWorkers : kWorkerCounts) {
            double configureMilliseconds = 0.0;
            uint32_t effectiveWorkers = 0;
            if (!configure(1, requestedWorkers, configureMilliseconds,
                           effectiveWorkers, VK_ENHANCED_AA_NONE, 0))
                return false;
            Surface surface;
            uint64_t frameId = 1;
            const auto renderOne = [&](bool bruteForce, double* elapsedMs,
                                       uint64_t& outputChecksum) {
                if (!vk_enhanced_set_lighting_brute_force_for_benchmark(
                        bruteForce ? 1 : 0))
                    return false;
                surface.reset();
                LARGE_INTEGER start{}, stop{};
                if (elapsedMs) QueryPerformanceCounter(&start);
                const bool rendered = renderLightingFrame(
                    surface, texture.data(), frameId++, material, lights,
                    resolve, positions);
                if (elapsedMs) {
                    QueryPerformanceCounter(&stop);
                    *elapsedMs = static_cast<double>(stop.QuadPart -
                        start.QuadPart) * 1000.0 /
                        static_cast<double>(g_qpcFrequency.QuadPart);
                }
                outputChecksum = surface.rgbaChecksum;
                return rendered;
            };
            bool warmupPassed = true;
            for (uint32_t warmup = 0; warmup < kWarmupPairs; ++warmup) {
                uint64_t ignored = 0;
                warmupPassed &= renderOne(false, nullptr, ignored);
                warmupPassed &= renderOne(true, nullptr, ignored);
            }
            if (!warmupPassed) return false;

            std::array<std::vector<double>, 2> times;
            times[0].reserve(kMeasuredPairs);
            times[1].reserve(kMeasuredPairs);
            std::array<VoodkaEnhancedLightingTileListStatsTestV1, 2>
                latestListStats{};
            uint64_t expectedChecksum = 0;
            for (uint32_t sample = 0; sample < kMeasuredPairs; ++sample) {
                std::array<uint64_t, 2> pairChecksums{};
                for (uint32_t order = 0; order < 2; ++order) {
                    const uint32_t mode = (sample & 1u) == 0
                        ? order : 1u - order;
                    double elapsed = 0.0;
                    if (!renderOne(mode == 1u, &elapsed,
                                   pairChecksums[mode]))
                        return false;
                    times[mode].push_back(elapsed);
                    if (sample == 0 && order == 0) {
                        expectedChecksum = pairChecksums[mode];
                    }
                    if (pairChecksums[mode] != expectedChecksum)
                        return false;
                    if (sample + 1u == kMeasuredPairs) {
                        vk_enhanced_set_stats_enabled(1);
                        const bool listRendered =
                            vk_enhanced_set_lighting_brute_force_for_benchmark(
                                mode == 1u ? 1 : 0) &&
                            renderLightingFrame(
                                surface, texture.data(), frameId++, material,
                                lights, resolve, positions,
                                &latestListStats[mode]);
                        VoodkaEnhancedRendererStats rendererStats{};
                        const bool rendererValid = listRendered &&
                            vk_enhanced_get_last_stats(&rendererStats) &&
                            rendererStats.fallback == 0;
                        vk_enhanced_set_stats_enabled(0);
                        if (!rendererValid)
                            return false;
                    }
                }
                if (pairChecksums[0] != pairChecksums[1]) {
                    std::fprintf(stderr,
                        "forward-plus mismatch for %u local lights, pair %u\n",
                        localLightCount, sample);
                    return false;
                }
            }

            if (latestListStats[0].mode !=
                    VK_ENHANCED_LIGHTING_TILE_LIST_MODE_BINNED_TEST ||
                latestListStats[1].mode !=
                    VK_ENHANCED_LIGHTING_TILE_LIST_MODE_BRUTE_FORCE_TEST ||
                latestListStats[0].light_references == 0 ||
                latestListStats[0].light_references >=
                    static_cast<uint64_t>(latestListStats[0].tiles_x) *
                    latestListStats[0].tiles_y * lights.size())
                return false;
            if (hasWorkerInvariantChecksum &&
                expectedChecksum != workerInvariantChecksum)
                return false;
            workerInvariantChecksum = expectedChecksum;
            hasWorkerInvariantChecksum = true;

            const double binnedMedian = median(times[0]);
            const double bruteMedian = median(times[1]);
            for (uint32_t mode = 0; mode < 2; ++mode) {
                const VoodkaEnhancedLightingTileListStatsTestV1& listStats =
                    latestListStats[mode];
                const double averageLightsPerTile =
                    listStats.tiles_x != 0 && listStats.tiles_y != 0
                        ? static_cast<double>(listStats.light_references) /
                            (static_cast<double>(listStats.tiles_x) *
                             listStats.tiles_y)
                        : 0.0;
                std::printf("\"%s\",%u,%u,%u,%u,%s,%u,%.4f,%.4f,%.4f,%.3f,%u,%llu,%016llx\n",
                    cpu, localLightCount, static_cast<uint32_t>(lights.size()),
                    requestedWorkers, effectiveWorkers,
                    mode == 0 ? "binned" : "brute-force", kMeasuredPairs,
                    median(times[mode]), percentile(times[mode], 0.95),
                    medianAbsoluteDeviation(times[mode], median(times[mode])),
                    averageLightsPerTile,
                    listStats.maximum_lights_per_tile,
                    static_cast<unsigned long long>(
                        listStats.candidate_intersection_tests),
                    static_cast<unsigned long long>(expectedChecksum));
            }
            std::fprintf(stderr,
                "L6 crossover local=%u workers=%u median binned/brute=%.3f/%.3f ms ratio=%.3f\n",
                localLightCount, requestedWorkers, binnedMedian, bruteMedian,
                bruteMedian > 0.0 ? binnedMedian / bruteMedian : 0.0);
        }
    }
    vk_enhanced_set_stats_enabled(0);
    return vk_enhanced_set_lighting_brute_force_for_benchmark(0) != 0 &&
           vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0;
}

bool measureVisibilityCrossover(const char* cpu,
                                uint32_t logicalProcessors) {
    constexpr uint32_t kWarmupPairs = 3;
    constexpr uint32_t kMeasuredPairs = 15;
    constexpr std::array<uint32_t, 3> kLayerCounts{4, 8, 16};
    constexpr std::array<uint32_t, 2> kWorkerCounts{1, 4};
    constexpr uint32_t kDirectionalLightCount = 8;
    g_colorSpace = VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT;
    makePalette();
    if (!vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) ||
        !vk_enhanced_set_scene_input_mode_v1(
            VK_ENHANCED_SCENE_INPUT_MODE_CAMERA))
        return false;
    struct StateReset {
        ~StateReset() {
            vk_enhanced_set_stats_enabled(0);
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
        }
    } stateReset;

    std::vector<uint8_t> texture(256u * 256u, 100);
    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model = VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
    material.stable_id = 1;
    material.revision = 1;
    material.base_color_linear_rgba[0] = 0.8f;
    material.base_color_linear_rgba[1] = 0.75f;
    material.base_color_linear_rgba[2] = 0.65f;
    material.base_color_linear_rgba[3] = 1.0f;
    material.roughness_factor = 0.7f;
    material.index_of_refraction = 1.5f;
    std::vector<VoodkaEnhancedLightingLightV1> lights;
    lights.reserve(kDirectionalLightCount);
    for (uint32_t index = 0; index < kDirectionalLightCount; ++index) {
        VoodkaEnhancedLightingLightV1 light{};
        light.struct_size = sizeof(light);
        light.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
        light.type = VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
        light.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
        light.stable_id = static_cast<uint64_t>(index) + 1u;
        light.revision = 1;
        light.direction_world[2] = 1.0f;
        light.color_linear_rgb[0] = 1.0f - 0.04f * index;
        light.color_linear_rgb[1] = 0.9f;
        light.color_linear_rgb[2] = 0.8f + 0.02f * index;
        light.radiometric_value = 2.0f;
        lights.push_back(light);
    }
    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.exposure_scale = 1.0f;
    const std::array<std::array<int32_t, 3>, 4> positions{{
        {{-240, -160, 128}}, {{240, -160, 128}},
        {{240, 160, 128}}, {{-240, 160, 128}},
    }};

    std::puts("cpu,layers,lights,requested_workers,effective_workers,mode,frames,p50_ms,p95_ms,mad_ms,shaded_samples,covered_fragments,visible_fragments,visibility_bytes,checksum");
    for (const uint32_t layers : kLayerCounts) {
        for (const uint32_t requestedWorkers : kWorkerCounts) {
            double configureMilliseconds = 0.0;
            uint32_t effectiveWorkers = 0;
            if (!configure(1, requestedWorkers, configureMilliseconds,
                           effectiveWorkers, VK_ENHANCED_AA_NONE, 0))
                return false;
            Surface surface;
            uint64_t frameId = 1;
            const auto renderOne = [&](uint32_t mode, double* elapsedMs,
                                       uint64_t& outputChecksum,
                                       std::vector<uint8_t>* rgbaCapture) {
                surface.reset();
                LARGE_INTEGER start{}, stop{};
                if (elapsedMs) QueryPerformanceCounter(&start);
                const bool rendered = renderLightingFrame(
                    surface, texture.data(), frameId++, material, lights,
                    resolve, positions, nullptr, mode, layers, rgbaCapture);
                if (elapsedMs) {
                    QueryPerformanceCounter(&stop);
                    *elapsedMs = static_cast<double>(stop.QuadPart -
                        start.QuadPart) * 1000.0 /
                        static_cast<double>(g_qpcFrequency.QuadPart);
                }
                outputChecksum = surface.rgbaChecksum;
                return rendered;
            };

            bool warmupPassed = true;
            for (uint32_t warmup = 0; warmup < kWarmupPairs; ++warmup) {
                uint64_t ignored = 0;
                const bool forwardFirst = (warmup & 1u) == 0;
                warmupPassed &= renderOne(
                    forwardFirst
                        ? VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS
                        : VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER,
                    nullptr, ignored, nullptr);
                warmupPassed &= renderOne(
                    forwardFirst
                        ? VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER
                        : VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS,
                    nullptr, ignored, nullptr);
            }
            if (!warmupPassed) return false;

            std::array<std::vector<double>, 2> times;
            times[0].reserve(kMeasuredPairs);
            times[1].reserve(kMeasuredPairs);
            std::array<uint64_t, 2> expectedChecksums{};
            std::array<bool, 2> hasExpectedChecksum{};
            for (uint32_t sample = 0; sample < kMeasuredPairs; ++sample) {
                std::array<uint64_t, 2> pairChecksums{};
                const bool forwardFirst = (sample & 1u) == 0;
                for (uint32_t order = 0; order < 2; ++order) {
                    const bool forward = (order == 0) == forwardFirst;
                    const uint32_t mode = forward
                        ? VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS
                        : VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER;
                    const uint32_t modeIndex = forward ? 0u : 1u;
                    double elapsed = 0.0;
                    if (!renderOne(mode, &elapsed,
                                   pairChecksums[modeIndex], nullptr))
                        return false;
                    times[modeIndex].push_back(elapsed);
                    if (!hasExpectedChecksum[modeIndex]) {
                        expectedChecksums[modeIndex] =
                            pairChecksums[modeIndex];
                        hasExpectedChecksum[modeIndex] = true;
                    } else if (pairChecksums[modeIndex] !=
                               expectedChecksums[modeIndex]) {
                        std::fprintf(stderr,
                            "visibility benchmark output changed: layers=%u workers=%u mode=%u sample=%u\n",
                            layers, requestedWorkers, mode, sample);
                        return false;
                    }
                }
            }

            std::array<VoodkaEnhancedRendererStats, 2> rendererStats{};
            std::array<VoodkaEnhancedVisibilityBufferStatsTestV1, 2>
                visibilityStats{};
            std::array<std::vector<uint8_t>, 2> diagnosticPixels;
            for (uint32_t modeIndex = 0; modeIndex < 2; ++modeIndex) {
                const uint32_t mode = modeIndex == 0
                    ? VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS
                    : VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER;
                uint64_t ignored = 0;
                vk_enhanced_set_stats_enabled(1);
                const bool rendered = renderOne(
                    mode, nullptr, ignored,
                    &diagnosticPixels[modeIndex]);
                const bool statsValid = rendered &&
                    vk_enhanced_get_last_stats(&rendererStats[modeIndex]) &&
                    rendererStats[modeIndex].fallback == 0 &&
                    vk_enhanced_benchmark_get_visibility_buffer_stats(
                        &visibilityStats[modeIndex]);
                vk_enhanced_set_stats_enabled(0);
                if (!statsValid ||
                    visibilityStats[modeIndex].requested_mode != mode ||
                    visibilityStats[modeIndex].active_mode != mode ||
                    visibilityStats[modeIndex].fallback_reason !=
                        VK_ENHANCED_VISIBILITY_FALLBACK_NONE_TEST)
                    return false;
            }

            if (diagnosticPixels[0].size() != diagnosticPixels[1].size())
                return false;
            uint64_t absoluteChannelError = 0;
            uint64_t changedColorChannels = 0;
            uint32_t maximumChannelError = 0;
            const uint64_t colorChannelCount =
                static_cast<uint64_t>(diagnosticPixels[0].size() / 4u) * 3u;
            for (size_t pixel = 0;
                 pixel < diagnosticPixels[0].size() / 4u; ++pixel) {
                for (size_t channel = 0; channel < 3u; ++channel) {
                    const size_t offset = pixel * 4u + channel;
                    const uint32_t delta = static_cast<uint32_t>(std::abs(
                        static_cast<int>(diagnosticPixels[0][offset]) -
                        static_cast<int>(diagnosticPixels[1][offset])));
                    absoluteChannelError += delta;
                    maximumChannelError = std::max(maximumChannelError, delta);
                    changedColorChannels += delta != 0 ? 1u : 0u;
                }
            }
            const double meanChannelError = colorChannelCount != 0
                ? static_cast<double>(absoluteChannelError) /
                    colorChannelCount
                : 0.0;

            if (rendererStats[1].shaded_samples !=
                    visibilityStats[1].visible_fragments ||
                rendererStats[0].shaded_samples <=
                    rendererStats[1].shaded_samples ||
                visibilityStats[1].covered_fragments <=
                    visibilityStats[1].visible_fragments ||
                visibilityStats[1].visibility_bytes !=
                    static_cast<uint64_t>(kWidth) * kHeight *
                        kVisibilityBytesPerSample)
                return false;

            const double forwardMedian = median(times[0]);
            const double visibilityMedian = median(times[1]);
            for (uint32_t modeIndex = 0; modeIndex < 2; ++modeIndex) {
                const VoodkaEnhancedVisibilityBufferStatsTestV1& stats =
                    visibilityStats[modeIndex];
                const double center = median(times[modeIndex]);
                std::printf("\"%s\",%u,%u,%u,%u,%s,%u,%.4f,%.4f,%.4f,%llu,%llu,%llu,%llu,%016llx\n",
                    cpu, layers, kDirectionalLightCount, requestedWorkers,
                    effectiveWorkers,
                    modeIndex == 0 ? "forward-plus" : "visibility",
                    kMeasuredPairs, center,
                    percentile(times[modeIndex], 0.95),
                    medianAbsoluteDeviation(times[modeIndex], center),
                    static_cast<unsigned long long>(
                        rendererStats[modeIndex].shaded_samples),
                    static_cast<unsigned long long>(stats.covered_fragments),
                    static_cast<unsigned long long>(stats.visible_fragments),
                    static_cast<unsigned long long>(stats.visibility_bytes),
                    static_cast<unsigned long long>(
                        expectedChecksums[modeIndex]));
            }
            std::fprintf(stderr,
                "L7 visibility crossover layers=%u workers=%u median forward/visibility=%.3f/%.3f ms ratio=%.3f image max/mean-channel-error=%u/%.5f changed=%.3f%%\n",
                layers, requestedWorkers, forwardMedian, visibilityMedian,
                forwardMedian > 0.0 ? visibilityMedian / forwardMedian : 0.0,
                maximumChannelError, meanChannelError,
                colorChannelCount != 0
                    ? static_cast<double>(changedColorChannels) * 100.0 /
                        colorChannelCount
                    : 0.0);
        }
    }
    return true;
}

bool configure(uint32_t scale, uint32_t workers, double& setupMilliseconds,
               uint32_t& effectiveWorkers,
               uint32_t aaMode = VK_ENHANCED_AA_NONE,
               uint32_t refinementBudget = 0) {
    const VoodkaEnhancedRendererOptions options{
        VK_ENHANCED_RENDERER_TILED,
        scale,
        1,
        VK_ENHANCED_FILTER_BILINEAR,
        workers,
        g_colorSpace,
    };
    LARGE_INTEGER start{}, stop{};
    QueryPerformanceCounter(&start);
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1),
        VK_ENHANCED_AA_CONFIG_VERSION_1,
        aaMode,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        refinementBudget,
        0};
    const bool tileConfigured = vk_enhanced_set_tile_size_for_benchmark(g_tileSize) != 0;
    const bool requiresScaleOne = aaMode == VK_ENHANCED_AA_COVERAGE4 ||
                                  aaMode == VK_ENHANCED_AA_ADAPTIVE;
    const bool aaReset = tileConfigured &&
        (requiresScaleOne ||
         vk_enhanced_configure_aa_v1(&aaConfig) != 0);
    const bool rendererConfigured = aaReset &&
        vk_enhanced_configure(&options) != 0;
    const bool batchConfigured = rendererConfigured &&
        (g_tileBatch == 0 ||
         vk_enhanced_set_tile_batch_for_benchmark(g_tileBatch) != 0);
    const bool aaConfigured = batchConfigured &&
        (!requiresScaleOne ||
         vk_enhanced_configure_aa_v1(&aaConfig) != 0);
    if (!aaConfigured) {
        std::fprintf(stderr,
            "benchmark setup rejected: tile=%u renderer=%u batch=%u aa=%u scale=%u mode=%u\n",
            tileConfigured, rendererConfigured, batchConfigured, aaConfigured,
            scale, aaMode);
        return false;
    }
    QueryPerformanceCounter(&stop);
    setupMilliseconds = static_cast<double>(stop.QuadPart - start.QuadPart) *
                        1000.0 / static_cast<double>(g_qpcFrequency.QuadPart);
    effectiveWorkers = vk_enhanced_active_workers();
    return effectiveWorkers >= 1 && effectiveWorkers <= VK_ENHANCED_MAX_WORKERS;
}

bool measureBatch(const Workload& workload, uint32_t scale, uint32_t workers,
                  Surface& surface, BatchResult& result,
                  uint32_t aaMode, uint32_t refinementBudget) {
    if (!configure(scale, workers, result.configureMilliseconds,
                   result.effectiveWorkers, aaMode, refinementBudget))
    {
        std::fprintf(stderr,
            "benchmark configure failed: scale=%u aa=%u budget=%u\n",
            scale, aaMode, refinementBudget);
        return false;
    }
    for (uint32_t i = 0; i < kWarmupFrames; ++i) {
        surface.reset();
        if (!renderFrame(surface, workload)) {
            std::fprintf(stderr,
                "benchmark warmup frame failed: scale=%u aa=%u frame=%u\n",
                scale, aaMode, i);
            return false;
        }
    }

    const int64_t targetTicks = static_cast<int64_t>(g_qpcFrequency.QuadPart) *
                                kBatchMilliseconds / 1000;
    int64_t elapsedTicks = 0;
    int64_t totalFrameTicks = 0;
    uint64_t processCpuStart = 0;
    if (!processCpuTime100ns(processCpuStart)) return false;
    do {
        surface.reset();
        LARGE_INTEGER start{}, stop{};
        QueryPerformanceCounter(&start);
        if (!renderFrame(surface, workload)) {
            std::fprintf(stderr,
                "benchmark sample frame failed: scale=%u aa=%u frame=%u\n",
                scale, aaMode, result.frames);
            return false;
        }
        QueryPerformanceCounter(&stop);
        const int64_t frameTicks = stop.QuadPart - start.QuadPart;
        elapsedTicks += frameTicks;
        totalFrameTicks += frameTicks;
        result.frameMilliseconds.push_back(
            static_cast<double>(frameTicks) * 1000.0 /
            static_cast<double>(g_qpcFrequency.QuadPart));
        ++result.frames;
    } while (elapsedTicks < targetTicks || result.frames < 3);

    uint64_t processCpuStop = 0;
    if (!processCpuTime100ns(processCpuStop) ||
        processCpuStop < processCpuStart)
        return false;

    result.nanosecondsPerFrame =
        static_cast<double>(totalFrameTicks) * 1.0e9 /
        static_cast<double>(g_qpcFrequency.QuadPart) / result.frames;
    result.processCpuMillisecondsPerFrame =
        static_cast<double>(processCpuStop - processCpuStart) * 0.0001 /
        result.frames;
    result.checksum = checksum(surface.pixels);

    if (!vk_enhanced_set_worker_diagnostics_for_benchmark(1)) {
        std::fprintf(stderr, "benchmark worker diagnostics setup failed\n");
        return false;
    }
    vk_enhanced_reset_worker_diagnostics_for_benchmark();
    surface.reset();
    const bool diagnosticFrameRendered = renderFrame(surface, workload);
    result.diagnosticWorkerCount =
        vk_enhanced_get_worker_diagnostics_for_benchmark(
            result.workerTaskCounts.data(), result.workerCpuTime100ns.data(),
            result.workerWallTime100ns.data(), result.workerCpuCycles.data(),
            static_cast<uint32_t>(result.workerTaskCounts.size()));
    const bool diagnosticOutputMatches =
        diagnosticFrameRendered && checksum(surface.pixels) == result.checksum;
    vk_enhanced_set_worker_diagnostics_for_benchmark(0);
    if (!diagnosticOutputMatches || result.diagnosticWorkerCount == 0) {
        std::fprintf(stderr,
            "benchmark worker diagnostics render/output validation failed\n");
        return false;
    }

    // Collect counters on one unmeasured pass. Diagnostic accounting is
    // opt-in and therefore does not contaminate the reported render timings.
    vk_enhanced_set_stats_enabled(1);
    surface.reset();
    const bool statsFrameRendered = renderFrame(surface, workload);
    const bool statsAvailable = statsFrameRendered &&
        vk_enhanced_get_last_stats(&result.stats) != 0;
    const bool aaStatsAvailable =
        vk_enhanced_get_last_aa_stats_v1(&result.aaStats) != 0;
    const bool timingStatsAvailable =
        vk_enhanced_get_last_timing_stats_v1(&result.timingStats) != 0;
    const bool refinementStatsAvailable =
        vk_enhanced_get_last_refinement_stats_v1(
            &result.refinementStats) != 0;
    vk_enhanced_set_stats_enabled(0);
    if (!statsAvailable || !aaStatsAvailable || !timingStatsAvailable ||
        !refinementStatsAvailable) {
        std::fprintf(stderr,
            "benchmark final stats unavailable: render=%u base=%u aa=%u timing=%u refinement=%u\n",
            statsFrameRendered, statsAvailable, aaStatsAvailable,
            timingStatsAvailable, refinementStatsAvailable);
        return false;
    }
    return true;
}

struct AAModeSummary {
    const char* name = nullptr;
    uint32_t scale = 1;
    uint32_t aaMode = VK_ENHANCED_AA_NONE;
    uint32_t refinementBudget = 0;
    uint64_t checksum = 0;
    bool haveChecksum = false;
    std::vector<double> frameTimes;
    std::vector<double> batchTimes;
    std::vector<double> setupTimes;
    std::vector<double> rasterTimes;
    std::vector<double> shadingTimes;
    std::vector<double> resolveTimes;
    BatchResult last{};
};

bool measureAAModes(const char* cpu, uint32_t logicalProcessors,
                    const Workload& workload) {
    std::array<AAModeSummary, 5> summaries{{
        {"none", 1, VK_ENHANCED_AA_NONE, 0},
        {"ssaa2", 2, VK_ENHANCED_AA_NONE, 0},
        {"ssaa4", 4, VK_ENHANCED_AA_NONE, 0},
        {"coverage4", 1, VK_ENHANCED_AA_COVERAGE4, 0},
        {"adaptive", 1, VK_ENHANCED_AA_ADAPTIVE, 262144},
    }};
    std::puts("cpu,color_space,logical_processors,mode,scale,workers,pairs,frames,p50_total_ms,p95_total_ms,setup_p50_ms,raster_p50_ms,material_worker_p50_ms,resolve_p50_ms,coverage_tests,covered_samples,shaded_samples,selected_pixels,edge_candidates,high_variance_candidates,refinement_requested,refinement_granted,refinement_budget,budget_saturated,allocation_bytes,fallback,checksum,batch_mad_total_ms");
    for (AAModeSummary& summary : summaries) {
        summary.frameTimes.reserve(kAAModePairs * 64u);
        summary.batchTimes.reserve(kAAModePairs);
        summary.setupTimes.reserve(kAAModePairs);
        summary.rasterTimes.reserve(kAAModePairs);
        summary.shadingTimes.reserve(kAAModePairs);
        summary.resolveTimes.reserve(kAAModePairs);
    }

    for (uint32_t pair = 0; pair < kAAModePairs; ++pair) {
        for (uint32_t ordinal = 0; ordinal < summaries.size(); ++ordinal) {
            const uint32_t index = pair % 2u == 0
                ? ordinal
                : static_cast<uint32_t>(summaries.size()) - 1u - ordinal;
            AAModeSummary& summary = summaries[index];
            Surface surface;
            BatchResult result{};
            if (!measureBatch(workload, summary.scale, 1, surface, result,
                              summary.aaMode, summary.refinementBudget)) {
                std::fprintf(stderr,
                    "AA benchmark render failed: mode=%s scale=%u\n",
                    summary.name, summary.scale);
                return false;
            }
            if (summary.haveChecksum && summary.checksum != result.checksum) {
                std::fprintf(stderr,
                    "AA benchmark output changed between paired runs: mode=%s\n",
                    summary.name);
                return false;
            }
            if (result.aaStats.requested_mode != summary.aaMode ||
                result.aaStats.active_mode != summary.aaMode ||
                result.aaStats.fallback != 0 || result.stats.fallback != 0 ||
                (summary.aaMode == VK_ENHANCED_AA_ADAPTIVE &&
                 result.refinementStats.granted_work >
                     result.refinementStats.work_budget)) {
                std::fprintf(stderr,
                    "AA benchmark fallback or budget failure: mode=%s active=%u fallback=%u\n",
                    summary.name, result.aaStats.active_mode,
                    result.aaStats.fallback);
                return false;
            }
            summary.checksum = result.checksum;
            summary.haveChecksum = true;
            summary.batchTimes.push_back(result.nanosecondsPerFrame / 1.0e6);
            summary.frameTimes.insert(summary.frameTimes.end(),
                result.frameMilliseconds.begin(), result.frameMilliseconds.end());
            summary.setupTimes.push_back(result.timingStats.setup_wall_ns / 1.0e6);
            summary.rasterTimes.push_back(result.timingStats.raster_wall_ns / 1.0e6);
            summary.shadingTimes.push_back(
                result.timingStats.material_shading_worker_ns / 1.0e6);
            summary.resolveTimes.push_back(result.timingStats.resolve_wall_ns / 1.0e6);
            summary.last = std::move(result);
        }
    }

    for (const AAModeSummary& summary : summaries) {
        const BatchResult& result = summary.last;
        std::printf("\"%s\",%s,%u,%s,%u,1,%u,%llu,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%u,%016llx,%.4f\n",
            cpu, colorSpaceName(g_colorSpace), logicalProcessors, summary.name,
            summary.scale, kAAModePairs,
            static_cast<unsigned long long>(summary.frameTimes.size()),
            median(summary.frameTimes), percentile(summary.frameTimes, 0.95),
            median(summary.setupTimes), median(summary.rasterTimes),
            median(summary.shadingTimes), median(summary.resolveTimes),
            static_cast<unsigned long long>(result.aaStats.coverage_tests),
            static_cast<unsigned long long>(result.aaStats.covered_samples),
            static_cast<unsigned long long>(result.aaStats.shaded_samples),
            static_cast<unsigned long long>(
                result.refinementStats.selected_pixels),
            static_cast<unsigned long long>(
                result.refinementStats.edge_candidate_pixels),
            static_cast<unsigned long long>(
                result.refinementStats.high_variance_candidate_pixels),
            static_cast<unsigned long long>(
                result.refinementStats.requested_work),
            static_cast<unsigned long long>(
                result.refinementStats.granted_work),
            static_cast<unsigned long long>(
                result.refinementStats.work_budget),
            static_cast<unsigned long long>(
                result.refinementStats.budget_saturated),
            static_cast<unsigned long long>(
                result.aaStats.allocation_high_water),
            result.aaStats.fallback,
            static_cast<unsigned long long>(summary.checksum),
            medianAbsoluteDeviation(summary.batchTimes,
                                    median(summary.batchTimes)));
    }
    return vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0;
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

bool sameRenderWorkAcrossTiles(const VoodkaEnhancedRendererStats& a,
                               const VoodkaEnhancedRendererStats& b) {
    return a.primitive_count == b.primitive_count &&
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

double percentile(std::vector<double> values, double fraction) {
    if (values.empty()) return 0.0;
    std::sort(values.begin(), values.end());
    const double rank = std::clamp(fraction, 0.0, 1.0) * values.size();
    const size_t index = std::min(values.size() - 1,
        static_cast<size_t>(std::ceil(rank)) - (rank > 0.0 ? 1u : 0u));
    return values[index];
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

std::string workerTaskDistribution(
    const std::array<uint64_t, VK_ENHANCED_MAX_WORKERS>& taskCounts,
    uint32_t workerCount) {
    std::string output;
    for (uint32_t i = 0; i < workerCount; ++i) {
        if (!output.empty()) output.push_back(';');
        output += i == 0 ? "caller=" : "worker" + std::to_string(i) + "=";
        output += std::to_string(taskCounts[i]);
    }
    return output;
}

std::string workerCpuDistribution(
    const std::array<uint64_t, VK_ENHANCED_MAX_WORKERS>& cpuTime100ns,
    uint32_t workerCount, uint64_t frames) {
    std::string output;
    for (uint32_t i = 0; i < workerCount; ++i) {
        if (!output.empty()) output.push_back(';');
        output += i == 0 ? "caller=" : "worker" + std::to_string(i) + "=";
        const double milliseconds = frames == 0 ? 0.0
            : static_cast<double>(cpuTime100ns[i]) * 0.0001 / frames;
        char value[32]{};
        std::snprintf(value, sizeof(value), "%.4f", milliseconds);
        output += value;
    }
    return output;
}

std::string workerWallDistribution(
    const std::array<uint64_t, VK_ENHANCED_MAX_WORKERS>& wallTime100ns,
    uint32_t workerCount, uint64_t frames) {
    std::string output;
    for (uint32_t i = 0; i < workerCount; ++i) {
        if (!output.empty()) output.push_back(';');
        output += i == 0 ? "caller=" : "worker" + std::to_string(i) + "=";
        const double milliseconds = frames == 0 ? 0.0
            : static_cast<double>(wallTime100ns[i]) * 0.0001 / frames;
        char value[32]{};
        std::snprintf(value, sizeof(value), "%.4f", milliseconds);
        output += value;
    }
    return output;
}

std::string workerCycleDistribution(
    const std::array<uint64_t, VK_ENHANCED_MAX_WORKERS>& cpuCycles,
    uint32_t workerCount, uint64_t frames) {
    std::string output;
    for (uint32_t i = 0; i < workerCount; ++i) {
        if (!output.empty()) output.push_back(';');
        output += i == 0 ? "caller=" : "worker" + std::to_string(i) + "=";
        const double cycles = frames == 0 ? 0.0
            : static_cast<double>(cpuCycles[i]) / frames;
        char value[32]{};
        std::snprintf(value, sizeof(value), "%.0f", cycles);
        output += value;
    }
    return output;
}

void printCsvRow(const char* cpu, uint32_t logicalProcessors,
                 uint32_t scale, const char* workload,
                 const char* requestedWorkers, uint32_t effectiveWorkers,
                 double medianNs, double p95Milliseconds, double madNs,
                 double medianSpeedup, double madSpeedup, double configureMs,
                 double processCpuMillisecondsPerFrame,
    uint32_t diagnosticWorkerCount, uint64_t diagnosticSamples,
                 const std::array<uint64_t, VK_ENHANCED_MAX_WORKERS>& workerTasks,
                 const std::array<uint64_t, VK_ENHANCED_MAX_WORKERS>& workerCpu,
                  const std::array<uint64_t, VK_ENHANCED_MAX_WORKERS>& workerWall,
                  const std::array<uint64_t, VK_ENHANCED_MAX_WORKERS>& workerCycles,
                 uint64_t hash, const VoodkaEnhancedRendererStats& stats) {
    const double medianMilliseconds = medianNs / 1.0e6;
    const double busyCores = medianMilliseconds > 0.0
        ? processCpuMillisecondsPerFrame / medianMilliseconds : 0.0;
    const double cpuUtilization = logicalProcessors > 0
        ? busyCores * 100.0 / logicalProcessors : 0.0;
    const std::string taskDistribution =
        workerTaskDistribution(workerTasks, diagnosticWorkerCount);
    const std::string cpuDistribution = workerCpuDistribution(
        workerCpu, diagnosticWorkerCount, diagnosticSamples);
    const std::string wallDistribution = workerWallDistribution(
        workerWall, diagnosticWorkerCount, diagnosticSamples);
    const std::string cycleDistribution = workerCycleDistribution(
        workerCycles, diagnosticWorkerCount, diagnosticSamples);
    const std::string batchName = g_tileBatch == 0 ? "auto-4or8"
        : std::to_string(g_tileBatch);
    std::printf("\"%s\",%s,%u,%u,%u,%u,%s,%s,%s,%u,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.2f,%.2f,"
                "\"%s\",\"%s\",\"%s\",\"%s\",%016llx,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",
        cpu, colorSpaceName(g_colorSpace), logicalProcessors, scale,
        kWidth * scale, kHeight * scale,
        workload, batchName.c_str(),
        requestedWorkers, effectiveWorkers,
        medianMilliseconds, p95Milliseconds, madNs / 1.0e6,
        medianSpeedup, madSpeedup,
        configureMs,
        processCpuMillisecondsPerFrame, busyCores, cpuUtilization,
        taskDistribution.c_str(), cpuDistribution.c_str(),
        wallDistribution.c_str(), cycleDistribution.c_str(),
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
    constexpr std::array<uint32_t, 5> kCandidates{2, 4, 6, 8, 0};
    std::vector<double> allSerialTimes;
    std::vector<double> allSerialSetup;
    std::vector<double> allSerialFrameTimes;
    std::vector<double> allSerialCpuMilliseconds;
    std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> serialWorkerTasks{};
    std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> serialWorkerCpu{};
    std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> serialWorkerWall{};
    std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> serialWorkerCycles{};
    uint32_t serialDiagnosticWorkerCount = 0;
    uint64_t serialDiagnosticSamples = 0;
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
        std::vector<double> frameTimes;
        std::vector<double> cpuMilliseconds;
        std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> workerTasks{};
        std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> workerCpu{};
        std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> workerWall{};
        std::array<uint64_t, VK_ENHANCED_MAX_WORKERS> workerCycles{};
        uint32_t diagnosticWorkerCount = 0;
        uint64_t diagnosticSamples = 0;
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
        summary.cpuMilliseconds.reserve(kPairs);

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
            allSerialFrameTimes.insert(allSerialFrameTimes.end(),
                serialResult.frameMilliseconds.begin(),
                serialResult.frameMilliseconds.end());
            allSerialCpuMilliseconds.push_back(
                serialResult.processCpuMillisecondsPerFrame);
            serialDiagnosticWorkerCount =
                serialResult.diagnosticWorkerCount;
            ++serialDiagnosticSamples;
            for (uint32_t worker = 0;
                 worker < serialResult.diagnosticWorkerCount; ++worker) {
                serialWorkerTasks[worker] +=
                    serialResult.workerTaskCounts[worker];
                serialWorkerCpu[worker] +=
                    serialResult.workerCpuTime100ns[worker];
                serialWorkerWall[worker] +=
                    serialResult.workerWallTime100ns[worker];
                serialWorkerCycles[worker] +=
                    serialResult.workerCpuCycles[worker];
            }
            summary.frameTimes.insert(summary.frameTimes.end(),
                candidateResult.frameMilliseconds.begin(),
                candidateResult.frameMilliseconds.end());
            summary.cpuMilliseconds.push_back(
                candidateResult.processCpuMillisecondsPerFrame);
            summary.diagnosticWorkerCount =
                candidateResult.diagnosticWorkerCount;
            ++summary.diagnosticSamples;
            for (uint32_t worker = 0;
                 worker < candidateResult.diagnosticWorkerCount; ++worker) {
                summary.workerTasks[worker] +=
                    candidateResult.workerTaskCounts[worker];
                summary.workerCpu[worker] +=
                    candidateResult.workerCpuTime100ns[worker];
                summary.workerWall[worker] +=
                    candidateResult.workerWallTime100ns[worker];
                summary.workerCycles[worker] +=
                    candidateResult.workerCpuCycles[worker];
            }
        }
    }

    const double serialMedian = median(allSerialTimes);
    const double serialMad = medianAbsoluteDeviation(allSerialTimes, serialMedian);
    const double serialSetupMedian = median(allSerialSetup);
    printCsvRow(cpu, logicalProcessors, scale, workload.name.c_str(), "1",
                1, serialMedian,
                percentile(allSerialFrameTimes, 0.95), serialMad,
                1.0, 0.0, serialSetupMedian,
                median(allSerialCpuMilliseconds),
                serialDiagnosticWorkerCount, serialDiagnosticSamples,
                serialWorkerTasks, serialWorkerCpu, serialWorkerWall,
                serialWorkerCycles,
                expectedChecksum,
                serialStats);

    for (const CandidateSummary& summary : summaries) {
        const double timeMedian = median(summary.times);
        const double speedupMedian = median(summary.speedups);
        printCsvRow(cpu, logicalProcessors, scale, workload.name.c_str(),
                    summary.requested == 0 ? "auto" :
                    summary.requested == 2 ? "2" :
                    summary.requested == 4 ? "4" :
                    summary.requested == 6 ? "6" : "8",
                    summary.effective, timeMedian,
                    percentile(summary.frameTimes, 0.95),
                    medianAbsoluteDeviation(summary.times, timeMedian),
                    speedupMedian,
                    medianAbsoluteDeviation(summary.speedups, speedupMedian),
                    median(summary.setup), median(summary.cpuMilliseconds),
                    summary.diagnosticWorkerCount, summary.diagnosticSamples,
                    summary.workerTasks, summary.workerCpu,
                    summary.workerWall, summary.workerCycles,
                    expectedChecksum,
                    summary.stats);
    }
    return true;
}

bool runTileScale(const char* cpu, uint32_t logicalProcessors, uint32_t scale,
                  const Workload& workload) {
    constexpr std::array<uint32_t, 3> kTileSizes{8, 16, 32};
    constexpr std::array<uint32_t, 5> kWorkerCounts{1, 2, 4, 6, 8};
    struct CandidateSummary {
        uint32_t effectiveWorkers = 0;
        uint64_t checksum = 0;
        uint64_t frames = 0;
        std::vector<double> frameTimes;
        std::vector<double> pairedSpeedups;
        std::vector<double> configureTimes;
        std::vector<double> setupTimes;
        std::vector<double> rasterTimes;
        std::vector<double> shadingTimes;
        std::vector<double> resolveTimes;
        std::vector<double> postFilterTimes;
        VoodkaEnhancedRendererStats stats{};
    };
    std::array<std::array<CandidateSummary, kWorkerCounts.size()>,
               kTileSizes.size()> summaries{};
    uint64_t referenceChecksum = 0;
    std::vector<uint8_t> referencePixels;
    VoodkaEnhancedRendererStats referenceStats{};
    bool haveReference = false;

    for (size_t tileIndex = 0; tileIndex < kTileSizes.size(); ++tileIndex) {
        g_tileSize = kTileSizes[tileIndex];
        for (size_t workerIndex = 0; workerIndex < kWorkerCounts.size();
             ++workerIndex) {
            const uint32_t requestedWorkers = kWorkerCounts[workerIndex];
            if (g_tileSweepWorkers != 0 &&
                requestedWorkers != g_tileSweepWorkers)
                continue;
            CandidateSummary& summary = summaries[tileIndex][workerIndex];
            summary.frameTimes.reserve(kTileSweepPairs * 24u);
            summary.pairedSpeedups.reserve(kTileSweepPairs);
            summary.configureTimes.reserve(kTileSweepPairs);
            summary.setupTimes.reserve(kTileSweepPairs);
            summary.rasterTimes.reserve(kTileSweepPairs);
            summary.shadingTimes.reserve(kTileSweepPairs);
            summary.resolveTimes.reserve(kTileSweepPairs);
            summary.postFilterTimes.reserve(kTileSweepPairs);

            for (uint32_t pair = 0; pair < kTileSweepPairs; ++pair) {
                Surface serialSurface;
                Surface candidateSurface;
                BatchResult serialResult{};
                BatchResult candidateResult{};
                bool ok = false;
                if (requestedWorkers == 1) {
                    ok = measureBatch(workload, scale, 1, candidateSurface,
                                      candidateResult);
                    serialResult = candidateResult;
                } else {
                    const bool candidateFirst =
                        ((pair + static_cast<uint32_t>(tileIndex) +
                          static_cast<uint32_t>(workerIndex)) & 1u) != 0;
                    ok = candidateFirst
                        ? measureBatch(workload, scale, requestedWorkers,
                                       candidateSurface, candidateResult) &&
                          measureBatch(workload, scale, 1,
                                       serialSurface, serialResult)
                        : measureBatch(workload, scale, 1,
                                       serialSurface, serialResult) &&
                          measureBatch(workload, scale, requestedWorkers,
                                       candidateSurface, candidateResult);
                }
                if (!ok) {
                    std::fprintf(stderr,
                        "tile benchmark setup/render failed: scale=%u tile=%u workers=%u\n",
                        scale, g_tileSize, requestedWorkers);
                    return false;
                }
                if (serialResult.checksum != candidateResult.checksum ||
                    !sameRenderCounts(serialResult.stats,
                                      candidateResult.stats)) {
                    std::fprintf(stderr,
                        "tile benchmark worker mismatch: scale=%u tile=%u workers=%u\n",
                        scale, g_tileSize, requestedWorkers);
                    return false;
                }
                if (!haveReference) {
                    referenceChecksum = candidateResult.checksum;
                    referencePixels = candidateSurface.pixels;
                    referenceStats = candidateResult.stats;
                    haveReference = true;
                } else if (candidateResult.checksum != referenceChecksum ||
                           candidateSurface.pixels != referencePixels ||
                           !sameRenderWorkAcrossTiles(referenceStats,
                                                      candidateResult.stats)) {
                    std::fprintf(stderr,
                        "tile benchmark pixel/output/work mismatch: scale=%u tile=%u workers=%u expected=%016llx actual=%016llx\n",
                        scale, g_tileSize, requestedWorkers,
                        static_cast<unsigned long long>(referenceChecksum),
                        static_cast<unsigned long long>(candidateResult.checksum));
                    return false;
                }
                if (summary.checksum != 0 &&
                    summary.checksum != candidateResult.checksum) {
                    std::fprintf(stderr,
                        "tile benchmark output changed between pairs: scale=%u tile=%u workers=%u\n",
                        scale, g_tileSize, requestedWorkers);
                    return false;
                }
                summary.checksum = candidateResult.checksum;
                summary.effectiveWorkers = candidateResult.effectiveWorkers;
                summary.stats = candidateResult.stats;
                summary.frames += candidateResult.frames;
                summary.frameTimes.insert(summary.frameTimes.end(),
                    candidateResult.frameMilliseconds.begin(),
                    candidateResult.frameMilliseconds.end());
                summary.configureTimes.push_back(
                    candidateResult.configureMilliseconds);
                summary.setupTimes.push_back(
                    candidateResult.timingStats.setup_wall_ns / 1.0e6);
                summary.rasterTimes.push_back(
                    candidateResult.timingStats.raster_wall_ns / 1.0e6);
                summary.shadingTimes.push_back(
                    candidateResult.timingStats.material_shading_worker_ns /
                    1.0e6);
                summary.resolveTimes.push_back(
                    candidateResult.timingStats.resolve_wall_ns / 1.0e6);
                summary.postFilterTimes.push_back(
                    candidateResult.timingStats.post_filter_wall_ns / 1.0e6);
                summary.pairedSpeedups.push_back(
                    requestedWorkers == 1 ? 1.0
                        : serialResult.nanosecondsPerFrame /
                          candidateResult.nanosecondsPerFrame);
            }
        }
    }

    for (size_t tileIndex = 0; tileIndex < kTileSizes.size(); ++tileIndex) {
        for (size_t workerIndex = 0; workerIndex < kWorkerCounts.size();
             ++workerIndex) {
            if (g_tileSweepWorkers != 0 &&
                kWorkerCounts[workerIndex] != g_tileSweepWorkers)
                continue;
            const CandidateSummary& summary = summaries[tileIndex][workerIndex];
            const std::string batchName = g_tileBatch == 0 ? "auto-4or8"
                : std::to_string(g_tileBatch);
            std::printf("%u,%u,%u,%u,%s,%u,%u,%llu,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%016llx,%llu,%llu,%llu,%llu,%llu\n",
                kTileSizes[tileIndex], scale, kWidth * scale,
                kHeight * scale, batchName.c_str(),
                kWorkerCounts[workerIndex],
                summary.effectiveWorkers,
                static_cast<unsigned long long>(summary.frames),
                median(summary.frameTimes),
                percentile(summary.frameTimes, 0.95),
                percentile(summary.frameTimes, 0.99),
                median(summary.pairedSpeedups),
                medianAbsoluteDeviation(summary.pairedSpeedups,
                                        median(summary.pairedSpeedups)),
                median(summary.configureTimes),
                median(summary.setupTimes),
                median(summary.rasterTimes),
                median(summary.shadingTimes),
                median(summary.resolveTimes),
                median(summary.postFilterTimes),
                static_cast<unsigned long long>(summary.checksum),
                static_cast<unsigned long long>(summary.stats.primitive_count),
                static_cast<unsigned long long>(summary.stats.tile_count),
                static_cast<unsigned long long>(summary.stats.covered_samples),
                static_cast<unsigned long long>(summary.stats.shaded_samples),
                static_cast<unsigned long long>(summary.stats.indexed_texel_reads));
        }
    }
    if (g_tileSweepWorkers != 0) {
        std::fprintf(stderr,
            "tile_sweep_verified cpu=\"%s\" logical=%u scale=%u tile_sizes=8|16|32 workers=%u pairs=%u batch=%s checksum=%016llx\n",
            cpu, logicalProcessors, scale, g_tileSweepWorkers,
            kTileSweepPairs, g_tileBatch == 0 ? "auto-4or8"
                : std::to_string(g_tileBatch).c_str(),
            static_cast<unsigned long long>(referenceChecksum));
    } else {
        std::fprintf(stderr,
            "tile_sweep_verified cpu=\"%s\" logical=%u scale=%u tile_sizes=8|16|32 workers=1|2|4|6|8 pairs=%u batch=%s checksum=%016llx\n",
            cpu, logicalProcessors, scale, kTileSweepPairs,
            g_tileBatch == 0 ? "auto-4or8"
                : std::to_string(g_tileBatch).c_str(),
            static_cast<unsigned long long>(referenceChecksum));
    }
    return true;
}

bool measureTileSweep(const char* cpu, uint32_t logicalProcessors,
                      const Workload& workload) {
    std::puts("tile_size,scale,width,height,tile_batch,requested_workers,effective_workers,frames,p50_ms,p95_ms,p99_ms,paired_speedup_p50,paired_speedup_mad,configure_p50_ms,setup_p50_ms,raster_p50_ms,material_shading_p50_ms,resolve_p50_ms,post_filter_p50_ms,checksum,primitive_count,tile_count,covered_samples,shaded_samples,indexed_texel_reads");
    bool ok = true;
    if (g_tileSweepScale != 0) {
        ok = runTileScale(cpu, logicalProcessors, g_tileSweepScale,
                          workload) && ok;
    } else {
        for (const uint32_t scale : {1u, 2u, 4u})
            ok = runTileScale(cpu, logicalProcessors, scale, workload) && ok;
    }
    g_tileSize = 16;
    return ok;
}

bool measurePaletteRebuild() {
    double configureMs = 0.0;
    uint32_t workers = 0;
    if (!configure(1, 1, configureMs, workers)) return false;
    Surface surface;
    const std::array<uint8_t, 768> originalPalette = g_palette;
    std::vector<double> times;
    times.reserve(9);
    for (uint32_t sample = 0; sample < 9; ++sample) {
        const uint32_t offset = sample + 1;
        for (size_t i = 0; i < g_palette.size(); ++i)
            g_palette[i] = static_cast<uint8_t>((originalPalette[i] + offset) % 64u);
        LARGE_INTEGER start{}, stop{};
        QueryPerformanceCounter(&start);
        const bool began = vk_enhanced_begin_frame(&surface.frame, surface.worker.get()) != 0;
        QueryPerformanceCounter(&stop);
        if (!began) {
            g_palette = originalPalette;
            return false;
        }
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());
        times.push_back(static_cast<double>(stop.QuadPart - start.QuadPart) *
                        1000.0 / static_cast<double>(g_qpcFrequency.QuadPart));
    }
    g_palette = originalPalette;
    const double p50 = median(times);
    std::fprintf(stderr,
        "palette_epoch_rebuild color_space=%s samples=%u p50_begin_frame_ms=%.4f mad_ms=%.4f\n",
        colorSpaceName(g_colorSpace), static_cast<unsigned>(times.size()),
        p50, medianAbsoluteDeviation(times, p50));
    return true;
}

bool renderMipCacheFrame(Surface& surface,
                         const VoodkaEnhancedTextureViewV1& view,
                         const VoodkaEnhancedTriangleInput& input,
                         const VoodkaEnhancedSamplerStateV1& sampler) {
    if (!vk_enhanced_begin_frame(&surface.frame, surface.worker.get()))
        return false;
    VoodkaRenderTriangle exact{};
    exact.flags = 1;
    VoodkaRenderMaterial material{};
    material.texture0 = view.pixels;
    vk_enhanced_submit_triangle_v1(surface.worker.get(), &exact, &material,
                                   &input, &view, &sampler);
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    return true;
}

double measureMipCacheFrame(Surface& surface,
                            const VoodkaEnhancedTextureViewV1& view,
                            const VoodkaEnhancedTriangleInput& input,
                            const VoodkaEnhancedSamplerStateV1& sampler,
                            bool& ok) {
    LARGE_INTEGER start{}, stop{};
    QueryPerformanceCounter(&start);
    ok = renderMipCacheFrame(surface, view, input, sampler);
    QueryPerformanceCounter(&stop);
    return static_cast<double>(stop.QuadPart - start.QuadPart) * 1000.0 /
           static_cast<double>(g_qpcFrequency.QuadPart);
}

bool renderFilterBenchmarkFrame(
    Surface& surface, const VoodkaEnhancedTextureViewV1& view,
    const VoodkaEnhancedTriangleInput& input,
    const VoodkaEnhancedSamplerStateV1& sampler, uint32_t repeats) {
    if (!vk_enhanced_begin_frame(&surface.frame, surface.worker.get()))
        return false;
    VoodkaRenderTriangle exact{};
    exact.flags = 1;
    VoodkaRenderMaterial material{};
    material.texture0 = view.pixels;
    for (uint32_t i = 0; i < repeats; ++i) {
        vk_enhanced_submit_triangle_v1(surface.worker.get(), &exact, &material,
                                       &input, &view, &sampler);
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    return true;
}

bool renderBudgetedFilterBenchmarkFrame(
    Surface& surface, const VoodkaEnhancedTextureViewV1& view,
    const VoodkaEnhancedTriangleInput& input,
    const VoodkaEnhancedSamplerStateV2& sampler, uint64_t probeBudget,
    uint32_t repeats) {
    const VoodkaEnhancedFrameQualityV1 quality{
        sizeof(VoodkaEnhancedFrameQualityV1),
        VK_ENHANCED_FRAME_QUALITY_VERSION_1, probeBudget};
    if (!vk_enhanced_begin_frame_v1(
            &surface.frame, surface.worker.get(), &quality))
        return false;
    VoodkaRenderTriangle exact{};
    exact.flags = 1;
    VoodkaRenderMaterial material{};
    material.texture0 = view.pixels;
    for (uint32_t i = 0; i < repeats; ++i)
        vk_enhanced_submit_triangle_v2(
            surface.worker.get(), &exact, &material, &input, &view, &sampler);
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    return true;
}

bool measureFilterBatch(
    Surface& surface, const VoodkaEnhancedTextureViewV1& view,
    const VoodkaEnhancedTriangleInput& input,
    const VoodkaEnhancedSamplerStateV1& sampler, uint32_t repeats,
    double& millisecondsPerFrame, uint64_t& expectedChecksum) {
    constexpr uint32_t warmupFrames = 2;
    constexpr uint32_t measuredFrames = 8;
    for (uint32_t i = 0; i < warmupFrames; ++i) {
        surface.reset();
        if (!renderFilterBenchmarkFrame(surface, view, input, sampler, repeats))
            return false;
    }

    LARGE_INTEGER start{}, stop{};
    QueryPerformanceCounter(&start);
    for (uint32_t i = 0; i < measuredFrames; ++i) {
        surface.reset();
        if (!renderFilterBenchmarkFrame(surface, view, input, sampler, repeats))
            return false;
        const uint64_t frameChecksum = checksum(surface.pixels);
        if (i == 0 && expectedChecksum == 0)
            expectedChecksum = frameChecksum;
        else if (frameChecksum != expectedChecksum)
            return false;
    }
    QueryPerformanceCounter(&stop);
    millisecondsPerFrame =
        static_cast<double>(stop.QuadPart - start.QuadPart) * 1000.0 /
        static_cast<double>(g_qpcFrequency.QuadPart) / measuredFrames;
    return true;
}

bool measureTrilinearFiltering() {
    constexpr uint32_t triangleRepeats = 48;
    constexpr uint32_t samples = 9;
    const VoodkaEnhancedRendererOptions options{
        VK_ENHANCED_RENDERER_TILED, 1, 0,
        VK_ENHANCED_FILTER_BILINEAR, 1, g_colorSpace};
    if (!vk_enhanced_configure(&options)) return false;

    std::vector<uint8_t> texture(256u * 256u);
    for (uint32_t y = 0; y < 256; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            texture[y * 256u + x] =
                static_cast<uint8_t>((x * 13u + y * 29u + (x ^ y)) & 0xffu);
    VoodkaEnhancedTextureViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENHANCED_TEXTURE_VIEW_VERSION_1;
    view.pixels = texture.data();
    view.byte_length = texture.size();
    view.width = 256;
    view.height = 256;
    view.row_stride = 256;
    view.format = VK_ENHANCED_TEXEL_INDEX8;
    view.palette_identity = 0x564f4f444b415452ull;
    view.palette_epoch = 1;

    VoodkaEnhancedTriangleInput input{};
    input.vertex[0] = makeVertex(128, 68, 5550, 16, 16);
    input.vertex[1] = makeVertex(192, 68, 5550, 240, 16);
    input.vertex[2] = makeVertex(128, 132, 5550, 16, 240);
    const VoodkaEnhancedSamplerStateV1 bilinearSampler{
        sizeof(VoodkaEnhancedSamplerStateV1),
        VK_ENHANCED_SAMPLER_STATE_VERSION_1,
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR,
        VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT};
    const VoodkaEnhancedSamplerStateV1 trilinearSampler{
        sizeof(VoodkaEnhancedSamplerStateV1),
        VK_ENHANCED_SAMPLER_STATE_VERSION_1,
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR,
        VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT};

    Surface coldSurface;
    coldSurface.reset();
    LARGE_INTEGER coldStart{}, coldStop{};
    QueryPerformanceCounter(&coldStart);
    if (!renderFilterBenchmarkFrame(coldSurface, view, input,
                                    trilinearSampler, triangleRepeats))
        return false;
    QueryPerformanceCounter(&coldStop);
    const double coldBuildMs =
        static_cast<double>(coldStop.QuadPart - coldStart.QuadPart) * 1000.0 /
        static_cast<double>(g_qpcFrequency.QuadPart);
    const uint64_t coldChecksum = checksum(coldSurface.pixels);

    Surface bilinearSurface;
    Surface trilinearSurface;
    std::vector<double> bilinearTimes;
    std::vector<double> trilinearTimes;
    bilinearTimes.reserve(samples);
    trilinearTimes.reserve(samples);
    uint64_t bilinearChecksum = 0;
    uint64_t trilinearChecksum = 0;
    for (uint32_t sample = 0; sample < samples; ++sample) {
        double bilinearMs = 0.0;
        double trilinearMs = 0.0;
        const bool trilinearFirst = (sample & 1u) != 0;
        const bool measured = trilinearFirst
            ? measureFilterBatch(trilinearSurface, view, input, trilinearSampler,
                                 triangleRepeats, trilinearMs, trilinearChecksum) &&
              measureFilterBatch(bilinearSurface, view, input, bilinearSampler,
                                 triangleRepeats, bilinearMs, bilinearChecksum)
            : measureFilterBatch(bilinearSurface, view, input, bilinearSampler,
                                 triangleRepeats, bilinearMs, bilinearChecksum) &&
              measureFilterBatch(trilinearSurface, view, input, trilinearSampler,
                                 triangleRepeats, trilinearMs, trilinearChecksum);
        if (!measured) return false;
        bilinearTimes.push_back(bilinearMs);
        trilinearTimes.push_back(trilinearMs);
    }
    const double bilinearMedian = median(bilinearTimes);
    const double trilinearMedian = median(trilinearTimes);
    char cpu[128]{};
    cpuBrand(cpu, sizeof(cpu));
    std::fprintf(stderr,
        "trilinear_filter cpu=%s color_space=%s backend=%s workload=48x64px_minified_triangles samples=%u frames_per_sample=8 cold_build_ms=%.4f bilinear_p50_ms=%.4f bilinear_mad_ms=%.4f trilinear_p50_ms=%.4f trilinear_mad_ms=%.4f overhead_percent=%.2f bilinear_checksum=%016llx trilinear_checksum=%016llx\n",
        cpu, colorSpaceName(g_colorSpace),
        filterBackendName(vk_enhanced_get_filter_backend()), samples, coldBuildMs,
        bilinearMedian, medianAbsoluteDeviation(bilinearTimes, bilinearMedian),
        trilinearMedian,
        medianAbsoluteDeviation(trilinearTimes, trilinearMedian),
        bilinearMedian > 0.0
            ? (trilinearMedian / bilinearMedian - 1.0) * 100.0 : 0.0,
        static_cast<unsigned long long>(bilinearChecksum),
        static_cast<unsigned long long>(trilinearChecksum));
    return bilinearChecksum != 0 && trilinearChecksum != 0 &&
           coldChecksum == trilinearChecksum;
}

bool measureAnisotropicBatch(
    Surface& surface, const VoodkaEnhancedTextureViewV1& view,
    const VoodkaEnhancedTriangleInput& input,
    const VoodkaEnhancedSamplerStateV1& sampler, uint32_t repeats,
    std::vector<double>& frameTimes, uint64_t& expectedChecksum) {
    constexpr uint32_t warmupFrames = 2;
    constexpr uint32_t measuredFrames = 8;
    for (uint32_t i = 0; i < warmupFrames; ++i) {
        surface.reset();
        if (!renderFilterBenchmarkFrame(surface, view, input, sampler, repeats))
            return false;
    }
    for (uint32_t i = 0; i < measuredFrames; ++i) {
        surface.reset();
        LARGE_INTEGER start{}, stop{};
        QueryPerformanceCounter(&start);
        if (!renderFilterBenchmarkFrame(surface, view, input, sampler, repeats))
            return false;
        QueryPerformanceCounter(&stop);
        frameTimes.push_back(
            static_cast<double>(stop.QuadPart - start.QuadPart) * 1000.0 /
            static_cast<double>(g_qpcFrequency.QuadPart));
        const uint64_t frameChecksum = checksum(surface.pixels);
        if (expectedChecksum == 0)
            expectedChecksum = frameChecksum;
        else if (frameChecksum != expectedChecksum)
            return false;
    }
    return true;
}

bool measureBudgetedAnisotropicBatch(
    Surface& surface, const VoodkaEnhancedTextureViewV1& view,
    const VoodkaEnhancedTriangleInput& input,
    const VoodkaEnhancedSamplerStateV2& sampler, uint64_t probeBudget,
    uint32_t repeats, std::vector<double>& frameTimes,
    uint64_t& expectedChecksum) {
    constexpr uint32_t warmupFrames = 2;
    constexpr uint32_t measuredFrames = 8;
    for (uint32_t i = 0; i < warmupFrames; ++i) {
        surface.reset();
        if (!renderBudgetedFilterBenchmarkFrame(
                surface, view, input, sampler, probeBudget, repeats))
            return false;
    }
    for (uint32_t i = 0; i < measuredFrames; ++i) {
        surface.reset();
        LARGE_INTEGER start{}, stop{};
        QueryPerformanceCounter(&start);
        if (!renderBudgetedFilterBenchmarkFrame(
                surface, view, input, sampler, probeBudget, repeats))
            return false;
        QueryPerformanceCounter(&stop);
        frameTimes.push_back(
            static_cast<double>(stop.QuadPart - start.QuadPart) * 1000.0 /
            static_cast<double>(g_qpcFrequency.QuadPart));
        const uint64_t frameChecksum = checksum(surface.pixels);
        if (expectedChecksum == 0)
            expectedChecksum = frameChecksum;
        else if (frameChecksum != expectedChecksum)
            return false;
    }
    return true;
}

bool measureAnisotropicFiltering() {
    constexpr uint32_t triangleRepeats = 48;
    constexpr uint32_t sampleBatches = 9;
    constexpr uint32_t framesPerBatch = 8;
    const VoodkaEnhancedRendererOptions options{
        VK_ENHANCED_RENDERER_TILED, 1, 0,
        VK_ENHANCED_FILTER_BILINEAR, 1, g_colorSpace};
    if (!vk_enhanced_configure(&options)) return false;

    std::vector<uint8_t> texture(256u * 256u);
    for (uint32_t y = 0; y < 256; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            texture[y * 256u + x] = ((x - y) & 1u) ? 63 : 0;
    VoodkaEnhancedTextureViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENHANCED_TEXTURE_VIEW_VERSION_1;
    view.pixels = texture.data();
    view.byte_length = texture.size();
    view.width = 256;
    view.height = 256;
    view.row_stride = 256;
    view.format = VK_ENHANCED_TEXEL_INDEX8;
    view.palette_identity = 0x564f4f444b414e42ull;
    view.palette_epoch = 1;

    VoodkaEnhancedTriangleInput input{};
    input.vertex[0] = makeVertex(128, 68, 5550, 20, 20);
    input.vertex[1] = makeVertex(192, 68, 5550, 236, 204);
    input.vertex[2] = makeVertex(128, 132, 5550, 204, 236);
    const VoodkaEnhancedSamplerStateV1 trilinearSampler{
        sizeof(VoodkaEnhancedSamplerStateV1),
        VK_ENHANCED_SAMPLER_STATE_VERSION_1,
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR,
        VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT};
    const VoodkaEnhancedSamplerStateV1 anisotropicSampler{
        sizeof(VoodkaEnhancedSamplerStateV1),
        VK_ENHANCED_SAMPLER_STATE_VERSION_1,
        VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
        VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT};
    constexpr uint64_t qualityBudget = 300000;
    const VoodkaEnhancedSamplerStateV2 budgetSampler{
        sizeof(VoodkaEnhancedSamplerStateV2),
        VK_ENHANCED_SAMPLER_STATE_VERSION_2,
        VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
        VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_MATERIAL_HINT_ORDINARY_COLOR};

    Surface coldSurface;
    coldSurface.reset();
    LARGE_INTEGER coldStart{}, coldStop{};
    QueryPerformanceCounter(&coldStart);
    if (!renderFilterBenchmarkFrame(coldSurface, view, input,
                                    anisotropicSampler, triangleRepeats))
        return false;
    QueryPerformanceCounter(&coldStop);
    const double coldFirstUseMs =
        static_cast<double>(coldStop.QuadPart - coldStart.QuadPart) * 1000.0 /
        static_cast<double>(g_qpcFrequency.QuadPart);
    const uint64_t coldChecksum = checksum(coldSurface.pixels);

    Surface trilinearSurface;
    Surface anisotropicSurface;
    Surface budgetedSurface;
    std::vector<double> trilinearTimes;
    std::vector<double> anisotropicTimes;
    std::vector<double> budgetedTimes;
    trilinearTimes.reserve(sampleBatches * framesPerBatch);
    anisotropicTimes.reserve(sampleBatches * framesPerBatch);
    budgetedTimes.reserve(sampleBatches * framesPerBatch);
    uint64_t trilinearChecksum = 0;
    uint64_t anisotropicChecksum = coldChecksum;
    uint64_t budgetedChecksum = 0;
    const auto runTrilinear = [&] {
        return measureAnisotropicBatch(
            trilinearSurface, view, input, trilinearSampler,
            triangleRepeats, trilinearTimes, trilinearChecksum);
    };
    const auto runAnisotropic = [&] {
        return measureAnisotropicBatch(
            anisotropicSurface, view, input, anisotropicSampler,
            triangleRepeats, anisotropicTimes, anisotropicChecksum);
    };
    const auto runBudgeted = [&] {
        return measureBudgetedAnisotropicBatch(
            budgetedSurface, view, input, budgetSampler, qualityBudget,
            triangleRepeats, budgetedTimes, budgetedChecksum);
    };
    for (uint32_t batch = 0; batch < sampleBatches; ++batch) {
        bool measured = false;
        switch (batch % 3u) {
        case 0:
            measured = runTrilinear() && runAnisotropic() && runBudgeted();
            break;
        case 1:
            measured = runAnisotropic() && runBudgeted() && runTrilinear();
            break;
        default:
            measured = runBudgeted() && runTrilinear() && runAnisotropic();
            break;
        }
        if (!measured) return false;
    }

    char cpu[128]{};
    cpuBrand(cpu, sizeof(cpu));
    const double trilinearP50 = median(trilinearTimes);
    const double anisotropicP50 = median(anisotropicTimes);
    const double budgetedP50 = median(budgetedTimes);
    std::fprintf(stderr,
        "anisotropic_filter cpu=%s color_space=%s backend=%s workload=48x64px_oblique_checker samples=%u frames_per_sample=%u probes=adaptive_1_2_4 quality_budget_extra_probe_pixels=%llu quality_budget_class=ordinary_color cold_first_use_ms=%.4f trilinear_p50_ms=%.4f trilinear_p95_ms=%.4f anisotropic_p50_ms=%.4f anisotropic_p95_ms=%.4f budgeted_p50_ms=%.4f budgeted_p95_ms=%.4f budgeted_overhead_vs_trilinear_percent=%.2f trilinear_checksum=%016llx anisotropic_checksum=%016llx budgeted_checksum=%016llx\n",
        cpu, colorSpaceName(g_colorSpace),
        filterBackendName(vk_enhanced_get_filter_backend()), sampleBatches,
        framesPerBatch,
        static_cast<unsigned long long>(qualityBudget), coldFirstUseMs,
        trilinearP50, percentile(trilinearTimes, 0.95),
        anisotropicP50, percentile(anisotropicTimes, 0.95),
        budgetedP50, percentile(budgetedTimes, 0.95),
        trilinearP50 > 0.0
            ? (budgetedP50 / trilinearP50 - 1.0) * 100.0 : 0.0,
        static_cast<unsigned long long>(trilinearChecksum),
        static_cast<unsigned long long>(anisotropicChecksum),
        static_cast<unsigned long long>(budgetedChecksum));
    return trilinearChecksum != 0 && anisotropicChecksum != 0 &&
           trilinearChecksum != anisotropicChecksum &&
           budgetedChecksum != 0 && anisotropicChecksum == coldChecksum &&
           budgetedP50 < anisotropicP50;
}

bool measureEwaFiltering() {
    constexpr uint32_t triangleRepeats = 24;
    constexpr uint32_t sampleBatches = 5;
    const VoodkaEnhancedRendererOptions options{
        VK_ENHANCED_RENDERER_TILED, 1, 0,
        VK_ENHANCED_FILTER_BILINEAR, 1, g_colorSpace};
    if (!vk_enhanced_configure(&options)) return false;

    std::vector<uint8_t> texture(256u * 256u);
    for (uint32_t y = 0; y < 256; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            texture[y * 256u + x] = ((x - y) & 1u) ? 63 : 0;
    VoodkaEnhancedTextureViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENHANCED_TEXTURE_VIEW_VERSION_1;
    view.pixels = texture.data();
    view.byte_length = texture.size();
    view.width = 256;
    view.height = 256;
    view.row_stride = 256;
    view.format = VK_ENHANCED_TEXEL_INDEX8;
    view.palette_identity = 0x564f4f444b414557ull;
    view.palette_epoch = 1;

    VoodkaEnhancedTriangleInput input{};
    input.vertex[0] = makeVertex(120, 60, 5550, 20, 20);
    input.vertex[1] = makeVertex(200, 60, 5550, 236, 204);
    input.vertex[2] = makeVertex(120, 140, 5550, 204, 236);
    const auto makeSampler = [](uint32_t filter) {
        return VoodkaEnhancedSamplerStateV1{
            sizeof(VoodkaEnhancedSamplerStateV1),
            VK_ENHANCED_SAMPLER_STATE_VERSION_1,
            filter,
            VK_ENHANCED_WRAP_REPEAT,
            VK_ENHANCED_WRAP_REPEAT};
    };
    const auto trilinearSampler =
        makeSampler(VK_ENHANCED_SAMPLER_FILTER_TRILINEAR);
    const auto anisotropicSampler =
        makeSampler(VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC);
    const auto ewaSampler = makeSampler(VK_ENHANCED_SAMPLER_FILTER_EWA);

    Surface trilinearSurface;
    Surface anisotropicSurface;
    Surface ewaSurface;
    std::vector<double> trilinearTimes;
    std::vector<double> anisotropicTimes;
    std::vector<double> ewaTimes;
    uint64_t trilinearChecksum = 0;
    uint64_t anisotropicChecksum = 0;
    uint64_t ewaChecksum = 0;
    const auto runTrilinear = [&] {
        return measureAnisotropicBatch(
            trilinearSurface, view, input, trilinearSampler,
            triangleRepeats, trilinearTimes, trilinearChecksum);
    };
    const auto runAnisotropic = [&] {
        return measureAnisotropicBatch(
            anisotropicSurface, view, input, anisotropicSampler,
            triangleRepeats, anisotropicTimes, anisotropicChecksum);
    };
    const auto runEwa = [&] {
        return measureAnisotropicBatch(
            ewaSurface, view, input, ewaSampler,
            triangleRepeats, ewaTimes, ewaChecksum);
    };
    for (uint32_t batch = 0; batch < sampleBatches; ++batch) {
        bool measured = false;
        switch (batch % 3u) {
        case 0:
            measured = runTrilinear() && runAnisotropic() && runEwa();
            break;
        case 1:
            measured = runAnisotropic() && runEwa() && runTrilinear();
            break;
        default:
            measured = runEwa() && runTrilinear() && runAnisotropic();
            break;
        }
        if (!measured) return false;
    }

    VoodkaEnhancedEwaStatsV1 ewaStats{};
    vk_enhanced_set_stats_enabled(1);
    ewaSurface.reset();
    const bool statsFrame = renderFilterBenchmarkFrame(
        ewaSurface, view, input, ewaSampler, triangleRepeats);
    VoodkaEnhancedRendererStats renderStats{};
    const bool haveRenderStats = vk_enhanced_get_last_stats(&renderStats) != 0;
    vk_enhanced_get_last_ewa_stats(&ewaStats);
    vk_enhanced_set_stats_enabled(0);
    if (!statsFrame || !haveRenderStats) return false;

    char cpu[128]{};
    cpuBrand(cpu, sizeof(cpu));
    const double trilinearP50 = median(trilinearTimes);
    const double anisotropicP50 = median(anisotropicTimes);
    const double ewaP50 = median(ewaTimes);
    std::fprintf(stderr,
        "ewa_filter cpu=%s color_space=%s backend=%s workload=24x64px_oblique_checker sample_batches=%u measured_frames_per_mode=%u tap_cap=%u ewa_mean_taps_per_sample=%.2f ewa_max_taps=%u ewa_fallback_samples=%llu trilinear_p50_ms=%.4f trilinear_p95_ms=%.4f anisotropic_p50_ms=%.4f anisotropic_p95_ms=%.4f ewa_p50_ms=%.4f ewa_p95_ms=%.4f ewa_overhead_vs_anisotropic_percent=%.2f shaded_samples=%llu trilinear_checksum=%016llx anisotropic_checksum=%016llx ewa_checksum=%016llx\n",
        cpu, colorSpaceName(g_colorSpace),
        filterBackendName(vk_enhanced_get_filter_backend()), sampleBatches,
        sampleBatches * 8u, VK_ENHANCED_EWA_MAX_TAPS,
        ewaStats.ewa_samples
            ? static_cast<double>(ewaStats.source_texel_taps) /
                  ewaStats.ewa_samples
            : 0.0,
        ewaStats.max_taps_per_sample,
        static_cast<unsigned long long>(ewaStats.fallback_samples),
        trilinearP50, percentile(trilinearTimes, 0.95),
        anisotropicP50, percentile(anisotropicTimes, 0.95),
        ewaP50, percentile(ewaTimes, 0.95),
        anisotropicP50 > 0.0
            ? (ewaP50 / anisotropicP50 - 1.0) * 100.0 : 0.0,
        static_cast<unsigned long long>(renderStats.shaded_samples),
        static_cast<unsigned long long>(trilinearChecksum),
        static_cast<unsigned long long>(anisotropicChecksum),
        static_cast<unsigned long long>(ewaChecksum));
    return trilinearChecksum != 0 && anisotropicChecksum != 0 &&
           ewaChecksum != 0 && ewaStats.ewa_samples > 0 &&
           ewaStats.max_taps_per_sample <= VK_ENHANCED_EWA_MAX_TAPS &&
           ewaStats.source_texel_taps <=
               ewaStats.ewa_samples * VK_ENHANCED_EWA_MAX_TAPS;
}

struct SimdFilterMetrics {
    std::vector<double> warmTimes;
    std::vector<double> coldTimes;
    uint64_t checksum = 0;
};

void flushCpuCaches(const std::vector<uint8_t>& buffer) {
    uint64_t sum = 0;
    for (size_t offset = 0; offset < buffer.size(); offset += 64)
        sum += buffer[offset];
    g_cacheFlushSink = sum;
}

bool measureColdFilterBatch(
    Surface& surface, const VoodkaEnhancedTextureViewV1& view,
    const VoodkaEnhancedTriangleInput& input,
    const VoodkaEnhancedSamplerStateV1& sampler, uint32_t repeats,
    const std::vector<uint8_t>& cacheFlush, std::vector<double>& times,
    uint64_t& expectedChecksum) {
    constexpr uint32_t measuredFrames = 6;
    for (uint32_t frame = 0; frame < measuredFrames; ++frame) {
        flushCpuCaches(cacheFlush);
        surface.reset();
        LARGE_INTEGER start{}, stop{};
        QueryPerformanceCounter(&start);
        if (!renderFilterBenchmarkFrame(surface, view, input, sampler, repeats))
            return false;
        QueryPerformanceCounter(&stop);
        times.push_back(static_cast<double>(stop.QuadPart - start.QuadPart) *
                        1000.0 / static_cast<double>(g_qpcFrequency.QuadPart));
        const uint64_t frameChecksum = checksum(surface.pixels);
        if (expectedChecksum == 0)
            expectedChecksum = frameChecksum;
        else if (frameChecksum != expectedChecksum)
            return false;
    }
    return true;
}

bool measureSimdFiltering(bool perspectiveOnly) {
    constexpr uint32_t triangleRepeats = 24;
    constexpr uint32_t backendBatches = 5;
    const uint32_t candidateBackends[] = {
        VK_ENHANCED_SIMD_BACKEND_SCALAR,
        VK_ENHANCED_SIMD_BACKEND_SSE2,
        VK_ENHANCED_SIMD_BACKEND_AVX2,
    };
    std::vector<uint32_t> backends;
    for (uint32_t backend : candidateBackends) {
        if (vk_enhanced_filter_backend_available(backend))
            backends.push_back(backend);
    }
    if (backends.empty()) return false;

    std::vector<uint8_t> texture(256u * 256u);
    for (uint32_t y = 0; y < 256; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            texture[y * 256u + x] =
                static_cast<uint8_t>((x * 13u + y * 29u + (x ^ y)) & 0xffu);
    VoodkaEnhancedTextureViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENHANCED_TEXTURE_VIEW_VERSION_1;
    view.pixels = texture.data();
    view.byte_length = texture.size();
    view.width = 256;
    view.height = 256;
    view.row_stride = 256;
    view.format = VK_ENHANCED_TEXEL_INDEX8;
    view.palette_identity = 0x53494d4442454e43ull;
    view.palette_epoch = 1;

    VoodkaEnhancedTriangleInput input{};
    input.vertex[0] = makeVertex(128, 68, 5550, 16, 16);
    input.vertex[1] = makeVertex(192, 68, 5550, 240, 16);
    input.vertex[2] = makeVertex(128, 132, 5550, 16, 240);
    const uint32_t filters[] = {
        VK_ENHANCED_SAMPLER_FILTER_NEAREST,
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR,
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR,
        VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
    };
    VoodkaEnhancedSamplerStateV1 samplers[4]{};
    for (uint32_t i = 0; i < std::size(filters); ++i) {
        samplers[i] = {sizeof(VoodkaEnhancedSamplerStateV1),
                       VK_ENHANCED_SAMPLER_STATE_VERSION_1, filters[i],
                       VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT};
    }

    const VoodkaEnhancedRendererOptions options{
        VK_ENHANCED_RENDERER_TILED, 1, 0,
        VK_ENHANCED_FILTER_BILINEAR, 1, g_colorSpace};
    if (!vk_enhanced_set_filter_backend(VK_ENHANCED_SIMD_BACKEND_SCALAR) ||
        !vk_enhanced_set_perspective_backend(
            VK_ENHANCED_SIMD_BACKEND_SCALAR) ||
        !vk_enhanced_configure(&options))
        return false;
    Surface surface;
    surface.reset();
    LARGE_INTEGER coldStart{}, coldStop{};
    QueryPerformanceCounter(&coldStart);
    if (!renderFilterBenchmarkFrame(surface, view, input, samplers[2],
                                    triangleRepeats))
        return false;
    QueryPerformanceCounter(&coldStop);
    const double coldMipBuildMs =
        static_cast<double>(coldStop.QuadPart - coldStart.QuadPart) * 1000.0 /
        static_cast<double>(g_qpcFrequency.QuadPart);

    if (!vk_enhanced_set_filter_backend(VK_ENHANCED_SIMD_BACKEND_AUTO) ||
        !vk_enhanced_set_perspective_backend(
            VK_ENHANCED_SIMD_BACKEND_AUTO) ||
        !vk_enhanced_configure(&options))
        return false;
    const uint32_t automaticBackend = vk_enhanced_get_filter_backend();

    // A 64 MiB streaming read evicts the small test texture from the host's
    // last-level cache before each cold-cache timing sample. The eviction work
    // itself is outside the measured render interval.
    std::vector<uint8_t> cacheFlush(64u * 1024u * 1024u, 0x5a);
    std::array<std::array<SimdFilterMetrics, 4>, 3> metrics{};
    std::array<uint64_t, 4> scalarChecksums{};

    for (uint32_t batch = 0; batch < backendBatches; ++batch) {
        for (uint32_t backendOffset = 0; backendOffset < backends.size();
             ++backendOffset) {
            const uint32_t backend =
                backends[(batch + backendOffset) % backends.size()];
            if (!(perspectiveOnly
                      ? (vk_enhanced_set_filter_backend(
                             VK_ENHANCED_SIMD_BACKEND_SCALAR) &&
                         vk_enhanced_set_perspective_backend(backend))
                      : vk_enhanced_set_filter_backend(backend)) ||
                !vk_enhanced_configure(&options))
                return false;
            const uint32_t backendSlot = backend - 1u;
            for (uint32_t filterOffset = 0; filterOffset < 4; ++filterOffset) {
                const uint32_t filterIndex = (batch + filterOffset) % 4u;
                SimdFilterMetrics& result = metrics[backendSlot][filterIndex];
                surface.reset();
                if (!measureAnisotropicBatch(
                        surface, view, input, samplers[filterIndex],
                        triangleRepeats, result.warmTimes, result.checksum) ||
                    !measureColdFilterBatch(
                        surface, view, input, samplers[filterIndex],
                        triangleRepeats, cacheFlush, result.coldTimes,
                        result.checksum))
                    return false;
                if (backend == VK_ENHANCED_SIMD_BACKEND_SCALAR) {
                    scalarChecksums[filterIndex] = result.checksum;
                } else if (scalarChecksums[filterIndex] != result.checksum) {
                    return false;
                }
            }
        }
    }

    char cpu[128]{};
    cpuBrand(cpu, sizeof(cpu));
    std::fprintf(stderr,
        "simd_filter_benchmark cpu=%s color_space=%s workload=%s kernel_scope=%s color_backend=%s cold_mip_build_ms=%.4f cache_flush_bytes=%zu warm_frames_per_backend_filter=%zu cold_frames_per_backend_filter=%zu automatic_backend=%s\n",
        cpu, colorSpaceName(g_colorSpace),
        perspectiveOnly ? "48x64px_steep_perspective_index8"
                        : "48x64px_minified_index8",
        perspectiveOnly ? "perspective_only" : "color_only",
        perspectiveOnly ? "scalar" : "selected",
        coldMipBuildMs, cacheFlush.size(),
        metrics[0][0].warmTimes.size(), metrics[0][0].coldTimes.size(),
        filterBackendName(automaticBackend));
    for (uint32_t backend : backends) {
        const uint32_t backendSlot = backend - 1u;
        for (uint32_t filterIndex = 0; filterIndex < 4; ++filterIndex) {
            const SimdFilterMetrics& result = metrics[backendSlot][filterIndex];
            const double warmP50 = median(result.warmTimes);
            const double coldP50 = median(result.coldTimes);
            std::fprintf(stderr,
                "simd_filter cpu=%s color_space=%s %s=%s filter=%s warm_p50_ms=%.4f warm_p95_ms=%.4f cold_cache_p50_ms=%.4f cold_cache_p95_ms=%.4f checksum=%016llx\n",
                cpu, colorSpaceName(g_colorSpace),
                perspectiveOnly ? "perspective_backend" : "color_backend",
                filterBackendName(backend),
                filterName(filters[filterIndex]), warmP50,
                percentile(result.warmTimes, 0.95), coldP50,
                percentile(result.coldTimes, 0.95),
                static_cast<unsigned long long>(result.checksum));
        }
    }
    return std::all_of(scalarChecksums.begin(), scalarChecksums.end(),
                       [](uint64_t value) { return value != 0; });
}

bool measureGeneratedMipCache() {
    const VoodkaEnhancedRendererOptions options{
        VK_ENHANCED_RENDERER_TILED, 1, 0,
        VK_ENHANCED_FILTER_BILINEAR, 1, g_colorSpace};
    if (!vk_enhanced_configure(&options)) return false;

    std::vector<uint8_t> texture(256u * 256u);
    for (uint32_t y = 0; y < 256; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            texture[y * 256u + x] =
                static_cast<uint8_t>((x * 13u + y * 29u + (x ^ y)) & 0xffu);
    VoodkaEnhancedTextureViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENHANCED_TEXTURE_VIEW_VERSION_1;
    view.pixels = texture.data();
    view.byte_length = texture.size();
    view.width = 256;
    view.height = 256;
    view.row_stride = 256;
    view.format = VK_ENHANCED_TEXEL_INDEX8;
    view.palette_identity = 0x564f4f444b41424full;
    view.palette_epoch = 1;
    const VoodkaEnhancedSamplerStateV1 sampler{
        sizeof(VoodkaEnhancedSamplerStateV1),
        VK_ENHANCED_SAMPLER_STATE_VERSION_1,
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR,
        VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT};
    VoodkaEnhancedTriangleInput input{};
    input.vertex[0] = makeVertex(24, 24, 5550, 0, 0);
    input.vertex[1] = makeVertex(296, 32, 5550, 255, 0);
    input.vertex[2] = makeVertex(160, 184, 5550, 128, 255);
    Surface surface;
    bool ok = false;
    const double coldMs = measureMipCacheFrame(
        surface, view, input, sampler, ok);
    if (!ok) return false;
    const uint64_t warmChecksum = checksum(surface.pixels);

    std::vector<double> warmTimes;
    warmTimes.reserve(9);
    for (uint32_t sample = 0; sample < 9; ++sample) {
        const double elapsed = measureMipCacheFrame(
            surface, view, input, sampler, ok);
        if (!ok || checksum(surface.pixels) != warmChecksum) return false;
        warmTimes.push_back(elapsed);
    }

    const std::array<uint8_t, 768> originalPalette = g_palette;
    std::vector<double> fadeTimes;
    fadeTimes.reserve(9);
    for (uint32_t sample = 0; sample < 9; ++sample) {
        const uint32_t offset = sample + 1;
        for (size_t i = 0; i < g_palette.size(); ++i)
            g_palette[i] = static_cast<uint8_t>((originalPalette[i] + offset) % 64u);
        const double elapsed = measureMipCacheFrame(
            surface, view, input, sampler, ok);
        if (!ok) {
            g_palette = originalPalette;
            return false;
        }
        fadeTimes.push_back(elapsed);
    }
    g_palette = originalPalette;

    VoodkaEnhancedMipCacheStats stats{};
    vk_enhanced_get_mip_cache_stats(&stats);
    const double warmMedian = median(warmTimes);
    const double fadeMedian = median(fadeTimes);
    std::fprintf(stderr,
        "generated_mip_cache color_space=%s base=256x256 payload_bytes=%llu entries=%llu builds=%llu hits=%llu cold_frame_ms=%.4f warm_p50_ms=%.4f warm_mad_ms=%.4f palette_fade_p50_ms=%.4f palette_fade_mad_ms=%.4f\n",
        colorSpaceName(g_colorSpace),
        static_cast<unsigned long long>(stats.bytes),
        static_cast<unsigned long long>(stats.entries),
        static_cast<unsigned long long>(stats.builds),
        static_cast<unsigned long long>(stats.hits), coldMs, warmMedian,
        medianAbsoluteDeviation(warmTimes, warmMedian), fadeMedian,
        medianAbsoluteDeviation(fadeTimes, fadeMedian));
    return stats.builds >= 10 && stats.hits >= 9 &&
           stats.bytes <= 8u * 1024u * 1024u;
}

} // namespace

extern "C" void vk_get_palette(uint8_t* rgb768) {
    std::memcpy(rgb768, g_palette.data(), g_palette.size());
}

namespace {

void benchmarkExactFallback(VoodkaRenderWorkerContext*,
                            const VoodkaRenderTriangle*,
                            const VoodkaRenderMaterial*) {}

const VoodkaEnhancedProjectedMaterialProfileV1 kLightingBenchMaterialProfile{
    sizeof(VoodkaEnhancedProjectedMaterialProfileV1),
    VK_ENHANCED_PROJECTED_MATERIAL_PROFILE_VERSION_1,
    256, 256, 256, 0, 0, 0,
    VK_ENHANCED_PROJECTED_UV_ATTR0,
    VK_ENHANCED_PROJECTED_UV_ATTR0,
    VK_ENHANCED_PROJECTED_MATERIAL_INDEXED,
    VK_ENHANCED_PROJECTED_FILTER_INHERIT,
    VK_ENHANCED_WRAP_REPEAT,
    VK_ENHANCED_WRAP_REPEAT,
    {0, 0},
};

const VoodkaEnhancedProjectedSceneProfileV1 kLightingBenchSceneProfile{
    sizeof(VoodkaEnhancedProjectedSceneProfileV1),
    VK_ENHANCED_PROJECTED_SCENE_PROFILE_VERSION_1,
    VK_RENDER_SCENE_P1, 1, 0, 0, &kLightingBenchMaterialProfile,
    benchmarkExactFallback,
};

} // namespace

extern "C" const VoodkaEnhancedProjectedSceneProfileV1*
vk_render_get_enhanced_projected_scene_profile_v1(uint32_t sceneId) {
    // The standalone lighting fixture needs the public camera-space frame
    // contract, but does not link the demo's scene callbacks.
    return sceneId == VK_RENDER_SCENE_P1 ? &kLightingBenchSceneProfile
                                         : nullptr;
}

extern "C" void vk_tm_face(VoodkaRenderWorkerContext*,
                            const VoodkaRenderTriangle*,
                            const VoodkaRenderMaterial*) {
    // The deterministic benchmark input stays on the enhanced path.
}

int main(int argc, char** argv) {
    if (!QueryPerformanceFrequency(&g_qpcFrequency)) return 2;
    bool paletteOnly = false;
    bool mipCacheOnly = false;
    bool trilinearOnly = false;
    bool anisotropicOnly = false;
    bool ewaOnly = false;
    bool simdOnly = false;
    bool perspectiveOnly = false;
    bool tileSweep = false;
    bool outputModes = false;
    bool aaBenchmark = false;
    bool lightingOnly = false;
    bool visibilityOnly = false;
    bool shadowsOnly = false;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--palette-only") {
            paletteOnly = true;
        } else if (argument == "--mip-cache") {
            mipCacheOnly = true;
        } else if (argument == "--trilinear") {
            trilinearOnly = true;
        } else if (argument == "--anisotropic") {
            anisotropicOnly = true;
        } else if (argument == "--ewa") {
            ewaOnly = true;
        } else if (argument == "--simd") {
            simdOnly = true;
        } else if (argument == "--perspective") {
            perspectiveOnly = true;
        } else if (argument == "--tile-sweep") {
            tileSweep = true;
        } else if (argument == "--tile-scale" && i + 1 < argc) {
            const std::string value = argv[++i];
            if (value != "1" && value != "2" && value != "4") {
                std::fprintf(stderr, "invalid tile-sweep scale: %s\n",
                             value.c_str());
                return 2;
            }
            g_tileSweepScale = static_cast<uint32_t>(std::stoul(value));
        } else if (argument == "--tile-workers" && i + 1 < argc) {
            const std::string value = argv[++i];
            if (value != "1" && value != "2" && value != "4" &&
                value != "6" && value != "8") {
                std::fprintf(stderr, "invalid tile-sweep worker count: %s\n",
                             value.c_str());
                return 2;
            }
            g_tileSweepWorkers = static_cast<uint32_t>(std::stoul(value));
        } else if (argument == "--tile-batch" && i + 1 < argc) {
            const std::string value = argv[++i];
            if (value != "1" && value != "2" && value != "4" &&
                value != "8") {
                std::fprintf(stderr, "invalid tile claim batch size: %s\n",
                             value.c_str());
                return 2;
            }
            g_tileBatch = static_cast<uint32_t>(std::stoul(value));
        } else if (argument == "--output-modes") {
            outputModes = true;
        } else if (argument == "--aa") {
            aaBenchmark = true;
        } else if (argument == "--lighting") {
            lightingOnly = true;
        } else if (argument == "--visibility") {
            visibilityOnly = true;
        } else if (argument == "--shadows") {
            shadowsOnly = true;
        } else if (argument == "--color-space" && i + 1 < argc) {
            const std::string value = argv[++i];
            if (value == "compatibility")
                g_colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
            else if (value == "display")
                g_colorSpace = VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB;
            else if (value == "linear")
                g_colorSpace = VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT;
            else {
                std::fprintf(stderr, "invalid color space: %s\n", value.c_str());
                return 2;
            }
        } else {
            std::fprintf(stderr,
                "usage: enhanced_renderer_bench [--color-space compatibility|display|linear] [--tile-batch 1|2|4|8] [--palette-only|--mip-cache|--trilinear|--anisotropic|--ewa|--simd|--perspective|--tile-sweep|--output-modes|--aa|--lighting|--visibility|--shadows]\n");
            return 2;
        }
    }
    if ((g_tileSweepScale != 0 || g_tileSweepWorkers != 0) && !tileSweep) {
        std::fprintf(stderr,
            "--tile-scale and --tile-workers require --tile-sweep\n");
        return 2;
    }
    makePalette();
    if (lightingOnly) {
        SYSTEM_INFO systemInfo{};
        GetSystemInfo(&systemInfo);
        char cpu[128]{};
        cpuBrand(cpu, sizeof(cpu));
        std::fprintf(stderr,
            "Enhanced renderer lighting benchmark: CPU=%s logical=%u build=%s "
            "lighting=GGX-forward-plus-and-brute-force-and-visibility output=RGBA8-sRGB audio=disabled "
            "single_light_warmup=5 single_light_frames=31 "
            "crossover_warmup_pairs=3 crossover_pairs=15 workers=1,2,4 "
            "timing=QPC checksum=byte-exact-RGBA\n",
            cpu, systemInfo.dwNumberOfProcessors, buildConfigurationName());
        return measureLightingRenderer(cpu, systemInfo.dwNumberOfProcessors) &&
               measureForwardPlusCrossover(
                   cpu, systemInfo.dwNumberOfProcessors) &&
               measureVisibilityCrossover(
                   cpu, systemInfo.dwNumberOfProcessors)
            ? 0 : 1;
    }
    if (visibilityOnly) {
        SYSTEM_INFO systemInfo{};
        GetSystemInfo(&systemInfo);
        char cpu[128]{};
        cpuBrand(cpu, sizeof(cpu));
        std::fprintf(stderr,
            "Enhanced renderer visibility benchmark: CPU=%s logical=%u build=%s "
            "renderer=enhanced-reference material=GGX output=RGBA8-sRGB audio=disabled "
            "warmup_pairs=3 measured_pairs=15 layers=4,8,16 workers=1,4 "
            "timing=QPC order=alternating checksum=repeatable-per-mode\n",
            cpu, systemInfo.dwNumberOfProcessors, buildConfigurationName());
        return measureVisibilityCrossover(
            cpu, systemInfo.dwNumberOfProcessors) ? 0 : 1;
    }
    if (shadowsOnly) {
        SYSTEM_INFO systemInfo{};
        GetSystemInfo(&systemInfo);
        char cpu[128]{};
        cpuBrand(cpu, sizeof(cpu));
        std::fprintf(stderr,
            "Enhanced renderer shadow-filter benchmark: CPU=%s logical=%u build=%s "
            "renderer=enhanced-reference lighting=linear output=RGBA8-sRGB "
            "audio=disabled warmup_pairs=3 measured_pairs=15 workers=1,4 "
            "profiles=L8-hard,L9-three-cascade-3x3-PCF fixture=4 opaque triangles map=256x256 order=alternating "
            "timing=QPC checksums=static-dynamic-byte-exact\n",
            cpu, systemInfo.dwNumberOfProcessors, buildConfigurationName());
        return measureShadowCache(cpu, systemInfo.dwNumberOfProcessors) ? 0 : 1;
    }
    if (paletteOnly) return measurePaletteRebuild() ? 0 : 1;
    if (mipCacheOnly) return measureGeneratedMipCache() ? 0 : 1;
    if (trilinearOnly) return measureTrilinearFiltering() ? 0 : 1;
    if (anisotropicOnly) return measureAnisotropicFiltering() ? 0 : 1;
    if (ewaOnly) return measureEwaFiltering() ? 0 : 1;
    if (simdOnly) return measureSimdFiltering(false) ? 0 : 1;
    if (perspectiveOnly) return measureSimdFiltering(true) ? 0 : 1;
    Workload workload = makeWorkload();
    for (TriangleJob& job : workload.triangles)
        job.material.texture0 = workload.texture.data();
    SYSTEM_INFO systemInfo{};
    GetSystemInfo(&systemInfo);
    const uint32_t logicalProcessors = systemInfo.dwNumberOfProcessors;
    char cpu[128]{};
    cpuBrand(cpu, sizeof(cpu));

    if (tileSweep) {
        std::fprintf(stderr,
            "Enhanced renderer tile sweep: CPU=%s logical=%u build=%s color-space=%s "
            "renderer=enhanced-reference audio=disabled warmup_frames=%u pairs=%u "
            "qpc_hz=%lld output_validation=byte-exact-pixels-checksum-work\n",
            cpu, logicalProcessors,
            buildConfigurationName(), colorSpaceName(g_colorSpace),
            kWarmupFrames, kTileSweepPairs,
            static_cast<long long>(g_qpcFrequency.QuadPart));
        return measureTileSweep(cpu, logicalProcessors, workload) ? 0 : 1;
    }

    if (outputModes) {
        std::fprintf(stderr,
            "Enhanced renderer output-mode benchmark: CPU=%s logical=%u build=%s "
            "color-space=%s renderer=enhanced-reference audio=disabled "
            "warmup_frames=%u samples=%u strategy=sequential-unpaired "
            "qpc_hz=%lld output_validation=repeat-checksum\n",
            cpu, logicalProcessors,
            buildConfigurationName(), colorSpaceName(g_colorSpace),
            kWarmupFrames, kOutputModeSamples,
            static_cast<long long>(g_qpcFrequency.QuadPart));
        return measureOutputModes(cpu, logicalProcessors, workload) ? 0 : 1;
    }

    if (aaBenchmark) {
        std::fprintf(stderr,
            "Enhanced renderer AA benchmark: CPU=%s logical=%u build=%s "
            "color-space=%s renderer=enhanced-reference audio=disabled "
            "warmup_frames=%u order-balanced-blocks=%u qpc_hz=%lld "
            "output_validation=repeat-checksum uncertainty=median+p95+batch-MAD\n",
            cpu, logicalProcessors,
            buildConfigurationName(), colorSpaceName(g_colorSpace),
            kWarmupFrames, kAAModePairs,
            static_cast<long long>(g_qpcFrequency.QuadPart));
        return measureAAModes(cpu, logicalProcessors, workload) ? 0 : 1;
    }

    std::fprintf(stderr,
        "Enhanced renderer benchmark: CPU=%s logical=%u build=%s color-space=%s "
        "renderer=enhanced-reference audio=disabled warmup_frames=%u "
        "paired_batches=%u qpc_hz=%lld output_validation=parallel-and-repeat-checksum\n",
        cpu, logicalProcessors,
        buildConfigurationName(),
        colorSpaceName(g_colorSpace),
        kWarmupFrames, kPairs,
        static_cast<long long>(g_qpcFrequency.QuadPart));
    std::puts("cpu,color_space,logical_processors,scale,width,height,workload,tile_batch,requested_workers,effective_workers,median_ms_per_frame,p95_ms_per_frame,mad_ms_per_frame,median_speedup,mad_speedup,configure_ms,process_cpu_ms_per_frame,busy_cores,cpu_util_percent,worker_task_distribution,worker_cpu_ms_per_frame_distribution,worker_wall_ms_per_frame_distribution,worker_cpu_cycles_per_frame_distribution,checksum,primitive_count,tile_count,covered_samples,shaded_samples,nearest_samples,bilinear_samples,indexed_texel_reads");

    bool ok = true;
    for (const uint32_t scale : {1u, 2u, 4u})
        ok = runScale(cpu, logicalProcessors, scale, workload) && ok;
    ok = measurePaletteRebuild() && ok;
    return ok ? 0 : 1;
}
