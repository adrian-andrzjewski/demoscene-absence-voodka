#include "enhanced_renderer.h"
#include "geometry_pipeline.h"
#include "enhanced_tile_binner.h"
#include "render_resource_adapter.h"
#include "scene_geometry_policy.h"
#include "demo_render_contract.h"
#include "demo_compatibility_abi.h"
#include "software_sprite_compositor.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <thread>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr uint32_t kWidth = VK_RENDER_WIDTH;
constexpr uint32_t kHeight = VK_RENDER_HEIGHT;
constexpr uint32_t kPitch = kWidth + 16;
constexpr size_t kGuardBytes = 32;
constexpr uint8_t kGuardValue = 0xa5;
constexpr double kDepthOffset = 185.0 * 16.0;
constexpr std::array<int, 3> kSimpleX{60, 260, 160};
constexpr std::array<int, 3> kSimpleY{60, 60, 160};

std::array<uint8_t, 768> g_palette{};
int g_exactFallbackCalls = 0;
std::array<int, 4> g_projectedFallbackCalls{};
std::vector<uint32_t> g_projectedFallbackOrder;
struct ExactFallbackTarget {
    uint8_t* pixels = nullptr;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t pitch = 0;
};
ExactFallbackTarget g_exactFallbackTarget{};

void setGrayPalette() {
    for (uint32_t i = 0; i < 256; ++i) {
        g_palette[i * 3 + 0] = static_cast<uint8_t>(i);
        g_palette[i * 3 + 1] = static_cast<uint8_t>(i);
        g_palette[i * 3 + 2] = static_cast<uint8_t>(i);
    }
}

void setFilterPalette() {
    g_palette.fill(0);
    g_palette[9 * 3 + 0] = 240;
    g_palette[10 * 3 + 0] = 255;
    g_palette[100 * 3 + 0] = 128;
    g_palette[100 * 3 + 2] = 128;
    g_palette[199 * 3 + 2] = 240;
    g_palette[200 * 3 + 2] = 255;
}

void setVgaPalette() {
    for (uint32_t i = 0; i < 256; ++i) {
        g_palette[i * 3 + 0] = static_cast<uint8_t>(i % 64u);
        g_palette[i * 3 + 1] = static_cast<uint8_t>((i * 17u) % 64u);
        g_palette[i * 3 + 2] = static_cast<uint8_t>((i * 31u) % 64u);
    }
}

std::vector<uint8_t> solidTexture(uint8_t color) {
    return std::vector<uint8_t>(256u * 256u, color);
}

struct Surface {
    explicit Surface(uint8_t background)
        : storage(kGuardBytes + static_cast<size_t>(kPitch) * kHeight + kGuardBytes,
                  kGuardValue),
          pixels(storage.data() + kGuardBytes),
          worker(std::make_unique<VoodkaRenderWorkerContext>()) {
        for (uint32_t y = 0; y < kHeight; ++y)
            std::fill_n(pixels + static_cast<size_t>(y) * kPitch,
                        kWidth, background);
        frame.backbuffer = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(pixels));
        frame.palette = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(g_palette.data()));
        frame.width = kWidth;
        frame.height = kHeight;
        frame.pitch = kPitch;
        worker->frame = &frame;
        worker->scratch_bytes = VK_RENDER_WORKER_SCRATCH_BYTES;
    }

    uint8_t at(uint32_t x, uint32_t y) const {
        return pixels[static_cast<size_t>(y) * kPitch + x];
    }

    bool guardsIntact() const {
        if (!std::all_of(storage.begin(), storage.begin() + kGuardBytes,
                         [](uint8_t v) { return v == kGuardValue; }))
            return false;
        for (uint32_t y = 0; y < kHeight; ++y) {
            const uint8_t* padding = pixels + static_cast<size_t>(y) * kPitch + kWidth;
            if (!std::all_of(padding, padding + (kPitch - kWidth),
                             [](uint8_t v) { return v == kGuardValue; }))
                return false;
        }
        const uint8_t* tail = pixels + static_cast<size_t>(kPitch) * kHeight;
        return std::all_of(tail, storage.data() + storage.size(),
                           [](uint8_t v) { return v == kGuardValue; });
    }

    std::vector<uint8_t> logicalPixels() const {
        std::vector<uint8_t> result(static_cast<size_t>(kWidth) * kHeight);
        for (uint32_t y = 0; y < kHeight; ++y)
            std::memcpy(result.data() + static_cast<size_t>(y) * kWidth,
                        pixels + static_cast<size_t>(y) * kPitch, kWidth);
        return result;
    }

    std::vector<uint8_t> storage;
    uint8_t* pixels;
    VoodkaRenderFrameContext frame{};
    std::unique_ptr<VoodkaRenderWorkerContext> worker;
};

struct ProjectedVertex {
    int screenX;
    int screenY;
    int depth;
    double u;
    double v;
};

struct TriangleJob {
    VoodkaEnhancedTriangleInput input{};
    const uint8_t* texture = nullptr;
};

struct PointJob {
    int32_t camera[3]{};
    int32_t screen[2]{};
    uint32_t color = 0;
};

double referenceShade(const VoodkaEnhancedTriangleInput& input);

struct Options {
    uint32_t scale = 1;
    uint32_t zbuffer = 0;
    uint32_t filter = VK_ENHANCED_FILTER_NEAREST;
    uint32_t workers = 1;
    bool failWorkerStart = false;
    bool scalarUvOracle = false;
    uint32_t colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
};

struct ScalarUvOracleScope {
    explicit ScalarUvOracleScope(bool enabled) {
        vk_enhanced_test_set_scalar_uv_oracle(enabled ? 1 : 0);
    }
    ~ScalarUvOracleScope() { vk_enhanced_test_set_scalar_uv_oracle(0); }
};

struct RendererStatsScope {
    RendererStatsScope() { vk_enhanced_set_stats_enabled(1); }
    ~RendererStatsScope() { vk_enhanced_set_stats_enabled(0); }
};

bool sameRenderCounts(const VoodkaEnhancedRendererStats& a,
                      const VoodkaEnhancedRendererStats& b) {
    return a.primitive_count == b.primitive_count &&
           a.covered_samples == b.covered_samples &&
           a.shaded_samples == b.shaded_samples &&
           a.nearest_samples == b.nearest_samples &&
           a.bilinear_samples == b.bilinear_samples &&
           a.indexed_texel_reads == b.indexed_texel_reads &&
           a.fallback == b.fallback;
}

uint64_t tileGridCount(uint32_t scale, uint32_t tileSize) {
    const uint32_t width = kWidth * scale;
    const uint32_t height = kHeight * scale;
    const uint32_t tilesX = (width + tileSize - 1) / tileSize;
    const uint32_t tilesY = (height + tileSize - 1) / tileSize;
    return static_cast<uint64_t>(tilesX) * tilesY;
}

VoodkaEnhancedVertexInput makeVertex(const ProjectedVertex& p) {
    const int32_t x = static_cast<int32_t>(std::lround(
        (p.screenX - 160.0) * p.depth / 185.0));
    const int32_t y = static_cast<int32_t>(std::lround(
        (p.screenY - 100.0) * p.depth / 185.0));
    const uint32_t u = static_cast<uint32_t>(std::lround(p.u * 256.0)) & 0xffffu;
    const uint32_t v = static_cast<uint32_t>(std::lround(p.v * 256.0)) & 0xffffu;
    return {x, y, static_cast<int32_t>(p.depth - kDepthOffset), u | (v << 16)};
}

VoodkaEnhancedTriangleInput makeTriangle(
    const ProjectedVertex& a, const ProjectedVertex& b,
    const ProjectedVertex& c) {
    VoodkaEnhancedTriangleInput result{};
    result.vertex[0] = makeVertex(a);
    result.vertex[1] = makeVertex(b);
    result.vertex[2] = makeVertex(c);
    return result;
}

VoodkaEnhancedTriangleInput simpleTriangle(int depth, double u = 0.0,
                                           double v = 0.0) {
    return makeTriangle({kSimpleX[0], kSimpleY[0], depth, u, v},
                        {kSimpleX[1], kSimpleY[1], depth, u, v},
                        {kSimpleX[2], kSimpleY[2], depth, u, v});
}

struct DepthReferenceVertex {
    double x = 0.0;
    double y = 0.0;
    double depth = 0.0;
};

bool depthReferenceAt(const TriangleJob& job, double sampleX,
                      double sampleY, double& reciprocalDepth,
                      double& minimumWeight) {
    DepthReferenceVertex vertex[3]{};
    for (size_t i = 0; i < 3; ++i) {
        const VoodkaEnhancedVertexInput& source = job.input.vertex[i];
        const double depth = static_cast<double>(source.camera_z) + kDepthOffset;
        if (!(depth > 0.0) || !std::isfinite(depth)) return false;
        vertex[i] = {160.0 + 185.0 * source.camera_x / depth,
                     100.0 + 185.0 * source.camera_y / depth, depth};
    }
    const DepthReferenceVertex& a = vertex[0];
    const DepthReferenceVertex& b = vertex[1];
    const DepthReferenceVertex& c = vertex[2];
    const double area = (b.x - a.x) * (c.y - a.y) -
                        (b.y - a.y) * (c.x - a.x);
    if (std::abs(area) < 1.0e-12) return false;
    const double w0 = ((b.x - sampleX) * (c.y - sampleY) -
                       (b.y - sampleY) * (c.x - sampleX)) / area;
    const double w1 = ((c.x - sampleX) * (a.y - sampleY) -
                       (c.y - sampleY) * (a.x - sampleX)) / area;
    const double w2 = 1.0 - w0 - w1;
    minimumWeight = std::min({w0, w1, w2});
    if (minimumWeight < -1.0e-10) return false;
    reciprocalDepth = w0 / a.depth + w1 / b.depth + w2 / c.depth;
    return reciprocalDepth > 0.0 && std::isfinite(reciprocalDepth);
}

struct DoubleCameraVertex {
    double x = 0.0;
    double y = 0.0;
    double depth = 0.0;
};

double referenceClipDistance(const DoubleCameraVertex& vertex,
                             unsigned plane) {
    constexpr double nearDepth = 185.0 * 16.0 + 1.0;
    constexpr double farDepth = 262144.0;
    switch (plane) {
    case 0: return vertex.depth - nearDepth;
    case 1: return farDepth - vertex.depth;
    case 2: return vertex.x + (160.0 / 185.0) * vertex.depth;
    case 3: return ((320.0 - 160.0) / 185.0) * vertex.depth - vertex.x;
    case 4: return vertex.y + (100.0 / 185.0) * vertex.depth;
    case 5: return ((200.0 - 100.0) / 185.0) * vertex.depth - vertex.y;
    default: return -std::numeric_limits<double>::infinity();
    }
}

std::vector<DepthReferenceVertex> referenceClipToFrustum(
    const TriangleJob& job) {
    std::vector<DoubleCameraVertex> polygon;
    polygon.reserve(9);
    for (size_t i = 0; i < 3; ++i) {
        const VoodkaEnhancedVertexInput& source = job.input.vertex[i];
        polygon.push_back({static_cast<double>(source.camera_x),
                           static_cast<double>(source.camera_y),
                           static_cast<double>(source.camera_z) + kDepthOffset});
    }
    for (unsigned plane = 0; plane < 6 && !polygon.empty(); ++plane) {
        std::vector<DoubleCameraVertex> output;
        output.reserve(polygon.size() + 1);
        DoubleCameraVertex previous = polygon.back();
        double previousDistance = referenceClipDistance(previous, plane);
        bool previousInside = previousDistance >= 0.0;
        for (const DoubleCameraVertex& current : polygon) {
            const double currentDistance = referenceClipDistance(current, plane);
            const bool currentInside = currentDistance >= 0.0;
            if (currentInside != previousInside) {
                const double t = previousDistance /
                    (previousDistance - currentDistance);
                output.push_back({
                    previous.x + (current.x - previous.x) * t,
                    previous.y + (current.y - previous.y) * t,
                    previous.depth + (current.depth - previous.depth) * t});
            }
            if (currentInside) output.push_back(current);
            previous = current;
            previousDistance = currentDistance;
            previousInside = currentInside;
        }
        polygon.swap(output);
    }

    std::vector<DepthReferenceVertex> projected;
    projected.reserve(polygon.size());
    for (const DoubleCameraVertex& vertex : polygon) {
        if (!(vertex.depth > 0.0)) return {};
        projected.push_back({160.0 + 185.0 * vertex.x / vertex.depth,
                             100.0 + 185.0 * vertex.y / vertex.depth,
                             vertex.depth});
    }
    return projected;
}

bool referencePolygonSample(const std::vector<DepthReferenceVertex>& polygon,
                            double x, double y, double edgeMargin,
                            bool& inside) {
    if (polygon.size() < 3) return false;
    double signedArea = 0.0;
    for (size_t i = 0; i < polygon.size(); ++i) {
        const auto& a = polygon[i];
        const auto& b = polygon[(i + 1) % polygon.size()];
        signedArea += a.x * b.y - a.y * b.x;
    }
    if (std::abs(signedArea) < 1.0e-12) return false;
    const bool positive = signedArea > 0.0;
    double minimumDistance = std::numeric_limits<double>::infinity();
    inside = true;
    for (size_t i = 0; i < polygon.size(); ++i) {
        const auto& a = polygon[i];
        const auto& b = polygon[(i + 1) % polygon.size()];
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double cross = dx * (y - a.y) - dy * (x - a.x);
        const double distance = std::abs(cross) / std::hypot(dx, dy);
        minimumDistance = std::min(minimumDistance, distance);
        if (positive ? cross < 0.0 : cross > 0.0) inside = false;
    }
    return minimumDistance > edgeMargin;
}

VoodkaEnhancedRendererOptions rendererOptions(const Options& options) {
    return {VK_ENHANCED_RENDERER_TILED, options.scale, options.zbuffer,
            options.filter, options.workers, options.colorSpace};
}

bool render(const std::vector<TriangleJob>& triangles,
            const std::vector<PointJob>& points,
            const Options& options, Surface& surface,
            bool configureRenderer = true,
            uint32_t aaMode = VK_ENHANCED_AA_NONE,
            uint32_t refinementBudget = 0) {
    ScalarUvOracleScope scalarOracleScope(options.scalarUvOracle);
    if (configureRenderer) {
        if (options.failWorkerStart)
            vk_enhanced_test_fail_next_worker_start();
        const VoodkaEnhancedAAConfigV1 aaConfig{
            sizeof(VoodkaEnhancedAAConfigV1),
            VK_ENHANCED_AA_CONFIG_VERSION_1,
            aaMode,
            VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
                VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
            refinementBudget, 0};
        const VoodkaEnhancedRendererOptions config = rendererOptions(options);
        const bool configured = aaMode == VK_ENHANCED_AA_COVERAGE4 ||
                                aaMode == VK_ENHANCED_AA_ADAPTIVE
            ? vk_enhanced_configure(&config) &&
                  vk_enhanced_configure_aa_v1(&aaConfig)
            : vk_enhanced_configure_aa_v1(&aaConfig) &&
                  vk_enhanced_configure(&config);
        if (!configured) return false;
    }
    if (!vk_enhanced_begin_frame(&surface.frame, surface.worker.get()))
        return false;
    for (const TriangleJob& job : triangles) {
        VoodkaRenderTriangle exactTriangle{};
        exactTriangle.flags = 1;
        VoodkaRenderMaterial material{};
        material.texture0 = job.texture;
        vk_enhanced_submit_triangle(surface.worker.get(), &exactTriangle,
                                    &material, &job.input);
    }
    for (const PointJob& point : points)
        vk_enhanced_submit_point(surface.worker.get(), point.camera,
                                 point.screen, point.color);
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    return surface.guardsIntact();
}

bool renderWithClipOutcodes(const std::vector<TriangleJob>& triangles,
                            const Options& options, Surface& surface,
                            uint32_t aaMode = VK_ENHANCED_AA_NONE) {
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        aaMode,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    if (!vk_enhanced_configure_aa_v1(&aaConfig) ||
        !vk_enhanced_configure(&config) ||
        !vk_enhanced_begin_frame(&surface.frame, surface.worker.get()))
        return false;

    for (const TriangleJob& job : triangles) {
        int32_t cameraXYZ[9]{};
        for (size_t i = 0; i < 3; ++i) {
            cameraXYZ[i * 3u + 0u] = job.input.vertex[i].camera_x;
            cameraXYZ[i * 3u + 1u] = job.input.vertex[i].camera_y;
            cameraXYZ[i * 3u + 2u] = job.input.vertex[i].camera_z;
        }
        uint8_t outcodes[3]{};
        uint32_t instanceOutcode = 0;
        if (vk_enhanced_prepare_mesh_clip_outcodes_v1(
                surface.worker.get(), cameraXYZ, 3, outcodes, 2,
                &instanceOutcode) != 0 ||
            !vk_enhanced_prepare_mesh_clip_outcodes_v1(
                surface.worker.get(), cameraXYZ, 3, outcodes, 3,
                &instanceOutcode))
            return false;
        VoodkaEnhancedTriangleInputV2 input{};
        input.struct_size = sizeof(input);
        input.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
        input.flags = VK_ENHANCED_TRIANGLE_INPUT_FLAG_CLIP_OUTCODES;
        input.instance_outcode = instanceOutcode;
        std::copy(std::begin(job.input.vertex), std::end(job.input.vertex),
                  std::begin(input.vertex));
        for (size_t i = 0; i < 3; ++i)
            input.vertex_outcodes[i] = outcodes[i];
        VoodkaRenderTriangle exactTriangle{};
        exactTriangle.flags = 1;
        VoodkaRenderMaterial material{};
        material.texture0 = job.texture;
        vk_enhanced_submit_triangle_v3(surface.worker.get(), &exactTriangle,
                                       &material, &input);
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    return surface.guardsIntact();
}

bool renderWithView(const std::vector<TriangleJob>& triangles,
                    const VoodkaEnhancedTextureViewV1& textureView,
                    const VoodkaEnhancedSamplerStateV1* samplerState,
                    const Options& options, Surface& surface) {
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    if (!vk_enhanced_configure(&config) ||
        !vk_enhanced_begin_frame(&surface.frame, surface.worker.get()))
        return false;
    for (const TriangleJob& job : triangles) {
        VoodkaRenderTriangle exactTriangle{};
        exactTriangle.flags = 1;
        VoodkaRenderMaterial material{};
        material.texture0 = job.texture;
        vk_enhanced_submit_triangle_v1(surface.worker.get(), &exactTriangle,
                                       &material, &job.input, &textureView,
                                       samplerState);
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    return surface.guardsIntact();
}

bool renderWithQualityPolicy(
    const std::vector<TriangleJob>& triangles,
    const std::vector<VoodkaEnhancedSamplerStateV2>& samplers,
    const VoodkaEnhancedTextureViewV1& textureView, uint64_t probeBudget,
    const Options& options, Surface& surface) {
    if (triangles.size() != samplers.size()) return false;
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    const VoodkaEnhancedFrameQualityV1 quality{
        sizeof(VoodkaEnhancedFrameQualityV1),
        VK_ENHANCED_FRAME_QUALITY_VERSION_1, probeBudget};
    if (!vk_enhanced_configure(&config) ||
        !vk_enhanced_begin_frame_v1(&surface.frame, surface.worker.get(),
                                    &quality))
        return false;
    for (size_t i = 0; i < triangles.size(); ++i) {
        VoodkaRenderTriangle exactTriangle{};
        exactTriangle.flags = 1;
        VoodkaRenderMaterial material{};
        material.texture0 = triangles[i].texture;
        vk_enhanced_submit_triangle_v2(
            surface.worker.get(), &exactTriangle, &material,
            &triangles[i].input, &textureView, &samplers[i]);
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    return surface.guardsIntact();
}

VoodkaEnhancedTextureViewV1 makeTextureView(
    const uint8_t* pixels, uint64_t byteLength, uint32_t width,
    uint32_t height, uint32_t rowStride) {
    VoodkaEnhancedTextureViewV1 view{};
    view.struct_size = sizeof(VoodkaEnhancedTextureViewV1);
    view.version = VK_ENHANCED_TEXTURE_VIEW_VERSION_1;
    view.pixels = pixels;
    view.byte_length = byteLength;
    view.width = width;
    view.height = height;
    view.row_stride = rowStride;
    view.format = VK_ENHANCED_TEXEL_INDEX8;
    return view;
}

VoodkaEnhancedSamplerStateV1 makeSampler(uint32_t filter, uint32_t wrapU,
                                         uint32_t wrapV) {
    return {sizeof(VoodkaEnhancedSamplerStateV1),
            VK_ENHANCED_SAMPLER_STATE_VERSION_1, filter, wrapU, wrapV};
}

VoodkaEnhancedSamplerStateV2 makeSamplerV2(uint32_t filter, uint32_t wrapU,
                                           uint32_t wrapV,
                                           uint32_t materialHint) {
    return {sizeof(VoodkaEnhancedSamplerStateV2),
            VK_ENHANCED_SAMPLER_STATE_VERSION_2, filter, wrapU, wrapV,
            materialHint};
}

bool check(bool condition, const char* name, const char* message) {
    if (condition) return true;
    std::fprintf(stderr, "[enhanced_renderer] %s: %s\n", name, message);
    return false;
}

bool testExactModeRemainsSeparate() {
    Surface surface(23);
    VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_EXACT, 1, 1,
        VK_ENHANCED_FILTER_NEAREST, 1};
    if (!check(vk_enhanced_configure(&config) != 0,
               "exact separation", "exact configuration rejected"))
        return false;
    if (!check(vk_enhanced_begin_frame(&surface.frame, surface.worker.get()) == 0,
               "exact separation", "enhanced frame started in exact mode"))
        return false;
    return check(surface.at(10, 10) == 23 && surface.guardsIntact(),
                 "exact separation", "exact mode touched the framebuffer");
}

bool testNearAndFrustumClipping() {
    const auto texture = solidTexture(150);
    Surface nearSurface(0);
    const TriangleJob crossing{
        makeTriangle({80, 45, 2900, 40, 40},
                     {250, 45, 4700, 80, 40},
                     {160, 175, 4700, 60, 90}), texture.data()};
    if (!check(render({crossing}, {}, {}, nearSurface), "near clipping",
               "renderer wrote outside its framebuffer rows"))
        return false;
    const auto nearPixels = nearSurface.logicalPixels();
    const bool hasVisiblePixels = std::any_of(
        nearPixels.begin(), nearPixels.end(), [](uint8_t c) { return c != 0; });
    if (!check(hasVisiblePixels, "near clipping",
               "triangle crossing the near plane produced no pixels"))
        return false;

    const std::vector<TriangleJob> crossingSides{
        {makeTriangle({350, 100, 5550, 20, 20},
                     {250, 50, 5550, 80, 20},
                     {250, 150, 5550, 80, 80}), texture.data()},
        {makeTriangle({-30, 100, 5550, 20, 20},
                     {70, 50, 5550, 80, 20},
                     {70, 150, 5550, 80, 80}), texture.data()},
        {makeTriangle({160, -30, 5550, 20, 20},
                     {100, 60, 5550, 80, 20},
                     {220, 60, 5550, 80, 80}), texture.data()},
        {makeTriangle({160, 230, 5550, 20, 20},
                     {100, 140, 5550, 80, 20},
                     {220, 140, 5550, 80, 80}), texture.data()},
    };
    for (const TriangleJob& crossing : crossingSides) {
        Surface crossingSurface(0);
        if (!check(render({crossing}, {}, {}, crossingSurface),
                   "frustum crossing", "renderer wrote outside framebuffer rows"))
            return false;
        const auto pixels = crossingSurface.logicalPixels();
        if (!check(std::any_of(pixels.begin(), pixels.end(),
                               [](uint8_t c) { return c != 0; }),
                   "frustum crossing", "triangle crossing a side plane was discarded"))
            return false;
    }

    Surface farSurface(0);
    const TriangleJob beyondFar{
        makeTriangle({80, 45, 300000, 40, 40},
                     {250, 45, 300000, 80, 40},
                     {160, 175, 300000, 60, 90}), texture.data()};
    if (!check(render({beyondFar}, {}, {}, farSurface), "far clipping",
               "renderer wrote outside its framebuffer rows"))
        return false;
    const auto farPixels = farSurface.logicalPixels();
    if (!check(std::all_of(farPixels.begin(), farPixels.end(),
                           [](uint8_t c) { return c == 0; }),
               "far clipping", "geometry beyond the far plane was drawn"))
        return false;

    Surface sideSurface(0);
    const std::vector<TriangleJob> outsideFrustum{
        {makeTriangle({370, 40, 5550, 0, 0},
                      {390, 80, 5550, 0, 0},
                      {365, 150, 5550, 0, 0}), texture.data()},
        {makeTriangle({-45, 40, 5550, 0, 0},
                     {-20, 80, 5550, 0, 0},
                     {-40, 150, 5550, 0, 0}), texture.data()},
        {makeTriangle({80, -50, 5550, 0, 0},
                     {160, -30, 5550, 0, 0},
                     {250, -10, 5550, 0, 0}), texture.data()},
        {makeTriangle({80, 210, 5550, 0, 0},
                     {160, 230, 5550, 0, 0},
                     {250, 215, 5550, 0, 0}), texture.data()},
    };
    if (!check(render(outsideFrustum, {}, {}, sideSurface), "frustum clipping",
               "renderer wrote outside its framebuffer rows"))
        return false;
    const auto sidePixels = sideSurface.logicalPixels();
    return check(std::all_of(sidePixels.begin(), sidePixels.end(),
                             [](uint8_t c) { return c == 0; }),
                 "frustum clipping", "triangle wholly outside a side plane was drawn");
}

bool testSixClipPlanesAgainstDoubleReference() {
    setGrayPalette();
    const auto texture = solidTexture(220);
    struct ClipCase {
        const char* name;
        ProjectedVertex vertex[3];
    };
    const ClipCase cases[] = {
        {"near", {{70, 45, 2500, 0, 0},
                   {250, 45, 5550, 0, 0},
                   {160, 175, 5550, 0, 0}}},
        {"far", {{70, 45, 300000, 0, 0},
                  {250, 45, 200000, 0, 0},
                  {160, 175, 200000, 0, 0}}},
        {"left", {{-100, 45, 5550, 0, 0},
                   {250, 45, 5550, 0, 0},
                   {160, 175, 5550, 0, 0}}},
        {"right", {{70, 45, 5550, 0, 0},
                    {420, 45, 5550, 0, 0},
                    {160, 175, 5550, 0, 0}}},
        {"top", {{70, -60, 5550, 0, 0},
                  {250, 45, 5550, 0, 0},
                  {160, 175, 5550, 0, 0}}},
        {"bottom", {{70, 45, 5550, 0, 0},
                     {250, 45, 5550, 0, 0},
                     {160, 260, 5550, 0, 0}}},
    };
    for (const ClipCase& clipCase : cases) {
        const TriangleJob job{
            makeTriangle(clipCase.vertex[0], clipCase.vertex[1],
                         clipCase.vertex[2]), texture.data()};
        const std::vector<DepthReferenceVertex> polygon =
            referenceClipToFrustum(job);
        if (!check(polygon.size() == 4, clipCase.name,
                   "double reference did not intersect exactly one clip plane"))
            return false;

        Surface surface(0);
        if (!check(render({job}, {}, {1, 1, VK_ENHANCED_FILTER_NEAREST, 1},
                          surface), clipCase.name,
                   "clipped triangle failed or wrote through a framebuffer guard"))
            return false;
        size_t insideSamples = 0;
        size_t outsideSamples = 0;
        for (uint32_t y = 0; y < kHeight; ++y) {
            for (uint32_t x = 0; x < kWidth; ++x) {
                bool inside = false;
                if (!referencePolygonSample(polygon, x + 0.5, y + 0.5,
                                            1.25, inside))
                    continue;
                const uint8_t actual = surface.at(x, y);
                if (inside) {
                    ++insideSamples;
                    if (actual == 0)
                        return check(false, clipCase.name,
                                     "double-reference interior pixel was clipped away");
                } else {
                    ++outsideSamples;
                    if (actual != 0)
                        return check(false, clipCase.name,
                                     "double-reference exterior pixel was rasterized");
                }
            }
        }
        if (!check(insideSamples > 500 && outsideSamples > 500,
                   clipCase.name,
                   "reference did not exercise both robust interior and exterior samples"))
            return false;
    }
    std::puts("[enhanced_renderer] near/far/left/right/top/bottom clipping matches double-precision coverage away from edges");
    return true;
}

bool testTopLeftCoverage() {
    const auto firstTexture = solidTexture(100);
    const auto secondTexture = solidTexture(200);
    const ProjectedVertex a{60, 60, 5550, 0, 0};
    const ProjectedVertex b{120, 60, 5550, 0, 0};
    const ProjectedVertex c{120, 120, 5550, 0, 0};
    const ProjectedVertex d{60, 120, 5550, 0, 0};
    Surface surface(0);
    const std::vector<TriangleJob> jobs{
        {makeTriangle(a, b, c), firstTexture.data()},
        {makeTriangle(a, c, d), secondTexture.data()},
    };
    if (!check(render(jobs, {}, {}, surface), "top-left coverage",
               "renderer wrote outside its framebuffer rows"))
        return false;
    for (uint32_t y = 60; y < 120; ++y) {
        for (uint32_t x = 60; x < 120; ++x) {
            if (surface.at(x, y) == 0)
                return check(false, "top-left coverage",
                             "two triangles forming a rectangle left a coverage crack");
        }
    }
    for (uint32_t i = 65; i < 115; ++i) {
        if (!check(surface.at(i, i) == 95, "top-left ownership",
                   "shared diagonal was not owned by exactly the top-left triangle"))
            return false;
    }
    return true;
}

bool testPerspectiveCorrectUv() {
    setGrayPalette();
    std::vector<uint8_t> gradient(256u * 256u);
    for (uint32_t y = 0; y < 256; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            gradient[y * 256 + x] = static_cast<uint8_t>(x);
    const TriangleJob job{
        makeTriangle({20, 20, 2000, 0, 0},
                     {300, 20, 8000, 200, 0},
                     {160, 190, 4000, 200, 0}), gradient.data()};
    Surface surface(0);
    if (!check(render({job}, {}, {}, surface), "perspective UV",
               "renderer wrote outside its framebuffer rows"))
        return false;
    const uint8_t sample = surface.at(160, 90);
    // The perspective result is near U=97 before flat shading. An affine
    // interpolation would be near U=141 and therefore a substantially larger
    // grayscale index at this sample.
    return check(sample >= 55 && sample <= 100, "perspective UV",
                 "sample matches affine interpolation or misses the expected perspective range");
}

bool testTextureWrapSeam() {
    setGrayPalette();
    std::vector<uint8_t> texture(256u * 256u, 0);
    for (uint32_t y = 10; y <= 11; ++y) {
        texture[y * 256u] = 200;
        texture[y * 256u + 255u] = 0;
    }
    const TriangleJob job{simpleTriangle(5550, 255.5, 10.5), texture.data()};
    Surface nearestSurface(0);
    Surface bilinearSurface(0);
    if (!check(render({job}, {}, {1, 0, VK_ENHANCED_FILTER_NEAREST, 1},
                     nearestSurface) &&
               render({job}, {}, {1, 0, VK_ENHANCED_FILTER_BILINEAR, 1},
                      bilinearSurface),
               "texture wrap seam", "wrapped texture sampling failed to render"))
        return false;
    if (!check(nearestSurface.at(160, 100) == 0, "nearest wrap seam",
               "nearest sampling did not repeat at U=256"))
        return false;
    return check(bilinearSurface.at(160, 100) >= 90 &&
                 bilinearSurface.at(160, 100) <= 110, "bilinear wrap seam",
                 "bilinear sampling did not blend texels across U=256");
}

bool testTextureViewDimensionsAndSamplers() {
    setGrayPalette();
    struct Dimensions { uint32_t width; uint32_t height; };
    constexpr Dimensions dimensions[] = {
        {256, 128}, {256, 152}, {256, 172}, {256, 200}, {128, 152},
    };
    const auto nearestSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_NEAREST, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT);
    for (const Dimensions size : dimensions) {
        const uint32_t stride = size.width + 13;
        std::vector<uint8_t> texture(static_cast<size_t>(stride) * size.height, 0xee);
        for (uint32_t y = 0; y < size.height; ++y)
            std::fill_n(texture.data() + static_cast<size_t>(y) * stride,
                        size.width, static_cast<uint8_t>(y));
        const VoodkaEnhancedTextureViewV1 view = makeTextureView(
            texture.data(), texture.size(), size.width, size.height, stride);
        const TriangleJob job{simpleTriangle(5550, 20.0, size.height - 0.5),
                              texture.data()};
        Surface nearest(0), repeated(0), clamped(0);
        if (!check(renderWithView({job}, view, &nearestSampler,
                                 {1, 0, VK_ENHANCED_FILTER_NEAREST, 1}, nearest),
                   "texture view dimensions", "nearest padded-stride render failed"))
            return false;
        const auto repeatSampler = makeSampler(
            VK_ENHANCED_SAMPLER_FILTER_BILINEAR, VK_ENHANCED_WRAP_REPEAT,
            VK_ENHANCED_WRAP_REPEAT);
        const auto clampSampler = makeSampler(
            VK_ENHANCED_SAMPLER_FILTER_BILINEAR, VK_ENHANCED_WRAP_REPEAT,
            VK_ENHANCED_WRAP_CLAMP);
        if (!check(renderWithView({job}, view, &repeatSampler,
                                 {1, 0, VK_ENHANCED_FILTER_NEAREST, 1}, repeated) &&
                   renderWithView({job}, view, &clampSampler,
                                 {1, 0, VK_ENHANCED_FILTER_NEAREST, 1}, clamped),
                   "texture V sampler", "repeat/clamp edge render failed"))
            return false;
        const uint8_t nearestValue = nearest.at(160, 100);
        const uint8_t repeatedValue = repeated.at(160, 100);
        const uint8_t clampedValue = clamped.at(160, 100);
        if (!check(nearestValue > size.height * 0.75 &&
                   repeatedValue > size.height * 0.30 &&
                   repeatedValue < size.height * 0.65 &&
                   clampedValue > repeatedValue + size.height * 0.25,
                   "texture view dimensions",
                   "height, stride, repeat seam, or clamp edge was ignored"))
            return false;
    }

    constexpr uint32_t width = 128;
    constexpr uint32_t height = 152;
    constexpr uint32_t stride = width + 9;
    std::vector<uint8_t> horizontal(static_cast<size_t>(stride) * height, 0xee);
    for (uint32_t y = 0; y < height; ++y)
        for (uint32_t x = 0; x < width; ++x)
            horizontal[static_cast<size_t>(y) * stride + x] =
                static_cast<uint8_t>(x);
    VoodkaEnhancedTextureViewV1 horizontalView = makeTextureView(
        horizontal.data(), horizontal.size(), width, height, stride);
    const TriangleJob horizontalJob{
        simpleTriangle(5550, width - 0.5, 32.0), horizontal.data()};
    const auto repeatU = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_CLAMP);
    const auto clampU = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR, VK_ENHANCED_WRAP_CLAMP,
        VK_ENHANCED_WRAP_CLAMP);
    Surface repeatSurface(0), clampSurface(0);
    if (!check(renderWithView({horizontalJob}, horizontalView, &repeatU,
                              {1, 0, VK_ENHANCED_FILTER_NEAREST, 1}, repeatSurface) &&
               renderWithView({horizontalJob}, horizontalView, &clampU,
                              {1, 0, VK_ENHANCED_FILTER_NEAREST, 1}, clampSurface),
               "texture U sampler", "repeat/clamp U rendering failed"))
        return false;
    if (!check(clampSurface.at(160, 100) > repeatSurface.at(160, 100) + 40,
               "texture U sampler", "bilinear U repeat did not cross the texture seam"))
        return false;

    std::vector<uint8_t> blend = solidTexture(0);
    blend[10u * 256u + 11u] = 200;
    blend[11u * 256u + 11u] = 200;
    const auto blendView = makeTextureView(
        blend.data(), blend.size(), 256, 256, 256);
    const TriangleJob blendJob{simpleTriangle(5550, 10.5, 10.5), blend.data()};
    const auto forcedBilinear = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT);
    Surface bilinearOverride(0);
    if (!check(renderWithView({blendJob}, blendView, &forcedBilinear,
                              {1, 0, VK_ENHANCED_FILTER_NEAREST, 1}, bilinearOverride),
               "sampler filter override", "explicit bilinear state failed to render"))
        return false;
    if (!check(bilinearOverride.at(160, 100) >= 90 &&
               bilinearOverride.at(160, 100) <= 110,
               "sampler filter override", "sampler state did not override global nearest"))
        return false;

    auto shiftedTexture = solidTexture(250);
    auto shiftedView = makeTextureView(
        shiftedTexture.data(), shiftedTexture.size(), 256, 256, 256);
    shiftedView.index_offset = 10;
    shiftedView.transform_flags = VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET;
    const TriangleJob shiftedJob{
        simpleTriangle(5550, 20.0, 20.0), shiftedTexture.data()};
    Surface shifted(0);
    if (!check(renderWithView({shiftedJob}, shiftedView, &nearestSampler,
                              {1, 0, VK_ENHANCED_FILTER_NEAREST, 1}, shifted),
               "palette index transform", "modulo index offset failed to render"))
        return false;
    if (!check(shifted.at(160, 100) < 20,
               "palette index transform", "index offset did not wrap 250 + 10 to 4"))
        return false;

    std::vector<uint8_t> rgbMip(64u * 76u * 3u, 127);
    const VoodkaEnhancedMipLevelV1 mip{
        rgbMip.data(), rgbMip.size(), 64, 76, 64u * 3u,
        VK_ENHANCED_TEXEL_RGB8};
    VoodkaEnhancedTextureViewV1 mipView = horizontalView;
    mipView.palette_identity = 0x766f6f646b61ull;
    mipView.palette_epoch = 17;
    mipView.mip_levels = &mip;
    mipView.mip_level_count = 1;
    Surface mipSurface(0), baseSurface(0);
    if (!check(renderWithView({horizontalJob}, mipView, &nearestSampler,
                              {1, 0, VK_ENHANCED_FILTER_NEAREST, 1}, mipSurface) &&
               renderWithView({horizontalJob}, horizontalView, &nearestSampler,
                              {1, 0, VK_ENHANCED_FILTER_NEAREST, 1}, baseSurface),
               "mip metadata", "optional RGB8 mip metadata was rejected"))
        return false;
    return check(mipSurface.logicalPixels() == baseSurface.logicalPixels(),
                 "mip metadata", "base-only filters unexpectedly sampled an unused mip");
}

bool testPaletteAwareMipGeneration() {
    setVgaPalette();
    const auto repeatSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_NEAREST, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT);
    const auto clampSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_NEAREST, VK_ENHANCED_WRAP_CLAMP,
        VK_ENHANCED_WRAP_CLAMP);
    const Options displayOptions{
        1, 0, VK_ENHANCED_FILTER_NEAREST, 1, false, false,
        VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};

    auto getLevel = [](uint64_t identity, uint32_t expectedWidth,
                       uint32_t expectedHeight, uint32_t expectedComponentBytes,
                       const void** data, uint64_t* bytes) {
        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t componentBytes = 0;
        if (!vk_enhanced_test_get_mip_level(identity, 0, &width, &height,
                                            &componentBytes, data, bytes))
            return false;
        return width == expectedWidth && height == expectedHeight &&
               componentBytes == expectedComponentBytes;
    };

    const std::array<uint8_t, 3> oddTexture{0, 0, 63};
    auto oddView = makeTextureView(oddTexture.data(), oddTexture.size(), 3, 1, 3);
    oddView.palette_identity = 0x564f4f4400000101ull;
    const TriangleJob oddJob{simpleTriangle(5550), oddTexture.data()};
    Surface repeatSurface(0), repeatBaseline(0);
    if (!check(renderWithView({oddJob}, oddView, &repeatSampler,
                              displayOptions, repeatSurface),
               "mip repeat edge", "repeat-edge mip generation failed"))
        return false;
    auto uncachedOddView = oddView;
    uncachedOddView.palette_identity = 0;
    if (!check(renderWithView({oddJob}, uncachedOddView, &repeatSampler,
                             displayOptions, repeatBaseline) &&
               repeatSurface.logicalPixels() == repeatBaseline.logicalPixels(),
               "mip output compatibility", "building a chain changed base-level output"))
        return false;
    VoodkaEnhancedMipCacheStats statsAfterRepeat{};
    vk_enhanced_get_mip_cache_stats(&statsAfterRepeat);
    const void* repeatData = nullptr;
    uint64_t repeatBytes = 0;
    if (!check(getLevel(oddView.palette_identity, 2, 1, 1,
                        &repeatData, &repeatBytes) && repeatBytes == 6,
               "mip dimensions", "odd-sized texture did not produce ceil-halved RGB8 levels"))
        return false;
    const auto* repeatRgb = static_cast<const uint8_t*>(repeatData);
    uint8_t displayZero[3]{};
    uint16_t linearZero[3]{};
    uint8_t displayEdge[3]{};
    uint16_t linearEdge[3]{};
    vk_enhanced_test_get_palette_entry(0, displayZero, linearZero);
    vk_enhanced_test_get_palette_entry(63, displayEdge, linearEdge);
    for (uint32_t channel = 0; channel < 3; ++channel) {
        const uint8_t expected = static_cast<uint8_t>(
            (static_cast<uint32_t>(displayZero[channel]) +
             displayEdge[channel] + 1u) / 2u);
        if (!check(repeatRgb[3u + channel] == expected,
                   "mip repeat edge", "odd repeat edge was not filtered across the seam"))
            return false;
    }
    Surface repeatHit(0);
    if (!check(renderWithView({oddJob}, oddView, &repeatSampler,
                              displayOptions, repeatHit),
               "mip cache hit", "cached chain could not be reused"))
        return false;
    VoodkaEnhancedMipCacheStats statsAfterHit{};
    vk_enhanced_get_mip_cache_stats(&statsAfterHit);
    if (!check(statsAfterHit.builds == statsAfterRepeat.builds &&
               statsAfterHit.hits > statsAfterRepeat.hits,
               "mip cache hit", "repeated resource did not reuse its generated chain"))
        return false;

    Surface clampSurface(0);
    if (!check(renderWithView({oddJob}, oddView, &clampSampler,
                              displayOptions, clampSurface),
               "mip clamp edge", "clamp-edge mip generation failed"))
        return false;
    const void* clampData = nullptr;
    uint64_t clampBytes = 0;
    if (!check(getLevel(oddView.palette_identity, 2, 1, 1,
                        &clampData, &clampBytes),
               "mip clamp edge", "wrap mode was not part of the mip cache key"))
        return false;
    const auto* clampRgb = static_cast<const uint8_t*>(clampData);
    for (uint32_t channel = 0; channel < 3; ++channel) {
        if (!check(clampRgb[3u + channel] == displayEdge[channel],
                   "mip clamp edge", "clamped odd edge did not replicate its final texel"))
            return false;
    }

    const std::array<uint8_t, 4> transformedTexture{0, 1, 2, 3};
    auto transformedView = makeTextureView(
        transformedTexture.data(), transformedTexture.size(), 2, 2, 2);
    transformedView.palette_identity = 0x564f4f4400000202ull;
    transformedView.palette_epoch = 9;
    transformedView.index_offset = 1;
    transformedView.transform_flags = VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET;
    const TriangleJob transformedJob{
        simpleTriangle(5550), transformedTexture.data()};
    Surface transformedDisplay(0);
    if (!check(renderWithView({transformedJob}, transformedView, &repeatSampler,
                              displayOptions, transformedDisplay),
               "mip transform order", "transformed texture chain failed"))
        return false;
    const void* transformedData = nullptr;
    uint64_t transformedBytes = 0;
    if (!check(getLevel(transformedView.palette_identity, 1, 1, 1,
                        &transformedData, &transformedBytes) && transformedBytes == 3,
               "mip transform order", "transformed 2x2 chain has wrong dimensions"))
        return false;
    const auto* transformedRgb = static_cast<const uint8_t*>(transformedData);
    uint32_t expectedDisplay[3]{};
    for (uint32_t index = 1; index <= 4; ++index) {
        uint8_t display[3]{};
        uint16_t linear[3]{};
        vk_enhanced_test_get_palette_entry(index, display, linear);
        for (uint32_t channel = 0; channel < 3; ++channel)
            expectedDisplay[channel] += display[channel];
    }
    for (uint32_t channel = 0; channel < 3; ++channel) {
        expectedDisplay[channel] = (expectedDisplay[channel] + 2u) / 4u;
        if (!check(transformedRgb[channel] == expectedDisplay[channel],
                   "mip transform order", "index offset was not applied before palette lookup"))
            return false;
    }

    const auto previousDisplay = std::array<uint8_t, 3>{
        transformedRgb[0], transformedRgb[1], transformedRgb[2]};
    g_palette[3] = static_cast<uint8_t>((g_palette[3] + 19u) % 64u);
    Surface paletteChangedSurface(0);
    if (!check(renderWithView({transformedJob}, transformedView, &repeatSampler,
                              displayOptions, paletteChangedSurface),
               "mip palette epoch", "palette change prevented base-level rendering"))
        return false;
    VoodkaEnhancedMipCacheStats statsAfterPaletteChange{};
    vk_enhanced_get_mip_cache_stats(&statsAfterPaletteChange);
    if (!check(statsAfterPaletteChange.builds > statsAfterHit.builds,
               "mip palette epoch", "renderer palette epoch did not rebuild dependent mips"))
        return false;
    const void* changedData = nullptr;
    uint64_t changedBytes = 0;
    if (!check(getLevel(transformedView.palette_identity, 1, 1, 1,
                        &changedData, &changedBytes),
               "mip palette epoch", "updated palette chain was not cached"))
        return false;
    const auto* changedRgb = static_cast<const uint8_t*>(changedData);
    if (!check(!std::equal(previousDisplay.begin(), previousDisplay.end(), changedRgb),
               "mip palette epoch", "palette edit left cached mip colors stale"))
        return false;

    Options linearOptions = displayOptions;
    linearOptions.colorSpace = VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT;
    Surface linearSurface(0);
    if (!check(renderWithView({transformedJob}, transformedView, &repeatSampler,
                              linearOptions, linearSurface),
               "mip linear storage", "linear-light chain failed to generate"))
        return false;
    const void* linearData = nullptr;
    uint64_t linearBytes = 0;
    if (!check(getLevel(transformedView.palette_identity, 1, 1, 2,
                        &linearData, &linearBytes) && linearBytes == 6,
               "mip linear storage", "linear-light chain did not retain Q16 components"))
        return false;
    uint32_t expectedLinear[3]{};
    for (uint32_t index = 1; index <= 4; ++index) {
        uint8_t display[3]{};
        uint16_t linear[3]{};
        vk_enhanced_test_get_palette_entry(index, display, linear);
        for (uint32_t channel = 0; channel < 3; ++channel)
            expectedLinear[channel] += linear[channel];
    }
    const auto* linearQ16 = static_cast<const uint16_t*>(linearData);
    for (uint32_t channel = 0; channel < 3; ++channel) {
        expectedLinear[channel] = (expectedLinear[channel] + 2u) / 4u;
        if (!check(linearQ16[channel] == expectedLinear[channel],
                   "mip supersampled reference", "2x2 linear mip differs from its exact box average"))
            return false;
    }

    Options compatibilityOptions = displayOptions;
    compatibilityOptions.colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
    Surface compatibilitySurface(0);
    if (!check(renderWithView({transformedJob}, transformedView, &repeatSampler,
                              compatibilityOptions, compatibilitySurface),
               "mip compatibility", "compatibility-domain chain failed to generate"))
        return false;
    const void* compatibilityData = nullptr;
    uint64_t compatibilityBytes = 0;
    if (!check(getLevel(transformedView.palette_identity, 1, 1, 1,
                        &compatibilityData, &compatibilityBytes) &&
               compatibilityBytes == 3,
               "mip compatibility", "compatibility chain used the wrong component size"))
        return false;
    const auto* compatibilityRgb =
        static_cast<const uint8_t*>(compatibilityData);
    uint32_t expectedCompatibility[3]{};
    for (uint32_t index = 1; index <= 4; ++index)
        for (uint32_t channel = 0; channel < 3; ++channel)
            expectedCompatibility[channel] += g_palette[index * 3u + channel];
    for (uint32_t channel = 0; channel < 3; ++channel) {
        expectedCompatibility[channel] =
            (expectedCompatibility[channel] + 2u) / 4u;
        if (!check(compatibilityRgb[channel] == expectedCompatibility[channel],
                   "mip compatibility", "legacy working palette values were not preserved"))
            return false;
    }

    VoodkaEnhancedMipCacheStats beforeEviction{};
    vk_enhanced_get_mip_cache_stats(&beforeEviction);
    std::vector<std::vector<uint8_t>> largeTextures;
    largeTextures.reserve(9);
    for (uint32_t i = 0; i < 9; ++i) {
        largeTextures.emplace_back(1024u * 1024u, static_cast<uint8_t>(i));
        auto largeView = makeTextureView(
            largeTextures.back().data(), largeTextures.back().size(),
            1024, 1024, 1024);
        largeView.palette_identity = 0x564f4f4400001000ull + i;
        const TriangleJob largeJob{
            simpleTriangle(5550), largeTextures.back().data()};
        Surface largeSurface(0);
        if (!check(renderWithView({largeJob}, largeView, &repeatSampler,
                                  displayOptions, largeSurface),
                   "mip cache budget", "large texture frame failed"))
            return false;
    }
    VoodkaEnhancedMipCacheStats afterEviction{};
    vk_enhanced_get_mip_cache_stats(&afterEviction);
    const void* evictedData = nullptr;
    uint32_t evictedWidth = 0;
    uint32_t evictedHeight = 0;
    uint32_t evictedComponentBytes = 0;
    uint64_t evictedBytes = 0;
    const bool oldestWasEvicted = !vk_enhanced_test_get_mip_level(
        0x564f4f4400001000ull, 0, &evictedWidth, &evictedHeight,
        &evictedComponentBytes, &evictedData, &evictedBytes);
    if (!check(afterEviction.bytes <= 8u * 1024u * 1024u &&
               afterEviction.entries <= 8 && oldestWasEvicted,
               "mip cache budget", "LRU cache exceeded its payload budget or retained its oldest chain"))
        return false;

    std::vector<uint8_t> oversizedTexture(4096u * 4096u, 5);
    auto oversizedView = makeTextureView(
        oversizedTexture.data(), oversizedTexture.size(), 4096, 4096, 4096);
    oversizedView.palette_identity = 0x564f4f4400002000ull;
    const TriangleJob oversizedJob{
        simpleTriangle(5550), oversizedTexture.data()};
    Surface oversizedSurface(0);
    if (!check(renderWithView({oversizedJob}, oversizedView, &repeatSampler,
                              displayOptions, oversizedSurface),
               "mip cache budget", "over-budget texture lost its base-level path"))
        return false;
    VoodkaEnhancedMipCacheStats afterOversized{};
    vk_enhanced_get_mip_cache_stats(&afterOversized);
    const bool oversizedWasSkipped = !vk_enhanced_test_get_mip_level(
        oversizedView.palette_identity, 0, &evictedWidth, &evictedHeight,
        &evictedComponentBytes, &evictedData, &evictedBytes);
    const bool sameBaseOutput =
        repeatHit.logicalPixels() == repeatBaseline.logicalPixels();
    if (!check(afterOversized.bytes == afterEviction.bytes &&
               afterOversized.builds == afterEviction.builds &&
               oversizedWasSkipped && sameBaseOutput,
               "mip cache budget", "budget skip changed base rendering or cache usage"))
        return false;

    const std::array<uint8_t, 2> tinyTexture{0, 1};
    const TriangleJob tinyJob{simpleTriangle(5550), tinyTexture.data()};
    Surface tinySurface(0);
    for (uint32_t i = 0; i < 140; ++i) {
        auto tinyView = makeTextureView(
            tinyTexture.data(), tinyTexture.size(), 1, 2, 1);
        tinyView.palette_identity = 0x564f4f4400003000ull + i;
        if (!check(renderWithView({tinyJob}, tinyView, &repeatSampler,
                                  displayOptions, tinySurface),
                   "mip cache entry cap", "tiny texture frame failed"))
            return false;
    }
    VoodkaEnhancedMipCacheStats afterEntryCap{};
    vk_enhanced_get_mip_cache_stats(&afterEntryCap);
    setGrayPalette();
    return check(afterEntryCap.entries <= 128 &&
                 afterEntryCap.bytes <= 8u * 1024u * 1024u,
                 "mip cache entry cap", "small chains exceeded cache entry or payload limits");
}

bool testTrilinearMipSampling(const std::string& reportDirectory) {
    setGrayPalette();
    constexpr uint32_t textureSize = 256;
    std::vector<uint8_t> checker(textureSize * textureSize);
    for (uint32_t y = 0; y < textureSize; ++y)
        for (uint32_t x = 0; x < textureSize; ++x)
            checker[static_cast<size_t>(y) * textureSize + x] =
                ((x + y) & 1u) ? 63 : 0;

    auto mipView = makeTextureView(
        checker.data(), checker.size(), textureSize, textureSize, textureSize);
    mipView.palette_identity = 0x564f4f444b414d50ull;
    mipView.palette_epoch = 1;
    auto baseOnlyView = mipView;
    baseOnlyView.palette_identity = 0;
    const auto trilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT);
    const auto bilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT);

    const auto makeFootprintJob = [&](double rho, double phase) {
        const double baseU = rho > 3.0 ? 16.0 + phase
                                       : 64.0 - 22.5 * rho + phase;
        const double baseV = rho > 3.0 ? 16.0 + phase
                                       : 64.0 - 24.5 * rho + phase;
        const auto input = makeTriangle(
            {128, 68, 5550, baseU, baseV},
            {192, 68, 5550, baseU + 64.0 * rho, baseV},
            {128, 132, 5550, baseU, baseV + 64.0 * rho});
        return TriangleJob{input, checker.data()};
    };

    std::array<uint8_t, 16> bilinearPhases{};
    std::array<uint8_t, 16> trilinearPhases{};
    std::array<std::vector<uint8_t>, 16> bilinearFrames{};
    std::array<std::vector<uint8_t>, 16> trilinearFrames{};
    const Options displayOptions{
        1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false,
        VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};
    for (uint32_t phase = 0; phase < bilinearPhases.size(); ++phase) {
        const TriangleJob job = makeFootprintJob(3.5, phase / 16.0);
        Surface bilinearSurface(0), trilinearSurface(0);
        if (!check(renderWithView({job}, baseOnlyView, &bilinearSampler,
                                  displayOptions, bilinearSurface) &&
                   renderWithView({job}, mipView, &trilinearSampler,
                                  displayOptions, trilinearSurface),
                   "trilinear phase sweep", "phase sample failed to render"))
            return false;
        bilinearPhases[phase] = bilinearSurface.at(150, 92);
        trilinearPhases[phase] = trilinearSurface.at(150, 92);
        bilinearFrames[phase] = bilinearSurface.logicalPixels();
        trilinearFrames[phase] = trilinearSurface.logicalPixels();
    }
    const auto phaseRange = [](const auto& samples) {
        const auto bounds = std::minmax_element(samples.begin(), samples.end());
        return static_cast<uint32_t>(*bounds.second - *bounds.first);
    };
    if (!check(phaseRange(bilinearPhases) >= 8,
               "trilinear phase sweep", "base bilinear reference did not expose checker shimmer"))
        return false;
    if (!check(phaseRange(trilinearPhases) <= 1,
               "trilinear phase sweep", "generated mip sampling did not suppress phase shimmer"))
        return false;
    const auto temporalVariance = [](const auto& frames) {
        double totalVariance = 0.0;
        const size_t pixelCount = frames.front().size();
        for (size_t pixel = 0; pixel < pixelCount; ++pixel) {
            double mean = 0.0;
            for (const auto& frame : frames) mean += frame[pixel];
            mean /= frames.size();
            double variance = 0.0;
            for (const auto& frame : frames) {
                const double delta = frame[pixel] - mean;
                variance += delta * delta;
            }
            totalVariance += variance / frames.size();
        }
        return totalVariance / pixelCount;
    };
    const double bilinearVariance = temporalVariance(bilinearFrames);
    const double trilinearVariance = temporalVariance(trilinearFrames);
    if (!check(trilinearVariance <= bilinearVariance * 0.01,
               "trilinear temporal variance", "phase sweep variance remained too high"))
        return false;
    std::fprintf(stdout,
        "[enhanced_renderer] checker phase luminance-index variance bilinear=%.6f trilinear=%.6f ratio=%.6f\n",
        bilinearVariance, trilinearVariance,
        bilinearVariance > 0.0 ? trilinearVariance / bilinearVariance : 0.0);
    const TriangleJob minified = makeFootprintJob(3.5, 0.25);

    uint32_t mipWidth = 0;
    uint32_t mipHeight = 0;
    uint32_t componentBytes = 0;
    uint64_t mipBytes = 0;
    const void* mipPixels = nullptr;
    if (!check(vk_enhanced_test_get_mip_level(
                   mipView.palette_identity, 0, &mipWidth, &mipHeight,
                   &componentBytes, &mipPixels, &mipBytes) &&
               mipWidth == 128 && mipHeight == 128 && mipPixels && mipBytes,
               "trilinear generated chain", "sampling did not prepare a valid first mip"))
        return false;

    std::vector<uint8_t> authoredIndices(128u * 128u, 63);
    VoodkaEnhancedMipLevelV1 authoredIndexLevel{
        authoredIndices.data(), authoredIndices.size(), 128, 128, 128,
        VK_ENHANCED_TEXEL_INDEX8};
    auto authoredIndexView = baseOnlyView;
    authoredIndexView.mip_levels = &authoredIndexLevel;
    authoredIndexView.mip_level_count = 1;
    Surface authoredIndexSurface(0);
    if (!check(renderWithView({minified}, authoredIndexView, &trilinearSampler,
                              displayOptions, authoredIndexSurface),
               "trilinear authored INDEX8 mip", "indexed mip level failed to render"))
        return false;

    std::vector<uint8_t> authoredRgb(128u * 128u * 3u, 255);
    VoodkaEnhancedMipLevelV1 authoredRgbLevel{
        authoredRgb.data(), authoredRgb.size(), 128, 128, 128u * 3u,
        VK_ENHANCED_TEXEL_RGB8};
    auto authoredRgbView = baseOnlyView;
    authoredRgbView.mip_levels = &authoredRgbLevel;
    authoredRgbView.mip_level_count = 1;
    Surface authoredRgbSurface(0);
    if (!check(renderWithView({minified}, authoredRgbView, &trilinearSampler,
                              displayOptions, authoredRgbSurface),
               "trilinear authored RGB8 mip", "RGB mip level failed to render"))
        return false;
    const auto whiteTexture = solidTexture(63);
    const auto whiteView = makeTextureView(
        whiteTexture.data(), whiteTexture.size(), 256, 256, 256);
    const TriangleJob whiteJob{minified.input, whiteTexture.data()};
    Surface whiteBaseSurface(0);
    if (!check(renderWithView({whiteJob}, whiteView, &bilinearSampler,
                              displayOptions, whiteBaseSurface) &&
               authoredIndexSurface.logicalPixels() == whiteBaseSurface.logicalPixels() &&
               authoredRgbSurface.logicalPixels() == whiteBaseSurface.logicalPixels(),
               "trilinear authored mip formats",
               "INDEX8/RGB8 mip interpretation did not match its white-color reference"))
        return false;

    if (!reportDirectory.empty()) {
        const TriangleJob captureJob = makeFootprintJob(3.5, 0.25);
        std::ofstream capture(reportDirectory + "/trilinear_mip_comparison.raw",
                              std::ios::binary | std::ios::trunc);
        for (const auto* mode : {&bilinearSampler, &trilinearSampler}) {
            Surface surface(0);
            if (!capture ||
                !renderWithView({captureJob},
                    mode == &bilinearSampler ? baseOnlyView : mipView,
                    mode, displayOptions, surface))
                return check(false, "trilinear visual capture",
                             "could not render comparison image");
            const std::vector<uint8_t> pixels = surface.logicalPixels();
            capture.write(reinterpret_cast<const char*>(pixels.data()),
                          static_cast<std::streamsize>(pixels.size()));
            for (uint8_t channel : g_palette) {
                const uint8_t sixBit = static_cast<uint8_t>(
                    (channel * 63u + 127u) / 255u);
                capture.put(static_cast<char>(sixBit));
            }
        }
        if (!capture)
            return check(false, "trilinear visual capture",
                         "failed writing comparison frames");
    }

    std::array<uint8_t, 9> lodBoundarySamples{};
    constexpr std::array<double, 9> footprintScales{
        1.80, 1.85, 1.90, 1.95, 2.00, 2.05, 2.10, 2.15, 2.20};
    for (size_t i = 0; i < footprintScales.size(); ++i) {
        const TriangleJob job = makeFootprintJob(footprintScales[i], 0.0);
        Surface surface(0);
        if (!check(renderWithView({job}, mipView, &trilinearSampler,
                                  displayOptions, surface),
                   "trilinear LOD boundary", "scale sweep sample failed to render"))
            return false;
        lodBoundarySamples[i] = surface.at(150, 92);
    }
    uint32_t maxBoundaryDelta = 0;
    for (size_t i = 1; i < lodBoundarySamples.size(); ++i) {
        const uint32_t difference = lodBoundarySamples[i] > lodBoundarySamples[i - 1]
            ? lodBoundarySamples[i] - lodBoundarySamples[i - 1]
            : lodBoundarySamples[i - 1] - lodBoundarySamples[i];
        maxBoundaryDelta = std::max(maxBoundaryDelta, difference);
        if (!check(difference <= 8, "trilinear LOD boundary",
                   "palette output jumped while crossing a mip boundary"))
            return false;
    }
    std::fprintf(stdout,
        "[enhanced_renderer] trilinear LOD sweep rho=1.80..2.20 max_adjacent_palette_delta=%u\n",
        maxBoundaryDelta);

    Surface trilinearBaseOnly(0), explicitBilinear(0);
    if (!check(renderWithView({minified}, baseOnlyView, &trilinearSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 1},
                              trilinearBaseOnly) &&
               renderWithView({minified}, baseOnlyView, &bilinearSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 1},
                              explicitBilinear),
               "trilinear base fallback", "base-only fallback frame failed"))
        return false;
    if (!check(trilinearBaseOnly.logicalPixels() == explicitBilinear.logicalPixels(),
               "trilinear base fallback", "missing mip data changed bilinear output"))
        return false;

    std::vector<TriangleJob> parallelJobs(64, minified);
    Surface serialSurface(0), parallelSurface(0);
    if (!check(renderWithView(parallelJobs, mipView, &trilinearSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 1}, serialSurface) &&
               renderWithView(parallelJobs, mipView, &trilinearSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 4}, parallelSurface),
               "trilinear worker determinism", "serial or worker frame failed"))
        return false;
    if (!check(serialSurface.logicalPixels() == parallelSurface.logicalPixels(),
               "trilinear worker determinism", "output changed across worker counts"))
        return false;
    const uint32_t activeWorkers = vk_enhanced_active_workers();

    const TriangleJob perspectiveJob{
        makeTriangle({128, 68, 5550, 16.0, 16.0},
                     {192, 68, 5570, 240.0, 16.0},
                     {128, 132, 5530, 16.0, 240.0}),
        checker.data()};
    Surface blockLodSurface(0), scalarLodSurface(0);
    if (!check(renderWithView({perspectiveJob}, mipView, &trilinearSampler,
                              displayOptions, blockLodSurface),
               "trilinear perspective LOD", "block-selected LOD frame failed"))
        return false;
    {
        ScalarUvOracleScope scalarLodOracle(true);
        if (!check(renderWithView({perspectiveJob}, mipView, &trilinearSampler,
                                  displayOptions, scalarLodSurface),
                   "trilinear perspective LOD", "per-sample LOD oracle frame failed"))
            return false;
    }
    const auto blockPixels = blockLodSurface.logicalPixels();
    const auto scalarPixels = scalarLodSurface.logicalPixels();
    size_t lodOracleDifferences = 0;
    for (size_t i = 0; i < blockPixels.size(); ++i)
        if (blockPixels[i] != scalarPixels[i]) ++lodOracleDifferences;
    if (!check(lodOracleDifferences <= 32,
               "trilinear perspective LOD",
               "two-pixel LOD reuse diverged from the per-sample oracle"))
        return false;
    std::fprintf(stdout,
        "[enhanced_renderer] trilinear worker_count=%u per-sample_Lod_oracle_differences=%zu\n",
        activeWorkers, lodOracleDifferences);

    for (uint32_t colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
         colorSpace <= VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT; ++colorSpace) {
        Surface surface(0);
        const Options colorSpaceOptions{
            1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false, colorSpace};
        if (!check(renderWithView({minified}, mipView, &trilinearSampler,
                                  colorSpaceOptions, surface),
                   "trilinear color space", "a configured working space failed to render"))
            return false;
    }
    return check(g_exactFallbackCalls == 0, "trilinear sampling",
                 "valid trilinear descriptors selected exact fallback");
}

bool testAnisotropicMipSampling(const std::string& reportDirectory) {
    setGrayPalette();
    constexpr uint32_t textureSize = 256;
    std::vector<uint8_t> acrossMinor(textureSize * textureSize);
    std::vector<uint8_t> acrossMajor(textureSize * textureSize);
    for (uint32_t y = 0; y < textureSize; ++y) {
        for (uint32_t x = 0; x < textureSize; ++x) {
            acrossMinor[static_cast<size_t>(y) * textureSize + x] =
                ((static_cast<int>(x) - static_cast<int>(y)) & 1) ? 63 : 0;
            acrossMajor[static_cast<size_t>(y) * textureSize + x] =
                ((x + y) & 1u) ? 63 : 0;
        }
    }
    auto minorView = makeTextureView(
        acrossMinor.data(), acrossMinor.size(), textureSize, textureSize,
        textureSize);
    minorView.palette_identity = 0x564f4f444b414e4full;
    minorView.palette_epoch = 1;
    auto majorView = makeTextureView(
        acrossMajor.data(), acrossMajor.size(), textureSize, textureSize,
        textureSize);
    majorView.palette_identity = 0x564f4f444b414e50ull;
    majorView.palette_epoch = 1;
    auto baseMinorView = minorView;
    baseMinorView.palette_identity = 0;
    auto baseMajorView = majorView;
    baseMajorView.palette_identity = 0;

    const auto anisotropicSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const auto trilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const auto bilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const Options displayOptions{
        1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false,
        VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};

    const auto makeObliqueJob = [](const uint8_t* texture, double phase) {
        // The UV Jacobian columns are (2.7, 2.3) and (2.3, 2.7), giving
        // major/minor singular values 5.0/0.4 and a diagonal major axis.
        const double u = 20.0 + phase;
        const double v = 20.0 + phase;
        return TriangleJob{
            makeTriangle({120, 60, 5550, u, v},
                         {200, 60, 5550, u + 216.0, v + 184.0},
                         {120, 140, 5550, u + 184.0, v + 216.0}),
            texture};
    };
    const TriangleJob minorJob = makeObliqueJob(acrossMinor.data(), 0.0);
    Surface trilinearSurface(0), anisotropicSurface(0);
    if (!check(renderWithView({minorJob}, minorView, &trilinearSampler,
                              displayOptions, trilinearSurface) &&
               renderWithView({minorJob}, minorView, &anisotropicSampler,
                              displayOptions, anisotropicSurface),
               "anisotropic detail retention", "oblique checker failed to render"))
        return false;

    uint32_t authoredWidth = 0;
    uint32_t authoredHeight = 0;
    uint32_t authoredComponentBytes = 0;
    uint64_t authoredBytes = 0;
    const void* authoredData = nullptr;
    if (!check(vk_enhanced_test_get_mip_level(
                   minorView.palette_identity, 0, &authoredWidth,
                   &authoredHeight, &authoredComponentBytes,
                   &authoredData, &authoredBytes) &&
               authoredWidth == 128 && authoredHeight == 128 &&
               authoredComponentBytes == 1 && authoredData && authoredBytes,
               "anisotropic generated mip", "first generated level was unavailable"))
        return false;
    VoodkaEnhancedMipLevelV1 authoredLevel{
        static_cast<const uint8_t*>(authoredData), authoredBytes,
        authoredWidth, authoredHeight, authoredWidth * 3u,
        VK_ENHANCED_TEXEL_RGB8};
    auto authoredView = baseMinorView;
    authoredView.mip_levels = &authoredLevel;
    authoredView.mip_level_count = 1;
    Surface authoredAnisotropicSurface(0);
    if (!check(renderWithView({minorJob}, authoredView, &anisotropicSampler,
                              displayOptions, authoredAnisotropicSurface) &&
               authoredAnisotropicSurface.logicalPixels() ==
                   anisotropicSurface.logicalPixels(),
               "anisotropic authored mip",
               "caller RGB8 mip output differs from its generated-level equivalent"))
        return false;

    VoodkaEnhancedRendererStats anisotropicStats{};
    {
        RendererStatsScope statsScope;
        Surface statsSurface(0);
        if (!check(renderWithView({minorJob}, minorView, &anisotropicSampler,
                                  displayOptions, statsSurface) &&
                   vk_enhanced_get_last_stats(&anisotropicStats),
                   "anisotropic sample stats", "diagnostic render did not complete"))
            return false;
    }
    if (!check(anisotropicStats.shaded_samples > 0 &&
               anisotropicStats.bilinear_samples == anisotropicStats.shaded_samples &&
               anisotropicStats.indexed_texel_reads ==
                   anisotropicStats.shaded_samples * 16u,
               "anisotropic sample stats",
               "output samples or four-probe indexed reads were miscounted"))
        return false;

    const auto interior = [](int x, int y) {
        return x >= 128 && x < 192 && y >= 68 && y < 132 && x + y < 258;
    };
    uint64_t trilinearDetail = 0;
    uint64_t anisotropicDetail = 0;
    uint64_t trilinearError = 0;
    uint64_t anisotropicError = 0;
    uint64_t comparisonPixels = 0;
    constexpr uint32_t referenceTaps = 32;
    const double axis = 1.0 / std::sqrt(2.0);
    const auto sampleCheckerDisplay = [&](double u, double v) {
        u -= std::floor(u / textureSize) * textureSize;
        v -= std::floor(v / textureSize) * textureSize;
        const double floorU = std::floor(u);
        const double floorV = std::floor(v);
        const uint32_t x0 = static_cast<uint32_t>(floorU) & 255u;
        const uint32_t y0 = static_cast<uint32_t>(floorV) & 255u;
        const uint32_t x1 = (x0 + 1u) & 255u;
        const uint32_t y1 = (y0 + 1u) & 255u;
        const double fx = u - floorU;
        const double fy = v - floorV;
        const auto value = [&](uint32_t x, uint32_t y) {
            return acrossMinor[static_cast<size_t>(y) * textureSize + x]
                ? 255.0 : 0.0;
        };
        const double top = value(x0, y0) + (value(x1, y0) - value(x0, y0)) * fx;
        const double bottom = value(x0, y1) + (value(x1, y1) - value(x0, y1)) * fx;
        return top + (bottom - top) * fy;
    };
    const double shadeFactor = 0.25 + 0.75 * 14.0 / 15.0;
    for (int y = 68; y < 132; ++y) {
        for (int x = 128; x < 192; ++x) {
            if (!interior(x, y)) continue;
            double reference = 0.0;
            const double centerU = 20.0 + 2.7 * (x + 0.5 - 120.0) +
                                   2.3 * (y + 0.5 - 60.0);
            const double centerV = 20.0 + 2.3 * (x + 0.5 - 120.0) +
                                   2.7 * (y + 0.5 - 60.0);
            for (uint32_t tap = 0; tap < referenceTaps; ++tap) {
                const double position =
                    (static_cast<double>(tap) + 0.5) / referenceTaps - 0.5;
                reference += sampleCheckerDisplay(
                    centerU + axis * 5.0 * position,
                    centerV + axis * 5.0 * position) / referenceTaps;
            }
            const uint8_t referenceIndex = static_cast<uint8_t>(std::clamp(
                std::lround(reference * shadeFactor * 63.0 / 255.0), 0l, 63l));
            const uint8_t tri = trilinearSurface.at(x, y);
            const uint8_t aniso = anisotropicSurface.at(x, y);
            trilinearError += static_cast<uint64_t>(std::abs(
                static_cast<int>(tri) - referenceIndex));
            anisotropicError += static_cast<uint64_t>(std::abs(
                static_cast<int>(aniso) - referenceIndex));
            if (interior(x + 1, y)) {
                trilinearDetail += static_cast<uint64_t>(std::abs(
                    static_cast<int>(tri) - trilinearSurface.at(x + 1, y)));
                anisotropicDetail += static_cast<uint64_t>(std::abs(
                    static_cast<int>(aniso) - anisotropicSurface.at(x + 1, y)));
            }
            ++comparisonPixels;
        }
    }
    const double trilinearMae = static_cast<double>(trilinearError) / comparisonPixels;
    const double anisotropicMae = static_cast<double>(anisotropicError) / comparisonPixels;
    std::fprintf(stdout,
        "[enhanced_renderer] anisotropic 5.0:0.4 footprint detail=%llu/%llu high_sample_MAE=%.3f/%.3f (trilinear/anisotropic)\n",
        static_cast<unsigned long long>(trilinearDetail),
        static_cast<unsigned long long>(anisotropicDetail),
        trilinearMae, anisotropicMae);
    if (!check(comparisonPixels > 100 && anisotropicDetail > trilinearDetail * 4 &&
               anisotropicMae < trilinearMae * 0.65 && anisotropicMae < 12.0,
               "anisotropic detail retention",
               "four-tap output did not retain detail or approach the 32-tap reference"))
        return false;

    if (!reportDirectory.empty()) {
        Surface referenceSurface(0);
        for (int y = 68; y < 132; ++y) {
            for (int x = 128; x < 192; ++x) {
                if (!interior(x, y)) continue;
                double reference = 0.0;
                const double centerU = 20.0 + 2.7 * (x + 0.5 - 120.0) +
                                       2.3 * (y + 0.5 - 60.0);
                const double centerV = 20.0 + 2.3 * (x + 0.5 - 120.0) +
                                       2.7 * (y + 0.5 - 60.0);
                for (uint32_t tap = 0; tap < referenceTaps; ++tap) {
                    const double position =
                        (static_cast<double>(tap) + 0.5) / referenceTaps - 0.5;
                    reference += sampleCheckerDisplay(
                        centerU + axis * 5.0 * position,
                        centerV + axis * 5.0 * position) / referenceTaps;
                }
                referenceSurface.pixels[static_cast<size_t>(y) * kPitch + x] =
                    static_cast<uint8_t>(std::clamp(std::lround(
                        reference * shadeFactor * 63.0 / 255.0), 0l, 63l));
            }
        }
        std::ofstream capture(
            reportDirectory + "/anisotropic_mip_comparison.raw",
            std::ios::binary | std::ios::trunc);
        for (const Surface* surface : {&trilinearSurface,
                                       &anisotropicSurface,
                                       &referenceSurface}) {
            if (!capture)
                return check(false, "anisotropic visual capture",
                             "could not open comparison capture");
            const std::vector<uint8_t> pixels = surface->logicalPixels();
            capture.write(reinterpret_cast<const char*>(pixels.data()),
                          static_cast<std::streamsize>(pixels.size()));
            for (uint8_t channel : g_palette) {
                const uint8_t sixBit = static_cast<uint8_t>(
                    (channel * 63u + 127u) / 255u);
                capture.put(static_cast<char>(sixBit));
            }
        }
        if (!capture)
            return check(false, "anisotropic visual capture",
                         "failed writing comparison frames");
    }

    std::array<std::vector<uint8_t>, 8> bilinearMajorFrames{};
    std::array<std::vector<uint8_t>, 8> trilinearMajorFrames{};
    std::array<std::vector<uint8_t>, 8> anisotropicMajorFrames{};
    for (uint32_t phase = 0; phase < bilinearMajorFrames.size(); ++phase) {
        const TriangleJob job = makeObliqueJob(
            acrossMajor.data(), static_cast<double>(phase) / 8.0);
        Surface bilinear(0), trilinear(0), anisotropic(0);
        if (!check(renderWithView({job}, baseMajorView, &bilinearSampler,
                                  displayOptions, bilinear) &&
                   renderWithView({job}, majorView, &trilinearSampler,
                                  displayOptions, trilinear) &&
                   renderWithView({job}, majorView, &anisotropicSampler,
                                  displayOptions, anisotropic),
                   "anisotropic phase sweep", "translated oblique checker failed to render"))
            return false;
        bilinearMajorFrames[phase] = bilinear.logicalPixels();
        trilinearMajorFrames[phase] = trilinear.logicalPixels();
        anisotropicMajorFrames[phase] = anisotropic.logicalPixels();
    }
    const auto phaseVariance = [&](const auto& frames) {
        double sum = 0.0;
        uint64_t count = 0;
        for (int y = 68; y < 132; ++y) {
            for (int x = 128; x < 192; ++x) {
                if (!interior(x, y)) continue;
                double mean = 0.0;
                for (const auto& frame : frames)
                    mean += frame[static_cast<size_t>(y) * kWidth + x];
                mean /= frames.size();
                for (const auto& frame : frames) {
                    const double delta =
                        frame[static_cast<size_t>(y) * kWidth + x] - mean;
                    sum += delta * delta;
                }
                count += frames.size();
            }
        }
        return sum / count;
    };
    const double bilinearVariance = phaseVariance(bilinearMajorFrames);
    const double trilinearVariance = phaseVariance(trilinearMajorFrames);
    const double anisotropicVariance = phaseVariance(anisotropicMajorFrames);
    std::fprintf(stdout,
        "[enhanced_renderer] anisotropic major-axis phase variance bilinear=%.4f trilinear=%.4f anisotropic=%.4f\n",
        bilinearVariance, trilinearVariance, anisotropicVariance);
    if (!check(bilinearVariance > 0.0 &&
               anisotropicVariance < bilinearVariance * 0.25,
               "anisotropic phase stability",
               "four-tap major-axis integration did not suppress phase shimmer"))
        return false;

    constexpr double minorFootprint = 1.2;
    uint8_t centerSamples[41]{};
    for (uint32_t i = 0; i < 41; ++i) {
        const double ratio = 1.0 + i * 0.1;
        const double major = minorFootprint * ratio;
        const double u0 = 128.0 - major * 16.0;
        const double v0 = 127.7 - major * 16.0;
        const double duDx = (major + minorFootprint) * 0.5;
        const double dvDx = (major - minorFootprint) * 0.5;
        const double duDy = dvDx;
        const double dvDy = duDx;
        const TriangleJob job{
            makeTriangle({144, 84, 5550, u0, v0},
                         {176, 84, 5550, u0 + duDx * 32.0,
                          v0 + dvDx * 32.0},
                         {144, 116, 5550, u0 + duDy * 32.0,
                          v0 + dvDy * 32.0}),
            acrossMajor.data()};
        Surface surface(0);
        if (!check(renderWithView({job}, majorView, &anisotropicSampler,
                                  displayOptions, surface),
                   "anisotropic quality transition", "ratio sweep failed to render"))
            return false;
        centerSamples[i] = surface.at(152, 96);
    }
    uint32_t maxTransitionDelta = 0;
    for (size_t i = 1; i < 41; ++i) {
        const uint32_t delta = static_cast<uint32_t>(std::abs(
            static_cast<int>(centerSamples[i]) - centerSamples[i - 1]));
        maxTransitionDelta = std::max(maxTransitionDelta, delta);
    }
    std::fprintf(stdout,
        "[enhanced_renderer] anisotropic tap-class sweep ratio=1.0..5.0 max_adjacent_palette_delta=%u\n",
        maxTransitionDelta);
    if (!check(maxTransitionDelta <= 12,
               "anisotropic quality transition",
               "output jumped across the one/two/four-probe transitions"))
        return false;

    const TriangleJob perspectiveJob{
        makeTriangle({120, 60, 5350, 20.0, 20.0},
                     {200, 60, 5550, 236.0, 204.0},
                     {120, 140, 5750, 204.0, 236.0}),
        acrossMinor.data()};
    Surface blockSurface(0), scalarSurface(0);
    if (!check(renderWithView({perspectiveJob}, minorView,
                              &anisotropicSampler, displayOptions, blockSurface),
               "anisotropic perspective oracle", "block footprint failed to render"))
        return false;
    {
        ScalarUvOracleScope scalarOracle(true);
        if (!check(renderWithView({perspectiveJob}, minorView,
                                  &anisotropicSampler, displayOptions, scalarSurface),
                   "anisotropic perspective oracle", "per-sample oracle failed to render"))
            return false;
    }
    const auto blockPixels = blockSurface.logicalPixels();
    const auto scalarPixels = scalarSurface.logicalPixels();
    size_t perspectiveDifferences = 0;
    for (size_t i = 0; i < blockPixels.size(); ++i)
        perspectiveDifferences += blockPixels[i] != scalarPixels[i];
    std::fprintf(stdout,
        "[enhanced_renderer] anisotropic perspective block/scalar differences=%zu\n",
        perspectiveDifferences);
    if (!check(perspectiveDifferences <= 64,
               "anisotropic perspective oracle",
               "block footprint diverged excessively from per-sample evaluation"))
        return false;

    const std::vector<TriangleJob> parallelJobs(64, minorJob);
    Surface serialSurface(0), parallelSurface(0);
    if (!check(renderWithView(parallelJobs, minorView, &anisotropicSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 1}, serialSurface) &&
               renderWithView(parallelJobs, minorView, &anisotropicSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 4}, parallelSurface),
               "anisotropic worker determinism", "serial/worker render failed"))
        return false;
    if (!check(serialSurface.logicalPixels() == parallelSurface.logicalPixels() &&
               vk_enhanced_active_workers() == 4,
               "anisotropic worker determinism",
               "parallel output changed or failed to activate four workers"))
        return false;

    Surface noMipAnisotropic(0), noMipBilinear(0);
    if (!check(renderWithView({minorJob}, baseMinorView, &anisotropicSampler,
                              displayOptions, noMipAnisotropic) &&
               renderWithView({minorJob}, baseMinorView, &bilinearSampler,
                              displayOptions, noMipBilinear) &&
               noMipAnisotropic.logicalPixels() == noMipBilinear.logicalPixels(),
               "anisotropic base fallback",
               "missing mips did not preserve the base bilinear fallback"))
        return false;

    for (uint32_t colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
         colorSpace <= VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT; ++colorSpace) {
        Surface surface(0);
        const Options colorOptions{
            1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false, colorSpace};
        if (!check(renderWithView({minorJob}, minorView, &anisotropicSampler,
                                  colorOptions, surface),
                   "anisotropic color space", "a working color space failed"))
            return false;
    }
    return check(g_exactFallbackCalls == 0, "anisotropic filtering",
                 "valid anisotropic input selected exact fallback");
}

bool testEwaMipSampling(const std::string& reportDirectory) {
    setGrayPalette();
    constexpr uint32_t textureSize = 256;
    std::vector<uint8_t> acrossMinor(textureSize * textureSize);
    for (uint32_t y = 0; y < textureSize; ++y)
        for (uint32_t x = 0; x < textureSize; ++x)
            acrossMinor[static_cast<size_t>(y) * textureSize + x] =
                ((static_cast<int>(x) - static_cast<int>(y)) & 1) ? 63 : 0;
    auto view = makeTextureView(
        acrossMinor.data(), acrossMinor.size(), textureSize, textureSize,
        textureSize);
    view.palette_identity = 0x564f4f444b414557ull;
    view.palette_epoch = 1;
    const auto ewaSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_EWA,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const auto anisotropicSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const auto trilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const auto bilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const Options displayOptions{
        1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false,
        VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};
    const auto makeObliqueJob = [&](const uint8_t* texture, double phase) {
        const double u = 20.0 + phase;
        const double v = 20.0 + phase;
        return TriangleJob{
            makeTriangle({120, 60, 5550, u, v},
                         {200, 60, 5550, u + 216.0, v + 184.0},
                         {120, 140, 5550, u + 184.0, v + 216.0}),
            texture};
    };
    const TriangleJob job = makeObliqueJob(acrossMinor.data(), 0.0);
    Surface ewaSurface(0), anisotropicSurface(0), trilinearSurface(0);
    if (!check(renderWithView({job}, view, &ewaSampler, displayOptions, ewaSurface) &&
               renderWithView({job}, view, &anisotropicSampler, displayOptions,
                              anisotropicSurface) &&
               renderWithView({job}, view, &trilinearSampler, displayOptions,
                              trilinearSurface),
               "EWA quality reference", "oblique checker failed to render"))
        return false;
    const auto ewaSamplerV2 = makeSamplerV2(
        VK_ENHANCED_SAMPLER_FILTER_EWA,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_MATERIAL_HINT_ORDINARY_COLOR);
    Surface ewaV2Surface(0);
    if (!check(renderWithQualityPolicy(
                   {job}, {ewaSamplerV2}, view,
                   std::numeric_limits<uint64_t>::max(), displayOptions,
                   ewaV2Surface) &&
               ewaV2Surface.logicalPixels() == ewaSurface.logicalPixels(),
               "EWA sampler V2", "V2 material submission changed EWA output"))
        return false;

    VoodkaEnhancedEwaStatsV1 ewaStats{};
    {
        RendererStatsScope statsScope;
        Surface statsSurface(0);
        if (!check(renderWithView({job}, view, &ewaSampler, displayOptions,
                                  statsSurface),
                   "EWA diagnostics", "diagnostic frame failed to render"))
            return false;
        vk_enhanced_get_last_ewa_stats(&ewaStats);
    }
    if (!check(ewaStats.ewa_samples > 0 &&
               ewaStats.max_taps_per_sample > 0 &&
               ewaStats.max_taps_per_sample <= VK_ENHANCED_EWA_MAX_TAPS &&
               ewaStats.source_texel_taps <=
                   ewaStats.ewa_samples * VK_ENHANCED_EWA_MAX_TAPS &&
               ewaStats.fallback_samples == 0,
               "EWA tap cap", "normal EWA footprint exceeded its cap or fell back"))
        return false;

    const auto interior = [](int x, int y) {
        return x >= 128 && x < 192 && y >= 68 && y < 132 && x + y < 258;
    };
    const auto sampleCheckerDisplay = [&](double u, double v) {
        u -= std::floor(u / textureSize) * textureSize;
        v -= std::floor(v / textureSize) * textureSize;
        const double floorU = std::floor(u);
        const double floorV = std::floor(v);
        const uint32_t x0 = static_cast<uint32_t>(floorU) & 255u;
        const uint32_t y0 = static_cast<uint32_t>(floorV) & 255u;
        const uint32_t x1 = (x0 + 1u) & 255u;
        const uint32_t y1 = (y0 + 1u) & 255u;
        const double fx = u - floorU;
        const double fy = v - floorV;
        const auto value = [&](uint32_t x, uint32_t y) {
            return acrossMinor[static_cast<size_t>(y) * textureSize + x]
                ? 255.0 : 0.0;
        };
        const double top = value(x0, y0) + (value(x1, y0) - value(x0, y0)) * fx;
        const double bottom = value(x0, y1) + (value(x1, y1) - value(x0, y1)) * fx;
        return top + (bottom - top) * fy;
    };
    constexpr uint32_t referenceTaps = 128;
    const double axis = 1.0 / std::sqrt(2.0);
    const double shadeFactor = 0.25 + 0.75 * 14.0 / 15.0;
    uint64_t ewaError = 0;
    uint64_t anisotropicError = 0;
    uint64_t trilinearError = 0;
    uint64_t comparisonPixels = 0;
    Surface referenceSurface(0);
    for (int y = 68; y < 132; ++y) {
        for (int x = 128; x < 192; ++x) {
            if (!interior(x, y)) continue;
            double reference = 0.0;
            const double centerU = 20.0 + 2.7 * (x + 0.5 - 120.0) +
                                   2.3 * (y + 0.5 - 60.0);
            const double centerV = 20.0 + 2.3 * (x + 0.5 - 120.0) +
                                   2.7 * (y + 0.5 - 60.0);
            for (uint32_t tap = 0; tap < referenceTaps; ++tap) {
                const double position =
                    (static_cast<double>(tap) + 0.5) / referenceTaps - 0.5;
                reference += sampleCheckerDisplay(
                    centerU + axis * 5.0 * position,
                    centerV + axis * 5.0 * position) / referenceTaps;
            }
            const uint8_t referenceIndex = static_cast<uint8_t>(std::clamp(
                std::lround(reference * shadeFactor * 63.0 / 255.0), 0l, 63l));
            referenceSurface.pixels[static_cast<size_t>(y) * kPitch + x] =
                referenceIndex;
            ewaError += static_cast<uint64_t>(std::abs(
                static_cast<int>(ewaSurface.at(x, y)) - referenceIndex));
            anisotropicError += static_cast<uint64_t>(std::abs(
                static_cast<int>(anisotropicSurface.at(x, y)) - referenceIndex));
            trilinearError += static_cast<uint64_t>(std::abs(
                static_cast<int>(trilinearSurface.at(x, y)) - referenceIndex));
            ++comparisonPixels;
        }
    }
    const double ewaMae = static_cast<double>(ewaError) / comparisonPixels;
    const double anisotropicMae =
        static_cast<double>(anisotropicError) / comparisonPixels;
    const double trilinearMae = static_cast<double>(trilinearError) / comparisonPixels;
    std::fprintf(stdout,
        "[enhanced_renderer] EWA 5.0:0.4 footprint mean_taps=%.2f max_taps=%u high_sample_MAE(EWA/Feline/trilinear)=%.3f/%.3f/%.3f\n",
        static_cast<double>(ewaStats.source_texel_taps) / ewaStats.ewa_samples,
        ewaStats.max_taps_per_sample,
        ewaMae, anisotropicMae, trilinearMae);
    if (!check(comparisonPixels > 100 && ewaMae < 12.0 &&
               ewaMae <= anisotropicMae * 0.95 && ewaMae < trilinearMae,
               "EWA quality reference",
               "EWA did not preserve minor-axis detail against Feline and the 128-sample reference"))
        return false;

    std::vector<uint8_t> acrossMajor(textureSize * textureSize);
    for (uint32_t y = 0; y < textureSize; ++y)
        for (uint32_t x = 0; x < textureSize; ++x)
            acrossMajor[static_cast<size_t>(y) * textureSize + x] =
                ((x + y) & 1u) ? 63 : 0;
    auto majorView = makeTextureView(
        acrossMajor.data(), acrossMajor.size(), textureSize, textureSize,
        textureSize);
    majorView.palette_identity = 0x564f4f444b41454dull;
    majorView.palette_epoch = 1;
    auto majorBaseView = majorView;
    majorBaseView.palette_identity = 0;
    constexpr uint32_t phaseCount = 8;
    std::array<std::vector<uint8_t>, phaseCount> bilinearPhaseFrames{};
    std::array<std::vector<uint8_t>, phaseCount> anisotropicPhaseFrames{};
    std::array<std::vector<uint8_t>, phaseCount> ewaPhaseFrames{};
    for (uint32_t phase = 0; phase < phaseCount; ++phase) {
        const TriangleJob phaseJob = makeObliqueJob(
            acrossMajor.data(), static_cast<double>(phase) / phaseCount);
        Surface bilinearPhase(0), anisotropicPhase(0), ewaPhase(0);
        if (!check(renderWithView({phaseJob}, majorBaseView, &bilinearSampler,
                                  displayOptions, bilinearPhase) &&
                   renderWithView({phaseJob}, majorView, &anisotropicSampler,
                                  displayOptions, anisotropicPhase) &&
                   renderWithView({phaseJob}, majorView, &ewaSampler,
                                  displayOptions, ewaPhase),
                   "EWA phase stability", "translated checker frame failed to render"))
            return false;
        bilinearPhaseFrames[phase] = bilinearPhase.logicalPixels();
        anisotropicPhaseFrames[phase] = anisotropicPhase.logicalPixels();
        ewaPhaseFrames[phase] = ewaPhase.logicalPixels();
    }
    const auto phaseVariance = [&](const auto& frames) {
        double sum = 0.0;
        uint64_t count = 0;
        for (int y = 68; y < 132; ++y) {
            for (int x = 128; x < 192; ++x) {
                if (!interior(x, y)) continue;
                double mean = 0.0;
                for (const auto& frame : frames)
                    mean += frame[static_cast<size_t>(y) * kWidth + x];
                mean /= frames.size();
                for (const auto& frame : frames) {
                    const double delta =
                        frame[static_cast<size_t>(y) * kWidth + x] - mean;
                    sum += delta * delta;
                }
                count += frames.size();
            }
        }
        return sum / count;
    };
    const double bilinearPhaseVariance = phaseVariance(bilinearPhaseFrames);
    const double anisotropicPhaseVariance =
        phaseVariance(anisotropicPhaseFrames);
    const double ewaPhaseVariance = phaseVariance(ewaPhaseFrames);
    std::fprintf(stdout,
        "[enhanced_renderer] EWA major-axis phase variance bilinear=%.4f Feline=%.4f EWA=%.4f\n",
        bilinearPhaseVariance, anisotropicPhaseVariance, ewaPhaseVariance);
    if (!check(bilinearPhaseVariance > 0.0 &&
               ewaPhaseVariance < bilinearPhaseVariance * 0.25 &&
               ewaPhaseVariance <= anisotropicPhaseVariance * 1.2,
               "EWA phase stability",
               "EWA did not reduce phase shimmer relative to bilinear and Feline sampling"))
        return false;

    if (!reportDirectory.empty()) {
        std::ofstream capture(reportDirectory + "/ewa_mip_comparison.raw",
                              std::ios::binary | std::ios::trunc);
        for (const Surface* surface : {&trilinearSurface, &anisotropicSurface,
                                       &ewaSurface, &referenceSurface}) {
            if (!capture)
                return check(false, "EWA visual capture",
                             "could not open comparison capture");
            const std::vector<uint8_t> pixels = surface->logicalPixels();
            capture.write(reinterpret_cast<const char*>(pixels.data()),
                          static_cast<std::streamsize>(pixels.size()));
            for (uint8_t channel : g_palette) {
                const uint8_t sixBit = static_cast<uint8_t>(
                    (channel * 63u + 127u) / 255u);
                capture.put(static_cast<char>(sixBit));
            }
        }
        if (!capture)
            return check(false, "EWA visual capture", "capture write failed");
    }

    const TriangleJob capJob{
        makeTriangle({158, 98, 5550, 0.0, 0.0},
                     {161, 98, 5550, 240.0, 0.0},
                     {158, 101, 5550, 0.0, 0.0}),
        acrossMinor.data()};
    Surface capEwaSurface(0), capTrilinearSurface(0);
    VoodkaEnhancedEwaStatsV1 capStats{};
    {
        RendererStatsScope statsScope;
        if (!renderWithView({capJob}, view, &ewaSampler, displayOptions,
                            capEwaSurface))
            return check(false, "EWA cap fallback", "stress footprint failed to render");
        vk_enhanced_get_last_ewa_stats(&capStats);
    }
    if (!check(capStats.fallback_samples > 0 &&
               capStats.max_taps_per_sample <= VK_ENHANCED_EWA_MAX_TAPS &&
               renderWithView({capJob}, view, &trilinearSampler, displayOptions,
                              capTrilinearSurface) &&
               capEwaSurface.logicalPixels() == capTrilinearSurface.logicalPixels(),
               "EWA cap fallback",
               "oversized ellipse did not use bounded deterministic trilinear fallback"))
        return false;

    const auto clampEwaSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_EWA,
        VK_ENHANCED_WRAP_CLAMP, VK_ENHANCED_WRAP_CLAMP);
    const TriangleJob clampEdgeJob{
        makeTriangle({158, 98, 5550, 250.0, 250.0},
                     {161, 98, 5550, 255.0, 250.0},
                     {158, 101, 5550, 250.0, 255.0}),
        acrossMinor.data()};
    Surface clampEdgeSurface(0);
    VoodkaEnhancedEwaStatsV1 clampStats{};
    {
        RendererStatsScope statsScope;
        if (!check(renderWithView({clampEdgeJob}, view, &clampEwaSampler,
                                  displayOptions, clampEdgeSurface) &&
                   clampEdgeSurface.guardsIntact(),
                   "EWA clamp edge", "clamped footprint damaged or failed to render"))
            return false;
        vk_enhanced_get_last_ewa_stats(&clampStats);
    }
    if (!check(clampStats.ewa_samples > 0 &&
               clampStats.max_taps_per_sample <= VK_ENHANCED_EWA_MAX_TAPS,
               "EWA clamp edge", "clamped edge samples exceeded the fixed tap cap"))
        return false;

    auto baseOnlyView = view;
    baseOnlyView.palette_identity = 0;
    const TriangleJob minifiedJob{
        makeTriangle({128, 68, 5550, 16.0, 16.0},
                     {192, 68, 5550, 240.0, 16.0},
                     {128, 132, 5550, 16.0, 240.0}),
        acrossMinor.data()};
    std::array<VoodkaEnhancedMipLevelV1, 2> generatedRgbMips{};
    for (uint32_t level = 0; level < generatedRgbMips.size(); ++level) {
        uint32_t mipWidth = 0;
        uint32_t mipHeight = 0;
        uint32_t componentBytes = 0;
        uint64_t mipBytes = 0;
        const void* mipData = nullptr;
        if (!check(vk_enhanced_test_get_mip_level(
                       view.palette_identity, level, &mipWidth, &mipHeight,
                       &componentBytes, &mipData, &mipBytes) &&
                   mipWidth == (level == 0 ? 128u : 64u) &&
                   mipHeight == mipWidth && componentBytes == 1 && mipData &&
                   mipBytes == static_cast<uint64_t>(mipWidth) * mipHeight * 3u,
                   "EWA generated mip chain",
                   "the display RGB mip chain did not expose two valid levels"))
            return false;
        generatedRgbMips[level] = {
            static_cast<const uint8_t*>(mipData), mipBytes,
            mipWidth, mipHeight, mipWidth * 3u, VK_ENHANCED_TEXEL_RGB8};
    }
    auto authoredRgbView = baseOnlyView;
    authoredRgbView.mip_levels = generatedRgbMips.data();
    authoredRgbView.mip_level_count = generatedRgbMips.size();
    Surface generatedMipSurface(0), authoredRgbSurface(0);
    if (!check(renderWithView({minifiedJob}, view, &ewaSampler,
                              displayOptions, generatedMipSurface) &&
               renderWithView({minifiedJob}, authoredRgbView, &ewaSampler,
                              displayOptions, authoredRgbSurface) &&
               generatedMipSurface.logicalPixels() ==
                   authoredRgbSurface.logicalPixels(),
               "EWA authored RGB mips",
               "generated and caller-provided RGB levels produced different EWA output"))
        return false;

    std::vector<uint8_t> authoredIndex0(128u * 128u, 63);
    std::vector<uint8_t> authoredIndex1(64u * 64u, 63);
    std::array<VoodkaEnhancedMipLevelV1, 2> authoredIndexMips{{
        {authoredIndex0.data(), authoredIndex0.size(), 128, 128, 128,
         VK_ENHANCED_TEXEL_INDEX8},
        {authoredIndex1.data(), authoredIndex1.size(), 64, 64, 64,
         VK_ENHANCED_TEXEL_INDEX8}}};
    auto authoredIndexView = baseOnlyView;
    authoredIndexView.mip_levels = authoredIndexMips.data();
    authoredIndexView.mip_level_count = authoredIndexMips.size();
    auto whiteTexture = solidTexture(63);
    const auto whiteView = makeTextureView(
        whiteTexture.data(), whiteTexture.size(), 256, 256, 256);
    const TriangleJob whiteJob{minifiedJob.input, whiteTexture.data()};
    Surface authoredIndexSurface(0), whiteBilinearSurface(0);
    if (!check(renderWithView({minifiedJob}, authoredIndexView, &ewaSampler,
                              displayOptions, authoredIndexSurface) &&
               renderWithView({whiteJob}, whiteView, &bilinearSampler,
                              displayOptions, whiteBilinearSurface) &&
               authoredIndexSurface.logicalPixels() ==
                   whiteBilinearSurface.logicalPixels(),
               "EWA authored INDEX8 mips",
               "indexed mip texels did not use the captured palette and shade"))
        return false;

    Surface missingMipEwa(0), baseBilinear(0);
    if (!check(renderWithView({job}, baseOnlyView, &ewaSampler,
                              displayOptions, missingMipEwa) &&
               renderWithView({job}, baseOnlyView, &bilinearSampler,
                              displayOptions, baseBilinear) &&
               missingMipEwa.logicalPixels() == baseBilinear.logicalPixels(),
               "EWA base fallback", "missing mip data changed bilinear output"))
        return false;

    for (uint32_t colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
         colorSpace <= VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT; ++colorSpace) {
        Surface colorSurface(0);
        const Options colorOptions{
            1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false, colorSpace};
        if (!check(renderWithView({job}, view, &ewaSampler,
                                  colorOptions, colorSurface),
                   "EWA color spaces", "a working color space failed"))
            return false;
    }

    std::vector<TriangleJob> repeatedJobs(64, job);
    Surface serialSurface(0), parallelSurface(0);
    Options serialOptions = displayOptions;
    Options parallelOptions = displayOptions;
    parallelOptions.workers = 4;
    VoodkaEnhancedEwaStatsV1 parallelStats{};
    {
        RendererStatsScope statsScope;
        if (!renderWithView(repeatedJobs, view, &ewaSampler,
                            serialOptions, serialSurface) ||
            !renderWithView(repeatedJobs, view, &ewaSampler,
                            parallelOptions, parallelSurface))
            return check(false, "EWA worker determinism", "serial or parallel render failed");
        vk_enhanced_get_last_ewa_stats(&parallelStats);
    }
    return check(serialSurface.logicalPixels() == parallelSurface.logicalPixels() &&
                 parallelStats.max_taps_per_sample <= VK_ENHANCED_EWA_MAX_TAPS &&
                 parallelStats.ewa_samples > 0 && g_exactFallbackCalls == 0,
                 "EWA worker determinism",
                 "parallel output, bounded taps, or enhanced-path routing changed");
}

bool testAnisotropicQualityBudgets(const std::string& reportDirectory) {
    setVgaPalette();
    std::vector<uint8_t> texture(256u * 256u);
    std::vector<uint8_t> mip(128u * 128u);
    for (uint32_t y = 0; y < 256; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            texture[static_cast<size_t>(y) * 256 + x] =
                ((x ^ y) & 1u) ? 200 : 24;
    for (uint32_t y = 0; y < 128; ++y)
        for (uint32_t x = 0; x < 128; ++x)
            mip[static_cast<size_t>(y) * 128 + x] =
                texture[static_cast<size_t>(y * 2) * 256 + x * 2];

    VoodkaEnhancedTextureViewV1 view = makeTextureView(
        texture.data(), texture.size(), 256, 256, 256);
    const VoodkaEnhancedMipLevelV1 mipLevel{
        mip.data(), mip.size(), 128, 128, 128, VK_ENHANCED_TEXEL_INDEX8};
    view.mip_levels = &mipLevel;
    view.mip_level_count = 1;

    const auto makeScreenJob = [&](int topY) {
        return TriangleJob{
            makeTriangle({80, topY, 4000, 20.0, 20.0},
                         {100, topY, 4000, 74.0, 66.0},
                         {80, topY + 12, 4000, 47.6, 52.4}),
            texture.data()};
    };
    const std::vector<TriangleJob> jobs{
        makeScreenJob(30), makeScreenJob(30), makeScreenJob(30)};
    const std::vector<VoodkaEnhancedSamplerStateV2> samplers{
        makeSamplerV2(VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
                     VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT,
                     VK_ENHANCED_MATERIAL_HINT_ORDINARY_COLOR),
        makeSamplerV2(VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
                     VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT,
                     VK_ENHANCED_MATERIAL_HINT_PIXEL_ART),
        makeSamplerV2(VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
                     VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT,
                     VK_ENHANCED_MATERIAL_HINT_LOOKUP_LIGHTMAP)};
    const Options serialOptions{
        1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false,
        VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};
    const VoodkaEnhancedRendererOptions config = rendererOptions(serialOptions);
    Surface rejectedQualitySurface(0);
    const VoodkaEnhancedFrameQualityV1 invalidQuality{
        sizeof(VoodkaEnhancedFrameQualityV1),
        VK_ENHANCED_FRAME_QUALITY_VERSION_1 + 1, 0};
    if (!vk_enhanced_configure(&config) ||
        !check(vk_enhanced_begin_frame_v1(
                   &rejectedQualitySurface.frame,
                   rejectedQualitySurface.worker.get(), &invalidQuality) == 0,
               "frame quality validation",
               "unsupported quality policy version was accepted"))
        return false;
    const VoodkaEnhancedSamplerStateV1 trilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const VoodkaEnhancedSamplerStateV1 anisotropicSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);

    RendererStatsScope statsScope;
    const auto renderBudget = [&](uint64_t budget, uint32_t workers,
                                  Surface& surface,
                                  VoodkaEnhancedRendererStats& stats) {
        Options options = serialOptions;
        options.workers = workers;
        const bool rendered = renderWithQualityPolicy(
            jobs, samplers, view, budget, options, surface);
        return rendered && vk_enhanced_get_last_stats(&stats) != 0;
    };
    const auto checkReads = [&](const char* label, uint64_t budget,
                                uint64_t probesPerPixel,
                                VoodkaEnhancedRendererStats& stats) {
        Surface surface(0);
        if (!renderBudget(budget, 1, surface, stats) ||
            stats.shaded_samples == 0 || stats.shaded_samples % jobs.size() != 0)
            return check(false, label, "budgeted frame or stats failed");
        const uint64_t samplesPerMaterial =
            stats.shaded_samples / jobs.size();
        return check(stats.bilinear_samples == stats.shaded_samples &&
                     stats.indexed_texel_reads ==
                         samplesPerMaterial * probesPerPixel,
                     label,
                     "probe budget did not select the expected deterministic tap tier");
    };

    VoodkaEnhancedRendererStats zeroBudgetStats{};
    if (!checkReads("zero filter budget", 0, 12, zeroBudgetStats))
        return false;
    Surface zeroBudgetSurface(0), trilinearSurface(0);
    if (!renderBudget(0, 1, zeroBudgetSurface, zeroBudgetStats) ||
        !renderWithView(jobs, view, &trilinearSampler,
                        serialOptions, trilinearSurface) ||
        !check(zeroBudgetSurface.logicalPixels() ==
                   trilinearSurface.logicalPixels(),
               "zero filter budget",
               "trilinear budget fallback changed the selected filter output"))
        return false;

    VoodkaEnhancedRendererStats priorityStats{};
    if (!checkReads("material budget priority", 720, 40, priorityStats))
        return false;
    VoodkaEnhancedRendererStats pixelArtStats{};
    if (!checkReads("pixel-art budget tier", 960, 44, pixelArtStats))
        return false;
    VoodkaEnhancedRendererStats lookupStats{};
    if (!checkReads("lookup budget tier", 1200, 48, lookupStats))
        return false;

    Surface unlimitedSurface(0), legacyAnisotropicSurface(0);
    VoodkaEnhancedRendererStats unlimitedStats{};
    if (!renderBudget(std::numeric_limits<uint64_t>::max(), 1,
                      unlimitedSurface, unlimitedStats) ||
        !renderWithView(jobs, view, &anisotropicSampler,
                        serialOptions, legacyAnisotropicSurface) ||
        !check(unlimitedSurface.logicalPixels() ==
                   legacyAnisotropicSurface.logicalPixels(),
               "unlimited filter budget",
               "the versioned quality path changed legacy anisotropic output"))
        return false;

    Surface serialBudgetSurface(0), parallelBudgetSurface(0);
    VoodkaEnhancedRendererStats serialBudgetStats{};
    VoodkaEnhancedRendererStats parallelBudgetStats{};
    if (!renderBudget(960, 1, serialBudgetSurface, serialBudgetStats) ||
        !renderBudget(960, 4, parallelBudgetSurface, parallelBudgetStats) ||
        !check(serialBudgetSurface.logicalPixels() ==
                   parallelBudgetSurface.logicalPixels() &&
               sameRenderCounts(serialBudgetStats, parallelBudgetStats) &&
               parallelBudgetStats.worker_count == 4,
               "budget worker determinism",
               "quality allocation or output changed across worker counts"))
        return false;

    if (!reportDirectory.empty()) {
        std::vector<uint8_t> visualTexture(256u * 256u);
        std::vector<uint8_t> visualMip(128u * 128u);
        for (uint32_t y = 0; y < 256; ++y)
            for (uint32_t x = 0; x < 256; ++x)
                visualTexture[static_cast<size_t>(y) * 256 + x] =
                    (((x / 8) + (y / 8)) & 1u) ? 200 : 24;
        for (uint32_t y = 0; y < 128; ++y)
            for (uint32_t x = 0; x < 128; ++x)
                visualMip[static_cast<size_t>(y) * 128 + x] =
                    visualTexture[static_cast<size_t>(y * 2) * 256 + x * 2];
        VoodkaEnhancedTextureViewV1 visualView = makeTextureView(
            visualTexture.data(), visualTexture.size(), 256, 256, 256);
        const VoodkaEnhancedMipLevelV1 visualMipLevel{
            visualMip.data(), visualMip.size(), 128, 128, 128,
            VK_ENHANCED_TEXEL_INDEX8};
        visualView.mip_levels = &visualMipLevel;
        visualView.mip_level_count = 1;
        const TriangleJob visualJob{
            makeTriangle({10, 20, 4000, 20.0, 20.0},
                         {110, 20, 4000, 240.0, 200.0},
                         {10, 80, 4000, 128.0, 152.0}),
            visualTexture.data()};
        Surface oneTapSurface(0), twoTapSurface(0), fourTapSurface(0);
        if (!renderWithQualityPolicy({visualJob}, {samplers[0]}, visualView, 0,
                                     serialOptions, oneTapSurface) ||
            !renderWithQualityPolicy({visualJob}, {samplers[0]}, visualView,
                                     8000,
                                     serialOptions, twoTapSurface) ||
            !renderWithQualityPolicy(
                {visualJob}, {samplers[0]}, visualView,
                std::numeric_limits<uint64_t>::max(), serialOptions,
                fourTapSurface))
            return check(false, "quality budget visual capture",
                         "could not render one/two/four probe comparison");
        std::ofstream capture(
            reportDirectory + "/anisotropic_budget_comparison.raw",
            std::ios::binary | std::ios::trunc);
        for (const Surface* surface : {&oneTapSurface, &twoTapSurface,
                                       &fourTapSurface}) {
            if (!capture)
                return check(false, "quality budget visual capture",
                             "could not open comparison capture");
            const std::vector<uint8_t> pixels = surface->logicalPixels();
            capture.write(reinterpret_cast<const char*>(pixels.data()),
                          static_cast<std::streamsize>(pixels.size()));
            for (uint8_t channel : g_palette) {
                const uint8_t sixBit = static_cast<uint8_t>(
                    (channel * 63u + 127u) / 255u);
                capture.put(static_cast<char>(sixBit));
            }
        }
        if (!capture)
            return check(false, "quality budget visual capture",
                         "failed writing comparison capture");
    }

    std::fprintf(stdout,
        "[enhanced_renderer] quality budget shaded=%llu reads zero/4x/priority/pixel-art/lookup=%llu/%llu/%llu/%llu/%llu\n",
        static_cast<unsigned long long>(zeroBudgetStats.shaded_samples),
        static_cast<unsigned long long>(zeroBudgetStats.indexed_texel_reads),
        static_cast<unsigned long long>(unlimitedStats.indexed_texel_reads),
        static_cast<unsigned long long>(priorityStats.indexed_texel_reads),
        static_cast<unsigned long long>(pixelArtStats.indexed_texel_reads),
        static_cast<unsigned long long>(lookupStats.indexed_texel_reads));
    return check(g_exactFallbackCalls == 0, "quality budget",
                 "valid budget or material hint selected exact fallback");
}

bool testInvalidTextureViewsFallBack() {
    setGrayPalette();
    constexpr uint32_t width = 128;
    constexpr uint32_t height = 152;
    constexpr uint32_t stride = width + 9;
    std::vector<uint8_t> texture(static_cast<size_t>(stride) * height, 80);
    const VoodkaEnhancedTextureViewV1 baseView = makeTextureView(
        texture.data(), texture.size(), width, height, stride);
    const TriangleJob job{simpleTriangle(5550, 20.0, 20.0), texture.data()};
    const auto sampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_NEAREST, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT);
    auto expectFallback = [&](const char* name,
                              const VoodkaEnhancedTextureViewV1& view,
                              const VoodkaEnhancedSamplerStateV1& state) {
        const int before = g_exactFallbackCalls;
        Surface surface(0);
        const bool rendered = renderWithView({job}, view, &state,
                                             {1, 0, VK_ENHANCED_FILTER_NEAREST, 1},
                                             surface);
        return check(rendered && g_exactFallbackCalls == before + 1,
                     name, "invalid descriptor did not select exact fallback safely");
    };

    VoodkaEnhancedTextureViewV1 invalid = baseView;
    invalid.byte_length = static_cast<uint64_t>(height - 1) * stride + width - 1;
    if (!expectFallback("truncated texture", invalid, sampler)) return false;
    invalid = baseView;
    invalid.row_stride = width - 1;
    if (!expectFallback("short texture stride", invalid, sampler)) return false;
    invalid = baseView;
    invalid.version = VK_ENHANCED_TEXTURE_VIEW_VERSION_1 + 1;
    if (!expectFallback("texture view version", invalid, sampler)) return false;
    invalid = baseView;
    invalid.struct_size = sizeof(VoodkaEnhancedTextureViewV1) - 1;
    if (!expectFallback("texture view size", invalid, sampler)) return false;
    invalid = baseView;
    invalid.format = VK_ENHANCED_TEXEL_RGB8;
    if (!expectFallback("texture view format", invalid, sampler)) return false;
    invalid = baseView;
    invalid.transform_flags = 0x80000000u;
    if (!expectFallback("texture transform flags", invalid, sampler)) return false;
    const VoodkaEnhancedMipLevelV1 badMip{
        texture.data(), texture.size(), 63, 76, 63, VK_ENHANCED_TEXEL_INDEX8};
    invalid = baseView;
    invalid.mip_levels = &badMip;
    invalid.mip_level_count = 1;
    if (!expectFallback("invalid mip dimensions", invalid, sampler)) return false;
    VoodkaEnhancedSamplerStateV1 invalidSampler = sampler;
    invalidSampler.filter = VK_ENHANCED_SAMPLER_FILTER_EWA + 1;
    if (!expectFallback("invalid sampler filter", baseView, invalidSampler)) return false;

    VoodkaEnhancedSamplerStateV2 invalidHint = makeSamplerV2(
        VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_MATERIAL_HINT_LOOKUP_LIGHTMAP + 1);
    Surface invalidHintSurface(0);
    const int beforeInvalidHint = g_exactFallbackCalls;
    if (!check(renderWithQualityPolicy(
                   {job}, {invalidHint}, baseView,
                   std::numeric_limits<uint64_t>::max(),
                   {1, 0, VK_ENHANCED_FILTER_NEAREST, 1},
                   invalidHintSurface) &&
               g_exactFallbackCalls == beforeInvalidHint + 1,
               "invalid material hint",
               "unsupported V2 material hint did not select exact fallback"))
        return false;

    const bool expectedFallbacks = g_exactFallbackCalls == 9;
    g_exactFallbackCalls = 0;
    return check(expectedFallbacks, "invalid texture fallback",
                 "fallback count did not match rejected descriptor cases");
}

bool testDepthBufferAndPainterOrder() {
    RendererStatsScope statsScope;
    const auto nearTexture = solidTexture(180);
    const auto farTexture = solidTexture(60);
    const TriangleJob nearJob{simpleTriangle(3960), nearTexture.data()};
    const TriangleJob farJob{simpleTriangle(7960), farTexture.data()};
    const Options depthOptions{1, 1, VK_ENHANCED_FILTER_NEAREST, 1};
    Surface initiallyUnusedDepthSurface(0);
    if (!check(render({}, {}, depthOptions, initiallyUnusedDepthSurface),
               "initial unused depth surface", "empty enhanced frame failed"))
        return false;
    VoodkaEnhancedDepthStatsV2 initiallyUnusedDepthStats{};
    if (!check(vk_enhanced_get_last_depth_stats_v2(
                       &initiallyUnusedDepthStats) &&
                   initiallyUnusedDepthStats.status ==
                       VK_ENHANCED_DEPTH_STATUS_CONFIGURED_UNUSED &&
                   initiallyUnusedDepthStats.depth_buffer_bytes == 0 &&
                   initiallyUnusedDepthStats.depth_storage_wall_ns == 0 &&
                   initiallyUnusedDepthStats.depth_clear_wall_ns == 0,
               "initial unused depth surface",
               "empty frame allocated or cleared a new depth surface"))
        return false;
    const uint8_t nearThenFar[] = {0, 1};
    const uint8_t farThenNear[] = {1, 0};
    auto drawOrder = [&](const uint8_t* order, bool depth) {
        Surface surface(0);
        const std::vector<TriangleJob> jobs{
            order[0] ? farJob : nearJob,
            order[1] ? farJob : nearJob,
        };
        const bool ok = render(jobs, {}, {1, depth ? 1u : 0u,
                                           VK_ENHANCED_FILTER_NEAREST, 1}, surface);
        return std::pair<bool, uint8_t>{ok, surface.at(160, 100)};
    };
    const auto depthA = drawOrder(farThenNear, true);
    const auto depthB = drawOrder(nearThenFar, true);
    if (!check(depthA.first && depthB.first && depthA.second == depthB.second,
               "z-buffer", "nearest surface depends on submission order"))
        return false;
    VoodkaEnhancedDepthStatsV1 activeDepthStats{};
    if (!check(vk_enhanced_get_last_depth_stats_v1(&activeDepthStats) &&
                   activeDepthStats.zbuffer_configured == 1 &&
                   activeDepthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
                   activeDepthStats.prepared_depth_test_primitives == 2 &&
                   activeDepthStats.effective_depth_test_primitives == 2 &&
                   activeDepthStats.depth_buffer_bytes ==
                       static_cast<uint64_t>(kWidth) * kHeight * sizeof(float),
               "depth policy stats",
               "camera-space triangles were not reported as depth-tested"))
        return false;
    VoodkaEnhancedDepthStatsV2 activeDepthStatsV2{};
    if (!check(vk_enhanced_get_last_depth_stats_v2(&activeDepthStatsV2) &&
                   activeDepthStatsV2.struct_size == sizeof(activeDepthStatsV2) &&
                   activeDepthStatsV2.version ==
                       VK_ENHANCED_DEPTH_STATS_VERSION_2 &&
                   activeDepthStatsV2.frame_id == activeDepthStats.frame_id &&
                   activeDepthStatsV2.depth_buffer_bytes ==
                       activeDepthStats.depth_buffer_bytes &&
                   activeDepthStatsV2.depth_clear_wall_ns > 0,
               "depth clear telemetry",
               "active frame did not report its depth initialization"))
        return false;

    Surface unusedDepthSurface(0);
    if (!check(render({}, {}, depthOptions, unusedDepthSurface),
               "unused depth surface", "empty enhanced frame failed"))
        return false;
    VoodkaEnhancedDepthStatsV2 unusedDepthStats{};
    if (!check(vk_enhanced_get_last_depth_stats_v2(&unusedDepthStats) &&
                   unusedDepthStats.status ==
                       VK_ENHANCED_DEPTH_STATUS_CONFIGURED_UNUSED &&
                   unusedDepthStats.prepared_depth_test_primitives == 0 &&
                   unusedDepthStats.effective_depth_test_primitives == 0 &&
                   unusedDepthStats.depth_clear_wall_ns == 0 &&
                   unusedDepthStats.depth_storage_wall_ns == 0,
               "unused depth surface",
               "depth storage was resized or cleared without a depth-tested primitive"))
        return false;
    const auto afterUnusedDepth = drawOrder(farThenNear, true);
    if (!check(afterUnusedDepth.first && afterUnusedDepth.second == depthA.second,
               "lazy depth clear",
               "reused depth storage retained stale values after an unused frame"))
        return false;

    const auto painter = drawOrder(nearThenFar, false);
    VoodkaEnhancedDepthStatsV1 disabledDepthStats{};
    if (!check(painter.first && painter.second < depthA.second,
               "painter order", "disabled z-buffer did not preserve last draw") ||
        !check(vk_enhanced_get_last_depth_stats_v1(&disabledDepthStats) &&
                   disabledDepthStats.zbuffer_configured == 0 &&
                   disabledDepthStats.status ==
                       VK_ENHANCED_DEPTH_STATUS_DISABLED &&
                   disabledDepthStats.effective_depth_test_primitives == 0,
               "depth policy stats",
               "disabled global depth was reported as active"))
        return false;

    const TriangleJob tieA{simpleTriangle(5550), nearTexture.data()};
    const TriangleJob tieB{simpleTriangle(5550), farTexture.data()};
    Surface tieAOnly(0), tieBOnly(0), tieAB(0), tieBA(0);
    if (!check(render({tieA}, {}, depthOptions, tieAOnly) &&
                   render({tieB}, {}, depthOptions, tieBOnly) &&
                   render({tieA, tieB}, {}, depthOptions, tieAB) &&
                   render({tieB, tieA}, {}, depthOptions, tieBA),
               "equal-depth tie", "one of the coplanar draws failed"))
        return false;
    if (!check(tieAOnly.at(160, 100) != tieBOnly.at(160, 100) &&
                   tieAB.at(160, 100) == tieAOnly.at(160, 100) &&
                   tieBA.at(160, 100) == tieBOnly.at(160, 100),
               "equal-depth tie",
               "strict depth equality did not preserve the first submitted primitive"))
        return false;

    const TriangleJob duplicateNear{simpleTriangle(3000), nearTexture.data()};
    const TriangleJob duplicateFar{simpleTriangle(3000), farTexture.data()};
    Surface duplicateOnly(0), duplicateFarOnly(0),
        duplicateNearThenFar(0), duplicateFarThenNear(0);
    if (!check(render({duplicateNear}, {}, depthOptions, duplicateOnly) &&
                   render({duplicateFar}, {}, depthOptions, duplicateFarOnly) &&
                   render({duplicateNear, duplicateFar}, {}, depthOptions,
                          duplicateNearThenFar) &&
                   render({duplicateFar, duplicateNear}, {}, depthOptions,
                          duplicateFarThenNear),
               "duplicate opaque geometry",
               "duplicate coplanar geometry did not render"))
        return false;
    if (!check(duplicateNearThenFar.logicalPixels() ==
                   duplicateOnly.logicalPixels() &&
                   duplicateFarThenNear.logicalPixels() ==
                   duplicateFarOnly.logicalPixels(),
               "duplicate opaque geometry",
               "float depth rounding let a duplicate overwrite the first surface"))
        return false;

    const auto intersectingA = makeTriangle(
        {50, 40, 4500, 0, 0}, {270, 40, 8500, 0, 0},
        {160, 180, 6500, 0, 0});
    const auto intersectingB = makeTriangle(
        {50, 40, 8500, 0, 0}, {270, 40, 4500, 0, 0},
        {160, 180, 6500, 0, 0});
    const TriangleJob intersectA{intersectingA, nearTexture.data()};
    const TriangleJob intersectB{intersectingB, farTexture.data()};
    Surface isolatedA(0), isolatedB(0), intersectionAB(0), intersectionBA(0);
    if (!check(render({intersectA}, {}, {}, isolatedA) &&
                   render({intersectB}, {}, {}, isolatedB) &&
                   render({intersectA, intersectB}, {}, depthOptions,
                          intersectionAB) &&
                   render({intersectB, intersectA}, {}, depthOptions,
                          intersectionBA),
               "intersecting depth", "one of the crossing planes failed to render"))
        return false;

    double leftA = 0.0, leftB = 0.0, leftWeightA = 0.0, leftWeightB = 0.0;
    double rightA = 0.0, rightB = 0.0, rightWeightA = 0.0, rightWeightB = 0.0;
    if (!check(depthReferenceAt(intersectA, 100.5, 100.5, leftA, leftWeightA) &&
                   depthReferenceAt(intersectB, 100.5, 100.5, leftB, leftWeightB) &&
                   leftA > leftB &&
                   depthReferenceAt(intersectA, 220.5, 100.5, rightA, rightWeightA) &&
                   depthReferenceAt(intersectB, 220.5, 100.5, rightB, rightWeightB) &&
                   rightB > rightA,
               "intersecting depth reference",
               "double-precision reciprocal-depth ordering did not cross the triangle"))
        return false;

    size_t checkedIntersectionSamples = 0;
    size_t aNearSamples = 0;
    size_t bNearSamples = 0;
    for (uint32_t y = 45; y < 165; ++y) {
        for (uint32_t x = 40; x < 280; ++x) {
            double qa = 0.0, qb = 0.0, weightA = 0.0, weightB = 0.0;
            if (!depthReferenceAt(intersectA, x + 0.5, y + 0.5, qa, weightA) ||
                !depthReferenceAt(intersectB, x + 0.5, y + 0.5, qb, weightB) ||
                weightA < 0.03 || weightB < 0.03 ||
                std::abs(qa - qb) < 1.0e-8)
                continue;
            const bool aIsNearer = qa > qb;
            const uint8_t expected = aIsNearer
                ? isolatedA.at(x, y) : isolatedB.at(x, y);
            if (!check(intersectionAB.at(x, y) == expected &&
                           intersectionBA.at(x, y) == expected,
                       "intersecting depth reference",
                       "per-pixel visibility disagreed with double reciprocal-depth order"))
                return false;
            ++checkedIntersectionSamples;
            if (aIsNearer) ++aNearSamples;
            else ++bNearSamples;
        }
    }
    return check(checkedIntersectionSamples > 5000 && aNearSamples > 1000 &&
                     bNearSamples > 1000,
                 "intersecting depth reference",
                 "the oracle did not compare substantial regions on both sides of the crossing");
}

bool testPaletteFilterAndShading() {
    setFilterPalette();
    auto texture = solidTexture(0);
    texture[10u * 256u + 10u] = 10;
    texture[10u * 256u + 11u] = 10;
    texture[11u * 256u + 10u] = 200;
    texture[11u * 256u + 11u] = 200;
    const TriangleJob job{simpleTriangle(5550, 10.5, 10.5), texture.data()};
    auto draw = [&](uint32_t filter) {
        Surface surface(0);
        const bool ok = render({job}, {}, {1, 0, filter, 1}, surface);
        return std::pair<bool, uint8_t>{ok, surface.at(160, 100)};
    };
    const auto nearest = draw(VK_ENHANCED_FILTER_NEAREST);
    const auto bilinear = draw(VK_ENHANCED_FILTER_BILINEAR);
    if (!check(nearest.first && bilinear.first, "palette filter",
               "render failed or touched a framebuffer guard"))
        return false;
    if (!check(nearest.second == 9, "palette shading",
               "diffuse shading did not map the red sample through the palette"))
        return false;
    return check(bilinear.second == 100, "palette bilinear",
                 "filtering did not interpolate RGB palette colors before quantization");
}

bool testSpriteGeometryPaletteEdgeAgreement() {
    g_palette.fill(0);
    g_palette[1 * 3 + 0] = 63;
    g_palette[2 * 3 + 1] = 63;
    g_palette[3 * 3 + 2] = 63;
    g_palette[4 * 3 + 0] = 63;
    g_palette[4 * 3 + 1] = 63;
    g_palette[4 * 3 + 2] = 63;
    const std::array<uint8_t, 4> indices{1, 2, 3, 4};

    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0,
               "cross-path palette edge", "could not select RGBA output"))
        return false;
    const VoodkaEnhancedTextureViewV1 geometryView = makeTextureView(
        indices.data(), indices.size(), 2, 2, 2);
    const auto geometrySampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR, VK_ENHANCED_WRAP_CLAMP,
        VK_ENHANCED_WRAP_CLAMP);
    const TriangleJob geometryJob{
        simpleTriangle(5550, 0.5, 0.5), indices.data()};
    const Options geometryOptions{
        1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    Surface geometrySurface(0);
    if (!check(renderWithView({geometryJob}, geometryView, &geometrySampler,
                              geometryOptions, geometrySurface),
               "cross-path palette edge", "geometry sample failed"))
        return false;
    VoodkaEnhancedRgbaFrameV1 geometryFrame{};
    if (!check(vk_enhanced_take_rgba_frame(&geometryFrame) != 0 &&
                   geometryFrame.pixels,
               "cross-path palette edge", "geometry RGBA frame was unavailable"))
        return false;
    const size_t geometryOffset = 80u * geometryFrame.row_stride + 160u * 4u;

    std::array<uint8_t, 768> palette = g_palette;
    VoodkaSpriteAssetViewV1 spriteAsset{};
    spriteAsset.struct_size = sizeof(spriteAsset);
    spriteAsset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    spriteAsset.pixels = indices.data();
    spriteAsset.byte_length = indices.size();
    spriteAsset.content_identity = 0x50414c4544474501ull;
    spriteAsset.width = 2;
    spriteAsset.height = 2;
    spriteAsset.row_stride_bytes = 2;
    spriteAsset.pixel_format = VOODKA_SPRITE_PIXEL_INDEX8;
    spriteAsset.alpha_mode = VOODKA_SPRITE_ALPHA_OPAQUE;
    spriteAsset.color_encoding = VOODKA_SPRITE_ENCODING_VGA_DAC6;
    spriteAsset.palette = palette.data();
    spriteAsset.palette_byte_length = palette.size();
    spriteAsset.palette_identity = 0x50414c4554544501ull;
    spriteAsset.palette_epoch = 1;
    spriteAsset.palette_format = VOODKA_SPRITE_PALETTE_DAC6_RGB;

    VoodkaSpriteCommandV1 spriteCommand{};
    spriteCommand.struct_size = sizeof(spriteCommand);
    spriteCommand.version = VOODKA_SPRITE_COMMAND_VERSION_1;
    spriteCommand.transform[0] = 1.0;
    spriteCommand.transform[2] = -0.5;
    spriteCommand.transform[4] = 1.0;
    spriteCommand.transform[5] = -0.5;
    spriteCommand.clip_right = 1;
    spriteCommand.clip_bottom = 1;
    spriteCommand.source_width = 2;
    spriteCommand.source_height = 2;
    spriteCommand.sampler = VOODKA_SPRITE_FILTER_BILINEAR;
    spriteCommand.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
    spriteCommand.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
    const uint16_t geometryShade = static_cast<uint16_t>(std::lround(
        referenceShade(geometryJob.input) * 65535.0));
    std::fill_n(spriteCommand.tint_linear_rgba, 3, geometryShade);
    spriteCommand.tint_linear_rgba[3] = 65535;

    VoodkaRgba16LinearPremultiplied spritePixel{};
    VoodkaSpriteTargetV1 spriteTarget{};
    spriteTarget.struct_size = sizeof(spriteTarget);
    spriteTarget.version = VOODKA_SPRITE_TARGET_VERSION_1;
    spriteTarget.pixels = reinterpret_cast<uint8_t*>(&spritePixel);
    spriteTarget.byte_length = sizeof(spritePixel);
    spriteTarget.width = 1;
    spriteTarget.height = 1;
    spriteTarget.row_stride_bytes = sizeof(spritePixel);
    spriteTarget.pixel_format =
        VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED;
    if (!check(voodka::render::compositeSpriteScalarV1(
                   spriteAsset, spriteCommand, spriteTarget) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "cross-path palette edge", "sprite bilinear sample failed"))
        return false;

    const auto& encode = voodka::render::linearQ16ToSrgb8V1();
    const std::array<uint8_t, 4> spriteRgba{
        encode[spritePixel.r], encode[spritePixel.g],
        encode[spritePixel.b], encode[spritePixel.a]};
    const uint8_t* geometryRgba = geometryFrame.pixels + geometryOffset;
    const bool agrees = std::equal(spriteRgba.begin(), spriteRgba.end(),
                                   geometryRgba,
                                   [](uint8_t a, uint8_t b) {
                                       return std::abs(static_cast<int>(a) -
                                                       static_cast<int>(b)) <= 1;
                                   });
    if (!agrees)
        std::fprintf(stderr,
                     "[enhanced_renderer] palette edge sprite=%u,%u,%u,%u geometry=%u,%u,%u,%u\n",
                     spriteRgba[0], spriteRgba[1], spriteRgba[2], spriteRgba[3],
                     geometryRgba[0], geometryRgba[1], geometryRgba[2],
                     geometryRgba[3]);
    if (!vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED))
        return check(false, "cross-path palette edge",
                     "could not restore indexed output");
    return check(agrees, "cross-path palette edge",
                 "sprite and geometry bilinear paths disagreed at a palette edge");
}

uint16_t expectedLinearQ16(uint8_t encoded) {
    const double value = static_cast<double>(encoded) / 255.0;
    const double linear = value <= 0.04045
        ? value / 12.92
        : std::pow((value + 0.055) / 1.055, 2.4);
    return static_cast<uint16_t>(std::lround(linear * 65535.0));
}

bool testPaletteNormalizationEpochAndQuantizer() {
    setVgaPalette();
    g_palette[255 * 3] = 255; // malformed input clamps to the VGA DAC maximum.
    const std::array<uint8_t, 768> original = g_palette;
    Options options{};
    Surface surface(0);
    auto verifyMode = [&](uint32_t colorSpace) {
        options.colorSpace = colorSpace;
        if (!check(render({}, {}, options, surface), "palette snapshot",
                   "empty palette frame failed or damaged guards"))
            return false;
        return check(vk_enhanced_test_verify_palette_quantizer() != 0,
                     "palette quantizer",
                     "lookup table differs from exact nearest-palette search at its grid points");
    };

    if (!verifyMode(VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) ||
        !verifyMode(VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB))
        return false;
    const uint64_t initialEpoch = vk_enhanced_get_palette_epoch();
    if (!check(initialEpoch > 0, "palette epoch",
               "first captured palette did not create an epoch"))
        return false;

    for (uint32_t index = 0; index < 256; ++index) {
        uint8_t displayRgb[3]{};
        uint16_t linearRgb[3]{};
        vk_enhanced_test_get_palette_entry(index, displayRgb, linearRgb);
        for (uint32_t channel = 0; channel < 3; ++channel) {
            const uint8_t raw = original[index * 3 + channel];
            const uint8_t expectedDisplay = static_cast<uint8_t>(
                (std::min<uint32_t>(raw, 63u) * 255u + 31u) / 63u);
            if (!check(displayRgb[channel] == expectedDisplay &&
                       linearRgb[channel] == expectedLinearQ16(expectedDisplay),
                       "palette normalization",
                       "a VGA palette component did not map to display and linear RGB"))
                return false;
        }
    }

    if (!check(render({}, {}, options, surface) &&
               vk_enhanced_get_palette_epoch() == initialEpoch,
               "palette epoch", "an unchanged palette advanced its epoch"))
        return false;
    g_palette[0] = static_cast<uint8_t>((g_palette[0] + 1u) % 64u);
    if (!check(render({}, {}, options, surface) &&
               vk_enhanced_get_palette_epoch() == initialEpoch + 1,
               "palette epoch", "a palette edit did not advance its epoch once"))
        return false;

    if (!verifyMode(VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT) ||
        !check(vk_enhanced_get_palette_epoch() == initialEpoch + 1,
               "palette epoch", "changing color space incorrectly changed palette epoch"))
        return false;
    VoodkaEnhancedRendererOptions invalid = rendererOptions(options);
    invalid.color_space = 3;
    if (!check(vk_enhanced_configure(&invalid) == 0,
               "palette color space", "unknown color space was accepted"))
        return false;
    g_palette = original;
    return true;
}

bool testPerspectivePlaneRecovery() {
    return check(vk_enhanced_test_verify_perspective_math() != 0,
                 "perspective plane math",
                 "quotient-rule derivatives or bounded block UV recovery failed");
}

bool testPerspectiveBlockErrorBudget() {
    setVgaPalette();
    size_t changedTotal = 0;
    size_t changedCases = 0;
    size_t changedByMode[3][2]{};
    std::vector<uint8_t> texture(256u * 256u);
    for (uint32_t y = 0; y < 256; ++y) {
        for (uint32_t x = 0; x < 256; ++x) {
            texture[y * 256u + x] = static_cast<uint8_t>(
                (x * 13u + y * 29u + ((x ^ y) & 31u)) & 255u);
        }
    }

    for (uint32_t colorSpace : {VK_ENHANCED_COLOR_SPACE_COMPATIBILITY,
                                VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB,
                                VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT}) {
        for (uint32_t filter : {VK_ENHANCED_FILTER_NEAREST,
                                VK_ENHANCED_FILTER_BILINEAR}) {
            for (uint32_t caseIndex = 0; caseIndex < 24; ++caseIndex) {
                const int depth0 = caseIndex % 6 == 0
                    ? 2700
                    : 3300 + static_cast<int>(caseIndex * 29);
                const int depth1 = 5000 + static_cast<int>(caseIndex * 211);
                const int depth2 = 10000 + static_cast<int>(caseIndex * 307);
                const auto triangle = makeTriangle(
                    {50 + static_cast<int>(caseIndex % 17),
                     30 + static_cast<int>(caseIndex % 11), depth0,
                     caseIndex * 0.75, caseIndex * 1.25},
                    {278 - static_cast<int>(caseIndex % 19),
                     42 + static_cast<int>(caseIndex % 7), depth1,
                     220.0 - caseIndex * 0.5, 15.0 + caseIndex},
                    {120 + static_cast<int>(caseIndex % 23),
                     187 - static_cast<int>(caseIndex % 13), depth2,
                     12.0 + caseIndex * 1.5, 245.0 - caseIndex * 0.75});
                const TriangleJob job{triangle, texture.data()};
                Options fastOptions{1, 0, filter, 1};
                fastOptions.colorSpace = colorSpace;
                Surface fastSurface(0);
                if (!render({job}, {}, fastOptions, fastSurface))
                    return check(false, "perspective block render",
                                 "optimized renderer failed or damaged guards");

                Options scalarOptions = fastOptions;
                scalarOptions.scalarUvOracle = true;
                Surface scalarSurface(0);
                if (!render({job}, {}, scalarOptions, scalarSurface))
                    return check(false, "scalar UV oracle",
                                 "scalar reference failed or damaged guards");
                const auto fastPixels = fastSurface.logicalPixels();
                const auto scalarPixels = scalarSurface.logicalPixels();
                size_t changedPixels = 0;
                for (size_t i = 0; i < fastPixels.size(); ++i)
                    if (fastPixels[i] != scalarPixels[i]) ++changedPixels;
                changedTotal += changedPixels;
                changedCases += changedPixels != 0;
                changedByMode[colorSpace][filter] += changedPixels;
            }
        }
    }
    std::printf("[enhanced_renderer] perspective block oracle: %zu changed pixels in %zu cases; compat=%zu/%zu display=%zu/%zu linear=%zu/%zu (nearest/bilinear)\n",
                changedTotal, changedCases,
                changedByMode[VK_ENHANCED_COLOR_SPACE_COMPATIBILITY][0],
                changedByMode[VK_ENHANCED_COLOR_SPACE_COMPATIBILITY][1],
                changedByMode[VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB][0],
                changedByMode[VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB][1],
                changedByMode[VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT][0],
                changedByMode[VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT][1]);
    return check(changedTotal <= 128, "perspective scalar comparison",
                 "bounded block recovery changed too many framebuffer indices");
}

bool testDisplayAndLinearFiltering() {
    setVgaPalette();
    g_palette[240 * 3 + 0] = 63;
    g_palette[240 * 3 + 1] = 0;
    g_palette[240 * 3 + 2] = 0;
    g_palette[241 * 3 + 0] = 0;
    g_palette[241 * 3 + 1] = 0;
    g_palette[241 * 3 + 2] = 63;
    g_palette[242 * 3 + 0] = 30;
    g_palette[242 * 3 + 1] = 0;
    g_palette[242 * 3 + 2] = 30;
    g_palette[243 * 3 + 0] = 45;
    g_palette[243 * 3 + 1] = 0;
    g_palette[243 * 3 + 2] = 45;

    auto texture = solidTexture(240);
    texture[10u * 256u + 11u] = 241;
    texture[11u * 256u + 10u] = 240;
    texture[11u * 256u + 11u] = 241;
    const TriangleJob job{simpleTriangle(5550, 10.5, 10.5), texture.data()};
    auto draw = [&](uint32_t colorSpace) {
        Options options{1, 0, VK_ENHANCED_FILTER_BILINEAR, 1};
        options.colorSpace = colorSpace;
        Surface surface(0);
        return std::pair<bool, uint8_t>{
            render({job}, {}, options, surface), surface.at(160, 100)};
    };
    const auto compatibility = draw(VK_ENHANCED_COLOR_SPACE_COMPATIBILITY);
    const auto display = draw(VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB);
    const auto linear = draw(VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT);
    if (!check(compatibility.first && display.first && linear.first,
               "color-space filtering", "one of the color-space renders failed"))
        return false;
    if (!check(display.second == 242,
               "display RGB filtering", "encoded-RGB interpolation chose the wrong palette match"))
        return false;
    if (!check(linear.second == 243,
               "linear-light filtering", "linear-light interpolation chose the wrong palette match"))
        return false;
    return check(compatibility.second != linear.second,
                 "compatibility color space", "legacy and linear modes unexpectedly matched");
}

bool testRenderResourceAdapters() {
    std::vector<uint8_t> pixels(11u * 20u + 16u, 37);
    VoodkaRenderTextureViewV1 resourceView{};
    if (!check(voodka::render::makeLegacyIndexedTextureViewV1(
                   pixels.data(), pixels.size(), 16, 12, 20, 0x1234, 0x55,
                   &resourceView),
               "legacy texture adapter", "valid indexed storage was rejected") ||
        !check(resourceView.struct_size == VK_RENDER_TEXTURE_VIEW_V1_SIZE &&
                   resourceView.version == VK_RENDER_TEXTURE_VIEW_VERSION_1 &&
                   resourceView.pixels == pixels.data() &&
                   resourceView.byte_length == pixels.size() &&
                   resourceView.width == 16 && resourceView.height == 12 &&
                   resourceView.row_stride_bytes == 20 &&
                   resourceView.format == VK_RENDER_PIXEL_FORMAT_INDEX8 &&
                   resourceView.flags == VK_RENDER_VIEW_FLAG_PALETTE_DEPENDENT &&
                   resourceView.content_identity == 0x1234 &&
                   resourceView.palette_epoch == 0x55,
               "legacy texture adapter", "resource metadata was not preserved"))
        return false;

    VoodkaEnhancedTextureViewV1 enhancedView{};
    if (!check(voodka::render::toEnhancedTextureViewV1(
                   &resourceView, &enhancedView),
               "enhanced texture adapter", "valid INDEX8 view was rejected") ||
        !check(enhancedView.struct_size == sizeof(enhancedView) &&
                   enhancedView.version ==
                       VK_ENHANCED_TEXTURE_VIEW_VERSION_1 &&
                   enhancedView.pixels == pixels.data() &&
                   enhancedView.byte_length == pixels.size() &&
                   enhancedView.width == 16 && enhancedView.height == 12 &&
                   enhancedView.row_stride == 20 &&
                   enhancedView.format == VK_ENHANCED_TEXEL_INDEX8 &&
                   enhancedView.palette_identity == 0x1234 &&
                   enhancedView.palette_epoch == 0x55 &&
                   enhancedView.mip_levels == nullptr &&
                   enhancedView.mip_level_count == 0,
               "enhanced texture adapter", "enhanced view mapping differs"))
        return false;

    VoodkaEnhancedSamplerStateV1 sampler{};
    if (!check(voodka::render::toEnhancedSamplerStateV1(
                   VK_RENDER_SAMPLER_FILTER_EWA, VK_RENDER_WRAP_CLAMP,
                   VK_RENDER_WRAP_REPEAT, &sampler),
               "enhanced sampler adapter", "valid sampler policy was rejected") ||
        !check(sampler.struct_size == sizeof(sampler) &&
                   sampler.version == VK_ENHANCED_SAMPLER_STATE_VERSION_1 &&
                   sampler.filter == VK_ENHANCED_SAMPLER_FILTER_EWA &&
                   sampler.wrap_u == VK_ENHANCED_WRAP_CLAMP &&
                   sampler.wrap_v == VK_ENHANCED_WRAP_REPEAT,
               "enhanced sampler adapter", "sampler IDs were not mapped"))
        return false;

    VoodkaRenderTextureViewV1 unchangedResource{};
    unchangedResource.struct_size = 91;
    unchangedResource.version = 27;
    unchangedResource.pixels = pixels.data();
    const VoodkaRenderTextureViewV1 resourceBeforeFailure = unchangedResource;
    if (!check(!voodka::render::makeLegacyIndexedTextureViewV1(
                   pixels.data(), pixels.size() - 1, 16, 12, 20, 7, 9,
                   &unchangedResource) &&
                   unchangedResource.struct_size ==
                       resourceBeforeFailure.struct_size &&
                   unchangedResource.version == resourceBeforeFailure.version &&
                   unchangedResource.pixels == resourceBeforeFailure.pixels,
               "legacy texture adapter validation",
               "short storage was accepted or output was modified") ||
        !check(!voodka::render::makeLegacyIndexedTextureViewV1(
                   pixels.data(), pixels.size(), 16, 12, 15, 7, 9,
                   &unchangedResource),
               "legacy texture adapter validation",
               "a stride shorter than the row was accepted"))
        return false;

    VoodkaEnhancedTextureViewV1 unchangedEnhanced{};
    unchangedEnhanced.version = 73;
    unchangedEnhanced.width = 91;
    const VoodkaEnhancedTextureViewV1 enhancedBeforeFailure = unchangedEnhanced;
    VoodkaRenderTextureViewV1 unsupported = resourceView;
    unsupported.format = VK_RENDER_PIXEL_FORMAT_RGB8;
    if (!check(!voodka::render::toEnhancedTextureViewV1(
                   &unsupported, &unchangedEnhanced) &&
                   unchangedEnhanced.version == enhancedBeforeFailure.version &&
                   unchangedEnhanced.width == enhancedBeforeFailure.width,
               "enhanced texture adapter validation",
               "unsupported RGB storage was accepted or output changed"))
        return false;

    VoodkaEnhancedSamplerStateV1 unchangedSampler{};
    unchangedSampler.version = 74;
    unchangedSampler.filter = 92;
    if (!check(!voodka::render::toEnhancedSamplerStateV1(
                   UINT32_MAX, VK_RENDER_WRAP_REPEAT, VK_RENDER_WRAP_REPEAT,
                   &unchangedSampler) && unchangedSampler.version == 74 &&
                   unchangedSampler.filter == 92,
               "enhanced sampler adapter validation",
               "invalid filter was accepted or output changed"))
        return false;

    std::puts("[enhanced_renderer] legacy indexed resource metadata and enhanced texture/sampler adapters preserve storage and reject invalid views");
    return true;
}

bool testSceneFrameContract() {
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
               "scene contract output", "indexed output mode rejected"))
        return false;
    setVgaPalette();
    Surface surface(0x23);
    constexpr uint32_t targetPitch = kPitch + 4;
    std::vector<uint8_t> currentTarget(
        static_cast<size_t>(targetPitch) * kHeight, 0x66);
    surface.frame.pitch = targetPitch;
    surface.frame.current_target =
        reinterpret_cast<uintptr_t>(currentTarget.data());
    const std::vector<uint8_t> texture1 = solidTexture(29);
    std::array<uint64_t, VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY> textureBases{};
    textureBases[3] = reinterpret_cast<uintptr_t>(texture1.data());
    VoodkaVrWorldProfileV1 profile{};
    profile.size = VK_VR_WORLD_PROFILE_V1_SIZE;
    profile.version = VK_VR_WORLD_PROFILE_VERSION_1;
    profile.sort_depth_shift = 4;
    profile.sort_direction = VK_VR_WORLD_SORT_FAR_TO_NEAR;
    profile.texture_table_stride_bytes = sizeof(uint16_t);
    profile.texture_slot_count = VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY;
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 0, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!check(vk_enhanced_configure(&config) != 0,
               "scene contract configure", "renderer configuration rejected") ||
        !check(vk_enhanced_begin_scene_frame_v1(
                   &surface.frame, surface.worker.get(), VK_RENDER_SCENE_P5,
                   0x1600, 3, textureBases.data(),
                   static_cast<uint32_t>(textureBases.size()), &profile) != 0,
               "scene contract begin", "valid P5 frame was rejected"))
        return false;

    RendererStatsScope statsScope;

    const VoodkaRenderFrameDescV1* descriptor =
        vk_enhanced_test_scene_frame_desc_v1();
    if (!check(descriptor != nullptr,
               "scene contract lifetime", "descriptor was not retained") ||
        !check(descriptor->struct_size == VK_RENDER_FRAME_DESC_V1_SIZE &&
                   descriptor->version == VK_RENDER_FRAME_DESC_VERSION_1 &&
                   descriptor->frame_id != 0 &&
                   descriptor->mod_pos == 0x1600 &&
                   descriptor->retrace_delta == 3,
               "scene contract metadata", "frame timing/version fields differ") ||
        !check(descriptor->logical_width == VK_RENDER_WIDTH &&
                   descriptor->logical_height == VK_RENDER_HEIGHT &&
                   descriptor->logical_pitch_bytes == VK_RENDER_PITCH &&
                   descriptor->backend == VK_RENDER_BACKEND_ENHANCED_GEOMETRY &&
                   descriptor->output_mode == VK_RENDER_OUTPUT_INDEXED,
               "scene contract output", "logical output contract differs") ||
        !check(descriptor->target &&
                   descriptor->target->pixels == currentTarget.data() &&
                   descriptor->target->row_stride_bytes == targetPitch &&
                   descriptor->target->format == VK_RENDER_PIXEL_FORMAT_INDEX8 &&
                   descriptor->target->byte_length ==
                       static_cast<uint64_t>(kHeight - 1) * targetPitch + kWidth &&
                   descriptor->target->flags == VK_RENDER_TARGET_FLAG_WRITABLE,
               "scene contract target", "current target view differs") ||
        !check(descriptor->palette &&
                   descriptor->palette->entry_count == 256 &&
                   descriptor->palette->format ==
                       VK_RENDER_PALETTE_FORMAT_DAC_RGB6 &&
                   descriptor->palette_epoch != 0 &&
                   descriptor->palette->content_identity ==
                       descriptor->palette_epoch &&
                   std::memcmp(descriptor->palette->entries, g_palette.data(),
                               g_palette.size()) == 0,
               "scene contract palette", "palette snapshot or epoch differs") ||
        !check(descriptor->profile &&
                   descriptor->profile->scene_id == VK_RENDER_SCENE_P5 &&
                   descriptor->profile->sort_depth_shift == 4 &&
                   descriptor->profile->sort_direction ==
                       VK_VR_WORLD_SORT_FAR_TO_NEAR &&
                   descriptor->profile->clip_right == VK_RENDER_WIDTH &&
                   descriptor->profile->clip_bottom == VK_RENDER_HEIGHT,
               "scene contract profile", "scene policy view differs") ||
        !check(descriptor->material_count == textureBases.size() &&
                   descriptor->materials && descriptor->materials[0].texture0 &&
                   descriptor->materials[0].texture0->pixels == nullptr &&
                   descriptor->materials[0].texture0->byte_length == 0 &&
                   descriptor->materials[3].texture0 &&
                   descriptor->materials[3].texture0->pixels == texture1.data() &&
                   descriptor->materials[3].texture0->byte_length ==
                       texture1.size() &&
                   descriptor->materials[3].texture0->width == 256 &&
                   descriptor->materials[3].texture0->height == 256 &&
                   descriptor->materials[3].texture0->row_stride_bytes == 256 &&
                   descriptor->materials[3].texture0->format ==
                       VK_RENDER_PIXEL_FORMAT_INDEX8 &&
                   descriptor->materials[3].texture0->flags ==
                       VK_RENDER_VIEW_FLAG_PALETTE_DEPENDENT &&
                   descriptor->materials[3].texture0->palette_epoch ==
                       descriptor->palette_epoch &&
                   descriptor->materials[3].shading_operation ==
                       VK_RENDER_MATERIAL_OP_SCENE_LEGACY &&
                   descriptor->materials[1].texture0 &&
                   descriptor->materials[1].texture0->pixels == nullptr &&
                   descriptor->materials[1].texture0->byte_length == 0 &&
                   descriptor->materials[3].sampler_filter ==
                       VK_RENDER_SAMPLER_FILTER_INHERIT &&
                   descriptor->materials[3].wrap_u == VK_RENDER_WRAP_REPEAT &&
                   descriptor->materials[3].wrap_v == VK_RENDER_WRAP_REPEAT,
               "scene contract materials", "resolved texture/sampler views differ"))
        return false;

    const VoodkaEnhancedTextureViewV1* enhancedTexture =
        vk_enhanced_test_scene_texture_view_v1(3);
    if (!check(enhancedTexture && enhancedTexture->pixels == texture1.data() &&
                   enhancedTexture->width == 256 &&
                   enhancedTexture->height == 256 &&
                   enhancedTexture->row_stride == 256 &&
                   enhancedTexture->palette_epoch == descriptor->palette_epoch &&
                   vk_enhanced_test_scene_texture_view_v1(0) != nullptr &&
                   vk_enhanced_test_scene_texture_view_v1(
                       VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY) == nullptr &&
                   vk_enhanced_test_scene_frame_desc_v1() == descriptor,
               "scene contract stable storage",
               "adapted texture or descriptor lifetime differs"))
        return false;

    VoodkaRenderTriangle exactTriangle{};
    exactTriangle.material_index = 3;
    exactTriangle.flags = 1;
    VoodkaRenderMaterial material{};
    material.texture0 = texture1.data();
    const VoodkaEnhancedTriangleInput input = simpleTriangle(5550, 17.0, 31.0);
    vk_enhanced_submit_triangle(surface.worker.get(), &exactTriangle,
                                &material, &input);
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    VoodkaEnhancedRendererStats sceneStats{};
    if (!check(vk_enhanced_test_scene_frame_desc_v1() == nullptr &&
                   vk_enhanced_test_scene_texture_view_v1(3) == nullptr,
               "scene contract end lifetime", "descriptor outlived its frame"))
        return false;
    if (!check(vk_enhanced_get_last_stats(&sceneStats) != 0 &&
                   sceneStats.primitive_count == 1 &&
                   sceneStats.indexed_texel_reads != 0 &&
                   sceneStats.fallback == 0,
               "scene texture material selection",
               "slot 3 was not consumed as an enhanced indexed texture"))
        return false;

    Surface legacySurface(0x66);
    if (!check(vk_enhanced_begin_frame(&legacySurface.frame,
                                      legacySurface.worker.get()) != 0,
               "scene texture material parity",
               "legacy indexed adapter frame did not begin"))
        return false;
    vk_enhanced_submit_triangle(legacySurface.worker.get(), &exactTriangle,
                                &material, &input);
    vk_enhanced_end_frame(&legacySurface.frame, legacySurface.worker.get());
    for (uint32_t y = 0; y < kHeight; ++y) {
        if (!std::equal(currentTarget.begin() +
                            static_cast<size_t>(y) * targetPitch,
                        currentTarget.begin() +
                            static_cast<size_t>(y) * targetPitch + kWidth,
                        legacySurface.pixels + static_cast<size_t>(y) * kPitch))
            return check(false, "scene texture material parity",
                         "frame resource adapter changed indexed output");
    }

    const auto rejectSceneSetup = [&](const char* label, uint32_t sceneId,
                                      uint32_t textureCount,
                                      const VoodkaVrWorldProfileV1& candidate) {
        const bool rejected = vk_enhanced_begin_scene_frame_v1(
            &surface.frame, surface.worker.get(), sceneId, 0x1601, 4,
            textureBases.data(), textureCount, &candidate) == 0;
        if (!check(rejected &&
                       vk_enhanced_test_scene_frame_desc_v1() == nullptr,
                   label, "invalid setup was accepted or retained a descriptor"))
            return false;

        // A rejected setup must leave the renderer reusable; this also proves
        // rejection happened before frame activation or command collection.
        Surface recoverySurface(0x66);
        if (!check(vk_enhanced_begin_frame(&recoverySurface.frame,
                                          recoverySurface.worker.get()) != 0,
                   label, "rejected setup left a frame active"))
            return false;
        vk_enhanced_end_frame(&recoverySurface.frame,
                              recoverySurface.worker.get());
        return check(recoverySurface.guardsIntact(), label,
                     "recovery frame damaged its target guards");
    };

    VoodkaVrWorldProfileV1 invalidProfile = profile;
    invalidProfile.version = VK_VR_WORLD_PROFILE_VERSION_1 + 1;
    if (!rejectSceneSetup("scene contract version rejection", VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.size = VK_VR_WORLD_PROFILE_V1_SIZE - 1;
    if (!rejectSceneSetup("scene contract size rejection", VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.texture_slot_count =
        VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY + 1;
    if (!rejectSceneSetup("scene contract capacity rejection", VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY + 1,
                          invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.texture_slot_count -= 1;
    if (!rejectSceneSetup("scene contract slot mismatch rejection",
                          VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY,
                          invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.texture_table_stride_bytes = 1;
    if (!rejectSceneSetup("scene contract stride rejection", VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.sort_depth_shift += 1;
    if (!rejectSceneSetup("scene contract scene range rejection",
                          VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY,
                          invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.sort_direction = 0;
    if (!rejectSceneSetup("scene contract enum rejection", VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, invalidProfile))
        return false;
    if (!rejectSceneSetup("scene contract scene ID rejection", 99,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, profile))
        return false;
    constexpr std::array<uint32_t, 6> kCompatibilityOnlyScenes = {
        VK_RENDER_SCENE_P1, VK_RENDER_SCENE_P3, VK_RENDER_SCENE_P4,
        VK_RENDER_SCENE_P6, VK_RENDER_SCENE_P7, VK_RENDER_SCENE_P8,
    };
    for (uint32_t sceneId : kCompatibilityOnlyScenes) {
        if (!rejectSceneSetup("compatibility-only scene geometry rejection",
                              sceneId,
                              VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, profile))
            return false;
    }
    std::puts("[enhanced_renderer] P5 scene entry adapts slot-indexed legacy views and consumes the selected enhanced material for one frame");
    return surface.guardsIntact();
}

bool testAllScenePresentationAdapter() {
    setVgaPalette();
    constexpr uint8_t guard = 0xcd;
    std::vector<uint8_t> indexedFrame(static_cast<size_t>(kPitch) * kHeight,
                                      guard);
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x)
            indexedFrame[static_cast<size_t>(y) * kPitch + x] =
                static_cast<uint8_t>((x * 5u + y * 13u) & 0xffu);
    const std::vector<uint8_t> originalFrame = indexedFrame;

    const VoodkaEnhancedRendererOptions options{
        VK_ENHANCED_RENDERER_TILED, 2, 1, VK_ENHANCED_FILTER_BILINEAR, 1,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaRenderIndexedCompatibilityProfileV1 p1CompatibilityProfile{
        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE,
        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1,
        VK_RENDER_SCENE_P1,
        VK_RENDER_BACKEND_CAP_EXACT |
            VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION,
        VK_RENDER_OUTPUT_CAP_INDEXED | VK_RENDER_OUTPUT_CAP_RGBA8_SRGB,
        VK_RENDER_PIXEL_FORMAT_INDEX8,
        VK_RENDER_PALETTE_FORMAT_DAC_RGB6,
        VK_RENDER_INDEXED_EFFECT_MASK_FADE |
            VK_RENDER_INDEXED_EFFECT_LOGO_OVERLAY |
            VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
        0};
    const VoodkaRenderIndexedCompatibilityProfileV1 p7CompatibilityProfile{
        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE,
        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1,
        VK_RENDER_SCENE_P7,
        VK_RENDER_BACKEND_CAP_EXACT |
            VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION,
        VK_RENDER_OUTPUT_CAP_INDEXED | VK_RENDER_OUTPUT_CAP_RGBA8_SRGB,
        VK_RENDER_PIXEL_FORMAT_INDEX8,
        VK_RENDER_PALETTE_FORMAT_DAC_RGB6,
        VK_RENDER_INDEXED_EFFECT_PHASE_IMAGE_MIX |
            VK_RENDER_INDEXED_EFFECT_WATER_SIMULATION |
            VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
        0};
    if (!check(vk_enhanced_configure(&options) != 0,
               "legacy frame adapter setup", "could not select tiled renderer") ||
        !check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0,
               "legacy frame adapter setup", "could not select RGBA output"))
        return false;

    if (!check(vk_enhanced_prepare_present_frame(
                   indexedFrame.data(), kPitch, g_palette.data()) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "legacy frame adapter", "legacy frame did not enter compatibility route"))
        return false;
    VoodkaEnhancedRgbaFrameV1 rgba{};
    if (!check(vk_enhanced_take_rgba_frame(&rgba) != 0 &&
                   rgba.width == kWidth && rgba.height == kHeight &&
                   rgba.row_stride == kWidth * 4u &&
                   rgba.byte_length ==
                       static_cast<uint64_t>(kWidth) * kHeight * 4u,
               "legacy frame adapter", "RGBA frame contract was not produced"))
        return false;

    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x) {
            const uint8_t index = originalFrame[static_cast<size_t>(y) * kPitch + x];
            const size_t out = (static_cast<size_t>(y) * kWidth + x) * 4u;
            for (uint32_t channel = 0; channel < 3; ++channel) {
                const uint32_t raw = std::min<uint32_t>(
                    g_palette[static_cast<size_t>(index) * 3u + channel], 63u);
                const uint8_t expected = static_cast<uint8_t>(
                    (raw * 255u + 31u) / 63u);
                if (rgba.pixels[out + channel] != expected)
                    return check(false, "legacy frame adapter",
                                 "palette expansion changed a source pixel");
            }
            if (rgba.pixels[out + 3u] != 255)
                return check(false, "legacy frame adapter",
                             "RGBA alpha was not opaque");
        }
        const size_t padding = static_cast<size_t>(y) * kPitch + kWidth;
        if (!std::all_of(indexedFrame.begin() + padding,
                         indexedFrame.begin() + padding + (kPitch - kWidth),
                         [guard](uint8_t value) { return value == guard; }))
            return check(false, "legacy frame adapter",
                         "adapter wrote past the indexed row width");
    }
    if (!check(indexedFrame == originalFrame,
               "legacy frame adapter", "adapter modified the legacy source frame"))
        return false;

    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
               "indexed effect adapter benchmark",
               "could not select indexed output for boundary timing"))
        return false;
    constexpr size_t kBoundaryBatches = 50;
    constexpr uint32_t kCallsPerBatch = 10000;
    std::array<uint64_t, kBoundaryBatches> legacySamples{};
    std::array<uint64_t, kBoundaryBatches> profileSamples{};
    for (size_t i = 0; i < kBoundaryBatches; ++i) {
        auto start = std::chrono::steady_clock::now();
        for (uint32_t call = 0; call < kCallsPerBatch; ++call) {
            if (vk_enhanced_prepare_present_frame(
                    indexedFrame.data(), kPitch, g_palette.data()) !=
                VK_ENHANCED_PRESENTATION_COMPATIBILITY)
                return check(false, "legacy frame adapter benchmark",
                             "repeated legacy frame handoff failed");
        }
        auto finish = std::chrono::steady_clock::now();
        legacySamples[i] = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                finish - start).count()) / kCallsPerBatch;

        start = std::chrono::steady_clock::now();
        for (uint32_t call = 0; call < kCallsPerBatch; ++call) {
            if (vk_enhanced_prepare_present_frame_v1(
                    indexedFrame.data(), kPitch, g_palette.data(),
                    &p1CompatibilityProfile) !=
                VK_ENHANCED_PRESENTATION_COMPATIBILITY)
                return check(false, "indexed effect adapter benchmark",
                             "repeated profile frame handoff failed");
        }
        finish = std::chrono::steady_clock::now();
        profileSamples[i] = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                finish - start).count()) / kCallsPerBatch;
    }
    std::sort(legacySamples.begin(), legacySamples.end());
    std::sort(profileSamples.begin(), profileSamples.end());
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0,
               "indexed effect adapter benchmark",
               "could not restore RGBA output after boundary timing"))
        return false;
    std::printf("[enhanced_renderer] indexed output handoff p50/p95 legacy=%llu/%llu ns profile=%llu/%llu ns\n",
                static_cast<unsigned long long>(legacySamples[24]),
                static_cast<unsigned long long>(legacySamples[47]),
                static_cast<unsigned long long>(profileSamples[24]),
                static_cast<unsigned long long>(profileSamples[47]));

    Surface geometrySurface(7);
    if (!check(vk_enhanced_begin_frame(&geometrySurface.frame,
                                       geometrySurface.worker.get()) != 0,
               "enhanced geometry route", "could not begin synthetic frame"))
        return false;
    vk_enhanced_end_frame(&geometrySurface.frame, geometrySurface.worker.get());
    if (!check(vk_enhanced_prepare_present_frame(
                   geometrySurface.pixels, kPitch, g_palette.data()) ==
                   VK_ENHANCED_PRESENTATION_GEOMETRY,
               "enhanced geometry route", "completed geometry frame was misrouted") ||
        !check(vk_enhanced_take_rgba_frame(&rgba) != 0,
               "enhanced geometry route", "completed RGBA geometry frame was lost"))
        return false;

    if (!check(vk_enhanced_begin_frame(&geometrySurface.frame,
                                       geometrySurface.worker.get()) != 0,
               "indexed effect compatibility route",
               "could not stage a pending geometry frame"))
        return false;
    vk_enhanced_end_frame(&geometrySurface.frame, geometrySurface.worker.get());
    if (!check(vk_enhanced_prepare_present_frame_v1(
                   indexedFrame.data(), kPitch, g_palette.data(),
                   &p1CompatibilityProfile) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "indexed effect compatibility route",
               "P1 indexed effects were routed through pending geometry") ||
        !check(vk_enhanced_take_rgba_frame(&rgba) != 0,
               "indexed effect compatibility route",
               "compatibility RGBA output was not produced"))
        return false;
    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x) {
            const uint8_t index = originalFrame[
                static_cast<size_t>(y) * kPitch + x];
            const size_t output =
                (static_cast<size_t>(y) * kWidth + x) * 4u;
            for (uint32_t channel = 0; channel < 3; ++channel) {
                const uint32_t raw = std::min<uint32_t>(
                    g_palette[static_cast<size_t>(index) * 3u + channel], 63u);
                const uint8_t expected = static_cast<uint8_t>(
                    (raw * 255u + 31u) / 63u);
                if (rgba.pixels[output + channel] != expected)
                    return check(false, "indexed effect compatibility route",
                                 "scene profile changed indexed palette expansion");
            }
            if (rgba.pixels[output + 3u] != 255)
                return check(false, "indexed effect compatibility route",
                             "scene profile changed opaque output alpha");
        }
    }

    VoodkaRenderIndexedCompatibilityProfileV1 invalidProfile =
        p1CompatibilityProfile;
    invalidProfile.reserved = 1;
    if (!check(vk_enhanced_prepare_present_frame_v1(
                   indexedFrame.data(), kPitch, g_palette.data(),
                   &invalidProfile) == VK_ENHANCED_PRESENTATION_FALLBACK,
               "indexed effect compatibility validation",
               "reserved profile bits were accepted"))
        return false;

    if (!check(vk_enhanced_prepare_present_frame_v1(
                   indexedFrame.data(), kPitch, g_palette.data(),
                   &p7CompatibilityProfile) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "P7 ripple compatibility route",
               "water simulation profile did not retain indexed output") ||
        !check(vk_enhanced_take_rgba_frame(&rgba) != 0,
               "P7 ripple compatibility route",
               "water simulation profile did not produce compatibility output"))
        return false;

    invalidProfile = p7CompatibilityProfile;
    invalidProfile.backend_capabilities |=
        VK_RENDER_BACKEND_CAP_ENHANCED_GEOMETRY;
    if (!check(vk_enhanced_prepare_present_frame_v1(
                   indexedFrame.data(), kPitch, g_palette.data(),
                   &invalidProfile) == VK_ENHANCED_PRESENTATION_FALLBACK,
               "indexed effect parallelism gate",
               "effect compatibility profile entered the geometry backend"))
        return false;

    const VoodkaEnhancedRendererOptions exactOptions{
        VK_ENHANCED_RENDERER_EXACT, 1, 1, VK_ENHANCED_FILTER_BILINEAR, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!check(vk_enhanced_configure(&exactOptions) != 0,
               "legacy renderer selection", "could not select exact renderer") ||
        !check(vk_enhanced_prepare_present_frame(
                   indexedFrame.data(), kPitch, g_palette.data()) ==
                   VK_ENHANCED_PRESENTATION_UNAVAILABLE,
               "legacy renderer selection", "exact mode entered enhanced output"))
        return false;

    return check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
                 "legacy renderer selection", "could not restore indexed output");
}

uint32_t packProjectedUv(uint16_t u, uint16_t v) {
    return static_cast<uint32_t>(u) |
           (static_cast<uint32_t>(v) << 16);
}

bool renderProjectedFixture(uint32_t sceneId, uint32_t materialIndex,
                            const VoodkaRenderMaterial& material,
                            uint32_t attr0, uint32_t attr1,
                            uint8_t expectedIndex, const char* name) {
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               name, "renderer configuration failed"))
        return false;

    Surface surface(5);
    if (!check(vk_enhanced_begin_projected_scene_frame_v1(
                   &surface.frame, surface.worker.get(), sceneId) != 0,
               name, "projected scene frame was rejected"))
        return false;

    VoodkaRenderTriangle triangle{};
    triangle.xy[0] = 40; triangle.xy[1] = 40;
    triangle.xy[2] = 140; triangle.xy[3] = 40;
    triangle.xy[4] = 80; triangle.xy[5] = 120;
    std::fill(std::begin(triangle.attr0), std::end(triangle.attr0), attr0);
    std::fill(std::begin(triangle.attr1), std::end(triangle.attr1), attr1);
    triangle.material_index = materialIndex;
    triangle.flags = 1;
    vk_enhanced_submit_projected_triangle_v1(
        surface.worker.get(), &triangle, &material);
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());

    VoodkaEnhancedDepthStatsV1 depthStats{};
    if (!check(vk_enhanced_get_last_depth_stats_v1(&depthStats) &&
                   depthStats.zbuffer_configured == 1 &&
                   depthStats.status ==
                       VK_ENHANCED_DEPTH_STATUS_CONFIGURED_UNUSED &&
                   depthStats.prepared_depth_test_primitives == 0 &&
                   depthStats.effective_depth_test_primitives == 0,
               name,
               "global depth configuration hid the projected scene's disabled depth policy"))
        return false;

    return check(surface.at(80, 70) == expectedIndex &&
                     surface.at(10, 10) == 5 && surface.guardsIntact(),
                 name,
                 "projected textured coverage, indexed result, or target bounds differ");
}

bool testProjectedSceneAdapters() {
    RendererStatsScope statsScope;
    const auto* p1 = vk_render_get_enhanced_projected_scene_profile_v1(
        VK_RENDER_SCENE_P1);
    const auto* p3 = vk_render_get_enhanced_projected_scene_profile_v1(
        VK_RENDER_SCENE_P3);
    const auto* p4 = vk_render_get_enhanced_projected_scene_profile_v1(
        VK_RENDER_SCENE_P4);
    const auto* p8 = vk_render_get_enhanced_projected_scene_profile_v1(
        VK_RENDER_SCENE_P8);
    if (!check(p1 && p3 && p4 && p8,
               "projected scene profiles", "a 3D scene profile is missing") ||
        !check(!vk_render_get_enhanced_projected_scene_profile_v1(
                   VK_RENDER_SCENE_P2) &&
                   !vk_render_get_enhanced_projected_scene_profile_v1(
                       VK_RENDER_SCENE_P5) &&
                   !vk_render_get_enhanced_projected_scene_profile_v1(
                       VK_RENDER_SCENE_P6) &&
                   !vk_render_get_enhanced_projected_scene_profile_v1(
                       VK_RENDER_SCENE_P7),
               "projected scene profiles",
               "world or indexed-effect scene claimed a projected adapter") ||
        !check(p3->materials[0].uv0_source ==
                   VK_ENHANCED_PROJECTED_UV_ATTR1 &&
                   p3->materials[0].uv1_source ==
                   VK_ENHANCED_PROJECTED_UV_ATTR0 &&
                   p3->materials[0].material_operation ==
                   VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD &&
                   p3->materials[0].filter ==
                   VK_ENHANCED_PROJECTED_FILTER_NEAREST,
               "P3 dual-map profile",
               "P3 map ordering or byte-index arithmetic changed") ||
        !check(p4->material_count == 4 && p8->material_count == 2 &&
                   p1->exact_fallback && p3->exact_fallback &&
                   p4->exact_fallback && p8->exact_fallback,
               "projected scene profiles",
               "material coverage or exact replay callback is incomplete"))
        return false;

    const uint32_t uv = packProjectedUv(32u * 256u, 40u * 256u);
    std::vector<uint8_t> p1Texture(256u * 200u, 31);
    VoodkaRenderMaterial p1Material{};
    p1Material.texture0 = p1Texture.data();
    if (!renderProjectedFixture(VK_RENDER_SCENE_P1, 0, p1Material, uv, 0,
                                31, "P1 projected raster"))
        return false;

    std::vector<uint8_t> p3Map(256u * 152u, 250);
    std::vector<uint8_t> p3LightMap(256u * 200u, 20);
    VoodkaRenderMaterial p3Material{};
    p3Material.texture0 = p3Map.data();
    p3Material.texture1 = p3LightMap.data();
    if (!renderProjectedFixture(VK_RENDER_SCENE_P3, 0, p3Material, uv, uv,
                                14, "P3 dual-map projected raster"))
        return false;

    std::vector<uint8_t> p4Texture(256u * 172u, 5);
    VoodkaRenderMaterial p4Material{};
    p4Material.texture0 = p4Texture.data();
    p4Material.color_offset = 13;
    if (!renderProjectedFixture(VK_RENDER_SCENE_P4, 0, p4Material, uv, 0,
                                18, "P4 indexed material projected raster"))
        return false;

    std::vector<uint8_t> p8Texture(256u * 172u, 250);
    VoodkaRenderMaterial p8Material{};
    p8Material.texture0 = p8Texture.data();
    p8Material.color_offset = 20;
    if (!renderProjectedFixture(VK_RENDER_SCENE_P8, 0, p8Material, uv, 0,
                                14, "P8 indexed material projected raster"))
        return false;

    const uint32_t sceneIds[] = {
        VK_RENDER_SCENE_P1, VK_RENDER_SCENE_P3,
        VK_RENDER_SCENE_P4, VK_RENDER_SCENE_P8};
    const VoodkaEnhancedProjectedSceneProfileV1* profiles[] = {p1, p3, p4, p8};
    VoodkaRenderTriangle invalidMaterialTriangle{};
    invalidMaterialTriangle.flags = 1;
    VoodkaRenderMaterial invalidMaterial{};
    for (size_t i = 0; i < std::size(sceneIds); ++i) {
        const VoodkaEnhancedRendererOptions config{
            VK_ENHANCED_RENDERER_TILED, 1, 0, VK_ENHANCED_FILTER_NEAREST, 1,
            VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
        if (!check(vk_enhanced_configure(&config) != 0,
                   "projected exact fallback", "renderer configuration failed"))
            return false;
        Surface surface(5);
        if (!check(vk_enhanced_begin_projected_scene_frame_v1(
                       &surface.frame, surface.worker.get(), sceneIds[i]) != 0,
                   "projected exact fallback", "projected frame was rejected"))
            return false;
        invalidMaterialTriangle.material_index = profiles[i]->material_count;
        const int before = g_projectedFallbackCalls[i];
        vk_enhanced_submit_projected_triangle_v1(
            surface.worker.get(), &invalidMaterialTriangle, &invalidMaterial);
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());
        if (!check(g_projectedFallbackCalls[i] == before + 1,
                   "projected exact fallback",
                   "invalid material did not replay through its scene callback"))
            return false;
    }

    // An arithmetic failure during preparation must replay the whole ordered
    // command list before any partially prepared enhanced image is committed.
    const VoodkaEnhancedRendererOptions overflowOptions{
        VK_ENHANCED_RENDERER_TILED, 4, 0, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!check(vk_enhanced_configure(&overflowOptions) != 0,
               "projected numeric fallback", "scale-4 setup failed"))
        return false;
    Surface overflowSurface(5);
    if (!check(vk_enhanced_begin_projected_scene_frame_v1(
                   &overflowSurface.frame, overflowSurface.worker.get(),
                   VK_RENDER_SCENE_P1) != 0,
               "projected numeric fallback", "P1 frame setup failed"))
        return false;
    VoodkaRenderMaterial overflowMaterial{};
    overflowMaterial.texture0 = p1Texture.data();
    VoodkaRenderTriangle validTriangle{};
    validTriangle.xy[0] = 40; validTriangle.xy[1] = 40;
    validTriangle.xy[2] = 140; validTriangle.xy[3] = 40;
    validTriangle.xy[4] = 80; validTriangle.xy[5] = 120;
    validTriangle.material_index = 0;
    validTriangle.flags = 1;
    VoodkaRenderTriangle overflowingTriangle = validTriangle;
    overflowingTriangle.xy[0] = std::numeric_limits<int32_t>::max();
    const int projectedFallbacksBefore = g_projectedFallbackCalls[0];
    g_exactFallbackCalls = 0;
    g_exactFallbackTarget = {
        overflowSurface.pixels, kWidth, kHeight, kPitch};
    vk_enhanced_submit_projected_triangle_v1(
        overflowSurface.worker.get(), &validTriangle, &overflowMaterial);
    vk_enhanced_submit_projected_triangle_v1(
        overflowSurface.worker.get(), &overflowingTriangle, &overflowMaterial);
    vk_enhanced_end_frame(&overflowSurface.frame,
                          overflowSurface.worker.get());
    g_exactFallbackTarget = {};
    VoodkaEnhancedRendererStats overflowStats{};
    const bool overflowStatsRead = vk_enhanced_get_last_stats(&overflowStats) != 0;
    const bool wholeFrameReplayed =
        g_projectedFallbackCalls[0] == projectedFallbacksBefore + 2 &&
        g_exactFallbackCalls == 2 && overflowSurface.at(0, 0) == 11 &&
        overflowSurface.at(1, 0) == 48 && overflowSurface.guardsIntact();
    g_exactFallbackCalls = 0;
    if (!check(overflowStatsRead && overflowStats.fallback == 1 &&
                   wholeFrameReplayed,
               "projected numeric fallback",
               "overflow committed partial enhanced output or skipped exact replay"))
        return false;

    g_exactFallbackCalls = 0;
    std::puts("[enhanced_renderer] P1/P3/P4/P8 projected meshes share tiled rasterization; P3 dual-map sums and scene-specific exact replay passed");
    return true;
}

bool testDitherAndRgbaOutput(const std::string& reportDirectory) {
    g_palette.fill(0);
    g_palette[3] = 63;
    g_palette[4] = 63;
    g_palette[5] = 63;
    std::vector<uint8_t> texture(256u * 256u, 0);
    for (uint32_t y = 0; y < 256; ++y)
        texture[y * 256u + 128u] = 1;

    VoodkaEnhancedTextureViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENHANCED_TEXTURE_VIEW_VERSION_1;
    view.pixels = texture.data();
    view.byte_length = texture.size();
    view.width = 256;
    view.height = 256;
    view.row_stride = 256;
    view.format = VK_ENHANCED_TEXEL_INDEX8;
    view.palette_identity = 0x4449544845523031ull;
    view.palette_epoch = 1;
    const VoodkaEnhancedSamplerStateV1 sampler{
        sizeof(VoodkaEnhancedSamplerStateV1),
        VK_ENHANCED_SAMPLER_STATE_VERSION_1,
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR,
        VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT};
    const TriangleJob job{simpleTriangle(5550, 127.5, 0.5), texture.data()};
    Options options{1, 0, VK_ENHANCED_FILTER_BILINEAR, 1};
    options.colorSpace = VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB;

    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
               "indexed output mode", "could not select legacy output"))
        return false;
    Surface indexedSurface(0);
    if (!check(renderWithView({job}, view, &sampler, options, indexedSurface),
               "indexed output", "legacy indexed fixture failed"))
        return false;
    const std::vector<uint8_t> indexedPixels = indexedSurface.logicalPixels();

    if (!check(vk_enhanced_set_output_mode(
                   VK_ENHANCED_OUTPUT_ORDERED_DITHER) != 0,
               "ordered dither mode", "could not enable ordered dithering"))
        return false;
    Surface ditherSurface(0);
    if (!check(renderWithView({job}, view, &sampler, options, ditherSurface),
               "ordered dither", "dither fixture failed"))
        return false;
    const std::vector<uint8_t> ditherPixels = ditherSurface.logicalPixels();
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0,
               "dither quality reference", "could not select truecolor reference"))
        return false;
    Surface qualityReferenceSurface(0);
    if (!check(renderWithView({job}, view, &sampler, options,
                              qualityReferenceSurface),
               "dither quality reference", "truecolor reference failed"))
        return false;
    VoodkaEnhancedRgbaFrameV1 qualityRgba{};
    if (!check(vk_enhanced_take_rgba_frame(&qualityRgba) != 0 &&
                   qualityRgba.pixels && qualityRgba.width == kWidth &&
                   qualityRgba.height == kHeight &&
                   qualityRgba.row_stride >= kWidth * 4u &&
                   qualityRgba.byte_length ==
                       static_cast<uint64_t>(qualityRgba.row_stride) * kHeight,
               "dither quality reference", "RGBA reference frame unavailable"))
        return false;
    std::vector<uint8_t> qualityRgbaPixels(
        static_cast<size_t>(kWidth) * kHeight * 4u);
    for (uint32_t y = 0; y < kHeight; ++y)
        std::memcpy(qualityRgbaPixels.data() +
                        static_cast<size_t>(y) * kWidth * 4u,
                    qualityRgba.pixels +
                        static_cast<size_t>(y) * qualityRgba.row_stride,
                    kWidth * 4u);
    uint32_t exactBlackPixels = 0;
    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x) {
            const size_t rgbaOffset =
                (static_cast<size_t>(y) * kWidth + x) * 4u;
            if (qualityRgbaPixels[rgbaOffset] == 0 &&
                qualityRgbaPixels[rgbaOffset + 1] == 0 &&
                qualityRgbaPixels[rgbaOffset + 2] == 0) {
                ++exactBlackPixels;
                if (ditherSurface.at(x, y) != 0)
                    return check(false, "exact palette preservation",
                                 "ordered dither changed an exact black palette color");
            }
        }
    }
    if (!check(exactBlackPixels > 0, "exact palette preservation",
               "fixture did not include exact palette colors"))
        return false;
    if (!reportDirectory.empty()) {
        std::ofstream indexedCapture(
            reportDirectory + "/palette_output_comparison.raw",
            std::ios::binary | std::ios::trunc);
        for (const std::vector<uint8_t>* pixels : {&indexedPixels, &ditherPixels}) {
            if (pixels->size() != static_cast<size_t>(kWidth) * kHeight)
                return check(false, "palette output capture",
                             "logical output extent was invalid");
            indexedCapture.write(reinterpret_cast<const char*>(pixels->data()),
                                 static_cast<std::streamsize>(pixels->size()));
            indexedCapture.write(reinterpret_cast<const char*>(g_palette.data()),
                                 static_cast<std::streamsize>(g_palette.size()));
        }
        std::ofstream rgbaCapture(
            reportDirectory + "/palette_output_truecolor.ppm",
            std::ios::binary | std::ios::trunc);
        rgbaCapture << "P6\n" << kWidth << " " << kHeight << "\n255\n";
        std::vector<uint8_t> rgb(static_cast<size_t>(kWidth) * kHeight * 3u);
        for (size_t pixel = 0; pixel < static_cast<size_t>(kWidth) * kHeight;
             ++pixel)
            std::memcpy(rgb.data() + pixel * 3u,
                        qualityRgbaPixels.data() + pixel * 4u, 3u);
        rgbaCapture.write(reinterpret_cast<const char*>(rgb.data()),
                          static_cast<std::streamsize>(rgb.size()));
        if (!check(indexedCapture.good() && rgbaCapture.good(),
                   "palette output capture", "could not write visual comparison files"))
            return false;
    }
    if (!check(vk_enhanced_set_output_mode(
                   VK_ENHANCED_OUTPUT_ORDERED_DITHER) != 0,
               "ordered dither mode", "could not restore ordered dithering"))
        return false;
    uint32_t whiteSamples = 0;
    uint64_t indexedGraySum = 0;
    uint64_t ditherGraySum = 0;
    uint64_t truecolorGraySum = 0;
    constexpr uint32_t roiX = 144;
    constexpr uint32_t roiY = 104;
    constexpr uint32_t roiExtent = 32;
    for (uint32_t y = roiY; y < roiY + roiExtent; ++y) {
        for (uint32_t x = roiX; x < roiX + roiExtent; ++x) {
            const uint8_t indexed = indexedSurface.at(x, y);
            const uint8_t dithered = ditherSurface.at(x, y);
            whiteSamples += dithered == 1;
            indexedGraySum += (static_cast<uint32_t>(g_palette[indexed * 3u]) *
                               255u + 31u) / 63u;
            ditherGraySum += (static_cast<uint32_t>(g_palette[dithered * 3u]) *
                              255u + 31u) / 63u;
            truecolorGraySum += qualityRgbaPixels[
                (static_cast<size_t>(y) * kWidth + x) * 4u];
        }
    }
    const uint64_t roiPixels = roiExtent * roiExtent;
    const uint64_t indexedMeanError = indexedGraySum > truecolorGraySum
        ? indexedGraySum - truecolorGraySum
        : truecolorGraySum - indexedGraySum;
    const uint64_t ditherMeanError = ditherGraySum > truecolorGraySum
        ? ditherGraySum - truecolorGraySum
        : truecolorGraySum - ditherGraySum;
    if (!check(whiteSamples > roiPixels / 4 && whiteSamples < roiPixels * 3 / 4 &&
                   ditherMeanError * 4 < indexedMeanError,
               "ordered dither quality",
               "screen-anchored pattern did not improve block-average gray error"))
        return false;

    options.scale = 4;
    options.workers = 1;
    Surface ditherScale4Serial(0);
    if (!check(renderWithView({job}, view, &sampler, options,
                              ditherScale4Serial),
               "ordered dither scale", "4x serial fixture failed"))
        return false;
    options.workers = 4;
    Surface ditherScale4Parallel(0);
    if (!check(renderWithView({job}, view, &sampler, options,
                              ditherScale4Parallel),
               "ordered dither workers", "4x parallel fixture failed"))
        return false;
    for (uint32_t y = roiY; y < roiY + roiExtent; ++y)
        for (uint32_t x = roiX; x < roiX + roiExtent; ++x)
            if (ditherScale4Serial.at(x, y) != ditherSurface.at(x, y))
                return check(false, "screen-anchored dither",
                             "pattern phase changed with internal render scale");
    if (!check(ditherScale4Serial.logicalPixels() ==
                   ditherScale4Parallel.logicalPixels(),
               "ordered dither determinism",
               "worker scheduling changed dither output"))
        return false;

    options.scale = 1;
    const auto& shadeA = job.input.vertex[0];
    const auto& shadeB = job.input.vertex[1];
    const auto& shadeC = job.input.vertex[2];
    const double abx = static_cast<double>(shadeB.camera_x) - shadeA.camera_x;
    const double aby = static_cast<double>(shadeB.camera_y) - shadeA.camera_y;
    const double abz = static_cast<double>(shadeB.camera_z) - shadeA.camera_z;
    const double acx = static_cast<double>(shadeC.camera_x) - shadeA.camera_x;
    const double acy = static_cast<double>(shadeC.camera_y) - shadeA.camera_y;
    const double acz = static_cast<double>(shadeC.camera_z) - shadeA.camera_z;
    const double nx = aby * acz - abz * acy;
    const double ny = abz * acx - abx * acz;
    const double nz = abx * acy - aby * acx;
    const double normalLength = std::sqrt(nx * nx + ny * ny + nz * nz);
    const double diffuse = std::abs((-0.20 * nx + 0.30 * ny - 0.93 * nz) /
                                    normalLength);
    const uint8_t shade = static_cast<uint8_t>(std::lround(
        (0.25 + 0.75 * diffuse) * 15.0));
    const double shadeFactor = 0.25 + 0.75 * shade / 15.0;
    for (uint32_t colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
         colorSpace <= VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT; ++colorSpace) {
        options.colorSpace = colorSpace;
        if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
                   "indexed output comparison", "could not select indexed mode"))
            return false;
        Surface indexedColorSpaceSurface(0);
        if (!check(renderWithView({job}, view, &sampler, options,
                                  indexedColorSpaceSurface),
                   "indexed output comparison", "indexed color-space render failed"))
            return false;
        const std::vector<uint8_t> indexedColorSpacePixels =
            indexedColorSpaceSurface.logicalPixels();
        if (!check(vk_enhanced_set_output_mode(
                       VK_ENHANCED_OUTPUT_ORDERED_DITHER) != 0,
                   "dither color-space output", "could not select dither mode"))
            return false;
        Surface ditherColorSpaceSurface(0);
        if (!check(renderWithView({job}, view, &sampler, options,
                                  ditherColorSpaceSurface),
                   "dither color-space output", "dither color-space render failed"))
            return false;
        options.workers = 4;
        Surface ditherColorSpaceParallel(0);
        if (!check(renderWithView({job}, view, &sampler, options,
                                  ditherColorSpaceParallel) &&
                       ditherColorSpaceParallel.logicalPixels() ==
                           ditherColorSpaceSurface.logicalPixels(),
                   "dither color-space determinism",
                   "worker count changed dither output"))
            return false;
        options.workers = 1;
        if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0,
                   "RGBA output mode", "could not select RGBA output"))
            return false;
        Surface rgbaSurface(0);
        if (!check(renderWithView({job}, view, &sampler, options, rgbaSurface),
                   "RGBA output", "truecolor fixture failed"))
            return false;
        VoodkaEnhancedRgbaFrameV1 rgbaFrame{};
        if (!check(vk_enhanced_take_rgba_frame(&rgbaFrame) != 0 &&
                       rgbaFrame.struct_size == sizeof(rgbaFrame) &&
                       rgbaFrame.version == 1 && rgbaFrame.pixels &&
                       rgbaFrame.width == kWidth && rgbaFrame.height == kHeight &&
                       rgbaFrame.row_stride == kWidth * 4u &&
                       rgbaFrame.byte_length ==
                           static_cast<uint64_t>(kWidth) * kHeight * 4u &&
                       rgbaFrame.format == VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB,
                   "RGBA frame contract", "completed frame metadata is invalid"))
            return false;
        const size_t center = static_cast<size_t>(100) * rgbaFrame.row_stride +
                              160u * 4u;
        uint8_t expected = 0;
        if (colorSpace == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) {
            const long raw = std::lround(31.5 * shadeFactor);
            expected = static_cast<uint8_t>((raw * 255 + 31) / 63);
        } else if (colorSpace == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB) {
            expected = static_cast<uint8_t>(std::lround(127.5 * shadeFactor));
        } else {
            const uint32_t linear = static_cast<uint32_t>(
                std::lround(32767.5 * shadeFactor));
            const double value = static_cast<double>(linear) / 65535.0;
            const double encoded = value <= 0.0031308
                ? value * 12.92
                : 1.055 * std::pow(value, 1.0 / 2.4) - 0.055;
            expected = static_cast<uint8_t>(std::lround(encoded * 255.0));
        }
        if (!check(std::abs(static_cast<int>(rgbaFrame.pixels[center]) - expected) <= 1 &&
                       rgbaFrame.pixels[center] == rgbaFrame.pixels[center + 1] &&
                       rgbaFrame.pixels[center + 1] == rgbaFrame.pixels[center + 2] &&
                       rgbaFrame.pixels[center + 3] == 255,
                   "RGBA color conversion",
                   "working-space result was not converted to sRGB RGBA8"))
            return false;
        if (!check(vk_enhanced_take_rgba_frame(&rgbaFrame) == 0,
                   "RGBA frame consumption", "frame was returned more than once"))
            return false;
        if (!check(rgbaSurface.logicalPixels() == indexedColorSpacePixels,
                   "RGBA indexed compatibility",
                   "truecolor output changed the indexed framebuffer"))
            return false;
    }

    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
               "indexed output reset", "could not restore default output"))
        return false;
    std::printf("[enhanced_renderer] ordered dither ROI error=%llu -> %llu, white=%u/%llu; RGBA8 color-space conversion and indexed parity passed\n",
        static_cast<unsigned long long>(indexedMeanError / roiPixels),
        static_cast<unsigned long long>(ditherMeanError / roiPixels),
        whiteSamples, static_cast<unsigned long long>(roiPixels));
    return true;
}

bool testLegacySpriteLayerComposition() {
    g_palette.fill(0);
    g_palette[1u * 3u + 0u] = 63;
    g_palette[243u * 3u + 1u] = 63;
    const Options options{1, 0, VK_ENHANCED_FILTER_NEAREST, 1, false, false,
                          VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               "legacy sprite composition setup",
               "could not select tiled linear RGBA output"))
        return false;

    Surface surface(1);
    if (!check(vk_enhanced_begin_frame(&surface.frame, surface.worker.get()) != 0,
               "legacy sprite composition setup", "frame begin failed"))
        return false;
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());

    const std::array<uint8_t, 4> source{0, 2, 3, 0};
    VoodkaLegacyIndexedSpriteV1 sprite{};
    sprite.struct_size = sizeof(sprite);
    sprite.version = 1;
    sprite.source = source.data();
    sprite.source_byte_length = source.size();
    sprite.target = surface.pixels;
    sprite.target_byte_length = static_cast<uint64_t>(kPitch) * kHeight;
    sprite.source_width = 2;
    sprite.source_height = 2;
    sprite.source_row_stride_bytes = 2;
    sprite.target_width = kWidth;
    sprite.target_height = kHeight;
    sprite.target_row_stride_bytes = kPitch;
    sprite.destination_x = static_cast<int32_t>(kWidth) - 1;
    sprite.destination_y = static_cast<int32_t>(kHeight) - 2;
    sprite.key_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
    sprite.key_index = 0;
    sprite.index_operation = VOODKA_SPRITE_INDEX_ADD_OFFSET;
    sprite.index_offset = 240;
    const VoodkaRenderIndexedCompatibilityProfileV1 p1Profile{
        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE,
        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1,
        VK_RENDER_SCENE_P1,
        VK_RENDER_BACKEND_CAP_EXACT |
            VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION,
        VK_RENDER_OUTPUT_CAP_INDEXED | VK_RENDER_OUTPUT_CAP_RGBA8_SRGB,
        VK_RENDER_PIXEL_FORMAT_INDEX8,
        VK_RENDER_PALETTE_FORMAT_DAC_RGB6,
        VK_RENDER_INDEXED_EFFECT_MASK_FADE |
            VK_RENDER_INDEXED_EFFECT_LOGO_OVERLAY |
            VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
        0};
    if (!check(vk_submit_legacy_indexed_sprite_v1(&sprite) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "legacy sprite composition submit",
               "shared clipped INDEX8 operation rejected a valid sprite") ||
        !check(surface.at(kWidth - 1, kHeight - 2) == 1 &&
                   surface.at(kWidth - 1, kHeight - 1) == 243,
               "legacy sprite composition indexed result",
               "key, index offset, or bottom-right clipping changed"))
        return false;

    if (!check(vk_enhanced_prepare_present_frame_v1(
                   surface.pixels, kPitch, g_palette.data(), &p1Profile) ==
                   VK_ENHANCED_PRESENTATION_GEOMETRY,
               "legacy sprite composition layer",
               "enhanced geometry presentation did not accept the sprite layer"))
        return false;
    VoodkaEnhancedRgbaFrameV1 frame{};
    if (!check(vk_enhanced_take_rgba_frame(&frame) != 0 && frame.pixels,
               "legacy sprite composition layer",
               "linear RGBA frame was unavailable after composition"))
        return false;
    const size_t spriteOffset =
        static_cast<size_t>(kHeight - 1) * frame.row_stride +
        static_cast<size_t>(kWidth - 1) * 4u;
    const size_t untouchedOffset =
        static_cast<size_t>(kHeight - 1) * frame.row_stride +
        static_cast<size_t>(kWidth - 2) * 4u;
    const bool colorsMatch =
        frame.pixels[spriteOffset + 0] == 0 &&
        frame.pixels[spriteOffset + 1] == 255 &&
        frame.pixels[spriteOffset + 2] == 0 &&
        frame.pixels[spriteOffset + 3] == 255 &&
        frame.pixels[untouchedOffset + 0] == 255 &&
        frame.pixels[untouchedOffset + 1] == 0 &&
        frame.pixels[untouchedOffset + 2] == 0 &&
        frame.pixels[untouchedOffset + 3] == 255;
    if (!check(colorsMatch, "legacy sprite composition color",
               "palette resolve, linear source-over, or neighboring pixels differ") ||
        !check(surface.guardsIntact(), "legacy sprite composition bounds",
               "sprite kernel touched row padding or guard bytes"))
        return false;

    // Force the parallel 32x32 sprite-tile path with overlapping keyed
    // commands. Resolving the final exact INDEX8 buffer is the independent
    // oracle for stable per-tile painter order and disjoint worker ownership.
    for (uint32_t index = 0; index < 256; ++index) {
        g_palette[index * 3u + 0] = static_cast<uint8_t>(index & 63u);
        g_palette[index * 3u + 1] = static_cast<uint8_t>((index * 17u) & 63u);
        g_palette[index * 3u + 2] = static_cast<uint8_t>((index * 31u) & 63u);
    }
    std::vector<uint8_t> tileSource(64u * 50u);
    for (size_t i = 0; i < tileSource.size(); ++i) {
        tileSource[i] = static_cast<uint8_t>((i * 23u + i / 11u) & 0xffu);
        if ((i % 5u) == 0) tileSource[i] = 0;
    }
    constexpr size_t tileBenchmarkSamples = 7;
    std::array<double, tileBenchmarkSamples> directMicroseconds{};
    std::array<double, tileBenchmarkSamples> tiledMicroseconds{};
    std::vector<uint8_t> directOutput;
    std::vector<uint8_t> tiledOutput;
    const auto runSpriteBatch = [&](uint32_t workers,
                                    std::vector<uint8_t>& output,
                                    double& elapsedMicroseconds) {
        const Options batchOptions{
            1, 0, VK_ENHANCED_FILTER_NEAREST, workers, false, false,
            VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
        const VoodkaEnhancedRendererOptions batchConfig =
            rendererOptions(batchOptions);
        if (!vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) ||
            !vk_enhanced_configure(&batchConfig))
            return false;
        Surface batchSurface(1);
        if (!vk_enhanced_begin_frame(
                &batchSurface.frame, batchSurface.worker.get()))
            return false;
        vk_enhanced_end_frame(&batchSurface.frame, batchSurface.worker.get());
        VoodkaLegacyIndexedSpriteV1 tileSprite = sprite;
        tileSprite.source = tileSource.data();
        tileSprite.source_byte_length = tileSource.size();
        tileSprite.target = batchSurface.pixels;
        tileSprite.target_byte_length =
            static_cast<uint64_t>(kPitch) * kHeight;
        tileSprite.source_width = 64;
        tileSprite.source_height = 50;
        tileSprite.source_row_stride_bytes = 64;
        tileSprite.target_width = kWidth;
        tileSprite.target_height = kHeight;
        tileSprite.target_row_stride_bytes = kPitch;
        tileSprite.key_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
        tileSprite.key_index = 0;
        for (uint32_t ordinal = 0; ordinal < 16; ++ordinal) {
            tileSprite.destination_x =
                static_cast<int32_t>(ordinal % 4u) * 60;
            tileSprite.destination_y =
                static_cast<int32_t>(ordinal / 4u) * 40;
            tileSprite.index_operation = ordinal & 1u
                ? VOODKA_SPRITE_INDEX_ADD_OFFSET : VOODKA_SPRITE_INDEX_COPY;
            tileSprite.index_offset = static_cast<int32_t>(ordinal * 7u);
            if (vk_submit_legacy_indexed_sprite_v1(&tileSprite) !=
                VOODKA_SPRITE_STATUS_DRAWN)
                return false;
        }
        const auto start = std::chrono::steady_clock::now();
        const uint32_t route = vk_enhanced_prepare_present_frame_v1(
            batchSurface.pixels, kPitch, g_palette.data(), &p1Profile);
        const auto end = std::chrono::steady_clock::now();
        elapsedMicroseconds = std::chrono::duration<double, std::micro>(
            end - start).count();
        if (route != VK_ENHANCED_PRESENTATION_GEOMETRY) return false;
        VoodkaEnhancedRgbaFrameV1 rgba{};
        if (!vk_enhanced_take_rgba_frame(&rgba) || !rgba.pixels ||
            rgba.width != kWidth || rgba.height != kHeight ||
            rgba.row_stride < kWidth * 4u)
            return false;
        output.resize(static_cast<size_t>(kWidth) * kHeight * 4u);
        bool matchesIndexedResolve = true;
        for (uint32_t y = 0; y < kHeight; ++y) {
            for (uint32_t x = 0; x < kWidth; ++x) {
                const uint8_t paletteIndex = batchSurface.at(x, y);
                const size_t paletteOffset =
                    static_cast<size_t>(paletteIndex) * 3u;
                const size_t outputOffset =
                    (static_cast<size_t>(y) * kWidth + x) * 4u;
                const size_t rgbaOffset = static_cast<size_t>(y) *
                    rgba.row_stride + static_cast<size_t>(x) * 4u;
                for (uint32_t channel = 0; channel < 3; ++channel) {
                    const uint8_t component =
                        g_palette[paletteOffset + channel];
                    const uint8_t expanded = static_cast<uint8_t>(
                        (static_cast<uint32_t>(component) * 255u + 31u) / 63u);
                    output[outputOffset + channel] = rgba.pixels[
                        rgbaOffset + channel];
                    if (output[outputOffset + channel] != expanded)
                        matchesIndexedResolve = false;
                }
                output[outputOffset + 3u] = rgba.pixels[rgbaOffset + 3u];
                if (output[outputOffset + 3u] != 255)
                    matchesIndexedResolve = false;
            }
        }
        return matchesIndexedResolve && batchSurface.guardsIntact();
    };
    for (size_t sampleIndex = 0; sampleIndex < tileBenchmarkSamples;
         ++sampleIndex) {
        const bool directFirst = (sampleIndex & 1u) == 0;
        const bool firstOk = directFirst
            ? runSpriteBatch(1, directOutput, directMicroseconds[sampleIndex])
            : runSpriteBatch(4, tiledOutput, tiledMicroseconds[sampleIndex]);
        const bool secondOk = directFirst
            ? runSpriteBatch(4, tiledOutput, tiledMicroseconds[sampleIndex])
            : runSpriteBatch(1, directOutput, directMicroseconds[sampleIndex]);
        if (!check(firstOk && secondOk,
                   "legacy sprite direct/tile benchmark",
                   "a batch failed output, clipping, or palette correctness"))
            return false;
        if (!check(directOutput == tiledOutput,
                   "legacy sprite direct/tile parity",
                   "parallel tiles differ from serial ordered composition"))
            return false;
    }
    std::sort(directMicroseconds.begin(), directMicroseconds.end());
    std::sort(tiledMicroseconds.begin(), tiledMicroseconds.end());
    const double tileSpeedup = directMicroseconds[tileBenchmarkSamples / 2] /
                               tiledMicroseconds[tileBenchmarkSamples / 2];
    std::printf(
        "[enhanced_renderer] 16x64x50 sprite batch direct/tiled median=%.1f/%.1f us speedup=%.2fx; palette-resolve parity passed\n",
        directMicroseconds[tileBenchmarkSamples / 2],
        tiledMicroseconds[tileBenchmarkSamples / 2], tileSpeedup);

    g_palette.fill(0);
    g_palette[1u * 3u + 0u] = 63;
    g_palette[243u * 3u + 1u] = 63;
    Surface effectSurface(1);
    sprite.target = effectSurface.pixels;
    sprite.target_byte_length = static_cast<uint64_t>(kPitch) * kHeight;
    if (!check(vk_enhanced_begin_frame(
                   &effectSurface.frame, effectSurface.worker.get()) != 0,
               "legacy sprite compatibility fallback", "frame begin failed"))
        return false;
    vk_enhanced_end_frame(&effectSurface.frame, effectSurface.worker.get());
    if (!check(vk_submit_legacy_indexed_sprite_v1(&sprite) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "legacy sprite compatibility fallback",
               "sprite command failed before the compatibility effect"))
        return false;
    effectSurface.pixels[10u * kPitch + 10u] = 2;
    if (!check(vk_enhanced_prepare_present_frame_v1(
                   effectSurface.pixels, kPitch, g_palette.data(), &p1Profile) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "legacy sprite compatibility fallback",
               "unrecorded indexed effect was not preserved"))
        return false;
    VoodkaEnhancedRgbaFrameV1 effectFrame{};
    if (!check(vk_enhanced_take_rgba_frame(&effectFrame) != 0 &&
                   effectFrame.pixels &&
                   effectFrame.pixels[
                       10u * effectFrame.row_stride + 10u * 4u] == 0 &&
                   effectFrame.pixels[
                       10u * effectFrame.row_stride + 10u * 4u + 1u] == 0,
               "legacy sprite compatibility fallback",
               "compatibility resolve omitted the indexed effect"))
        return false;

    Surface paletteSurface(1);
    VoodkaLegacyIndexedSpriteV1 paletteSprite = sprite;
    const std::array<uint8_t, 1> palettePixel{1};
    paletteSprite.source = palettePixel.data();
    paletteSprite.source_byte_length = palettePixel.size();
    paletteSprite.target = paletteSurface.pixels;
    paletteSprite.target_byte_length =
        static_cast<uint64_t>(kPitch) * kHeight;
    paletteSprite.source_width = 1;
    paletteSprite.source_height = 1;
    paletteSprite.source_row_stride_bytes = 1;
    paletteSprite.target_width = kWidth;
    paletteSprite.target_height = kHeight;
    paletteSprite.target_row_stride_bytes = kPitch;
    paletteSprite.destination_x = 5;
    paletteSprite.destination_y = 5;
    paletteSprite.key_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
    paletteSprite.key_index = 0;
    paletteSprite.index_operation = VOODKA_SPRITE_INDEX_COPY;
    if (!check(vk_enhanced_begin_frame(
                   &paletteSurface.frame, paletteSurface.worker.get()) != 0,
               "legacy sprite palette epoch fallback",
               "frame begin failed"))
        return false;
    vk_enhanced_end_frame(&paletteSurface.frame, paletteSurface.worker.get());
    g_palette[1u * 3u + 0u] = 0;
    g_palette[1u * 3u + 1u] = 63;
    if (!check(vk_submit_legacy_indexed_sprite_v1(&paletteSprite) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "legacy sprite palette epoch fallback",
               "sprite submit failed under the intermediate palette"))
        return false;
    g_palette[1u * 3u + 0u] = 63;
    g_palette[1u * 3u + 1u] = 0;
    if (!check(vk_enhanced_prepare_present_frame_v1(
                   paletteSurface.pixels, kPitch, g_palette.data(), &p1Profile) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "legacy sprite palette epoch fallback",
               "intermediate sprite palette was composed as a late RGBA layer"))
        return false;
    VoodkaEnhancedRgbaFrameV1 paletteFrame{};
    if (!check(vk_enhanced_take_rgba_frame(&paletteFrame) != 0 &&
                   paletteFrame.pixels,
               "legacy sprite palette epoch fallback",
               "final palette resolve was not available"))
        return false;
    const size_t palettePixelOffset =
        static_cast<size_t>(5) * paletteFrame.row_stride + 5u * 4u;
    if (!check(paletteFrame.pixels[palettePixelOffset + 0] == 255 &&
                   paletteFrame.pixels[palettePixelOffset + 1] == 0 &&
                   paletteFrame.pixels[palettePixelOffset + 2] == 0,
               "legacy sprite palette epoch fallback",
               "final VGA palette did not resolve the indexed sprite"))
        return false;

    return check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
                 "legacy sprite composition cleanup",
                 "could not restore indexed output mode");
}

bool testGenericSpriteCommandSubmission() {
    g_palette.fill(0);
    g_palette[2u * 3u + 1u] = 63;
    g_palette[3u * 3u + 2u] = 63;
    const Options options{1, 0, VK_ENHANCED_FILTER_NEAREST, 1, false, false,
                          VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               "generic sprite setup", "could not select tiled RGBA output"))
        return false;

    Surface surface(0);
    if (!check(vk_enhanced_begin_frame(&surface.frame,
                                      surface.worker.get()) != 0,
               "generic sprite setup", "frame begin failed"))
        return false;
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());

    const std::array<uint8_t, 1> indexedSource{2};
    VoodkaLegacyIndexedSpriteV1 legacy{};
    legacy.struct_size = sizeof(legacy);
    legacy.version = 1;
    legacy.source = indexedSource.data();
    legacy.source_byte_length = indexedSource.size();
    legacy.target = surface.pixels;
    legacy.target_byte_length =
        static_cast<uint64_t>(kPitch) * kHeight;
    legacy.source_width = 1;
    legacy.source_height = 1;
    legacy.source_row_stride_bytes = 1;
    legacy.target_width = kWidth;
    legacy.target_height = kHeight;
    legacy.target_row_stride_bytes = kPitch;
    legacy.destination_x = 20;
    legacy.destination_y = 20;
    legacy.key_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
    legacy.key_index = 0;

    const std::array<uint8_t, 4> rgbaSource{255, 0, 0, 128};
    VoodkaSpriteAssetViewV1 asset{};
    asset.struct_size = sizeof(asset);
    asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    asset.pixels = rgbaSource.data();
    asset.byte_length = rgbaSource.size();
    asset.content_identity = 0x4753505249540001ull;
    asset.width = 1;
    asset.height = 1;
    asset.row_stride_bytes = 4;
    asset.pixel_format = VOODKA_SPRITE_PIXEL_RGBA8;
    asset.alpha_mode = VOODKA_SPRITE_ALPHA_STRAIGHT;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_SRGB;

    VoodkaSpriteCommandV1 command{};
    command.struct_size = sizeof(command);
    command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
    command.transform[0] = 1.0;
    command.transform[2] = 20.0;
    command.transform[4] = 1.0;
    command.transform[5] = 20.0;
    command.clip_right = kWidth;
    command.clip_bottom = kHeight;
    command.source_width = 1;
    command.source_height = 1;
    command.sampler = VOODKA_SPRITE_FILTER_NEAREST;
    command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
    command.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
    command.depth_policy = VOODKA_SPRITE_DEPTH_DISABLED;
    command.tint_linear_rgba[0] = 65535;
    command.tint_linear_rgba[1] = 65535;
    command.tint_linear_rgba[2] = 65535;
    command.tint_linear_rgba[3] = 65535;

    if (!check(vk_submit_legacy_indexed_sprite_v1(&legacy) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "generic sprite mixed order", "legacy sprite submit failed") ||
        !check(vk_submit_sprite_v1(&asset, &command) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "generic sprite submit", "valid RGBA command was rejected"))
        return false;

    VoodkaSpriteCommandV1 invalidCommand = command;
    invalidCommand.source_width = 0;
    if (!check(vk_submit_sprite_v1(&asset, &invalidCommand) ==
                   VOODKA_SPRITE_STATUS_INVALID,
               "generic sprite validation",
               "invalid metadata was accepted or modified the batch"))
        return false;

    if (!check(vk_enhanced_prepare_present_frame(
                   surface.pixels, kPitch, g_palette.data()) ==
                   VK_ENHANCED_PRESENTATION_GEOMETRY,
               "generic sprite enhanced route",
               "validated sprite batch did not compose with enhanced output"))
        return false;
    VoodkaEnhancedRgbaFrameV1 enhancedFrame{};
    if (!check(vk_enhanced_take_rgba_frame(&enhancedFrame) != 0 &&
                   enhancedFrame.pixels,
               "generic sprite enhanced route",
               "enhanced RGBA frame was not available"))
        return false;
    const size_t enhancedMixedOffset =
        20u * enhancedFrame.row_stride + 20u * 4u;
    if (!check(std::abs(static_cast<int>(
                           enhancedFrame.pixels[enhancedMixedOffset + 0]) - 188) <= 1 &&
                   std::abs(static_cast<int>(
                           enhancedFrame.pixels[enhancedMixedOffset + 1]) - 188) <= 1 &&
                   enhancedFrame.pixels[enhancedMixedOffset + 2] == 0 &&
                   enhancedFrame.pixels[enhancedMixedOffset + 3] == 255,
               "generic sprite mixed order",
               "legacy then generic sprites differed from linear source-over"))
        return false;

    // Force indexed compatibility fallback with a write that was not submitted
    // through the legacy adapter. Generic color sprites must still compose on
    // top of that resolved frame, after the earlier legacy indexed command.
    Surface fallbackSurface(0);
    if (!check(vk_enhanced_begin_frame(&fallbackSurface.frame,
                                      fallbackSurface.worker.get()) != 0,
               "generic sprite fallback", "frame begin failed"))
        return false;
    vk_enhanced_end_frame(&fallbackSurface.frame,
                          fallbackSurface.worker.get());
    legacy.target = fallbackSurface.pixels;
    legacy.target_byte_length =
        static_cast<uint64_t>(kPitch) * kHeight;
    if (!check(vk_submit_legacy_indexed_sprite_v1(&legacy) ==
                   VOODKA_SPRITE_STATUS_DRAWN &&
                   vk_submit_sprite_v1(&asset, &command) ==
                       VOODKA_SPRITE_STATUS_DRAWN,
               "generic sprite fallback", "mixed sprite submit failed"))
        return false;
    fallbackSurface.pixels[30u * kPitch + 30u] = 3;
    if (!check(vk_enhanced_prepare_present_frame(
                   fallbackSurface.pixels, kPitch, g_palette.data()) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "generic sprite fallback",
               "unrecorded indexed write did not select compatibility resolve"))
        return false;
    VoodkaEnhancedRgbaFrameV1 frame{};
    if (!check(vk_enhanced_take_rgba_frame(&frame) != 0 && frame.pixels,
               "generic sprite fallback", "RGBA frame was not available"))
        return false;
    const size_t mixedOffset = 20u * frame.row_stride + 20u * 4u;
    const size_t indexedOffset = 30u * frame.row_stride + 30u * 4u;
    if (!check(std::abs(static_cast<int>(frame.pixels[mixedOffset + 0]) - 188) <= 1 &&
                   std::abs(static_cast<int>(frame.pixels[mixedOffset + 1]) - 188) <= 1 &&
                   frame.pixels[mixedOffset + 2] == 0 &&
                   frame.pixels[mixedOffset + 3] == 255,
               "generic sprite linear source-over",
               "ordered mixed sprites were not composed in linear light") ||
        !check(frame.pixels[indexedOffset + 0] == 0 &&
                   frame.pixels[indexedOffset + 1] == 0 &&
                   frame.pixels[indexedOffset + 2] == 255 &&
                   frame.pixels[indexedOffset + 3] == 255,
               "generic sprite fallback preservation",
               "compatibility indexed write was lost under generic composition") ||
        !check(fallbackSurface.guardsIntact(), "generic sprite bounds",
               "generic composition touched indexed target guards"))
        return false;

    std::vector<uint8_t> batchPixels(64u * 50u * 4u);
    for (size_t pixel = 0; pixel < 64u * 50u; ++pixel) {
        batchPixels[pixel * 4u + 0] = static_cast<uint8_t>(pixel * 13u);
        batchPixels[pixel * 4u + 1] = static_cast<uint8_t>(pixel * 29u);
        batchPixels[pixel * 4u + 2] = static_cast<uint8_t>(pixel * 7u);
        batchPixels[pixel * 4u + 3] =
            static_cast<uint8_t>((pixel * 17u) & 255u);
    }
    const auto runGenericBatch = [&](uint32_t workers,
                                     std::vector<uint8_t>& output) {
        const Options batchOptions{
            1, 1, VK_ENHANCED_FILTER_NEAREST, workers, false, false,
            VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
        const VoodkaEnhancedRendererOptions batchConfig =
            rendererOptions(batchOptions);
        if (!vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) ||
            !vk_enhanced_configure(&batchConfig))
            return false;
        Surface batchSurface(0);
        if (!vk_enhanced_begin_frame(&batchSurface.frame,
                                     batchSurface.worker.get())) {
            std::printf("[enhanced_renderer] generic batch begin failed workers=%u\n", workers);
            return false;
        }
        VoodkaSpriteAssetViewV1 batchAsset = asset;
        batchAsset.pixels = batchPixels.data();
        batchAsset.byte_length = batchPixels.size();
        batchAsset.content_identity = 0x4753505249540064ull;
        batchAsset.width = 64;
        batchAsset.height = 50;
        batchAsset.row_stride_bytes = 64u * 4u;
        for (uint32_t ordinal = 0; ordinal < 16; ++ordinal) {
            VoodkaSpriteCommandV1 batchCommand = command;
            batchCommand.source_width = 64;
            batchCommand.source_height = 50;
            batchCommand.transform[2] =
                static_cast<double>(ordinal % 4u) * 56.0;
            batchCommand.transform[5] =
                static_cast<double>(ordinal / 4u) * 36.0;
            batchCommand.depth_policy = VOODKA_SPRITE_DEPTH_TEST_WRITE;
            batchCommand.depth_value = 9000.0f - ordinal * 100.0f;
            const uint32_t submitStatus =
                vk_submit_sprite_v1(&batchAsset, &batchCommand);
            if (submitStatus != VOODKA_SPRITE_STATUS_DRAWN) {
                std::printf("[enhanced_renderer] generic batch submit failed workers=%u ordinal=%u status=%u\n", workers, ordinal, submitStatus);
                return false;
            }
        }
        vk_enhanced_end_frame(&batchSurface.frame,
                              batchSurface.worker.get());
        const uint32_t route = vk_enhanced_prepare_present_frame(
            batchSurface.pixels, kPitch, g_palette.data());
        if (route != VK_ENHANCED_PRESENTATION_GEOMETRY) {
            std::printf("[enhanced_renderer] generic batch present failed workers=%u route=%u\n", workers, route);
            return false;
        }
        VoodkaEnhancedRgbaFrameV1 batchFrame{};
        if (!vk_enhanced_take_rgba_frame(&batchFrame) || !batchFrame.pixels ||
            batchFrame.width != kWidth || batchFrame.height != kHeight ||
            batchFrame.row_stride < kWidth * 4u)
            return false;
        output.resize(static_cast<size_t>(kWidth) * kHeight * 4u);
        for (uint32_t y = 0; y < kHeight; ++y)
            std::memcpy(output.data() + static_cast<size_t>(y) * kWidth * 4u,
                        batchFrame.pixels + static_cast<size_t>(y) *
                                               batchFrame.row_stride,
                        kWidth * 4u);
        return batchSurface.guardsIntact();
    };
    std::vector<uint8_t> serialBatch;
    std::vector<uint8_t> tiledBatch;
    if (!check(runGenericBatch(1, serialBatch) &&
                   runGenericBatch(4, tiledBatch),
               "generic sprite tile execution",
               "serial or multiworker generic batch did not render") ||
        !check(serialBatch == tiledBatch,
               "generic sprite tile determinism",
               "stable per-tile painter order differs from serial output"))
        return false;
    return check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
                 "generic sprite cleanup", "could not restore indexed output");
}

bool testGenericSpriteDepthAgainstGeometry() {
    setGrayPalette();
    const Options options{1, 1, VK_ENHANCED_FILTER_NEAREST, 1, false, false,
                          VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               "generic sprite depth setup",
               "could not enable scale-1 enhanced RGBA output"))
        return false;

    Surface surface(0);
    if (!check(vk_enhanced_begin_frame(&surface.frame,
                                      surface.worker.get()) != 0,
               "generic sprite depth setup",
               "enhanced frame did not begin"))
        return false;
    const std::vector<uint8_t> geometryTexture = solidTexture(5);
    const TriangleJob geometryJob{simpleTriangle(8500),
                                  geometryTexture.data()};
    VoodkaRenderTriangle geometryTriangle{};
    geometryTriangle.flags = 1;
    VoodkaRenderMaterial geometryMaterial{};
    geometryMaterial.texture0 = geometryJob.texture;
    vk_enhanced_submit_triangle(surface.worker.get(), &geometryTriangle,
                                &geometryMaterial, &geometryJob.input);

    const std::array<uint8_t, 4> farBlue{0, 0, 255, 255};
    const std::array<uint8_t, 4> nearRed{255, 0, 0, 255};
    const std::array<uint8_t, 4> behindGreen{0, 255, 0, 255};
    const auto makeAsset = [](const std::array<uint8_t, 4>& pixels,
                              uint64_t identity) {
        VoodkaSpriteAssetViewV1 asset{};
        asset.struct_size = sizeof(asset);
        asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
        asset.pixels = pixels.data();
        asset.byte_length = pixels.size();
        asset.content_identity = identity;
        asset.width = 1;
        asset.height = 1;
        asset.row_stride_bytes = 4;
        asset.pixel_format = VOODKA_SPRITE_PIXEL_RGBA8;
        asset.alpha_mode = VOODKA_SPRITE_ALPHA_STRAIGHT;
        asset.color_encoding = VOODKA_SPRITE_ENCODING_SRGB;
        return asset;
    };
    const auto makeDepthCommand = [](float value, double x) {
        VoodkaSpriteCommandV1 command{};
        command.struct_size = sizeof(command);
        command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
        command.transform[0] = 1.0;
        command.transform[2] = x;
        command.transform[4] = 1.0;
        command.transform[5] = 100.0;
        command.clip_right = kWidth;
        command.clip_bottom = kHeight;
        command.source_width = 1;
        command.source_height = 1;
        command.sampler = VOODKA_SPRITE_FILTER_NEAREST;
        command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
        command.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
        command.depth_policy = VOODKA_SPRITE_DEPTH_TEST_WRITE;
        command.depth_value = value;
        command.tint_linear_rgba[0] = 65535;
        command.tint_linear_rgba[1] = 65535;
        command.tint_linear_rgba[2] = 65535;
        command.tint_linear_rgba[3] = 65535;
        return command;
    };
    const VoodkaSpriteAssetViewV1 blueAsset = makeAsset(farBlue, 0x424c5545);
    const VoodkaSpriteAssetViewV1 redAsset = makeAsset(nearRed, 0x52454400);
    const VoodkaSpriteAssetViewV1 greenAsset =
        makeAsset(behindGreen, 0x47524545);
    const VoodkaSpriteCommandV1 farCommand = makeDepthCommand(9000.0f, 150.0);
    const VoodkaSpriteCommandV1 nearCommand = makeDepthCommand(8000.0f, 160.0);
    const VoodkaSpriteCommandV1 behindRedCommand =
        makeDepthCommand(8100.0f, 160.0);
    const VoodkaSpriteCommandV1 behindGeometryCommand =
        makeDepthCommand(9000.0f, 170.0);
    const uint32_t blueStatus = vk_submit_sprite_v1(&blueAsset, &farCommand);
    const uint32_t redStatus = vk_submit_sprite_v1(&redAsset, &nearCommand);
    const uint32_t greenStatus =
        vk_submit_sprite_v1(&greenAsset, &behindRedCommand);
    const uint32_t behindGeometryStatus =
        vk_submit_sprite_v1(&blueAsset, &behindGeometryCommand);
    if (blueStatus != VOODKA_SPRITE_STATUS_DRAWN ||
        redStatus != VOODKA_SPRITE_STATUS_DRAWN ||
        greenStatus != VOODKA_SPRITE_STATUS_DRAWN ||
        behindGeometryStatus != VOODKA_SPRITE_STATUS_DRAWN) {
        return check(false, "generic sprite depth ordering",
                     "valid depth-tested sprites were rejected");
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    const uint32_t presentationRoute = vk_enhanced_prepare_present_frame(
        surface.pixels, kPitch, g_palette.data());
    if (!check(presentationRoute == VK_ENHANCED_PRESENTATION_GEOMETRY,
               "generic sprite depth ordering",
               "depth-aware sprite layer did not prepare on the enhanced route"))
        return false;
    VoodkaEnhancedRgbaFrameV1 frame{};
    if (!check(vk_enhanced_take_rgba_frame(&frame) != 0 && frame.pixels,
               "generic sprite depth ordering", "RGBA frame was unavailable"))
        return false;
    const size_t pixel = 100u * frame.row_stride + 160u * 4u;
    const size_t farPixel = 100u * frame.row_stride + 150u * 4u;
    const size_t behindPixel = 100u * frame.row_stride + 170u * 4u;
    const size_t geometryPixel = 100u * frame.row_stride + 180u * 4u;
    if (!check(frame.pixels[pixel + 0] == 255 &&
                   frame.pixels[pixel + 1] == 0 &&
                   frame.pixels[pixel + 2] == 0 &&
                   frame.pixels[pixel + 3] == 255,
               "generic sprite depth ordering",
               "near sprite failed the geometry depth test"))
        return false;
    if (!check(std::memcmp(frame.pixels + farPixel,
                           frame.pixels + geometryPixel, 4u) == 0 &&
                   std::memcmp(frame.pixels + behindPixel,
                               frame.pixels + geometryPixel, 4u) == 0,
               "generic sprite geometry depth",
               "sprites behind opaque geometry were not rejected"))
        return false;
    return check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
                 "generic sprite depth cleanup",
                 "could not restore indexed output");
}

bool testProjectiveCameraSpriteSubmission() {
    setGrayPalette();
    const Options options{1, 1, VK_ENHANCED_FILTER_NEAREST, 1, false, false,
                          VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0,
               "camera sprite setup",
               "could not configure the camera-space RGBA route"))
        return false;

    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1,
        0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    const std::array<uint8_t, 8> perspectivePixels{
        0, 255, 0, 255, 0, 0, 255, 255};
    VoodkaSpriteAssetViewV1 asset{};
    asset.struct_size = sizeof(asset);
    asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    asset.pixels = perspectivePixels.data();
    asset.byte_length = perspectivePixels.size();
    asset.content_identity = 0x43414d5350524954ull;
    asset.width = 2;
    asset.height = 1;
    asset.row_stride_bytes = 8;
    asset.pixel_format = VOODKA_SPRITE_PIXEL_RGBA8;
    asset.alpha_mode = VOODKA_SPRITE_ALPHA_STRAIGHT;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_SRGB;

    VoodkaSpriteCommandV1 command{};
    command.struct_size = sizeof(command);
    command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
    command.transform[0] = 1.0;
    command.transform[4] = 1.0;
    command.clip_right = kWidth;
    command.clip_bottom = kHeight;
    command.source_width = 2;
    command.source_height = 1;
    command.sampler = VOODKA_SPRITE_FILTER_NEAREST;
    command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
    command.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
    command.depth_policy = VOODKA_SPRITE_DEPTH_TEST_WRITE;
    command.tint_linear_rgba[0] = 65535;
    command.tint_linear_rgba[1] = 65535;
    command.tint_linear_rgba[2] = 65535;
    command.tint_linear_rgba[3] = 65535;

    Surface occlusionSurface(0);
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &occlusionSurface.frame, occlusionSurface.worker.get(),
                   &projection) == 2,
               "camera sprite frame",
               "the camera-space scene frame was not selected"))
        return false;

    const std::vector<uint8_t> geometryTexture = solidTexture(5);
    VoodkaRenderMaterial geometryMaterial{};
    geometryMaterial.texture0 = geometryTexture.data();
    VoodkaRenderTriangle geometryTriangle{};
    geometryTriangle.flags = 1;
    VoodkaEnhancedCameraTriangleInputV2 geometryInput{};
    geometryInput.struct_size = sizeof(geometryInput);
    geometryInput.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
    geometryInput.vertex[0] = { -5.0, -5.0, 50.0, 0.0, 0.0, 0.0, 0.0};
    geometryInput.vertex[1] = {  5.0, -5.0, 50.0, 0.0, 0.0, 0.0, 0.0};
    geometryInput.vertex[2] = {  0.0,  5.0, 50.0, 0.0, 0.0, 0.0, 0.0};
    vk_enhanced_submit_camera_triangle_v2(
        occlusionSurface.worker.get(), &geometryTriangle, &geometryMaterial,
        &geometryInput);

    VoodkaEnhancedCameraSpriteQuadV1 quad{};
    quad.struct_size = sizeof(quad);
    quad.version = VK_ENHANCED_CAMERA_SPRITE_QUAD_VERSION_1;
    quad.vertex[0] = {-50.0, -40.0, 100.0, 0.0, 0.0};
    quad.vertex[1] = {100.0, -80.0, 200.0, 2.0, 0.0};
    quad.vertex[2] = {100.0,  80.0, 200.0, 2.0, 1.0};
    quad.vertex[3] = {-50.0,  40.0, 100.0, 0.0, 1.0};
    const uint32_t submitStatus =
        vk_submit_camera_sprite_quad_v1(&asset, &command, &quad);
    VoodkaEnhancedCameraSpriteQuadV1 malformedQuad = quad;
    malformedQuad.struct_size -= 1;
    const uint32_t malformedStatus =
        vk_submit_camera_sprite_quad_v1(&asset, &command, &malformedQuad);
    if (!check(submitStatus == VOODKA_SPRITE_STATUS_DRAWN &&
                   malformedStatus == VOODKA_SPRITE_STATUS_INVALID,
               "camera sprite validation",
               "valid projective quad or malformed ABI handling failed"))
        return false;

    vk_enhanced_end_frame(&occlusionSurface.frame,
                          occlusionSurface.worker.get());
    const uint32_t route = vk_enhanced_prepare_present_frame(
        occlusionSurface.pixels, kPitch, g_palette.data());
    VoodkaEnhancedRgbaFrameV1 occlusionFrame{};
    if (!check(route == VK_ENHANCED_PRESENTATION_GEOMETRY &&
                   vk_enhanced_take_rgba_frame(&occlusionFrame) != 0 &&
                   occlusionFrame.pixels &&
                   occlusionSurface.at(160, 100) == 5 &&
                   occlusionSurface.guardsIntact(),
               "camera sprite geometry depth",
               "geometry setup or enhanced composition failed"))
        return false;
    const size_t visible = 100u * occlusionFrame.row_stride + 168u * 4u;
    const size_t occluded = 100u * occlusionFrame.row_stride + 160u * 4u;
    if (!check(occlusionFrame.pixels[visible + 0] == 0 &&
                   occlusionFrame.pixels[visible + 1] == 255 &&
                   occlusionFrame.pixels[visible + 2] == 0 &&
                   occlusionFrame.pixels[occluded + 1] != 255 &&
                   occlusionFrame.pixels[occluded + 2] != 255,
               "camera sprite perspective and depth",
               "perspective UV interpolation or imported geometry depth ordering failed"))
        return false;

    const size_t referenceBytes = static_cast<size_t>(occlusionFrame.row_stride) *
                                  occlusionFrame.height;
    const std::vector<uint8_t> serialReference(
        occlusionFrame.pixels, occlusionFrame.pixels + referenceBytes);
    const Options threadedOptions{1, 1, VK_ENHANCED_FILTER_NEAREST, 4,
                                  false, false,
                                  VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedRendererOptions threadedConfig =
        rendererOptions(threadedOptions);
    if (!check(vk_enhanced_configure(&threadedConfig) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0,
               "projective sprite tile setup",
               "could not configure the multiworker sprite queue"))
        return false;
    Surface threadedSurface(0);
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &threadedSurface.frame, threadedSurface.worker.get(),
                   &projection) == 2,
               "projective sprite tile setup",
               "multiworker camera frame did not begin"))
        return false;
    vk_enhanced_submit_camera_triangle_v2(
        threadedSurface.worker.get(), &geometryTriangle, &geometryMaterial,
        &geometryInput);
    bool allProjectiveCommandsQueued = true;
    for (uint32_t i = 0; i < 8; ++i)
        allProjectiveCommandsQueued &=
            vk_submit_camera_sprite_quad_v1(&asset, &command, &quad) ==
            VOODKA_SPRITE_STATUS_DRAWN;
    if (!check(allProjectiveCommandsQueued,
               "projective sprite tile submission",
               "one or more projective commands were rejected"))
        return false;
    vk_enhanced_end_frame(&threadedSurface.frame, threadedSurface.worker.get());
    const uint32_t threadedRoute = vk_enhanced_prepare_present_frame(
        threadedSurface.pixels, kPitch, g_palette.data());
    VoodkaEnhancedRgbaFrameV1 threadedFrame{};
    if (!check(threadedRoute == VK_ENHANCED_PRESENTATION_GEOMETRY &&
                   vk_enhanced_take_rgba_frame(&threadedFrame) != 0 &&
                   threadedFrame.pixels &&
                   threadedSurface.guardsIntact() &&
                   threadedFrame.row_stride == occlusionFrame.row_stride &&
                   threadedFrame.height == occlusionFrame.height &&
                   std::memcmp(threadedFrame.pixels, serialReference.data(),
                               referenceBytes) == 0,
               "projective sprite serial/tile determinism",
               "stable tile replay differed from single-command serial composition"))
        return false;

    Surface clippedSurface(0);
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &clippedSurface.frame, clippedSurface.worker.get(),
                   &projection) == 2,
               "camera sprite frustum clipping",
               "could not begin the clipped camera frame"))
        return false;
    const std::array<uint8_t, 4> redPixel{255, 0, 0, 255};
    VoodkaSpriteAssetViewV1 redAsset = asset;
    redAsset.pixels = redPixel.data();
    redAsset.byte_length = redPixel.size();
    redAsset.content_identity = 0x43414d5245440001ull;
    redAsset.width = 1;
    redAsset.row_stride_bytes = 4;
    command.source_width = 1;
    command.depth_policy = VOODKA_SPRITE_DEPTH_DISABLED;
    command.coverage_mode = VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2;
    VoodkaEnhancedCameraSpriteQuadV1 clippedQuad{};
    clippedQuad.struct_size = sizeof(clippedQuad);
    clippedQuad.version = VK_ENHANCED_CAMERA_SPRITE_QUAD_VERSION_1;
    clippedQuad.vertex[0] = {-0.4, -0.4, 0.5, 0.0, 0.0};
    clippedQuad.vertex[1] = { 0.4, -0.4, 2.0, 1.0, 0.0};
    clippedQuad.vertex[2] = { 0.4,  0.4, 2.0, 1.0, 1.0};
    clippedQuad.vertex[3] = {-0.4,  0.4, 0.5, 0.0, 1.0};
    const uint32_t clippedSubmit =
        vk_submit_camera_sprite_quad_v1(&redAsset, &command, &clippedQuad);
    VoodkaEnhancedCameraSpriteQuadV1 behindNearPlane = clippedQuad;
    for (auto& vertex : behindNearPlane.vertex) vertex.camera_z = 0.5;
    const uint32_t rejectedSubmit =
        vk_submit_camera_sprite_quad_v1(&redAsset, &command, &behindNearPlane);
    if (!check(clippedSubmit == VOODKA_SPRITE_STATUS_DRAWN &&
                   rejectedSubmit == VOODKA_SPRITE_STATUS_CLIPPED,
               "camera sprite near-plane clipping",
               "straddling quad was not clipped or fully hidden quad was queued"))
        return false;
    vk_enhanced_end_frame(&clippedSurface.frame, clippedSurface.worker.get());
    const uint32_t clippedRoute = vk_enhanced_prepare_present_frame(
        clippedSurface.pixels, kPitch, g_palette.data());
    VoodkaEnhancedRgbaFrameV1 clippedFrame{};
    if (!check(clippedRoute == VK_ENHANCED_PRESENTATION_GEOMETRY &&
                   vk_enhanced_take_rgba_frame(&clippedFrame) != 0 &&
                   clippedFrame.pixels && clippedSurface.guardsIntact(),
               "camera sprite frustum clipping",
               "clipped sprite did not complete on the enhanced route"))
        return false;
    const size_t clippedCenter = 100u * clippedFrame.row_stride + 160u * 4u;
    return check(clippedFrame.pixels[clippedCenter + 0] == 255 &&
                     clippedFrame.pixels[clippedCenter + 1] == 0 &&
                     clippedFrame.pixels[clippedCenter + 2] == 0 &&
                     vk_enhanced_set_output_mode(
                         VK_ENHANCED_OUTPUT_INDEXED) != 0,
                 "camera sprite near-plane clipping",
                 "frustum-clipped sprite did not cover its center pixel");
}

bool testFloatingSceneTransformAndCameraInput() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               "floating scene transform", "renderer configuration failed") ||
        !check(vk_enhanced_set_scene_input_mode_v1(
                   VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0 &&
                   vk_enhanced_set_scene_transform_mode_v1(
                       VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING) != 0,
               "floating scene transform", "camera/floating mode was rejected"))
        return false;

    const std::array<int16_t, 6> positions{{100, 0, 10, 0, 100, 0}};
    const std::array<int16_t, 6> normals{{100, 0, 0, 0, 100, 0}};
    std::array<double, 6> cameraPositions{};
    std::array<double, 4> normalUv{};
    VoodkaEnhancedSceneTransformInputV1 transform{};
    transform.struct_size = sizeof(transform);
    transform.version = VK_ENHANCED_SCENE_TRANSFORM_VERSION_1;
    transform.scene_id = VK_RENDER_SCENE_P1;
    transform.vertex_count = 2;
    transform.source_stride_bytes = 3 * sizeof(int16_t);
    transform.flags = VK_ENHANCED_SCENE_TRANSFORM_FLAG_NORMAL_UV0;
    transform.source_positions = positions.data();
    transform.camera_positions = cameraPositions.data();
    transform.source_normals = normals.data();
    transform.normal_uv0 = normalUv.data();
    transform.object_angle[2] = 256;
    transform.translation_x = 0.25;
    transform.translation_y = 0.5;
    transform.translation_z = 0.125;
    transform.normal_uv_bias_u = 128.25;
    transform.normal_uv_bias_v = 108.5;
    if (!check(vk_enhanced_transform_scene_vertices_v1(&transform) != 0 &&
                   std::abs(cameraPositions[0] - 0.25) < 1.0e-10 &&
                   std::abs(cameraPositions[1] - 100.5) < 1.0e-10 &&
                   std::abs(cameraPositions[2] - 10.125) < 1.0e-10 &&
                   std::abs(cameraPositions[3] + 99.75) < 1.0e-10 &&
                   std::abs(cameraPositions[4] - 0.5) < 1.0e-10 &&
                   std::abs(normalUv[0] - 128.25) < 1.0e-10 &&
                   std::abs(normalUv[1] - 8.5) < 1.0e-10,
               "floating scene transform",
               "Euler pose, fractional translation, or normal UV precision changed"))
        return false;

    const std::array<int16_t, 3> p4Position{{0, 0, 3666}};
    std::array<double, 3> p4Camera{};
    VoodkaEnhancedSceneTransformInputV1 p4Transform{};
    p4Transform.struct_size = sizeof(p4Transform);
    p4Transform.version = VK_ENHANCED_SCENE_TRANSFORM_VERSION_1;
    p4Transform.scene_id = VK_RENDER_SCENE_P4;
    p4Transform.vertex_count = 1;
    p4Transform.source_stride_bytes = 3 * sizeof(int16_t);
    p4Transform.source_positions = p4Position.data();
    p4Transform.camera_positions = p4Camera.data();
    p4Transform.object_angle[0] = 328;
    constexpr double kPi = 3.14159265358979323846;
    const double p4Sine = std::sin(328.0 * 2.0 * kPi / 1024.0);
    const uint32_t eulerScenes[]{VK_RENDER_SCENE_P1, VK_RENDER_SCENE_P3,
                                 VK_RENDER_SCENE_P4, VK_RENDER_SCENE_P8};
    for (uint32_t sceneId : eulerScenes) {
        p4Transform.scene_id = sceneId;
        if (!check(vk_enhanced_transform_scene_vertices_v1(&p4Transform) != 0 &&
                       p4Camera[1] < 0.0 &&
                       std::abs(p4Camera[1] + p4Sine * 3666.0) < 1.0,
                   "scene Euler matrix compatibility",
                   "the floating matrix does not match the source ob6 sign"))
            return false;
    }

    VoodkaEnhancedSceneTransformInputV1 invalidTransform = transform;
    invalidTransform.normal_uv0 = nullptr;
    if (!check(vk_enhanced_transform_scene_vertices_v1(
                   &invalidTransform) == 0,
               "floating scene transform validation",
               "unpaired normal and UV output pointers were accepted"))
        return false;

    if (!check(vk_enhanced_set_scene_transform_mode_v1(
                   VK_ENHANCED_SCENE_TRANSFORM_MODE_LEGACY) != 0 &&
                   vk_enhanced_transform_scene_vertices_v1(&transform) == 0 &&
                   vk_enhanced_set_scene_transform_mode_v1(
                       VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING) != 0,
               "floating scene transform compatibility",
               "legacy transform selection did not preserve the old route"))
        return false;

    Surface surface(5);
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1,
        0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &surface.frame, surface.worker.get(), &projection) == 2,
               "double camera input", "camera-space frame was not selected"))
        return false;

    std::vector<uint8_t> texture(256u * 200u, 37);
    VoodkaRenderMaterial material{};
    material.texture0 = texture.data();
    VoodkaRenderTriangle exactTriangle{};
    exactTriangle.material_index = 0;
    exactTriangle.flags = 1;
    VoodkaEnhancedCameraTriangleInputV2 input{};
    input.struct_size = sizeof(input);
    input.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
    input.vertex[0] = {-100.25, -40.25, 100.5, 31.25, 42.75,
                       0.0, 0.0};
    input.vertex[1] = {-20.25, -40.25, 100.5, 31.25, 42.75,
                       0.0, 0.0};
    input.vertex[2] = {-80.25, 39.75, 100.5, 31.25, 42.75,
                       0.0, 0.0};
    vk_enhanced_submit_camera_triangle_v2(
        surface.worker.get(), &exactTriangle, &material, &input);
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());

    VoodkaEnhancedRendererStats stats{};
    const bool statsRead = vk_enhanced_get_last_stats(&stats) != 0;
    VoodkaEnhancedDepthStatsV1 cameraDepthStats{};
    const bool cameraDepthStatsRead =
        vk_enhanced_get_last_depth_stats_v1(&cameraDepthStats) != 0;
    const bool rendered = statsRead && stats.primitive_count == 1 &&
        stats.fallback == 0 && surface.at(90, 80) == 37 &&
        surface.at(10, 10) == 5 && surface.guardsIntact() &&
        cameraDepthStatsRead && cameraDepthStats.frame_id == stats.frame_id &&
        cameraDepthStats.zbuffer_configured == 1 &&
        cameraDepthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
        cameraDepthStats.prepared_depth_test_primitives == 1 &&
        cameraDepthStats.effective_depth_test_primitives == 1;
    if (!check(rendered, "double camera input depth policy",
               "camera-space projected geometry did not enable effective depth testing"))
        return false;

    std::vector<uint8_t> nearTexture(256u * 200u, 180);
    std::vector<uint8_t> farTexture(256u * 200u, 60);
    const double farDepth = 200.5;
    const double nearDepth = 100.5;
    const double farScale = farDepth / nearDepth;
    const auto makeCameraTriangle = [](double depth, double xyScale) {
        VoodkaEnhancedCameraTriangleInputV2 camera{};
        camera.struct_size = sizeof(camera);
        camera.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
        camera.vertex[0] = {-30.0 * xyScale, -30.0 * xyScale, depth,
                            31.25, 42.75, 0.0, 0.0};
        camera.vertex[1] = { 30.0 * xyScale, -30.0 * xyScale, depth,
                            31.25, 42.75, 0.0, 0.0};
        camera.vertex[2] = {  0.0 * xyScale,  30.0 * xyScale, depth,
                            31.25, 42.75, 0.0, 0.0};
        return camera;
    };
    const auto nearCameraTriangle = makeCameraTriangle(nearDepth, 1.0);
    const auto farCameraTriangle = makeCameraTriangle(farDepth, farScale);
    VoodkaRenderMaterial nearMaterial{};
    nearMaterial.texture0 = nearTexture.data();
    VoodkaRenderMaterial farMaterial{};
    farMaterial.texture0 = farTexture.data();
    VoodkaRenderTriangle depthTriangle{};
    depthTriangle.material_index = 0;
    depthTriangle.flags = 1;
    const auto renderCameraDepthOrder = [&](bool nearFirst, Surface& target) {
        if (vk_enhanced_begin_scene_input_frame_v1(
                &target.frame, target.worker.get(), &projection) != 2)
            return false;
        const auto submitNear = [&]() {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &depthTriangle, &nearMaterial,
                &nearCameraTriangle);
        };
        const auto submitFar = [&]() {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &depthTriangle, &farMaterial,
                &farCameraTriangle);
        };
        if (nearFirst) {
            submitNear();
            submitFar();
        } else {
            submitFar();
            submitNear();
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        VoodkaEnhancedRendererStats rendererStats{};
        const bool depthStatsRead =
            vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0;
        const bool rendererStatsRead =
            vk_enhanced_get_last_stats(&rendererStats) != 0;
        const bool valid = depthStatsRead && rendererStatsRead &&
            depthStats.frame_id == rendererStats.frame_id &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.prepared_depth_test_primitives == 2 &&
            depthStats.effective_depth_test_primitives == 2 &&
            rendererStats.fallback == 0 && target.guardsIntact();
        if (!valid) {
            std::fprintf(stderr,
                "[enhanced_renderer] camera-depth fixture nearFirst=%u depthRead=%u rendererRead=%u depthFrame=%llu rendererFrame=%llu status=%u prepared=%llu effective=%llu fallback=%llu primitives=%llu\n",
                nearFirst ? 1u : 0u, depthStatsRead ? 1u : 0u,
                rendererStatsRead ? 1u : 0u,
                static_cast<unsigned long long>(depthStats.frame_id),
                static_cast<unsigned long long>(rendererStats.frame_id),
                depthStats.status,
                static_cast<unsigned long long>(
                    depthStats.prepared_depth_test_primitives),
                static_cast<unsigned long long>(
                    depthStats.effective_depth_test_primitives),
                static_cast<unsigned long long>(rendererStats.fallback),
                static_cast<unsigned long long>(rendererStats.primitive_count));
        }
        return valid;
    };
    Surface nearThenFar(5), farThenNear(5);
    const bool nearThenFarRendered =
        renderCameraDepthOrder(true, nearThenFar);
    const bool farThenNearRendered =
        renderCameraDepthOrder(false, farThenNear);
    if (nearThenFar.at(160, 90) != 180 || farThenNear.at(160, 90) != 180)
        std::fprintf(stderr,
            "[enhanced_renderer] camera-depth fixture center indices nearThenFar=%u farThenNear=%u\n",
            nearThenFar.at(160, 90), farThenNear.at(160, 90));
    if (!check(nearThenFarRendered && farThenNearRendered &&
                   nearThenFar.at(160, 90) == 180 &&
                   farThenNear.at(160, 90) == 180,
               "camera-space depth ordering",
               "nearest projected surface depended on submission order"))
        return false;

    VoodkaEnhancedCameraTriangleInputV2 clippedDoubleInput{};
    clippedDoubleInput.struct_size = sizeof(clippedDoubleInput);
    clippedDoubleInput.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
    clippedDoubleInput.vertex[0] = {
        -0.125, -0.375, 0.5, 10.125, 20.875, 30.25, 40.625};
    clippedDoubleInput.vertex[1] = {
        30.125, -20.375, 100.5, 80.75, 30.125, 70.25, 10.5};
    clippedDoubleInput.vertex[2] = {
        0.25, 30.625, 100.5, 40.375, 90.875, 11.25, 100.75};
    Surface clippedDoubleSurface(5);
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &clippedDoubleSurface.frame,
                   clippedDoubleSurface.worker.get(), &projection) == 2,
               "double camera clipping",
               "fractional V2 clip fixture did not select camera input"))
        return false;
    vk_enhanced_submit_camera_triangle_v2(
        clippedDoubleSurface.worker.get(), &depthTriangle, &nearMaterial,
        &clippedDoubleInput);
    vk_enhanced_end_frame(&clippedDoubleSurface.frame,
                          clippedDoubleSurface.worker.get());
    VoodkaEnhancedRendererStats clippedDoubleStats{};
    VoodkaEnhancedDepthStatsV1 clippedDoubleDepthStats{};
    VoodkaEnhancedGeometryProfileV1 clippedDoubleGeometry{};
    const auto clippedDoublePixels = clippedDoubleSurface.logicalPixels();
    if (!check(vk_enhanced_get_last_stats(&clippedDoubleStats) != 0 &&
                   vk_enhanced_get_last_depth_stats_v1(
                       &clippedDoubleDepthStats) != 0 &&
                   vk_enhanced_get_last_geometry_profile_v1(
                       &clippedDoubleGeometry) != 0 &&
                   clippedDoubleStats.fallback == 0 &&
                   clippedDoubleDepthStats.status ==
                       VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
                   clippedDoubleDepthStats.effective_depth_test_primitives > 0 &&
                   clippedDoubleGeometry.clipped_triangles == 1 &&
                   clippedDoubleStats.covered_samples > 0 &&
                   std::any_of(clippedDoublePixels.begin(),
                               clippedDoublePixels.end(),
                               [](uint8_t value) { return value != 5; }) &&
                   clippedDoubleSurface.guardsIntact(),
               "double camera clipping",
               "fractional camera-space geometry failed near clipping or depth submission"))
        return false;

    const std::vector<uint8_t> zeroTexture(256u * 200u, 0);
    nearMaterial.texture1 = zeroTexture.data();
    farMaterial.texture1 = zeroTexture.data();
    const std::vector<uint8_t> worldNearTexture(256u * 256u, 180);
    const std::vector<uint8_t> worldFarTexture(256u * 256u, 60);
    VoodkaRenderMaterial worldNearMaterial{};
    worldNearMaterial.texture0 = worldNearTexture.data();
    VoodkaRenderMaterial worldFarMaterial{};
    worldFarMaterial.texture0 = worldFarTexture.data();
    const auto worldNearInput = simpleTriangle(5000);
    const auto worldFarInput = simpleTriangle(7000);
    const auto renderWorldDepthOrder = [&](bool nearFirst, bool includeFar,
                                           Surface& target,
                                           uint64_t* coveredSamples) {
        if (!check(vk_enhanced_begin_frame(
                       &target.frame, target.worker.get()) != 0,
                   "world depth convention", "world frame did not start"))
            return false;
        const auto submitNear = [&]() {
            vk_enhanced_submit_triangle(
                target.worker.get(), &depthTriangle, &worldNearMaterial,
                &worldNearInput);
        };
        const auto submitFar = [&]() {
            vk_enhanced_submit_triangle(
                target.worker.get(), &depthTriangle, &worldFarMaterial,
                &worldFarInput);
        };
        if (!includeFar) {
            submitNear();
        } else if (nearFirst) {
            submitNear();
            submitFar();
        } else {
            submitFar();
            submitNear();
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        VoodkaEnhancedRendererStats rendererStats{};
        const bool statsRead =
            vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0 &&
            vk_enhanced_get_last_stats(&rendererStats) != 0;
        const uint64_t expectedPrimitives = includeFar ? 2u : 1u;
        const bool valid = statsRead &&
            depthStats.frame_id == rendererStats.frame_id &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.prepared_depth_test_primitives == expectedPrimitives &&
            depthStats.effective_depth_test_primitives == expectedPrimitives &&
            rendererStats.primitive_count == expectedPrimitives &&
            rendererStats.fallback == 0 && target.guardsIntact();
        if (coveredSamples) *coveredSamples = rendererStats.covered_samples;
        if (!valid)
            std::fprintf(stderr,
                "[enhanced_renderer] world adapter depthStatus=%u prepared=%llu effective=%llu primitives=%llu fallback=%llu center=%u guards=%u\n",
                depthStats.status,
                static_cast<unsigned long long>(
                    depthStats.prepared_depth_test_primitives),
                static_cast<unsigned long long>(
                    depthStats.effective_depth_test_primitives),
                static_cast<unsigned long long>(rendererStats.primitive_count),
                static_cast<unsigned long long>(rendererStats.fallback),
                target.at(160, 100), target.guardsIntact() ? 1u : 0u);
        return check(
            valid,
            "world depth convention",
            "default world adapter did not keep the nearest surface");
    };
    Surface worldNearReference(5), worldNearThenFar(5), worldFarThenNear(5);
    uint64_t worldCoveredSamples = 0;
    if (!renderWorldDepthOrder(true, false, worldNearReference,
                               &worldCoveredSamples) ||
        !renderWorldDepthOrder(true, true, worldNearThenFar, nullptr) ||
        !renderWorldDepthOrder(false, true, worldFarThenNear, nullptr) ||
        !check(worldNearThenFar.logicalPixels() ==
                   worldNearReference.logicalPixels() &&
                   worldFarThenNear.logicalPixels() ==
                   worldNearReference.logicalPixels(),
               "world depth convention",
               "world visibility depended on painter submission direction"))
        return false;

    struct CameraDepthAdapterCase {
        uint32_t sceneId;
        double depthScale;
        double depthOffset;
        const char* name;
    };
    constexpr CameraDepthAdapterCase depthAdapters[]{
        {VK_RENDER_SCENE_P1, -1.0, 3600.0, "P1"},
        {VK_RENDER_SCENE_P3, -1.0, 6200.0, "P3"},
        {VK_RENDER_SCENE_P4, 1.0, 7600.0, "P4"},
        {VK_RENDER_SCENE_P8, -1.0, 7600.0, "P8"},
    };
    const auto makeAdaptedCameraTriangle = [](
        const VoodkaEnhancedTriangleInput& source, double viewDepth,
        const CameraDepthAdapterCase& adapter) {
        VoodkaEnhancedCameraTriangleInputV2 camera{};
        camera.struct_size = sizeof(camera);
        camera.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
        for (size_t i = 0; i < 3; ++i) {
            const VoodkaEnhancedVertexInput& vertex = source.vertex[i];
            camera.vertex[i] = {
                static_cast<double>(vertex.camera_x),
                static_cast<double>(vertex.camera_y),
                (viewDepth - adapter.depthOffset) / adapter.depthScale,
                static_cast<double>(vertex.uv_8_8 & 0xffffu) / 256.0,
                static_cast<double>(vertex.uv_8_8 >> 16) / 256.0,
                0.0, 0.0};
        }
        return camera;
    };
    const auto renderAdaptedDepthOrder = [&](
        const CameraDepthAdapterCase& adapter, bool nearFirst,
        bool includeFar, Surface& target, uint64_t* coveredSamples) {
        const VoodkaEnhancedCameraProjectionV1 sceneProjection{
            sizeof(VoodkaEnhancedCameraProjectionV1),
            VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
            adapter.sceneId, 0,
            185.0, 185.0, 160.0, 100.0,
            adapter.depthScale, adapter.depthOffset, 1.0, 262144.0};
        if (!check(vk_enhanced_begin_scene_input_frame_v1(
                       &target.frame, target.worker.get(),
                       &sceneProjection) == 2,
                   "common view-depth convention",
                   "camera scene did not select the shared depth path"))
            return false;
        const auto nearCamera = makeAdaptedCameraTriangle(
            worldNearInput, 5000.0, adapter);
        const auto farCamera = makeAdaptedCameraTriangle(
            worldFarInput, 7000.0, adapter);
        const auto submitNear = [&]() {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &depthTriangle, &nearMaterial,
                &nearCamera);
        };
        const auto submitFar = [&]() {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &depthTriangle, &farMaterial,
                &farCamera);
        };
        if (!includeFar) {
            submitNear();
        } else if (nearFirst) {
            submitNear();
            submitFar();
        } else {
            submitFar();
            submitNear();
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        VoodkaEnhancedRendererStats rendererStats{};
        const uint64_t expectedPrimitives = includeFar ? 2u : 1u;
        const bool rendered =
            vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0 &&
            vk_enhanced_get_last_stats(&rendererStats) != 0 &&
            depthStats.frame_id == rendererStats.frame_id &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.prepared_depth_test_primitives == expectedPrimitives &&
            depthStats.effective_depth_test_primitives == expectedPrimitives &&
            rendererStats.primitive_count == expectedPrimitives &&
            rendererStats.fallback == 0 && target.guardsIntact();
        if (coveredSamples) *coveredSamples = rendererStats.covered_samples;
        if (!rendered)
            std::fprintf(stderr,
                "[enhanced_renderer] view-depth adapter %s depthStatus=%u prepared=%llu effective=%llu fallback=%llu primitives=%llu\n",
                adapter.name, depthStats.status,
                static_cast<unsigned long long>(
                    depthStats.prepared_depth_test_primitives),
                static_cast<unsigned long long>(
                    depthStats.effective_depth_test_primitives),
                static_cast<unsigned long long>(rendererStats.fallback),
                static_cast<unsigned long long>(rendererStats.primitive_count));
        return check(rendered,
                     "common view-depth convention",
                     "scene depth adapter did not prepare the expected primitives");
    };
    for (const CameraDepthAdapterCase& adapter : depthAdapters) {
        Surface reference(5), nearFirst(5), farFirst(5);
        uint64_t adaptedCoveredSamples = 0;
        if (!renderAdaptedDepthOrder(adapter, true, false, reference,
                                     &adaptedCoveredSamples) ||
            !renderAdaptedDepthOrder(adapter, true, true, nearFirst, nullptr) ||
            !renderAdaptedDepthOrder(adapter, false, true, farFirst, nullptr) ||
            !check(nearFirst.logicalPixels() == reference.logicalPixels() &&
                       farFirst.logicalPixels() == reference.logicalPixels() &&
                       adaptedCoveredSamples == worldCoveredSamples,
                   "common view-depth convention",
                   "scene depth sign/offset changed visibility, projection, or coverage"))
            return false;
    }

    const CameraDepthAdapterCase& p4Adapter = depthAdapters[2];
    const VoodkaEnhancedCameraProjectionV1 p4Projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        p4Adapter.sceneId, 0,
        185.0, 185.0, 160.0, 100.0,
        p4Adapter.depthScale, p4Adapter.depthOffset, 1.0, 262144.0};
    const auto p4Coplanar = makeAdaptedCameraTriangle(
        worldNearInput, 3000.0, p4Adapter);
    VoodkaRenderMaterial p4MaterialA = worldNearMaterial;
    VoodkaRenderMaterial p4MaterialB = worldNearMaterial;
    p4MaterialA.color_offset = 13;
    p4MaterialB.color_offset = 41;
    const auto renderP4MaterialTie = [&](bool submitBFirst, bool includeSecond,
                                         const VoodkaRenderMaterial& first,
                                         const VoodkaRenderMaterial& second,
                                         Surface& target) {
        if (vk_enhanced_begin_scene_input_frame_v1(
                &target.frame, target.worker.get(), &p4Projection) != 2)
            return false;
        const auto submit = [&](const VoodkaRenderMaterial& material) {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &depthTriangle, &material, &p4Coplanar);
        };
        if (!submitBFirst) {
            submit(first);
            if (includeSecond) submit(second);
        } else {
            submit(second);
            if (includeSecond) submit(first);
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        VoodkaEnhancedRendererStats rendererStats{};
        const uint64_t minimumPrimitives = includeSecond ? 2u : 1u;
        const bool valid = vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0 &&
            vk_enhanced_get_last_stats(&rendererStats) != 0 &&
            depthStats.frame_id == rendererStats.frame_id &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.effective_depth_test_primitives >= minimumPrimitives &&
            rendererStats.primitive_count >= minimumPrimitives &&
            rendererStats.fallback == 0 && target.guardsIntact();
        if (!valid)
            std::fprintf(stderr,
                "[enhanced_renderer] P4 material tie stats second=%u depthStatus=%u effective=%llu fallback=%llu primitives=%llu guards=%u\n",
                includeSecond ? 1u : 0u, depthStats.status,
                static_cast<unsigned long long>(
                    depthStats.effective_depth_test_primitives),
                static_cast<unsigned long long>(rendererStats.fallback),
                static_cast<unsigned long long>(rendererStats.primitive_count),
                target.guardsIntact() ? 1u : 0u);
        return valid;
    };
    Surface p4MaterialAOnly(5), p4MaterialBOnly(5),
        p4MaterialAB(5), p4MaterialBA(5);
    if (!check(renderP4MaterialTie(false, false, p4MaterialA, p4MaterialB,
                                   p4MaterialAOnly) &&
                   renderP4MaterialTie(false, false, p4MaterialB, p4MaterialA,
                                       p4MaterialBOnly) &&
                   renderP4MaterialTie(false, true, p4MaterialA, p4MaterialB,
                                       p4MaterialAB) &&
                   renderP4MaterialTie(true, true, p4MaterialA, p4MaterialB,
                                       p4MaterialBA),
               "P4 material tie setup",
               "palette-offset coplanar camera faces failed to render"))
        return false;
    if (!check(p4MaterialAOnly.at(160, 100) !=
                   p4MaterialBOnly.at(160, 100),
               "P4 palette-offset material fixture",
               "the P4 material offsets did not produce different indexed texels") ||
        !check(p4MaterialAB.logicalPixels() ==
                   p4MaterialAOnly.logicalPixels() &&
                   p4MaterialBA.logicalPixels() ==
                   p4MaterialBOnly.logicalPixels(),
               "P4 palette-offset tie",
               "equal-depth material overlay did not preserve its first face"))
        return false;

    Surface fallbackSurface(5);
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &fallbackSurface.frame, fallbackSurface.worker.get(),
                   &projection) == 2,
               "camera-space exact fallback",
               "camera-space fallback frame was not selected"))
        return false;
    VoodkaRenderTriangle firstFallbackTriangle = depthTriangle;
    firstFallbackTriangle.attr0[0] = 111;
    VoodkaRenderTriangle secondFallbackTriangle = depthTriangle;
    secondFallbackTriangle.attr0[0] = 222;
    VoodkaEnhancedCameraTriangleInputV2 invalidCameraTriangle =
        nearCameraTriangle;
    invalidCameraTriangle.vertex[0].camera_x =
        std::numeric_limits<double>::quiet_NaN();
    g_projectedFallbackOrder.clear();
    vk_enhanced_submit_camera_triangle_v2(
        fallbackSurface.worker.get(), &firstFallbackTriangle, &nearMaterial,
        &nearCameraTriangle);
    vk_enhanced_submit_camera_triangle_v2(
        fallbackSurface.worker.get(), &secondFallbackTriangle, &nearMaterial,
        &invalidCameraTriangle);
    vk_enhanced_end_frame(&fallbackSurface.frame,
                          fallbackSurface.worker.get());
    VoodkaEnhancedRendererStats fallbackRendererStats{};
    VoodkaEnhancedDepthStatsV1 fallbackDepthStats{};
    if (!check(vk_enhanced_get_last_stats(&fallbackRendererStats) != 0 &&
                   vk_enhanced_get_last_depth_stats_v1(&fallbackDepthStats) != 0 &&
                   fallbackRendererStats.fallback == 1 &&
                   fallbackDepthStats.status ==
                       VK_ENHANCED_DEPTH_STATUS_FALLBACK &&
                   fallbackDepthStats.effective_depth_test_primitives == 0 &&
                   g_projectedFallbackOrder ==
                       std::vector<uint32_t>{111, 222},
               "camera-space exact fallback",
               "invalid camera input did not replay the exact painter list in order"))
        return false;

    const bool restored =
        vk_enhanced_set_scene_input_mode_v1(
            VK_ENHANCED_SCENE_INPUT_MODE_PROJECTED) != 0 &&
        vk_enhanced_set_scene_transform_mode_v1(
            VK_ENHANCED_SCENE_TRANSFORM_MODE_LEGACY) != 0;
    return check(restored,
                 "double camera input",
                 "double camera/UV triangle did not clip, project, and rasterize cleanly");
}

bool testDepthProjectionNumericLimits() {
    RendererStatsScope statsScope;
    using namespace voodka::engine::render;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1,
        VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0,
               "depth numeric limits", "renderer configuration failed"))
        return false;

    const voodka::engine::render::ProjectionParameters projection =
        voodka::demo::reference::makeVoodkaCameraProfileProjection(
            VK_RENDER_WIDTH, VK_RENDER_HEIGHT, 185.0, 185.0, 160.0, 100.0,
            1.0, 262144.0);
    const auto referenceDistance = [&](const ClipVertex& vertex,
                                       unsigned plane) {
        switch (plane) {
        case 0: return vertex.depth - projection.nearDepth;
        case 1: return projection.farDepth - vertex.depth;
        case 2: return projection.centerX * vertex.depth +
                       projection.focalX * vertex.x;
        case 3: return (VK_RENDER_WIDTH - projection.centerX) *
                           vertex.depth - projection.focalX * vertex.x;
        case 4: return projection.centerY * vertex.depth +
                       projection.focalY * vertex.y;
        case 5: return (VK_RENDER_HEIGHT - projection.centerY) *
                           vertex.depth - projection.focalY * vertex.y;
        default: return std::numeric_limits<double>::quiet_NaN();
        }
    };
    const auto referenceInterpolate = [](const ClipVertex& a,
                                         const ClipVertex& b, double t) {
        const auto lerp = [t](double av, double bv) {
            return av + (bv - av) * t;
        };
        return ClipVertex{
            lerp(a.x, b.x), lerp(a.y, b.y), lerp(a.depth, b.depth),
            lerp(a.u, b.u), lerp(a.v, b.v),
            lerp(a.u1, b.u1), lerp(a.v1, b.v1)};
    };
    const auto close = [](double actual, double expected, double tolerance) {
        return std::abs(actual - expected) <= tolerance *
            std::max(1.0, std::abs(expected));
    };
    const auto sameAttributes = [&](const ClipVertex& actual,
                                    const ClipVertex& expected) {
        return close(actual.x, expected.x, 2.0e-11) &&
               close(actual.y, expected.y, 2.0e-11) &&
               close(actual.depth, expected.depth, 2.0e-11) &&
               close(actual.u, expected.u, 2.0e-11) &&
               close(actual.v, expected.v, 2.0e-11) &&
               close(actual.u1, expected.u1, 2.0e-11) &&
               close(actual.v1, expected.v1, 2.0e-11);
    };
    const auto verifyExtremeClip = [&](unsigned plane,
                                       const double depths[3],
                                       const char* name) {
        ClipVertex input[3]{};
        for (size_t i = 0; i < std::size(input); ++i) {
            input[i] = {
                -0.125 + static_cast<double>(i) * 0.375,
                0.25 - static_cast<double>(i) * 0.625,
                depths[i],
                11.125 + static_cast<double>(i) * 127.375,
                3.75 + static_cast<double>(i) * 41.625,
                251.5 - static_cast<double>(i) * 61.875,
                9.25 + static_cast<double>(i) * 93.125};
        }
        ClipVertex clipped[kClipVertexCapacity]{};
        size_t clippedCount = 0;
        if (!check(clipPolygonAgainstPlane(
                       input, std::size(input), clipped, clippedCount, plane,
                       projection) && clippedCount == 4,
                   name, "extreme-depth edge did not produce a clipped quad"))
            return false;

        double distances[3]{};
        for (size_t i = 0; i < std::size(input); ++i)
            distances[i] = referenceDistance(input[i], plane);
        ClipVertex expected[2]{};
        size_t expectedCount = 0;
        size_t previous = std::size(input) - 1;
        for (size_t current = 0; current < std::size(input); ++current) {
            if ((distances[previous] >= 0.0) !=
                (distances[current] >= 0.0)) {
                const double t = distances[previous] /
                    (distances[previous] - distances[current]);
                expected[expectedCount++] = referenceInterpolate(
                    input[previous], input[current], t);
            }
            previous = current;
        }
        if (!check(expectedCount == 2, name,
                   "double reference did not find two plane crossings"))
            return false;
        for (size_t i = 0; i < expectedCount; ++i) {
            if (!check(std::any_of(
                           clipped, clipped + clippedCount,
                           [&](const ClipVertex& candidate) {
                               return sameAttributes(candidate, expected[i]);
                           }),
                       name,
                       "extreme or near-parallel crossing diverged from double reference"))
                return false;
        }
        return true;
    };

    const double nearParallelDepths[]{
        1.0 - 1.0e-10, 1.0 + 1.0e-10, 1.0 + 1.0e-9};
    const double farExtremeDepths[]{
        262144.0 + 0.125, 262144.0 - 0.25, 262144.0 - 1.0};
    if (!verifyExtremeClip(0, nearParallelDepths,
                           "near-plane parallel-edge stability") ||
        !verifyExtremeClip(1, farExtremeDepths,
                           "far-plane extreme-depth stability"))
        return false;

    struct DepthAdapter {
        uint32_t sceneId;
        double scale;
        double offset;
        const char* name;
    };
    constexpr DepthAdapter adapters[]{
        {VK_RENDER_SCENE_P1, -1.0, 3600.0, "P1"},
        {VK_RENDER_SCENE_P3, -1.0, 6200.0, "P3"},
        {VK_RENDER_SCENE_P4, 1.0, 7600.0, "P4"},
        {VK_RENDER_SCENE_P8, -1.0, 7600.0, "P8"},
    };
    constexpr double nearDepth = 1.01;
    constexpr double farDepth = 262143.0;
    constexpr double screenX[]{160.2, 160.9, 160.2};
    constexpr double screenY[]{100.2, 100.2, 100.9};
    const auto texel0 = solidTexture(180);
    const auto texel1 = solidTexture(0);
    VoodkaRenderMaterial material{};
    material.texture0 = texel0.data();
    material.texture1 = texel1.data();
    VoodkaRenderTriangle triangle{};
    triangle.material_index = 0;
    triangle.flags = 1;
    std::vector<uint8_t> commonReference;

    const auto renderAtDepth = [&](const DepthAdapter& adapter, double depth,
                                   Surface& target,
                                   VoodkaEnhancedRendererStats& rendererStats) {
        VoodkaEnhancedCameraProjectionV1 cameraProjection{
            sizeof(VoodkaEnhancedCameraProjectionV1),
            VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
            adapter.sceneId, 0,
            185.0, 185.0, 160.0, 100.0,
            adapter.scale, adapter.offset, 1.0, 262144.0};
        VoodkaEnhancedCameraTriangleInputV2 input{};
        input.struct_size = sizeof(input);
        input.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
        for (size_t i = 0; i < 3; ++i) {
            input.vertex[i] = {
                (screenX[i] - 160.0) * depth / 185.0,
                (screenY[i] - 100.0) * depth / 185.0,
                (depth - adapter.offset) / adapter.scale,
                17.125 + static_cast<double>(i) * 0.375,
                31.25 + static_cast<double>(i) * 0.625,
                71.75 - static_cast<double>(i) * 0.25,
                19.125 + static_cast<double>(i) * 1.125};
        }
        if (vk_enhanced_begin_scene_input_frame_v1(
                &target.frame, target.worker.get(), &cameraProjection) != 2)
            return false;
        vk_enhanced_submit_camera_triangle_v2(
            target.worker.get(), &triangle, &material, &input);
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        const auto pixels = target.logicalPixels();
        return vk_enhanced_get_last_stats(&rendererStats) != 0 &&
            vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0 &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.effective_depth_test_primitives > 0 &&
            rendererStats.primitive_count > 0 &&
            rendererStats.covered_samples == 1 &&
            rendererStats.shaded_samples == 1 && rendererStats.fallback == 0 &&
            target.at(160, 100) == 180 &&
            std::count(pixels.begin(), pixels.end(), uint8_t{180}) == 1 &&
            std::count(pixels.begin(), pixels.end(), uint8_t{5}) + 1 ==
                pixels.size() && target.guardsIntact();
    };

    for (const DepthAdapter& adapter : adapters) {
        const double nearSourceZ = (nearDepth - adapter.offset) / adapter.scale;
        const double farSourceZ = (farDepth - adapter.offset) / adapter.scale;
        const bool sourceSignsMatch = adapter.scale < 0.0
            ? nearSourceZ > 0.0 && farSourceZ < 0.0
            : nearSourceZ < 0.0 && farSourceZ > 0.0;
        Surface nearSurface(5), farSurface(5);
        VoodkaEnhancedRendererStats nearStats{}, farStats{};
        if (!check(sourceSignsMatch,
                   "scene depth source sign",
                   "adapter no longer spans its source-coordinate depth signs") ||
            !check(renderAtDepth(adapter, nearDepth, nearSurface, nearStats) &&
                       renderAtDepth(adapter, farDepth, farSurface, farStats),
                   "depth numeric limits",
                   "small triangle failed at a near/far depth extreme") ||
            !check(nearSurface.logicalPixels() == farSurface.logicalPixels() &&
                       nearStats.covered_samples == farStats.covered_samples,
                   "depth numeric limits",
                   "view-depth scaling or camera sign changed projected coverage"))
            return false;
        if (commonReference.empty())
            commonReference = nearSurface.logicalPixels();
        else if (!check(commonReference == nearSurface.logicalPixels(),
                        "scene depth adapter parity",
                        "P1/P3/P4/P8 source depth signs changed the projected result"))
            return false;
        std::printf(
            "[enhanced_renderer] %s near/far sourceZ=%+.8f/%+.8f samples=%llu/%llu\n",
            adapter.name, nearSourceZ, farSourceZ,
            static_cast<unsigned long long>(nearStats.covered_samples),
            static_cast<unsigned long long>(farStats.covered_samples));
    }

    const bool restored = vk_enhanced_set_scene_input_mode_v1(
        VK_ENHANCED_SCENE_INPUT_MODE_PROJECTED) != 0;
    return check(restored,
                 "depth numeric limits",
                 "camera input mode was not restored after depth range probes");
}

bool testDepthReorderedSceneMaterials() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1,
        VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0,
               "depth material ordering", "renderer configuration failed"))
        return false;

    struct DepthAdapter {
        uint32_t sceneId;
        double scale;
        double offset;
        const char* name;
    };
    constexpr DepthAdapter p3Adapter{VK_RENDER_SCENE_P3, -1.0, 6200.0,
                                     "P3"};
    constexpr DepthAdapter p4Adapter{VK_RENDER_SCENE_P4, 1.0, 7600.0,
                                     "P4"};
    constexpr DepthAdapter p8Adapter{VK_RENDER_SCENE_P8, -1.0, 7600.0,
                                     "P8"};
    constexpr double screenX[]{60.25, 260.125, 160.5};
    constexpr double screenY[]{60.375, 60.25, 160.625};
    using UvQuad = std::array<double, 4>;
    const std::array<UvQuad, 3> nearUv{{
        UvQuad{10.125, 20.75, 41.75, 8.125},
        UvQuad{70.875, 25.375, 8.625, 78.5},
        UvQuad{33.5, 91.25, 122.125, 111.875},
    }};
    const auto makeInput = [&](const DepthAdapter& adapter, double depth,
                               const std::array<UvQuad, 3>& uv) {
        VoodkaEnhancedCameraTriangleInputV2 input{};
        input.struct_size = sizeof(input);
        input.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
        for (size_t i = 0; i < 3; ++i) {
            input.vertex[i] = {
                (screenX[i] - 160.0) * depth / 185.0,
                (screenY[i] - 100.0) * depth / 185.0,
                (depth - adapter.offset) / adapter.scale,
                uv[i][0], uv[i][1], uv[i][2], uv[i][3]};
        }
        return input;
    };
    const auto makeProfile = [&](const DepthAdapter& adapter) {
        return VoodkaEnhancedCameraProjectionV1{
            sizeof(VoodkaEnhancedCameraProjectionV1),
            VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
            adapter.sceneId, 0,
            185.0, 185.0, 160.0, 100.0,
            adapter.scale, adapter.offset, 1.0, 262144.0};
    };
    VoodkaRenderTriangle triangle{};
    triangle.material_index = 0;
    triangle.flags = 1;

    const auto renderOrdered = [&](const DepthAdapter& adapter,
                                   const VoodkaEnhancedCameraTriangleInputV2& firstInput,
                                   const VoodkaRenderMaterial& firstMaterial,
                                   const VoodkaEnhancedCameraTriangleInputV2* secondInput,
                                   const VoodkaRenderMaterial* secondMaterial,
                                   bool secondFirst, Surface& target) {
        const VoodkaEnhancedCameraProjectionV1 profile =
            makeProfile(adapter);
        if (vk_enhanced_begin_scene_input_frame_v1(
                &target.frame, target.worker.get(), &profile) != 2)
            return false;
        const auto submit = [&](
            const VoodkaEnhancedCameraTriangleInputV2& input,
            const VoodkaRenderMaterial& material) {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &triangle, &material, &input);
        };
        if (secondInput && secondMaterial && secondFirst) {
            submit(*secondInput, *secondMaterial);
            submit(firstInput, firstMaterial);
        } else {
            submit(firstInput, firstMaterial);
            if (secondInput && secondMaterial)
                submit(*secondInput, *secondMaterial);
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        VoodkaEnhancedRendererStats rendererStats{};
        const uint64_t minimumPrimitives =
            secondInput && secondMaterial ? 2u : 1u;
        return vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0 &&
            vk_enhanced_get_last_stats(&rendererStats) != 0 &&
            depthStats.frame_id == rendererStats.frame_id &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.effective_depth_test_primitives >= minimumPrimitives &&
            rendererStats.primitive_count >= minimumPrimitives &&
            rendererStats.fallback == 0 && target.guardsIntact();
    };

    std::vector<uint8_t> p3Map(256u * 152u);
    std::vector<uint8_t> p3LightMap(256u * 200u);
    std::vector<uint8_t> p3FarMap(256u * 152u, 0);
    std::vector<uint8_t> p3FarLightMap(256u * 200u, 0);
    for (uint32_t y = 0; y < 152; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            p3Map[static_cast<size_t>(y) * 256u + x] =
                static_cast<uint8_t>((x * 13u + y * 7u + 19u) & 255u);
    for (uint32_t y = 0; y < 200; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            p3LightMap[static_cast<size_t>(y) * 256u + x] =
                static_cast<uint8_t>((x * 5u + y * 17u + 71u) & 255u);
    VoodkaRenderMaterial p3NearMaterial{};
    p3NearMaterial.texture0 = p3Map.data();
    p3NearMaterial.texture1 = p3LightMap.data();
    VoodkaRenderMaterial p3FarMaterial{};
    p3FarMaterial.texture0 = p3FarMap.data();
    p3FarMaterial.texture1 = p3FarLightMap.data();
    const auto p3Near = makeInput(p3Adapter, 5000.0, nearUv);
    const auto p3Far = makeInput(p3Adapter, 7000.0, nearUv);

    const auto expectedP3AtCenter = [&](
        const VoodkaEnhancedCameraTriangleInputV2& input) {
        double px[3]{};
        double py[3]{};
        for (size_t i = 0; i < 3; ++i) {
            const auto& vertex = input.vertex[i];
            const double viewDepth =
                vertex.camera_z * p3Adapter.scale + p3Adapter.offset;
            px[i] = std::llround((160.0 + 185.0 * vertex.camera_x /
                                  viewDepth) * 256.0) / 256.0;
            py[i] = std::llround((100.0 + 185.0 * vertex.camera_y /
                                  viewDepth) * 256.0) / 256.0;
        }
        const double sampleX = 160.5;
        const double sampleY = 100.5;
        const double denominator =
            (py[1] - py[2]) * (px[0] - px[2]) +
            (px[2] - px[1]) * (py[0] - py[2]);
        const double weight0 =
            ((py[1] - py[2]) * (sampleX - px[2]) +
             (px[2] - px[1]) * (sampleY - py[2])) / denominator;
        const double weight1 =
            ((py[2] - py[0]) * (sampleX - px[2]) +
             (px[0] - px[2]) * (sampleY - py[2])) / denominator;
        const double weight2 = 1.0 - weight0 - weight1;
        const double u0 = weight0 * input.vertex[0].uv0_u +
                          weight1 * input.vertex[1].uv0_u +
                          weight2 * input.vertex[2].uv0_u;
        const double v0 = weight0 * input.vertex[0].uv0_v +
                          weight1 * input.vertex[1].uv0_v +
                          weight2 * input.vertex[2].uv0_v;
        const double u1 = weight0 * input.vertex[0].uv1_u +
                          weight1 * input.vertex[1].uv1_u +
                          weight2 * input.vertex[2].uv1_u;
        const double v1 = weight0 * input.vertex[0].uv1_v +
                          weight1 * input.vertex[1].uv1_v +
                          weight2 * input.vertex[2].uv1_v;
        const uint32_t x0 = static_cast<uint32_t>(std::floor(u0)) & 255u;
        const uint32_t y0 = static_cast<uint32_t>(std::floor(v0)) % 152u;
        const uint32_t x1 = static_cast<uint32_t>(std::floor(u1)) & 255u;
        const uint32_t y1 = static_cast<uint32_t>(std::floor(v1)) % 200u;
        return static_cast<uint8_t>(
            static_cast<uint32_t>(p3Map[static_cast<size_t>(y0) * 256u + x0]) +
            static_cast<uint32_t>(p3LightMap[
                static_cast<size_t>(y1) * 256u + x1]));
    };

    Surface p3NearOnly(5), p3FarOnly(5), p3NearFar(5), p3FarNear(5);
    if (!check(renderOrdered(p3Adapter, p3Near, p3NearMaterial,
                             nullptr, nullptr, false, p3NearOnly) &&
                   renderOrdered(p3Adapter, p3Far, p3FarMaterial,
                                 nullptr, nullptr, false, p3FarOnly) &&
                   renderOrdered(p3Adapter, p3Near, p3NearMaterial,
                                 &p3Far, &p3FarMaterial, false, p3NearFar) &&
                   renderOrdered(p3Adapter, p3Near, p3NearMaterial,
                                 &p3Far, &p3FarMaterial, true, p3FarNear),
               "P3 dual-map depth ordering",
               "P3 camera material or depth-order frame failed") ||
        !check(p3NearOnly.at(160, 100) == expectedP3AtCenter(p3Near) &&
                   p3NearOnly.at(160, 100) != p3FarOnly.at(160, 100) &&
                   p3NearFar.logicalPixels() == p3NearOnly.logicalPixels() &&
                   p3FarNear.logicalPixels() == p3NearOnly.logicalPixels(),
               "P3 dual-map depth ordering",
               "dual-map nearest surface differed from the double UV reference"))
        return false;

    auto uv0Variant = nearUv;
    auto uv1Variant = nearUv;
    for (UvQuad& uv : uv0Variant) {
        uv[0] += 19.25;
        uv[1] += 7.5;
    }
    for (UvQuad& uv : uv1Variant) {
        uv[2] += 23.125;
        uv[3] += 11.75;
    }
    const auto p3Uv0Variant = makeInput(p3Adapter, 5000.0, uv0Variant);
    const auto p3Uv1Variant = makeInput(p3Adapter, 5000.0, uv1Variant);
    Surface p3Uv0Surface(5), p3Uv1Surface(5);
    if (!check(renderOrdered(p3Adapter, p3Uv0Variant, p3NearMaterial,
                             nullptr, nullptr, false, p3Uv0Surface) &&
                   renderOrdered(p3Adapter, p3Uv1Variant, p3NearMaterial,
                                 nullptr, nullptr, false, p3Uv1Surface),
               "P3 dual-map UV lanes", "UV-lane variants failed to render") ||
        !check(p3Uv0Surface.at(160, 100) ==
                   expectedP3AtCenter(p3Uv0Variant) &&
                   p3Uv1Surface.at(160, 100) ==
                   expectedP3AtCenter(p3Uv1Variant) &&
                   p3Uv0Surface.at(160, 100) != p3NearOnly.at(160, 100) &&
                   p3Uv1Surface.at(160, 100) != p3NearOnly.at(160, 100),
               "P3 dual-map UV lanes",
               "either UV lane was ignored or failed the independent texel oracle"))
        return false;

    const auto offsetTexture = solidTexture(90);
    for (const DepthAdapter& adapter : {p4Adapter, p8Adapter}) {
        VoodkaRenderMaterial nearMaterial{};
        VoodkaRenderMaterial farMaterial{};
        nearMaterial.texture0 = offsetTexture.data();
        farMaterial.texture0 = offsetTexture.data();
        nearMaterial.color_offset = 13;
        farMaterial.color_offset = 41;
        const auto nearInput = makeInput(adapter, 5000.0, nearUv);
        const auto farInput = makeInput(adapter, 7000.0, nearUv);
        Surface nearOnly(5), farOnly(5), nearFar(5), farNear(5);
        if (!check(renderOrdered(adapter, nearInput, nearMaterial,
                                 nullptr, nullptr, false, nearOnly) &&
                       renderOrdered(adapter, farInput, farMaterial,
                                     nullptr, nullptr, false, farOnly) &&
                       renderOrdered(adapter, nearInput, nearMaterial,
                                     &farInput, &farMaterial, false, nearFar) &&
                       renderOrdered(adapter, nearInput, nearMaterial,
                                     &farInput, &farMaterial, true, farNear),
                   "palette-offset depth ordering",
                   "scene material or depth-order frame failed") ||
            !check(nearOnly.at(160, 100) == 103 &&
                       farOnly.at(160, 100) == 131 &&
                       nearFar.logicalPixels() == nearOnly.logicalPixels() &&
                       farNear.logicalPixels() == nearOnly.logicalPixels(),
                   "palette-offset depth ordering",
                   "scene palette offsets changed or far material won depth"))
            return false;
        std::printf("[enhanced_renderer] %s palette offsets 13/41 preserve near material under both submission orders\n",
                    adapter.name);
    }

    const bool restored = vk_enhanced_set_scene_input_mode_v1(
        VK_ENHANCED_SCENE_INPUT_MODE_PROJECTED) != 0;
    return check(restored,
                 "depth material ordering",
                 "camera input mode was not restored after material tests");
}

bool testRenderStatistics() {
    setGrayPalette();
    const auto texture = solidTexture(110);
    const TriangleJob job{simpleTriangle(5550, 10.5, 10.5), texture.data()};
    Surface nearestSurface(0);
    Surface bilinearSurface(0);
    VoodkaEnhancedRendererStats nearest{};
    VoodkaEnhancedRendererStats bilinear{};

    vk_enhanced_set_stats_enabled(1);
    const bool nearestRendered = render(
        {job}, {}, {1, 0, VK_ENHANCED_FILTER_NEAREST, 1}, nearestSurface);
    const bool nearestAvailable = vk_enhanced_get_last_stats(&nearest) != 0;
    const bool bilinearRendered = render(
        {job}, {}, {1, 0, VK_ENHANCED_FILTER_BILINEAR, 1}, bilinearSurface);
    const bool bilinearAvailable = vk_enhanced_get_last_stats(&bilinear) != 0;
    vk_enhanced_set_stats_enabled(0);

    if (!check(nearestRendered && bilinearRendered && nearestAvailable &&
               bilinearAvailable, "render statistics",
               "instrumented frame did not publish a completed record"))
        return false;
    if (!check(nearest.frame_id != 0 && nearest.worker_count == 1 &&
               nearest.primitive_count == 1 && nearest.tile_count > 0 &&
               nearest.fallback == 0, "render statistics",
               "frame metadata is incomplete or reports an unexpected fallback"))
        return false;
    if (!check(nearest.covered_samples > 0 &&
               nearest.covered_samples == nearest.shaded_samples &&
               nearest.nearest_samples == nearest.shaded_samples &&
               nearest.bilinear_samples == 0 &&
               nearest.indexed_texel_reads == nearest.nearest_samples,
               "nearest statistics", "coverage or nearest-fetch counts disagree"))
        return false;
    return check(bilinear.covered_samples > 0 &&
                 bilinear.covered_samples == bilinear.shaded_samples &&
                 bilinear.nearest_samples == 0 &&
                 bilinear.bilinear_samples == bilinear.shaded_samples &&
                 bilinear.indexed_texel_reads == bilinear.bilinear_samples * 4,
                 "bilinear statistics", "coverage or bilinear-fetch counts disagree");
}

bool testCoverageAA() {
    setGrayPalette();
    const auto texture = solidTexture(220);
    const TriangleJob job{
        makeTriangle({91, 43, 5550, 0, 0},
                     {263, 85, 5550, 0, 0},
                     {109, 173, 5550, 0, 0}), texture.data()};
    const Options serialOptions{1, 0, VK_ENHANCED_FILTER_NEAREST, 1, false,
                                false,
                                VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};
    const Options parallelOptions{1, 0, VK_ENHANCED_FILTER_NEAREST, 4, false,
                                  false,
                                  VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};
    Surface baseline(0), serial(0), parallel(0);
    if (!check(render({job}, {}, serialOptions, baseline),
               "coverage4 baseline", "none-mode reference failed"))
        return false;

    vk_enhanced_set_stats_enabled(1);
    const bool serialRendered = render(
        {job}, {}, serialOptions, serial, true, VK_ENHANCED_AA_COVERAGE4);
    VoodkaEnhancedAAStatsV1 stats{};
    const bool statsAvailable = vk_enhanced_get_last_aa_stats_v1(&stats) != 0;
    VoodkaEnhancedTimingStatsV1 timingStats{};
    const bool timingAvailable =
        vk_enhanced_get_last_timing_stats_v1(&timingStats) != 0;
    VoodkaEnhancedGeometryProfileV1 geometryProfile{};
    const bool geometryProfileAvailable =
        vk_enhanced_get_last_geometry_profile_v1(&geometryProfile) != 0;
    const bool parallelRendered = render(
        {job}, {}, parallelOptions, parallel, true,
        VK_ENHANCED_AA_COVERAGE4);
    vk_enhanced_set_stats_enabled(0);
    if (!check(serialRendered && parallelRendered && statsAvailable &&
                   timingAvailable && geometryProfileAvailable,
               "coverage4 rendering", "serial/parallel coverage frame failed"))
        return false;
    if (!check(timingStats.struct_size == sizeof(timingStats) &&
                   timingStats.version == 1 &&
                   timingStats.frame_id == stats.frame_id &&
                   timingStats.setup_wall_ns > 0 &&
                   timingStats.raster_wall_ns > 0 &&
                   timingStats.material_shading_worker_ns > 0 &&
                   timingStats.resolve_wall_ns > 0,
               "coverage4 stage timing",
               "versioned setup/raster/shading/resolve timing was incomplete"))
        return false;
    if (!check(geometryProfile.struct_size == sizeof(geometryProfile) &&
                   geometryProfile.version ==
                       VK_ENHANCED_GEOMETRY_PROFILE_VERSION_1 &&
                   geometryProfile.frame_id == stats.frame_id &&
                   geometryProfile.input_triangles == 1 &&
                   geometryProfile.input_vertex_references == 3 &&
                   geometryProfile.prepared_triangles == 1 &&
                   geometryProfile.tile_references > 0 &&
                   geometryProfile.clip_projection_wall_ns > 0 &&
                   geometryProfile.triangle_setup_wall_ns > 0 &&
                   geometryProfile.binning_wall_ns > 0 &&
                   geometryProfile.raster_non_sampling_worker_ns > 0 &&
                   geometryProfile.sampling_worker_ns > 0,
               "geometry profile",
               "versioned counters or geometry stage timings were incomplete"))
        return false;
    if (!check(serial.logicalPixels() == parallel.logicalPixels() &&
                   serial.logicalPixels() != baseline.logicalPixels(),
               "coverage4 worker parity",
               "worker count changed the AA image or AA did not affect edges"))
        return false;
    if (!check(stats.struct_size == sizeof(stats) &&
                   stats.version == VK_ENHANCED_AA_STATS_VERSION_1 &&
                   stats.requested_mode == VK_ENHANCED_AA_COVERAGE4 &&
                   stats.active_mode == VK_ENHANCED_AA_COVERAGE4 &&
                   stats.coverage_tests >= stats.covered_samples &&
                   stats.covered_samples > 0 && stats.covered_pixels > 0 &&
                   stats.shaded_samples > 0 && stats.shaded_pixels > 0 &&
                   stats.resolved_edge_pixels > 0 &&
                   stats.allocation_high_water > 0 && stats.fallback == 0,
               "coverage4 frame statistics",
               "sample counts, resolve coverage, allocation, or mode metadata are invalid"))
        return false;

    for (const uint32_t colorSpace : {
             VK_ENHANCED_COLOR_SPACE_COMPATIBILITY,
             VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT}) {
        Options spaceOptions = serialOptions;
        spaceOptions.colorSpace = colorSpace;
        Options spaceParallelOptions = parallelOptions;
        spaceParallelOptions.colorSpace = colorSpace;
        Surface spaceSerial(0), spaceParallel(0);
        if (!check(render({job}, {}, spaceOptions, spaceSerial, true,
                          VK_ENHANCED_AA_COVERAGE4) &&
                       render({job}, {}, spaceParallelOptions, spaceParallel,
                              true, VK_ENHANCED_AA_COVERAGE4) &&
                       spaceSerial.logicalPixels() ==
                           spaceParallel.logicalPixels(),
                   "coverage4 palette resolve",
                   "selected working color space changed across workers"))
            return false;
    }

    if (!check(vk_enhanced_set_output_mode(
                   VK_ENHANCED_OUTPUT_ORDERED_DITHER) != 0,
               "coverage4 ordered dither", "could not select dither output"))
        return false;
    Surface ditherSerial(0), ditherParallel(0);
    if (!check(render({job}, {}, serialOptions, ditherSerial, true,
                    VK_ENHANCED_AA_COVERAGE4) &&
                   render({job}, {}, parallelOptions, ditherParallel, true,
                          VK_ENHANCED_AA_COVERAGE4) &&
                   ditherSerial.logicalPixels() ==
                       ditherParallel.logicalPixels(),
               "coverage4 ordered dither",
               "resolve/dither output changed across worker counts"))
        return false;

    // Coverage resolve must average truecolor working samples before the
    // sRGB transfer, while keeping a valid indexed compatibility framebuffer.
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0,
               "coverage4 RGBA", "could not select truecolor output"))
        return false;
    Surface rgbaSurface(0);
    const bool rgbaRendered = render(
        {job}, {}, serialOptions, rgbaSurface, true,
        VK_ENHANCED_AA_COVERAGE4);
    VoodkaEnhancedRgbaFrameV1 rgba{};
    const bool rgbaAvailable = vk_enhanced_take_rgba_frame(&rgba) != 0;
    bool foundFractionalEdge = false;
    if (rgbaAvailable && rgba.pixels) {
        for (uint32_t y = 0; y < kHeight && !foundFractionalEdge; ++y)
            for (uint32_t x = 0; x < kWidth; ++x) {
                const size_t i = static_cast<size_t>(y) * rgba.row_stride + x * 4u;
                if (rgba.pixels[i] > 0 && rgba.pixels[i] < 255 &&
                    rgba.pixels[i] == rgba.pixels[i + 1] &&
                    rgba.pixels[i + 1] == rgba.pixels[i + 2] &&
                    rgba.pixels[i + 3] == 255) {
                    foundFractionalEdge = true;
                    break;
                }
            }
    }
    if (!check(rgbaRendered && rgbaAvailable && foundFractionalEdge,
               "coverage4 RGBA resolve",
               "working-space samples were not resolved to a fractional sRGB edge"))
        return false;

    constexpr uint32_t adaptiveBudget = 262144;
    Options adaptiveSerialOptions = serialOptions;
    Options adaptiveParallelOptions = parallelOptions;
    Surface adaptiveSerial(11), adaptiveRepeat(11), adaptiveParallel(11);
    vk_enhanced_set_stats_enabled(1);
    const bool adaptiveRendered = render(
        {job}, {}, adaptiveSerialOptions, adaptiveSerial, true,
        VK_ENHANCED_AA_ADAPTIVE, adaptiveBudget);
    VoodkaEnhancedAAStatsV1 adaptiveAAStats{};
    VoodkaEnhancedRefinementStatsV1 adaptiveStats{};
    const bool adaptiveStatsAvailable =
        vk_enhanced_get_last_aa_stats_v1(&adaptiveAAStats) != 0 &&
        vk_enhanced_get_last_refinement_stats_v1(&adaptiveStats) != 0;
    const bool adaptiveRepeatRendered = render(
        {job}, {}, adaptiveSerialOptions, adaptiveRepeat, true,
        VK_ENHANCED_AA_ADAPTIVE, adaptiveBudget);
    const bool adaptiveParallelRendered = render(
        {job}, {}, adaptiveParallelOptions, adaptiveParallel, true,
        VK_ENHANCED_AA_ADAPTIVE, adaptiveBudget);
    vk_enhanced_set_stats_enabled(0);
    if (!check(adaptiveRendered && adaptiveRepeatRendered &&
                   adaptiveParallelRendered && adaptiveStatsAvailable,
               "adaptive refinement", "serial/parallel adaptive frame failed"))
        return false;
    if (!check(adaptiveAAStats.active_mode == VK_ENHANCED_AA_ADAPTIVE &&
                   adaptiveAAStats.fallback == 0 &&
                   adaptiveAAStats.refinement_granted <= adaptiveBudget &&
                   adaptiveAAStats.refinement_granted > 0 &&
                   adaptiveStats.struct_size == sizeof(adaptiveStats) &&
                   adaptiveStats.version == 1 &&
                   adaptiveStats.work_budget == adaptiveBudget &&
                   adaptiveStats.granted_work ==
                       adaptiveAAStats.refinement_granted &&
                   adaptiveStats.requested_work >= adaptiveStats.granted_work &&
                   adaptiveStats.selected_pixels > 0,
               "adaptive refinement budget",
               "adaptive work or frame metadata exceeded its declared budget"))
        return false;
    if (!check(adaptiveSerial.logicalPixels() ==
                       adaptiveRepeat.logicalPixels() &&
                   adaptiveSerial.logicalPixels() ==
                       adaptiveParallel.logicalPixels() &&
                   adaptiveSerial.at(319, 199) == 11 &&
                   adaptiveSerial.at(0, 0) == 11,
               "adaptive refinement determinism",
               "worker count, repeat, or nonzero background changed output"))
        return false;

    Surface budgetLimited(0);
    vk_enhanced_set_stats_enabled(1);
    const bool budgetLimitedRendered = render(
        {job}, {}, serialOptions, budgetLimited, true,
        VK_ENHANCED_AA_ADAPTIVE, 256);
    VoodkaEnhancedRefinementStatsV1 limitedStats{};
    const bool limitedStatsAvailable =
        vk_enhanced_get_last_refinement_stats_v1(&limitedStats) != 0;
    vk_enhanced_set_stats_enabled(0);
    if (!check(budgetLimitedRendered && limitedStatsAvailable &&
                   limitedStats.work_budget == 256 &&
                   limitedStats.granted_work == 256 &&
                   limitedStats.selected_pixels == 1 &&
                   limitedStats.requested_work > limitedStats.granted_work &&
                   limitedStats.budget_saturated == 1,
               "adaptive budget saturation",
               "small budget did not stop at one complete refinement pixel"))
        return false;

    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
               "coverage4 fallback", "could not restore indexed output"))
        return false;
    vk_enhanced_set_stats_enabled(1);
    vk_enhanced_test_fail_next_aa_allocation();
    Surface fallbackSurface(0);
    const bool fallbackRendered = render(
        {job}, {}, serialOptions, fallbackSurface, true,
        VK_ENHANCED_AA_COVERAGE4);
    VoodkaEnhancedAAStatsV1 fallbackStats{};
    const bool fallbackStatsAvailable =
        vk_enhanced_get_last_aa_stats_v1(&fallbackStats) != 0;
    vk_enhanced_set_stats_enabled(0);
    if (!check(fallbackRendered && fallbackStatsAvailable &&
                   fallbackStats.requested_mode == VK_ENHANCED_AA_COVERAGE4 &&
                   fallbackStats.active_mode == VK_ENHANCED_AA_NONE &&
                   fallbackStats.fallback == 1 &&
                   fallbackStats.fallback_reason ==
                       VK_ENHANCED_AA_FALLBACK_ALLOCATION &&
                   fallbackSurface.logicalPixels() == baseline.logicalPixels(),
               "coverage4 allocation fallback",
               "AA allocation failure did not produce one complete none-mode frame"))
        return false;

    const VoodkaEnhancedRendererOptions adaptiveConfigOptions =
        rendererOptions(serialOptions);
    const VoodkaEnhancedAAConfigV1 invalidAdaptiveConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_ADAPTIVE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        63, 0};
    if (!check(vk_enhanced_configure(&adaptiveConfigOptions) != 0 &&
                   vk_enhanced_configure_aa_v1(&invalidAdaptiveConfig) == 0,
               "adaptive config validation",
               "adaptive mode accepted a budget below one pixel's sample cost"))
        return false;

    VoodkaEnhancedAAConfigV1 invalidConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_COVERAGE4, 0, 0, 1};
    if (!check(vk_enhanced_configure_aa_v1(&invalidConfig) == 0,
               "coverage4 config validation",
               "nonzero reserved field was accepted"))
        return false;
    const VoodkaEnhancedAAConfigV1 resetAA{
        sizeof(VoodkaEnhancedAAConfigV1),
        VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    return check(vk_enhanced_configure_aa_v1(&resetAA) != 0,
                 "coverage4 config reset", "could not restore none mode");
}

bool testP4SceneSubmitProfile() {
    vk_enhanced_set_stats_enabled(1);
    vk_enhanced_profile_stage_v1(
        VK_ENHANCED_PROFILE_STAGE_P4_SCENE_SUBMIT, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    vk_enhanced_profile_stage_v1(
        VK_ENHANCED_PROFILE_STAGE_P4_SCENE_SUBMIT, 0);
    const uint64_t elapsed =
        vk_enhanced_take_p4_scene_submit_wall_ns_v1();
    const uint64_t drained =
        vk_enhanced_take_p4_scene_submit_wall_ns_v1();
    vk_enhanced_set_stats_enabled(0);
    return check(elapsed >= 1000000ull && drained == 0,
                 "P4 scene submission profile",
                 "opt-in timing was missing or was not consumed once");
}

bool testTileBinMemoryPreflightFallback() {
    constexpr size_t kMemoryBudgetBytes = 23u * 1024u * 1024u;
    constexpr uint32_t kTriangleCount = 600;
    if (!check(vk_enhanced_test_set_frame_memory_budget(kMemoryBudgetBytes) != 0,
               "tile-bin memory preflight", "test memory budget rejected"))
        return false;

    Options options{VK_ENHANCED_MAX_SCALE, 1,
                    VK_ENHANCED_FILTER_NEAREST, 1};
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               "tile-bin memory preflight", "high-resolution setup failed"))
        return false;

    Surface surface(7);
    if (!check(vk_enhanced_begin_frame(&surface.frame, surface.worker.get()) != 0,
               "tile-bin memory preflight", "bounded frame buffers were rejected"))
        return false;

    const std::vector<uint8_t> texture = solidTexture(42);
    const VoodkaEnhancedTriangleInput input = makeTriangle(
        {-1000, -1000, static_cast<int>(kDepthOffset) + 1000, 0.0, 0.0},
        {2000, -1000, static_cast<int>(kDepthOffset) + 1000, 1.0, 0.0},
        {500, 3000, static_cast<int>(kDepthOffset) + 1000, 0.5, 1.0});
    VoodkaRenderTriangle exactTriangle{};
    exactTriangle.flags = 1;
    VoodkaRenderMaterial material{};
    material.texture0 = texture.data();
    for (uint32_t i = 0; i < kTriangleCount; ++i)
        vk_enhanced_submit_triangle(surface.worker.get(), &exactTriangle,
                                    &material, &input);

    std::vector<uint8_t> expected(static_cast<size_t>(kWidth) * kHeight, 7);
    g_exactFallbackCalls = 0;
    g_exactFallbackTarget = {surface.pixels, kWidth, kHeight, kPitch};
    {
        RendererStatsScope statsScope;
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());
        for (uint32_t i = 0; i < kTriangleCount; ++i) {
            const size_t pixel = i;
            expected[pixel] = static_cast<uint8_t>((i * 37u + 11u) & 0xffu);
        }
    }
    g_exactFallbackTarget = {};

    VoodkaEnhancedRendererStats stats{};
    const bool readStats = vk_enhanced_get_last_stats(&stats) != 0;
    const bool exactFramePreserved = surface.logicalPixels() == expected;
    const bool guardsIntact = surface.guardsIntact();
    const bool completeExactReplay = g_exactFallbackCalls ==
                                     static_cast<int>(kTriangleCount);
    g_exactFallbackCalls = 0;
    const bool budgetReset = vk_enhanced_test_set_frame_memory_budget(0) != 0;
    const bool outputReset = vk_enhanced_set_output_mode(
        VK_ENHANCED_OUTPUT_INDEXED) != 0;

    if (!check(readStats && stats.fallback == 1 &&
                   stats.primitive_count == kTriangleCount * 2u &&
                   stats.tile_count == 4000,
               "tile-bin memory preflight",
               "fully prepared over-budget bins were committed"))
        return false;
    if (!check(exactFramePreserved && completeExactReplay,
               "tile-bin memory preflight",
               "failure did not leave one complete exact indexed frame"))
        return false;
    if (!check(guardsIntact && budgetReset && outputReset,
               "tile-bin memory preflight",
               "fallback crossed frame guards or failed to restore test settings"))
        return false;
    std::puts("[enhanced_renderer] frame scratch and tile-bin memory are preflighted before enhanced output commit; over-budget bins replay a complete exact indexed frame");
    return true;
}

bool testInternalResolutionAndPoint() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const auto texture = solidTexture(180);
    const TriangleJob edgeJob{
        makeTriangle({100, 100, 5550, 0, 0},
                     {110, 100, 5550, 0, 0},
                     {100, 110, 5550, 0, 0}), texture.data()};
    auto drawScale = [&](uint32_t scale, std::vector<uint8_t>& pixels) {
        Surface surface(0);
        const bool ok = render({edgeJob}, {}, {scale, 0,
                                                VK_ENHANCED_FILTER_NEAREST, 1}, surface);
        VoodkaEnhancedRendererStats stats{};
        const uint32_t expectedTiles =
            static_cast<uint32_t>(tileGridCount(scale, 16u));
        if (!check(ok && vk_enhanced_get_last_stats(&stats) != 0 &&
                   stats.tile_count == expectedTiles,
                   "scale-aware tile policy",
                   "tile grid did not follow the measured 16x16/32x32 policy"))
            return false;
        pixels = surface.logicalPixels();
        return true;
    };
    std::vector<uint8_t> scale1, scale2, scale4;
    if (!check(drawScale(1, scale1) && drawScale(2, scale2) &&
               drawScale(4, scale4), "internal resolution",
               "one of the configured scales failed"))
        return false;
    if (!check(scale1.size() == 320u * 200u && scale2.size() == scale1.size() &&
               scale4.size() == scale1.size(), "internal resolution",
               "resolve changed the logical framebuffer dimensions"))
        return false;
    const bool edgeChanged = scale1 != scale2 && scale2 != scale4;
    if (!check(edgeChanged, "internal resolution",
               "supersampling scales produced identical edge coverage"))
        return false;

    Surface smallParallelSurface(0);
    VoodkaEnhancedRendererStats smallParallelStats{};
    if (!check(render({edgeJob}, {},
                      {VK_ENHANCED_MAX_SCALE, 0,
                       VK_ENHANCED_FILTER_NEAREST, 4},
                      smallParallelSurface) &&
               vk_enhanced_get_last_stats(&smallParallelStats) != 0 &&
               smallParallelStats.tile_count ==
                   tileGridCount(VK_ENHANCED_MAX_SCALE, 16u) &&
               smallParallelSurface.logicalPixels() == scale4,
               "small-frame tile policy",
               "a frame below the parallel threshold changed tile size or pixels"))
        return false;

    Surface pointSurface(0);
    const std::vector<PointJob> points{
        {{0, 0, 2590}, {160, 100}, 64},
        {{0, 0, -2000}, {160, 100}, 64}, // behind the near plane
        {{200000, 0, 2590}, {400, 100}, 64}, // outside the right plane
    };
    if (!check(render({}, points,
                      {1, 1, VK_ENHANCED_FILTER_NEAREST, 1}, pointSurface),
               "point path",
               "point render touched a framebuffer guard"))
        return false;
    VoodkaEnhancedDepthStatsV1 pointDepthStats{};
    if (!check(pointSurface.at(160, 100) == 64 &&
                   vk_enhanced_get_last_depth_stats_v1(&pointDepthStats) != 0 &&
                   pointDepthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
                   pointDepthStats.prepared_depth_test_primitives == 1 &&
                   pointDepthStats.effective_depth_test_primitives == 1,
               "point depth policy",
               "camera-space point was not projected through active depth testing"))
        return false;

    const auto verifyPointTriangleOrder = [&](const PointJob& point,
                                              const TriangleJob& triangle,
                                              bool pointFirst,
                                              uint8_t expected,
                                              const char* name) {
        const VoodkaEnhancedRendererOptions depthConfig{
            VK_ENHANCED_RENDERER_TILED, 1, 1,
            VK_ENHANCED_FILTER_NEAREST, 1,
            VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
        const VoodkaEnhancedAAConfigV1 noAA{
            sizeof(VoodkaEnhancedAAConfigV1),
            VK_ENHANCED_AA_CONFIG_VERSION_1, VK_ENHANCED_AA_NONE,
            VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
                VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
            0, 0};
        Surface target(0);
        if (!check(vk_enhanced_configure_aa_v1(&noAA) != 0 &&
                       vk_enhanced_configure(&depthConfig) != 0 &&
                       vk_enhanced_begin_frame(
                           &target.frame, target.worker.get()) != 0,
                   name, "mixed point/triangle frame did not start"))
            return false;
        VoodkaRenderTriangle exactTriangle{};
        exactTriangle.flags = 1;
        VoodkaRenderMaterial triangleMaterial{};
        triangleMaterial.texture0 = triangle.texture;
        const auto submitPoint = [&]() {
            vk_enhanced_submit_point(
                target.worker.get(), point.camera, point.screen, point.color);
        };
        const auto submitTriangle = [&]() {
            vk_enhanced_submit_triangle(
                target.worker.get(), &exactTriangle, &triangleMaterial,
                &triangle.input);
        };
        if (pointFirst) {
            submitPoint();
            submitTriangle();
        } else {
            submitTriangle();
            submitPoint();
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        VoodkaEnhancedRendererStats rendererStats{};
        const bool depthStatsRead =
            vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0;
        const bool rendererStatsRead =
            vk_enhanced_get_last_stats(&rendererStats) != 0;
        const bool valid = target.at(160, 100) == expected &&
            target.guardsIntact() && depthStatsRead && rendererStatsRead &&
            depthStats.frame_id == rendererStats.frame_id &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.prepared_depth_test_primitives == 2 &&
            depthStats.effective_depth_test_primitives == 2 &&
            rendererStats.primitive_count == 2 && rendererStats.fallback == 0;
        if (!valid)
            std::fprintf(stderr,
                "[enhanced_renderer] mixed depth fixture %s pointFirst=%u pixel=%u expected=%u depthStatus=%u prepared=%llu effective=%llu primitiveCount=%llu fallback=%llu\n",
                name, pointFirst ? 1u : 0u, target.at(160, 100), expected,
                depthStats.status,
                static_cast<unsigned long long>(
                    depthStats.prepared_depth_test_primitives),
                static_cast<unsigned long long>(
                    depthStats.effective_depth_test_primitives),
                static_cast<unsigned long long>(rendererStats.primitive_count),
                static_cast<unsigned long long>(rendererStats.fallback));
        return check(valid, name,
                     "point and triangle did not share order-independent depth");
    };
    const std::vector<uint8_t> farTriangleTexture = solidTexture(60);
    const std::vector<uint8_t> nearTriangleTexture = solidTexture(180);
    const TriangleJob farTriangle{
        simpleTriangle(7550), farTriangleTexture.data()};
    const TriangleJob nearTriangle{
        simpleTriangle(5550), nearTriangleTexture.data()};
    const PointJob nearPoint{{0, 0, 2590}, {160, 100}, 64};
    const PointJob farPoint{{0, 0, 4590}, {160, 100}, 64};
    Surface nearTriangleReference(0);
    if (!check(render({nearTriangle}, {},
                      {1, 1, VK_ENHANCED_FILTER_NEAREST, 1},
                      nearTriangleReference),
               "point/triangle depth reference",
               "isolated near triangle did not render"))
        return false;
    if (!verifyPointTriangleOrder(nearPoint, farTriangle, true, 64,
                                  "near point over far triangle") ||
        !verifyPointTriangleOrder(farPoint, nearTriangle, false,
                                  nearTriangleReference.at(160, 100),
                                  "near triangle over far point"))
        return false;

    const PointJob coplanarPoint{{0, 0, 2590}, {160, 100}, 64};
    const TriangleJob coplanarTriangle{
        simpleTriangle(5550), nearTriangleTexture.data()};
    Surface coplanarTriangleReference(0);
    if (!check(render({coplanarTriangle}, {},
                      {1, 1, VK_ENHANCED_FILTER_NEAREST, 1},
                      coplanarTriangleReference),
               "point/triangle equal-depth reference",
               "coplanar triangle reference did not render") ||
        !verifyPointTriangleOrder(coplanarPoint, coplanarTriangle, true, 64,
                                  "first coplanar point keeps depth tie") ||
        !verifyPointTriangleOrder(
            coplanarPoint, coplanarTriangle, false,
            coplanarTriangleReference.at(160, 100),
            "first coplanar triangle keeps depth tie"))
        return false;
    return true;
}

bool testPreparedTriangleSetupTileParity() {
    RendererStatsScope statsScope;
    if (!check(vk_enhanced_test_verify_triangle_edge_bounds() != 0,
               "triangle edge numeric bounds",
               "safe boundary edge arithmetic or unsafe coordinate rejection failed"))
        return false;
    struct TileSizeReset {
        ~TileSizeReset() { vk_enhanced_set_tile_size_for_benchmark(0); }
    } tileSizeReset;
    struct CoarseRejectReset {
        ~CoarseRejectReset() {
            vk_enhanced_set_coarse_tile_rejection_for_benchmark(0);
        }
    } coarseRejectReset;
    struct TileWorkProfileReset {
        ~TileWorkProfileReset() {
            vk_enhanced_set_tile_work_profile_for_benchmark(0);
        }
    } tileWorkProfileReset;
    setGrayPalette();
    const auto firstTexture = solidTexture(93);
    const auto secondTexture = solidTexture(177);
    std::vector<TriangleJob> jobs;
    jobs.reserve(104);
    for (int row = 0; row < 6; ++row) {
        for (int column = 0; column < 8; ++column) {
            const int x = 4 + column * 39;
            const int y = 4 + row * 31;
            const int right = x + 18;
            const int bottom = y + 18;
            jobs.push_back({
                makeTriangle({x, y, 5550, 0, 0},
                             {x, bottom, 5550, 0, 255},
                             {right, bottom, 5550, 255, 255}),
                firstTexture.data()});
            jobs.push_back({
                makeTriangle({x, y, 5550, 0, 0},
                             {right, bottom, 5550, 255, 255},
                             {right, y, 5550, 255, 0}),
                secondTexture.data()});
            if (((row * 8 + column) % 12) == 0) {
                jobs.push_back({
                    makeTriangle({x, y, 5550, 0, 0},
                                 {x + 6, y + 6, 5550, 0, 0},
                                 {x + 12, y + 12, 5550, 0, 0}),
                    firstTexture.data()});
            }
        }
    }
    jobs.push_back({makeTriangle({2, 7, 5550, 0, 0},
                                 {318, 31, 5550, 255, 0},
                                 {115, 198, 5550, 128, 255}),
                    secondTexture.data()});

    const auto renderVariant = [&](uint32_t tileSize, uint32_t workers,
                                   uint32_t scale, uint32_t aaMode,
                                   bool coarseReject,
                                   std::vector<uint8_t>& pixels) {
        if (!vk_enhanced_set_tile_size_for_benchmark(tileSize) ||
            !vk_enhanced_set_coarse_tile_rejection_for_benchmark(
                coarseReject ? 1 : 0) ||
            !vk_enhanced_set_tile_work_profile_for_benchmark(1))
            return false;
        Surface surface(0);
        const Options options{scale, 0, VK_ENHANCED_FILTER_NEAREST, workers};
        const uint32_t refinementBudget =
            aaMode == VK_ENHANCED_AA_ADAPTIVE ? 1u << 20 : 0;
        if (!render(jobs, {}, options, surface, true, aaMode,
                    refinementBudget) || !surface.guardsIntact()) {
            std::printf("[enhanced_renderer] tile render failed tile=%u workers=%u scale=%u aa=%u coarse=%u\n",
                        tileSize, workers, scale, aaMode,
                        coarseReject ? 1u : 0u);
            return false;
        }
        VoodkaEnhancedRendererStats stats{};
        VoodkaEnhancedTileWorkProfileV1 tileProfile{};
        const uint32_t rasterScale =
            aaMode == VK_ENHANCED_AA_COVERAGE4 ||
                    aaMode == VK_ENHANCED_AA_ADAPTIVE
                ? 2u : scale;
        const uint32_t expectedTiles = static_cast<uint32_t>(
            tileGridCount(rasterScale, tileSize));
        const bool gotStats = vk_enhanced_get_last_stats(&stats) != 0;
        const bool gotTileProfile =
            vk_enhanced_get_last_tile_work_profile_v1(&tileProfile) != 0;
        if (!gotStats || !gotTileProfile ||
            tileProfile.frame_id != stats.frame_id ||
            tileProfile.tile_size != tileSize ||
            tileProfile.tile_count != expectedTiles ||
            tileProfile.empty_tile_count + tileProfile.occupied_tile_count !=
                tileProfile.tile_count ||
            tileProfile.tile_references != tileProfile.triangle_references ||
            tileProfile.edge_outside_references +
                    tileProfile.edge_intersecting_references +
                    tileProfile.edge_inside_references == 0 ||
            (coarseReject && tileProfile.coarse_rejected_references == 0)) {
            std::printf("[enhanced_renderer] tile profile failed stats=%u profile=%u frame=%llu/%llu tile=%u/%u count=%llu/%u empty=%llu occupied=%llu refs=%llu triangles=%llu edge=%llu/%llu/%llu rejected=%llu\n",
                        gotStats ? 1u : 0u, gotTileProfile ? 1u : 0u,
                        static_cast<unsigned long long>(tileProfile.frame_id),
                        static_cast<unsigned long long>(stats.frame_id),
                        tileProfile.tile_size, tileSize,
                        static_cast<unsigned long long>(tileProfile.tile_count),
                        expectedTiles,
                        static_cast<unsigned long long>(tileProfile.empty_tile_count),
                        static_cast<unsigned long long>(tileProfile.occupied_tile_count),
                        static_cast<unsigned long long>(tileProfile.tile_references),
                        static_cast<unsigned long long>(tileProfile.triangle_references),
                        static_cast<unsigned long long>(tileProfile.edge_outside_references),
                        static_cast<unsigned long long>(tileProfile.edge_intersecting_references),
                        static_cast<unsigned long long>(tileProfile.edge_inside_references),
                        static_cast<unsigned long long>(tileProfile.coarse_rejected_references));
            return false;
        }
        pixels = surface.logicalPixels();
        return true;
    };

    struct RenderCase {
        uint32_t scale;
        uint32_t aaMode;
    };
    constexpr RenderCase cases[] = {
        {1, VK_ENHANCED_AA_NONE},
        {2, VK_ENHANCED_AA_NONE},
        {4, VK_ENHANCED_AA_NONE},
        {1, VK_ENHANCED_AA_COVERAGE4},
        {1, VK_ENHANCED_AA_ADAPTIVE},
    };
    constexpr uint32_t tileSizes[] = {8, 16, 32};
    for (const RenderCase& testCase : cases) {
        std::vector<uint8_t> reference;
        if (!renderVariant(16, 1, testCase.scale, testCase.aaMode, false,
                           reference))
            return check(false, "prepared triangle setup parity",
                         "reference tile render failed");
        for (uint32_t tileSize : tileSizes) {
            for (uint32_t workers : {1u, 4u}) {
                std::vector<uint8_t> candidate;
                if (!renderVariant(tileSize, workers, testCase.scale,
                                   testCase.aaMode, false, candidate) ||
                    candidate != reference)
                    return check(false, "prepared triangle setup parity",
                                 "tile size or worker count changed indexed output");
            }
        }
        std::vector<uint8_t> coarseRejected;
        if (!renderVariant(16, 1, testCase.scale, testCase.aaMode, true,
                           coarseRejected) || coarseRejected != reference)
            return check(false, "coarse tile rejection parity",
                         "conservative edge rejection changed indexed output");
    }
    if (!vk_enhanced_set_tile_size_for_benchmark(0) ||
        !vk_enhanced_set_coarse_tile_rejection_for_benchmark(0) ||
        !vk_enhanced_set_tile_work_profile_for_benchmark(0))
        return check(false, "prepared triangle setup parity",
                     "could not restore renderer tile benchmark settings");
    std::puts("[enhanced_renderer] tile sizes 8/16/32 and conservative edge rejection preserve shared-edge, degenerate, tile-crossing, scale, AA, and worker output; tile profiles match each frame");
    return true;
}

bool testGeometryMathContracts() {
    using namespace voodka::engine::render;
    using namespace voodka::demo::reference;
    using voodka::enhanced::tiles::PrimitiveBounds;

    const ProjectionParameters referenceProjection =
        makeVoodkaReferenceProjection(VK_RENDER_WIDTH, VK_RENDER_HEIGHT);
    const double depth = kVoodkaNearDepth + 1000.0;
    ClipVertex inside{0.0, 0.0, depth, 0.5, 1.25, 2.5, 5.0};
    if (!check(clipOutcode(inside, referenceProjection) == 0,
               "geometry clip contract", "central point was outside the frustum"))
        return false;

    const auto coveredAt = [](const ScreenVertex vertices[3],
                              const TriangleRasterSetup& setup,
                              int64_t x, int64_t y) {
        for (size_t edge = 0; edge < 3; ++edge) {
            const int64_t value = preparedEdgeAtFixedPoint(
                vertices, setup, edge, x, y);
            if (value < 0 ||
                (value == 0 && (setup.topLeftMask & (1u << edge)) == 0))
                return false;
        }
        return true;
    };
    ScreenVertex classifierTriangle[3]{{0, 0}, {4096, 0}, {0, 4096}};
    const int64_t classifierArea = edgeFunction(
        classifierTriangle[0], classifierTriangle[1],
        classifierTriangle[2].x, classifierTriangle[2].y);
    TriangleRasterSetup classifierSetup{};
    initializeTriangleRasterSetup(classifierSetup, classifierTriangle,
                                  classifierArea, false, 1, 1);
    if (!check(classifyTriangleSampleRect(classifierTriangle, classifierSetup,
                                         256, 256, 512, 512) ==
                       TriangleSampleRectClass::Inside &&
                   classifyTriangleSampleRect(classifierTriangle,
                                             classifierSetup,
                                             1536, 1536, 2560, 2560) ==
                       TriangleSampleRectClass::Intersecting &&
                   classifyTriangleSampleRect(classifierTriangle,
                                             classifierSetup,
                                             4608, 0, 5120, 512) ==
                       TriangleSampleRectClass::Outside &&
                   classifyTriangleSampleRect(classifierTriangle,
                                             classifierSetup,
                                             -(1ll << 21), 0, 0, 512) ==
                       TriangleSampleRectClass::Invalid,
               "triangle rectangle classification",
               "inside, intersecting, outside, or range handling changed"))
        return false;

    uint32_t classifierRandom = 0x6d2b79f5u;
    const auto nextClassifierRandom = [&classifierRandom]() {
        classifierRandom = classifierRandom * 1664525u + 1013904223u;
        return classifierRandom;
    };
    for (uint32_t trial = 0; trial < 512; ++trial) {
        ScreenVertex vertices[3]{};
        for (ScreenVertex& vertex : vertices) {
            vertex.x = static_cast<int32_t>(nextClassifierRandom() % 8193u) - 4096;
            vertex.y = static_cast<int32_t>(nextClassifierRandom() % 8193u) - 4096;
        }
        int64_t area = edgeFunction(vertices[0], vertices[1],
                                    vertices[2].x, vertices[2].y);
        if (area == 0) continue;
        if (area < 0) {
            std::swap(vertices[1], vertices[2]);
            area = -area;
        }
        TriangleRasterSetup setup{};
        initializeTriangleRasterSetup(setup, vertices, area, false, 1, 1);
        const int64_t x0 =
            static_cast<int32_t>(nextClassifierRandom() % 8193u) - 4096;
        const int64_t y0 =
            static_cast<int32_t>(nextClassifierRandom() % 8193u) - 4096;
        const int64_t x1 = x0 + nextClassifierRandom() % 1025u;
        const int64_t y1 = y0 + nextClassifierRandom() % 1025u;
        const TriangleSampleRectClass classification =
            classifyTriangleSampleRect(vertices, setup, x0, y0, x1, y1);
        if (classification == TriangleSampleRectClass::Invalid)
            return check(false, "triangle rectangle classification",
                         "safe generated rectangle was rejected");
        for (int64_t y : {y0, y1}) {
            for (int64_t x : {x0, x1}) {
                const bool covered = coveredAt(vertices, setup, x, y);
                if ((classification == TriangleSampleRectClass::Outside &&
                     covered) ||
                    (classification == TriangleSampleRectClass::Inside &&
                     !covered))
                    return check(false, "triangle rectangle classification",
                                 "classification contradicted exact edge coverage");
            }
        }
    }
    TriangleRasterSetup invalidClassifierSetup{};
    if (!check(classifyTriangleSampleRect(classifierTriangle,
                                         invalidClassifierSetup,
                                         0, 0, 1, 1) ==
                       TriangleSampleRectClass::Invalid,
               "triangle rectangle classification",
               "zero-area setup was accepted"))
        return false;

    for (unsigned plane = 0; plane < kClipPlaneCount; ++plane) {
        ClipVertex boundary = inside;
        ClipVertex outside = inside;
        ClipVertex interior = inside;
        switch (plane) {
        case 0:
            boundary.depth = kVoodkaNearDepth;
            outside.depth = kVoodkaNearDepth - 1.0;
            interior.depth = kVoodkaNearDepth + 1.0;
            break;
        case 1:
            boundary.depth = kVoodkaFarDepth;
            outside.depth = kVoodkaFarDepth + 1.0;
            interior.depth = kVoodkaFarDepth - 1.0;
            break;
        case 2: {
            const double limit = -(kVoodkaProjectionXCenter / kVoodkaProjectionFocal) * depth;
            boundary.x = limit;
            outside.x = limit - 1.0;
            interior.x = limit + 1.0;
            break;
        }
        case 3: {
            const double limit = ((VK_RENDER_WIDTH - kVoodkaProjectionXCenter) /
                                  kVoodkaProjectionFocal) * depth;
            boundary.x = limit;
            outside.x = limit + 1.0;
            interior.x = limit - 1.0;
            break;
        }
        case 4: {
            const double limit = -(kVoodkaProjectionYCenter / kVoodkaProjectionFocal) * depth;
            boundary.y = limit;
            outside.y = limit - 1.0;
            interior.y = limit + 1.0;
            break;
        }
        default: {
            const double limit = ((VK_RENDER_HEIGHT - kVoodkaProjectionYCenter) /
                                  kVoodkaProjectionFocal) * depth;
            boundary.y = limit;
            outside.y = limit + 1.0;
            interior.y = limit - 1.0;
            break;
        }
        }
        if (!check(std::abs(clipPlaneDistance(
                           boundary, plane, referenceProjection)) < 1.0e-8 &&
                       (clipOutcode(boundary, referenceProjection) &
                        (1u << plane)) == 0 &&
                       (clipOutcode(outside, referenceProjection) &
                        (1u << plane)) != 0 &&
                       (clipOutcode(interior, referenceProjection) &
                        (1u << plane)) == 0,
                   "geometry clip contract",
                   "inclusive boundary or canonical plane bit changed"))
            return false;
    }
    if (!check(!std::isfinite(clipPlaneDistance(
                   inside, kClipPlaneCount, referenceProjection)),
               "geometry clip contract", "invalid plane index was accepted"))
        return false;

    ClipVertex input[3]{
        {0.0, 0.0, kVoodkaNearDepth - 10.0, 0.0, 0.0, 2.0, 4.0},
        {10.0, 0.0, kVoodkaNearDepth + 10.0, 10.0, 2.0, 4.0, 8.0},
        {0.0, 10.0, kVoodkaNearDepth + 10.0, 20.0, 4.0, 6.0, 12.0},
    };
    ClipVertex clipped[kClipVertexCapacity]{};
    size_t clippedCount = 0;
    if (!check(clipPolygonAgainstPlane(input, 3, clipped, clippedCount, 0,
                                      referenceProjection) &&
                   clippedCount == 4 && clipped[0].u == 10.0 &&
                   clipped[0].v == 2.0 && clipped[0].u1 == 4.0 &&
                   clipped[0].v1 == 8.0 && clipped[1].u == 5.0 &&
                   clipped[1].v == 1.0 && clipped[1].u1 == 3.0 &&
                   clipped[1].v1 == 6.0,
               "geometry clipping contract", "near-plane polygon was not clipped"))
        return false;
    for (size_t i = 0; i < clippedCount; ++i) {
        if (!check(clipPlaneDistance(clipped[i], 0, referenceProjection) >=
                       -1.0e-9,
                   "geometry clipping contract",
                   "clipped output retained an outside vertex"))
            return false;
    }
    if (!check(!clipPolygonAgainstPlane(input, 3, clipped, clippedCount, 6,
                                       referenceProjection),
               "geometry clipping contract", "invalid clip plane did not fail"))
        return false;

    ScreenVertex projected{};
    inside = {0.0, 0.0, kVoodkaNearDepth + 1000.0, 0.5, 1.25, 2.5, 5.0};
    if (!check(projectClipVertex(inside, referenceProjection, 2, projected) &&
                   projected.x == 160 * 2 * 256 &&
                   projected.y == 100 * 2 * 256 &&
                   projected.invDepth == 1.0 / inside.depth &&
                   projected.uOverDepth == inside.u / inside.depth &&
                   !projectClipVertex(inside, referenceProjection, 0,
                                      projected) &&
                   !projectClipVertex(inside, referenceProjection, 5,
                                      projected),
               "geometry projection contract",
               "projection scale, 1/256 quantization, or rejection changed"))
        return false;
    ClipVertex invalidProjection = inside;
    invalidProjection.depth = 0.0;
    if (!check(!projectClipVertex(invalidProjection, referenceProjection, 1,
                                  projected),
               "geometry projection contract",
               "zero depth reached perspective divide"))
        return false;
    invalidProjection = inside;
    invalidProjection.x = std::numeric_limits<double>::max();
    if (!check(!projectClipVertex(invalidProjection, referenceProjection, 4,
                                  projected),
               "geometry projection contract",
               "unrepresentable screen coordinate was narrowed"))
        return false;

    const ProjectionParameters negativeFocalProjection =
        makeVoodkaCameraProfileProjection(
            VK_RENDER_WIDTH, VK_RENDER_HEIGHT, -192.0, 160.0, 160.0, 100.0,
            10.0, 1200.0);
    const double negativeFocalDepth = 1000.0;
    ClipVertex cameraBoundary{
        160.0 * negativeFocalDepth / 192.0, 0.0,
        negativeFocalDepth, 3.0, 7.0, 11.0, 13.0};
    ClipVertex cameraOutside = cameraBoundary;
    cameraOutside.x += 1.0;
    if (!check(std::abs(clipPlaneDistance(cameraBoundary, 2,
                                         negativeFocalProjection)) < 1.0e-9 &&
                   (clipOutcode(cameraBoundary,
                                negativeFocalProjection) & (1u << 2)) == 0 &&
                   (clipOutcode(cameraOutside,
                                negativeFocalProjection) & (1u << 2)) != 0 &&
                   projectClipVertex(cameraBoundary,
                                     negativeFocalProjection, 1, projected) &&
                   projected.x == 0 && projected.y == 100 * 256 &&
                   std::abs(projected.uOverDepth - 3.0 / negativeFocalDepth) <
                       1.0e-12,
               "configurable camera projection",
               "negative focal sign, side clipping, or perspective setup changed"))
        return false;

    ClipVertex nearCrossing[3]{
        {0.0, 0.0, 5.0, 0.0, 0.0, 0.0, 0.0},
        {20.0, 0.0, 20.0, 12.0, 2.0, 15.0, 12.0},
        {0.0, 20.0, 20.0, 24.0, 4.0, 18.0, 8.0},
    };
    ClipVertex nearClipped[kClipVertexCapacity]{};
    size_t nearClippedCount = 0;
    if (!check(clipPolygonAgainstPlane(
                   nearCrossing, 3, nearClipped, nearClippedCount, 0,
                   negativeFocalProjection) && nearClippedCount == 4 &&
                   nearClipped[1].depth == 10.0 &&
                   nearClipped[1].u == 4.0 &&
                   nearClipped[1].u1 == 5.0 &&
                   nearClipped[1].v1 == 4.0,
               "configurable perspective clipping",
               "near intersections failed to carry both UV lanes"))
        return false;

    ClipVertex farCrossing[3]{
        {0.0, 0.0, 1100.0, 1.0, 2.0, 3.0, 4.0},
        {0.0, 20.0, 1300.0, 21.0, 22.0, 23.0, 24.0},
        {20.0, 0.0, 1100.0, 31.0, 32.0, 33.0, 34.0},
    };
    ClipVertex farClipped[kClipVertexCapacity]{};
    size_t farClippedCount = 0;
    if (!check(clipPolygonAgainstPlane(
                   farCrossing, 3, farClipped, farClippedCount, 1,
                   negativeFocalProjection) && farClippedCount == 4 &&
                   farClipped[1].depth == 1200.0 &&
                   farClipped[1].u == 11.0 &&
                   farClipped[1].u1 == 13.0 &&
                   farClipped[1].v1 == 14.0 &&
                   farClipped[2].u == 26.0 &&
                   farClipped[2].u1 == 28.0,
               "configurable far clipping",
               "far intersections failed to carry both UV lanes"))
        return false;

    const ProjectionParameters attributeProjection = referenceProjection;
    const auto referencePlaneDistance = [&](const ClipVertex& vertex,
                                            unsigned plane) {
        switch (plane) {
        case 0: return vertex.depth - attributeProjection.nearDepth;
        case 1: return attributeProjection.farDepth - vertex.depth;
        case 2: return attributeProjection.centerX * vertex.depth +
                       attributeProjection.focalX * vertex.x;
        case 3: return (VK_RENDER_WIDTH - attributeProjection.centerX) *
                           vertex.depth -
                       attributeProjection.focalX * vertex.x;
        case 4: return attributeProjection.centerY * vertex.depth +
                       attributeProjection.focalY * vertex.y;
        case 5: return (VK_RENDER_HEIGHT - attributeProjection.centerY) *
                           vertex.depth -
                       attributeProjection.focalY * vertex.y;
        default: return std::numeric_limits<double>::quiet_NaN();
        }
    };
    const auto referenceInterpolate = [](const ClipVertex& a,
                                         const ClipVertex& b, double t) {
        const auto lerp = [t](double av, double bv) {
            return av + (bv - av) * t;
        };
        return ClipVertex{
            lerp(a.x, b.x), lerp(a.y, b.y), lerp(a.depth, b.depth),
            lerp(a.u, b.u), lerp(a.v, b.v),
            lerp(a.u1, b.u1), lerp(a.v1, b.v1)};
    };
    const auto closeAttribute = [](double actual, double expected) {
        return std::abs(actual - expected) <=
            1.0e-11 * std::max(1.0, std::abs(expected));
    };
    const auto sameClipAttributes = [&](const ClipVertex& actual,
                                        const ClipVertex& expected) {
        return closeAttribute(actual.x, expected.x) &&
               closeAttribute(actual.y, expected.y) &&
               closeAttribute(actual.depth, expected.depth) &&
               closeAttribute(actual.u, expected.u) &&
               closeAttribute(actual.v, expected.v) &&
               closeAttribute(actual.u1, expected.u1) &&
               closeAttribute(actual.v1, expected.v1);
    };
    for (unsigned plane = 0; plane < kClipPlaneCount; ++plane) {
        ClipVertex source[3]{};
        const double sideDistances[3]{-0.05, 0.04, 0.12};
        for (size_t i = 0; i < std::size(source); ++i) {
            ClipVertex& vertex = source[i];
            vertex.depth = 7000.25 + static_cast<double>(i) * 611.375;
            vertex.x = -41.125 + static_cast<double>(i) * 73.625;
            vertex.y = 29.375 - static_cast<double>(i) * 58.875;
            vertex.u = 13.125 + static_cast<double>(i) * 111.375;
            vertex.v = 7.75 + static_cast<double>(i) * 29.125;
            vertex.u1 = 241.5 - static_cast<double>(i) * 47.875;
            vertex.v1 = 3.25 + static_cast<double>(i) * 83.625;
            if (plane == 0) {
                const double distances[]{-11.25, 35.5, 81.75};
                vertex.depth = attributeProjection.nearDepth + distances[i];
            } else if (plane == 1) {
                const double distances[]{-125.0, 85.5, 300.25};
                vertex.depth = attributeProjection.farDepth - distances[i];
            } else {
                const double normalized = sideDistances[i];
                const double distance = normalized * vertex.depth;
                switch (plane) {
                case 2:
                    vertex.x = (distance - attributeProjection.centerX *
                                vertex.depth) / attributeProjection.focalX;
                    break;
                case 3:
                    vertex.x = ((VK_RENDER_WIDTH - attributeProjection.centerX) *
                                vertex.depth - distance) /
                               attributeProjection.focalX;
                    break;
                case 4:
                    vertex.y = (distance - attributeProjection.centerY *
                                vertex.depth) / attributeProjection.focalY;
                    break;
                case 5:
                    vertex.y = ((VK_RENDER_HEIGHT - attributeProjection.centerY) *
                                vertex.depth - distance) /
                               attributeProjection.focalY;
                    break;
                default: break;
                }
            }
        }

        double sourceDistances[3]{};
        for (size_t i = 0; i < std::size(source); ++i)
            sourceDistances[i] = referencePlaneDistance(source[i], plane);
        if (!check(sourceDistances[0] < 0.0 && sourceDistances[1] > 0.0 &&
                       sourceDistances[2] > 0.0,
                   "clip attribute reference",
                   "constructed attribute triangle did not cross one plane"))
            return false;

        ClipVertex output[kClipVertexCapacity]{};
        size_t outputCount = 0;
        if (!check(clipPolygonAgainstPlane(source, std::size(source), output,
                                           outputCount, plane,
                                           attributeProjection) &&
                       outputCount == 4,
                   "clip attribute reference",
                   "single-plane clip did not produce two intersections"))
            return false;

        ClipVertex expectedIntersections[2]{};
        size_t expectedCount = 0;
        size_t previous = std::size(source) - 1;
        for (size_t current = 0; current < std::size(source); ++current) {
            if ((sourceDistances[previous] >= 0.0) !=
                (sourceDistances[current] >= 0.0)) {
                const double t = sourceDistances[previous] /
                    (sourceDistances[previous] - sourceDistances[current]);
                expectedIntersections[expectedCount++] = referenceInterpolate(
                    source[previous], source[current], t);
            }
            previous = current;
        }
        if (!check(expectedCount == 2,
                   "clip attribute reference",
                   "independent double reference expected two crossings"))
            return false;
        for (size_t i = 0; i < expectedCount; ++i) {
            const bool found = std::any_of(
                output, output + outputCount,
                [&](const ClipVertex& candidate) {
                    return sameClipAttributes(candidate,
                                              expectedIntersections[i]);
                });
            if (!check(found,
                       "clip attribute reference",
                       "intersection lost camera position, depth, or a UV lane"))
                return false;
        }
        for (size_t i = 0; i < outputCount; ++i) {
            const double distance = referencePlaneDistance(output[i], plane);
            const double tolerance = 1.0e-10 *
                std::max(1.0, std::abs(output[i].depth));
            if (!check(std::isfinite(output[i].x) &&
                           std::isfinite(output[i].y) &&
                           std::isfinite(output[i].depth) &&
                           std::isfinite(output[i].u) &&
                           std::isfinite(output[i].v) &&
                           std::isfinite(output[i].u1) &&
                           std::isfinite(output[i].v1) &&
                           distance >= -tolerance,
                       "clip attribute reference",
                       "clipped output was non-finite or remained outside"))
                return false;
        }
    }

    const std::array<PrimitiveBounds, 2> bounds{{
        {0, 0, 31, 15},
        {16, 0, 16, 15},
    }};
    const auto boundsAt = [&bounds](size_t index) { return bounds[index]; };
    uint32_t counts[2]{};
    uint64_t referenceCount = 0;
    if (!check(voodka::enhanced::tiles::countReferences(
                   bounds.size(), boundsAt, 32, 16, 16, 2, 1, 8,
                   counts, 2, referenceCount) &&
                   counts[0] == 1 && counts[1] == 2 && referenceCount == 3,
               "tile-bin contract", "overlap counts or bounds changed"))
        return false;
    uint32_t offsets[3]{};
    uint32_t cursor[3]{};
    uint32_t references[3]{};
    if (!check(voodka::enhanced::tiles::buildOffsets(
                   counts, 2, offsets, 3, referenceCount) &&
                   offsets[0] == 0 && offsets[1] == 1 && offsets[2] == 3,
               "tile-bin contract", "exclusive prefix offsets changed"))
        return false;
    std::copy(std::begin(offsets), std::end(offsets), std::begin(cursor));
    if (!check(voodka::enhanced::tiles::scatterReferences(
                   bounds.size(), boundsAt, 32, 16, 16, 2, 1,
                   offsets, 3, cursor, 3, references, 3) &&
                   references[0] == 0 && references[1] == 0 &&
                   references[2] == 1,
               "tile-bin contract", "stable painter-order scatter changed"))
        return false;

    std::fill(std::begin(counts), std::end(counts), 0u);
    if (!check(!voodka::enhanced::tiles::countReferences(
                   bounds.size(), boundsAt, 32, 16, 16, 2, 1, 2,
                   counts, 2, referenceCount),
               "tile-bin failure contract",
               "reference budget overflow was accepted"))
        return false;
    const std::array<PrimitiveBounds, 1> invalidBounds{{{-1, 0, 1, 1}}};
    const auto invalidBoundsAt = [&invalidBounds](size_t index) {
        return invalidBounds[index];
    };
    std::fill(std::begin(counts), std::end(counts), 0u);
    return check(!voodka::enhanced::tiles::countReferences(
                     invalidBounds.size(), invalidBoundsAt, 32, 16, 16,
                     2, 1, 8, counts, 2, referenceCount),
                 "tile-bin failure contract",
                 "negative primitive bounds were accepted");
}

bool testClipOutcodeCacheParity() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const auto insideTexture = solidTexture(101);
    const auto clippedTexture = solidTexture(209);
    const std::vector<TriangleJob> jobs{
        {makeTriangle({80, 45, 5550, 0, 0},
                      {250, 45, 5550, 255, 0},
                      {160, 175, 5550, 128, 255}), insideTexture.data()},
        {makeTriangle({80, 45, 2900, 40, 40},
                      {250, 45, 4700, 80, 40},
                      {160, 175, 4700, 60, 90}), clippedTexture.data()},
        {makeTriangle({350, 100, 5550, 20, 20},
                      {250, 50, 5550, 80, 20},
                      {250, 150, 5550, 80, 80}), clippedTexture.data()},
        {makeTriangle({370, 40, 5550, 0, 0},
                      {390, 80, 5550, 0, 0},
                      {365, 150, 5550, 0, 0}), clippedTexture.data()},
        {makeTriangle({80, 45, 300000, 40, 40},
                      {250, 45, 300000, 80, 40},
                      {160, 175, 300000, 60, 90}), clippedTexture.data()},
    };

    for (uint32_t scale : {1u, 2u, 4u}) {
        const Options options{scale, 0, VK_ENHANCED_FILTER_NEAREST, 1};
        Surface reference(0), candidate(0);
        if (!check(render(jobs, {}, options, reference),
                   "outcode scalar reference", "reference frame failed") ||
            !check(renderWithClipOutcodes(jobs, options, candidate),
                   "outcode cached frame", "outcode frame failed") ||
            !check(reference.logicalPixels() == candidate.logicalPixels(),
                   "outcode parity",
                   "cached outcodes changed near, side, far, or interior pixels"))
            return false;
    }

    VoodkaEnhancedVisibilityStatsV1 stats{};
    if (!check(vk_enhanced_get_last_visibility_stats_v1(&stats) != 0 &&
                   stats.struct_size == sizeof(stats) &&
                   stats.version == VK_ENHANCED_VISIBILITY_STATS_VERSION_1 &&
                   stats.transformed_vertices == jobs.size() * 3u &&
                   stats.outcode_vertices == jobs.size() * 3u &&
                   stats.instances_tested == jobs.size() &&
                   stats.instances_common_outside > 0 &&
                   stats.triangles_instance_rejected > 0 &&
                   stats.triangles_inside_fast_path > 0 &&
                   stats.clip_planes_evaluated > 0 &&
                   stats.outcode_wall_ns > 0,
               "outcode counters",
               "frame-scoped transform reuse, instance bounds, or clip counters were incomplete"))
        return false;
    std::puts("[enhanced_renderer] cached mesh outcodes preserve coverage and bypass inside/outside clip work");
    return true;
}

struct Rgb {
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
};

struct QualityPattern {
    const char* name;
    bool colorPalette;
    double angle;
    double density;
    bool perspective;
    std::vector<uint8_t> texture;
};

struct ReferenceVertex {
    double x;
    double y;
    double depth;
    double u;
    double v;
};

struct ReferenceTriangle {
    ReferenceVertex vertex[3];
    const uint8_t* texture;
    double shade;
};

struct QualityMetrics {
    double psnr = 0.0;
    double ssim = 0.0;
    double deltaE76 = 0.0;
    double edgeContrast = 0.0;
    double highPassResidualMse = 0.0;
};

constexpr uint32_t kReferenceSamplesPerAxis = 8;
constexpr uint32_t kReferenceSampleCount =
    kReferenceSamplesPerAxis * kReferenceSamplesPerAxis;

void set332Palette() {
    for (uint32_t i = 0; i < 256; ++i) {
        g_palette[i * 3 + 0] = static_cast<uint8_t>(((i >> 5) & 7u) * 255u / 7u);
        g_palette[i * 3 + 1] = static_cast<uint8_t>(((i >> 2) & 7u) * 255u / 7u);
        g_palette[i * 3 + 2] = static_cast<uint8_t>((i & 3u) * 255u / 3u);
    }
}

std::vector<uint8_t> makeQualityTexture(unsigned pattern) {
    std::vector<uint8_t> texture(256u * 256u);
    constexpr double kPi = 3.14159265358979323846;
    for (uint32_t y = 0; y < 256; ++y) {
        for (uint32_t x = 0; x < 256; ++x) {
            uint8_t value = 0;
            switch (pattern) {
            case 0: // One-texel checkerboard, close to the sampling limit.
                value = ((x ^ y) & 1u) ? 232 : 24;
                break;
            case 1: { // Horizontal chirp, increasing beyond Nyquist.
                const double phase = 2.0 * kPi * (0.05 * x + 0.001 * x * x);
                value = static_cast<uint8_t>(std::lround(128.0 + 120.0 * std::sin(phase)));
                break;
            }
            case 2: // Repeating diagonal bars with a sharp high-frequency edge.
                value = ((x + 3u * y) % 8u < 4u) ? 220 : 32;
                break;
            default: { // Four-color 3-3-2 grid plus one-texel white grid lines.
                constexpr uint8_t colors[4] = {0xe0, 0x1c, 0x03, 0xfc};
                if ((x & 15u) == 0 || (y & 15u) == 0)
                    value = 0xff;
                else
                    value = colors[((x & 1u) | ((y & 1u) << 1))];
                break;
            }
            }
            texture[y * 256u + x] = value;
        }
    }
    return texture;
}

std::vector<TriangleJob> makeQualityQuad(const std::vector<uint8_t>& texture,
                                         double angle, double density,
                                         bool perspective,
                                         double screenShiftX = 0.0) {
    constexpr std::array<int, 4> xs{40, 280, 280, 40};
    constexpr std::array<int, 4> ys{20, 20, 180, 180};
    constexpr double kDepth = 7000.0;
    constexpr double kTilt = 0.32;
    const double cosine = std::cos(angle);
    const double sine = std::sin(angle);
    std::array<ProjectedVertex, 4> vertices{};
    for (size_t i = 0; i < vertices.size(); ++i) {
        const double dx = xs[i] - 160.0;
        const double dy = ys[i] - 100.0;
        const double depth = perspective
            ? std::round(kDepth / (1.0 + kTilt * dx / 185.0))
            : kDepth;
        const double u = 128.0 + density * (cosine * dx + sine * dy) +
                         density * cosine * screenShiftX;
        const double v = 128.0 + density * (-sine * dx + cosine * dy) -
                         density * sine * screenShiftX;
        vertices[i] = {xs[i], ys[i], static_cast<int>(depth), u, v};
    }
    return {{makeTriangle(vertices[0], vertices[1], vertices[2]), texture.data()},
            {makeTriangle(vertices[0], vertices[2], vertices[3]), texture.data()}};
}

uint8_t paletteNearest(uint8_t r, uint8_t g, uint8_t b) {
    uint32_t bestDistance = std::numeric_limits<uint32_t>::max();
    uint8_t bestIndex = 0;
    for (uint32_t i = 0; i < 256; ++i) {
        const int dr = static_cast<int>(r) - g_palette[i * 3 + 0];
        const int dg = static_cast<int>(g) - g_palette[i * 3 + 1];
        const int db = static_cast<int>(b) - g_palette[i * 3 + 2];
        const uint32_t distance = static_cast<uint32_t>(dr * dr + dg * dg + db * db);
        if (distance < bestDistance) {
            bestDistance = distance;
            bestIndex = static_cast<uint8_t>(i);
        }
    }
    return bestIndex;
}

using PaletteCube = std::array<uint8_t, 4096>;

PaletteCube makePaletteCube() {
    PaletteCube cube{};
    for (uint32_t r = 0; r < 16; ++r)
        for (uint32_t g = 0; g < 16; ++g)
            for (uint32_t b = 0; b < 16; ++b)
                cube[(r << 8) | (g << 4) | b] = paletteNearest(
                    static_cast<uint8_t>(r * 17), static_cast<uint8_t>(g * 17),
                    static_cast<uint8_t>(b * 17));
    return cube;
}

uint8_t quantizeReference(const Rgb& color, const PaletteCube& cube) {
    const auto channel = [](double value) {
        return static_cast<uint8_t>(std::clamp(std::lround(value), 0l, 255l));
    };
    const uint8_t r = channel(color.r);
    const uint8_t g = channel(color.g);
    const uint8_t b = channel(color.b);
    const uint32_t ri = (static_cast<uint32_t>(r) * 15 + 127) / 255;
    const uint32_t gi = (static_cast<uint32_t>(g) * 15 + 127) / 255;
    const uint32_t bi = (static_cast<uint32_t>(b) * 15 + 127) / 255;
    return cube[(ri << 8) | (gi << 4) | bi];
}

double referenceShade(const VoodkaEnhancedTriangleInput& input) {
    const auto& a = input.vertex[0];
    const auto& b = input.vertex[1];
    const auto& c = input.vertex[2];
    const double abx = static_cast<double>(b.camera_x) - a.camera_x;
    const double aby = static_cast<double>(b.camera_y) - a.camera_y;
    const double abz = static_cast<double>(b.camera_z) - a.camera_z;
    const double acx = static_cast<double>(c.camera_x) - a.camera_x;
    const double acy = static_cast<double>(c.camera_y) - a.camera_y;
    const double acz = static_cast<double>(c.camera_z) - a.camera_z;
    const double nx = aby * acz - abz * acy;
    const double ny = abz * acx - abx * acz;
    const double nz = abx * acy - aby * acx;
    const double length = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (length < 1.0) return 1.0;
    const double diffuse = std::abs((-0.20 * nx + 0.30 * ny - 0.93 * nz) / length);
    const uint8_t shade = static_cast<uint8_t>(std::lround(
        (0.25 + 0.75 * diffuse) * 15.0));
    return 0.25 + 0.75 * shade / 15.0;
}

ReferenceTriangle decodeReferenceTriangle(const TriangleJob& job) {
    ReferenceTriangle result{};
    result.texture = job.texture;
    result.shade = referenceShade(job.input);
    for (size_t i = 0; i < 3; ++i) {
        const VoodkaEnhancedVertexInput& input = job.input.vertex[i];
        const double depth = static_cast<double>(input.camera_z) + kDepthOffset;
        result.vertex[i] = {
            160.0 + 185.0 * input.camera_x / depth,
            100.0 + 185.0 * input.camera_y / depth,
            depth,
            static_cast<double>(input.uv_8_8 & 0xffffu) / 256.0,
            static_cast<double>(input.uv_8_8 >> 16) / 256.0,
        };
    }
    return result;
}

bool referenceSample(const ReferenceTriangle& triangle, double x, double y,
                     Rgb& color) {
    const ReferenceVertex& a = triangle.vertex[0];
    const ReferenceVertex& b = triangle.vertex[1];
    const ReferenceVertex& c = triangle.vertex[2];
    const double area = (b.x - a.x) * (c.y - a.y) -
                        (b.y - a.y) * (c.x - a.x);
    if (std::abs(area) < 1e-9) return false;
    const double w0 = ((b.x - x) * (c.y - y) - (b.y - y) * (c.x - x)) / area;
    const double w1 = ((c.x - x) * (a.y - y) - (c.y - y) * (a.x - x)) / area;
    const double w2 = 1.0 - w0 - w1;
    constexpr double kInsideTolerance = -1e-10;
    if (w0 < kInsideTolerance || w1 < kInsideTolerance || w2 < kInsideTolerance)
        return false;
    const double invDepth = w0 / a.depth + w1 / b.depth + w2 / c.depth;
    if (invDepth <= 0.0) return false;
    const double u = (w0 * a.u / a.depth + w1 * b.u / b.depth +
                      w2 * c.u / c.depth) / invDepth;
    const double v = (w0 * a.v / a.depth + w1 * b.v / b.depth +
                      w2 * c.v / c.depth) / invDepth;
    const double wrappedU = u - std::floor(u / 256.0) * 256.0;
    const double wrappedV = v - std::floor(v / 256.0) * 256.0;
    const uint32_t tx = static_cast<uint32_t>(std::floor(wrappedU)) & 255u;
    const uint32_t ty = static_cast<uint32_t>(std::floor(wrappedV)) & 255u;
    const uint8_t texel = triangle.texture[ty * 256u + tx];
    color = {
        g_palette[texel * 3 + 0] * triangle.shade,
        g_palette[texel * 3 + 1] * triangle.shade,
        g_palette[texel * 3 + 2] * triangle.shade,
    };
    return true;
}

struct ReferenceImage {
    std::vector<Rgb> rgb;
    std::vector<uint8_t> indexed;
};

ReferenceImage makeSupersampledReference(const std::vector<TriangleJob>& jobs,
                                         const PaletteCube& cube) {
    std::vector<ReferenceTriangle> triangles;
    triangles.reserve(jobs.size());
    for (const TriangleJob& job : jobs)
        triangles.push_back(decodeReferenceTriangle(job));
    ReferenceImage result;
    result.rgb.resize(static_cast<size_t>(kWidth) * kHeight);
    result.indexed.resize(result.rgb.size());
    for (uint32_t py = 0; py < kHeight; ++py) {
        for (uint32_t px = 0; px < kWidth; ++px) {
            Rgb total{};
            for (uint32_t sy = 0; sy < kReferenceSamplesPerAxis; ++sy) {
                for (uint32_t sx = 0; sx < kReferenceSamplesPerAxis; ++sx) {
                    const double sampleX = px + (sx + 0.5) / kReferenceSamplesPerAxis;
                    const double sampleY = py + (sy + 0.5) / kReferenceSamplesPerAxis;
                    Rgb sample{};
                    for (const ReferenceTriangle& triangle : triangles) {
                        if (referenceSample(triangle, sampleX, sampleY, sample)) break;
                    }
                    total.r += sample.r;
                    total.g += sample.g;
                    total.b += sample.b;
                }
            }
            const size_t index = static_cast<size_t>(py) * kWidth + px;
            result.rgb[index] = {
                total.r / kReferenceSampleCount,
                total.g / kReferenceSampleCount,
                total.b / kReferenceSampleCount,
            };
            result.indexed[index] = quantizeReference(result.rgb[index], cube);
        }
    }
    return result;
}

Rgb paletteColor(uint8_t index) {
    return {static_cast<double>(g_palette[index * 3 + 0]),
            static_cast<double>(g_palette[index * 3 + 1]),
            static_cast<double>(g_palette[index * 3 + 2])};
}

double luminance(const Rgb& color) {
    return 0.2126 * color.r + 0.7152 * color.g + 0.0722 * color.b;
}

double labPivot(double value) {
    constexpr double epsilon = 216.0 / 24389.0;
    constexpr double kappa = 24389.0 / 27.0;
    return value > epsilon ? std::cbrt(value) : (kappa * value + 16.0) / 116.0;
}

std::array<double, 3> toLab(const Rgb& input) {
    const auto linear = [](double channel) {
        const double srgb = channel / 255.0;
        return srgb <= 0.04045 ? srgb / 12.92
                               : std::pow((srgb + 0.055) / 1.055, 2.4);
    };
    const double r = linear(input.r);
    const double g = linear(input.g);
    const double b = linear(input.b);
    const double x = labPivot((0.4124564 * r + 0.3575761 * g + 0.1804375 * b) / 0.95047);
    const double y = labPivot(0.2126729 * r + 0.7151522 * g + 0.0721750 * b);
    const double z = labPivot((0.0193339 * r + 0.1191920 * g + 0.9503041 * b) / 1.08883);
    return {116.0 * y - 16.0, 500.0 * (x - y), 200.0 * (y - z)};
}

std::vector<Rgb> decodeIndexed(const std::vector<uint8_t>& pixels) {
    std::vector<Rgb> result(pixels.size());
    for (size_t i = 0; i < pixels.size(); ++i)
        result[i] = paletteColor(pixels[i]);
    return result;
}

QualityMetrics compareQuality(const std::vector<uint8_t>& pixels,
                              const std::vector<Rgb>& reference) {
    const std::vector<Rgb> actual = decodeIndexed(pixels);
    const size_t count = pixels.size();
    double squaredError = 0.0;
    double deltaESum = 0.0;
    for (size_t i = 0; i < count; ++i) {
        const double dr = actual[i].r - reference[i].r;
        const double dg = actual[i].g - reference[i].g;
        const double db = actual[i].b - reference[i].b;
        squaredError += dr * dr + dg * dg + db * db;
        const auto actualLab = toLab(actual[i]);
        const auto referenceLab = toLab(reference[i]);
        const double dl = actualLab[0] - referenceLab[0];
        const double da = actualLab[1] - referenceLab[1];
        const double dbLab = actualLab[2] - referenceLab[2];
        deltaESum += std::sqrt(dl * dl + da * da + dbLab * dbLab);
    }
    const double mse = squaredError / (count * 3.0);
    QualityMetrics metrics{};
    metrics.psnr = mse <= 1e-12 ? std::numeric_limits<double>::infinity()
                                 : 10.0 * std::log10(255.0 * 255.0 / mse);
    metrics.deltaE76 = deltaESum / count;

    constexpr uint32_t window = 8;
    constexpr double c1 = (0.01 * 255.0) * (0.01 * 255.0);
    constexpr double c2 = (0.03 * 255.0) * (0.03 * 255.0);
    double ssimSum = 0.0;
    uint32_t windows = 0;
    for (uint32_t y0 = 0; y0 < kHeight; y0 += window) {
        for (uint32_t x0 = 0; x0 < kWidth; x0 += window) {
            double meanActual = 0.0;
            double meanReference = 0.0;
            for (uint32_t y = y0; y < y0 + window; ++y)
                for (uint32_t x = x0; x < x0 + window; ++x) {
                    const size_t index = static_cast<size_t>(y) * kWidth + x;
                    meanActual += luminance(actual[index]);
                    meanReference += luminance(reference[index]);
                }
            constexpr double samples = static_cast<double>(window * window);
            meanActual /= samples;
            meanReference /= samples;
            double varianceActual = 0.0;
            double varianceReference = 0.0;
            double covariance = 0.0;
            for (uint32_t y = y0; y < y0 + window; ++y)
                for (uint32_t x = x0; x < x0 + window; ++x) {
                    const size_t index = static_cast<size_t>(y) * kWidth + x;
                    const double da = luminance(actual[index]) - meanActual;
                    const double dr = luminance(reference[index]) - meanReference;
                    varianceActual += da * da;
                    varianceReference += dr * dr;
                    covariance += da * dr;
                }
            varianceActual /= samples - 1.0;
            varianceReference /= samples - 1.0;
            covariance /= samples - 1.0;
            ssimSum += ((2.0 * meanActual * meanReference + c1) *
                        (2.0 * covariance + c2)) /
                       ((meanActual * meanActual + meanReference * meanReference + c1) *
                        (varianceActual + varianceReference + c2));
            ++windows;
        }
    }
    metrics.ssim = ssimSum / windows;

    double actualGradient = 0.0;
    double referenceGradient = 0.0;
    double residualEnergy = 0.0;
    uint64_t edgeSamples = 0;
    for (uint32_t y = 1; y + 1 < kHeight; ++y) {
        for (uint32_t x = 1; x + 1 < kWidth; ++x) {
            const size_t i = static_cast<size_t>(y) * kWidth + x;
            const double actualDx = luminance(actual[i + 1]) - luminance(actual[i - 1]);
            const double actualDy = luminance(actual[i + kWidth]) - luminance(actual[i - kWidth]);
            const double referenceDx = luminance(reference[i + 1]) - luminance(reference[i - 1]);
            const double referenceDy = luminance(reference[i + kWidth]) - luminance(reference[i - kWidth]);
            actualGradient += std::sqrt(actualDx * actualDx + actualDy * actualDy);
            referenceGradient += std::sqrt(referenceDx * referenceDx + referenceDy * referenceDy);
            const double actualHigh = 4.0 * luminance(actual[i]) -
                luminance(actual[i - 1]) - luminance(actual[i + 1]) -
                luminance(actual[i - kWidth]) - luminance(actual[i + kWidth]);
            const double referenceHigh = 4.0 * luminance(reference[i]) -
                luminance(reference[i - 1]) - luminance(reference[i + 1]) -
                luminance(reference[i - kWidth]) - luminance(reference[i + kWidth]);
            const double residual = actualHigh - referenceHigh;
            residualEnergy += residual * residual;
            ++edgeSamples;
        }
    }
    metrics.edgeContrast = referenceGradient > 1e-9
        ? actualGradient / referenceGradient : 1.0;
    metrics.highPassResidualMse = residualEnergy / edgeSamples;
    return metrics;
}

double percentile(std::vector<double> values, double p) {
    if (values.empty()) return 0.0;
    std::sort(values.begin(), values.end());
    const size_t index = static_cast<size_t>(std::ceil(p * values.size())) - 1;
    return values[std::min(index, values.size() - 1)];
}

bool writeRawFrame(std::ofstream& stream, const std::vector<uint8_t>& pixels) {
    if (pixels.size() != static_cast<size_t>(kWidth) * kHeight) return false;
    stream.write(reinterpret_cast<const char*>(pixels.data()),
                 static_cast<std::streamsize>(pixels.size()));
    for (uint8_t channel : g_palette) {
        const uint8_t sixBit = static_cast<uint8_t>((channel * 63u + 127u) / 255u);
        stream.put(static_cast<char>(sixBit));
    }
    return static_cast<bool>(stream);
}

void writeQualityRow(std::ofstream& csv, const char* pattern, uint32_t scale,
                     const char* filter, const QualityMetrics& metrics,
                     double temporalVariance, double p50, double p95) {
    csv << pattern << ',' << scale << ',' << filter << ','
        << metrics.psnr << ',' << metrics.ssim << ',' << metrics.deltaE76 << ','
        << metrics.edgeContrast << ',' << metrics.highPassResidualMse << ','
        << temporalVariance << ',' << p50 << ',' << p95 << '\n';
}

double temporalVariance(const std::vector<std::vector<Rgb>>& frames) {
    if (frames.empty()) return 0.0;
    double total = 0.0;
    for (size_t pixel = 0; pixel < frames.front().size(); ++pixel) {
        double mean = 0.0;
        for (const auto& frame : frames) mean += luminance(frame[pixel]);
        mean /= frames.size();
        double variance = 0.0;
        for (const auto& frame : frames) {
            const double delta = luminance(frame[pixel]) - mean;
            variance += delta * delta;
        }
        total += variance / frames.size();
    }
    return total / frames.front().size();
}

bool testSyntheticFilterQuality(const std::string& reportDirectory) {
    std::ofstream csv;
    std::string reportPrefix;
    if (!reportDirectory.empty()) {
        reportPrefix = reportDirectory;
        if (reportPrefix.back() != '/' && reportPrefix.back() != '\\')
            reportPrefix += '/';
        csv.open(reportPrefix + "synthetic_quality.csv", std::ios::trunc);
        if (!check(static_cast<bool>(csv), "synthetic quality report",
                   "could not open synthetic_quality.csv; create the report directory first"))
            return false;
        csv << "pattern,scale,filter,psnr_db,ssim_8x8,mean_delta_e76,edge_contrast_ratio,"
               "highpass_residual_mse,temporal_variance_luma,p50_ms,p95_ms\n";
        csv << std::fixed << std::setprecision(6);
    }

    const std::array<QualityPattern, 4> patterns{{
        {"checkerboard", false, 0.31, 0.82, true, makeQualityTexture(0)},
        {"chirp", false, -0.42, 0.78, true, makeQualityTexture(1)},
        {"diagonal", false, 0.61, 0.80, false, makeQualityTexture(2)},
        {"colored_grid", true, 0.13, 0.82, true, makeQualityTexture(3)},
    }};
    constexpr uint32_t scales[] = {1, 2, 4};
    constexpr uint32_t filters[] = {VK_ENHANCED_FILTER_NEAREST,
                                    VK_ENHANCED_FILTER_BILINEAR};
    const char* filterNames[] = {"nearest", "bilinear"};

    for (const QualityPattern& pattern : patterns) {
        if (pattern.colorPalette) set332Palette();
        else setGrayPalette();
        const PaletteCube cube = makePaletteCube();
        const auto jobs = makeQualityQuad(pattern.texture, pattern.angle,
                                          pattern.density, pattern.perspective);
        const ReferenceImage reference = makeSupersampledReference(jobs, cube);
        for (const uint32_t scale : scales) {
            std::array<std::vector<uint8_t>, 2> outputs;
            std::array<QualityMetrics, 2> metrics{};
            std::array<double, 2> p50{};
            std::array<double, 2> p95{};
            for (size_t filterIndex = 0; filterIndex < 2; ++filterIndex) {
                const Options options{scale, 0, filters[filterIndex], 1};
                const VoodkaEnhancedRendererOptions config = rendererOptions(options);
                if (!check(vk_enhanced_configure(&config) != 0,
                           "synthetic filter setup", "renderer configuration failed"))
                    return false;
                Surface surface(0);
                if (!check(render(jobs, {}, options, surface, false),
                           "synthetic filter render", "baseline render failed or damaged guards"))
                    return false;
                outputs[filterIndex] = surface.logicalPixels();
                metrics[filterIndex] = compareQuality(outputs[filterIndex], reference.rgb);
                const QualityMetrics& m = metrics[filterIndex];
                if (!check(std::isfinite(m.psnr) && std::isfinite(m.ssim) &&
                           std::isfinite(m.deltaE76) &&
                           std::isfinite(m.edgeContrast) &&
                           std::isfinite(m.highPassResidualMse),
                           "synthetic filter metrics", "quality metric is not finite"))
                    return false;
                if (!check(render(jobs, {}, options, surface, false) &&
                           surface.logicalPixels() == outputs[filterIndex],
                           "synthetic determinism", "same scene produced different indexed pixels"))
                    return false;

                if (!reportDirectory.empty()) {
                    if (!check(render(jobs, {}, options, surface, false),
                               "synthetic repeat", "warm-up render failed"))
                        return false;
                    std::vector<double> elapsedMs;
                    elapsedMs.reserve(7);
                    for (unsigned iteration = 0; iteration < 7; ++iteration) {
                        const auto start = std::chrono::steady_clock::now();
                        const bool rendered = render(jobs, {}, options, surface, false);
                        const auto stop = std::chrono::steady_clock::now();
                        if (!check(rendered && surface.logicalPixels() == outputs[filterIndex],
                                   "synthetic benchmark", "timed frame differs from its oracle"))
                            return false;
                        elapsedMs.push_back(std::chrono::duration<double, std::milli>(
                            stop - start).count());
                    }
                    p50[filterIndex] = percentile(elapsedMs, 0.50);
                    p95[filterIndex] = percentile(elapsedMs, 0.95);
                }
                if (csv.is_open())
                    writeQualityRow(csv, pattern.name, scale, filterNames[filterIndex],
                                    metrics[filterIndex], 0.0, p50[filterIndex],
                                    p95[filterIndex]);
            }
            if (!reportDirectory.empty()) {
                std::ofstream raw(reportPrefix + pattern.name + "_scale" +
                                  std::to_string(scale) + ".raw", std::ios::binary);
                if (!check(static_cast<bool>(raw) && writeRawFrame(raw, reference.indexed) &&
                           writeRawFrame(raw, outputs[0]) && writeRawFrame(raw, outputs[1]),
                           "synthetic visual artifact", "could not write reference/filter frames"))
                    return false;
            }
        }
    }

    setGrayPalette();
    const PaletteCube motionCube = makePaletteCube();
    const std::vector<uint8_t> checker = makeQualityTexture(0);
    std::array<std::vector<std::vector<Rgb>>, 3> motionColors;
    std::array<std::vector<std::vector<uint8_t>>, 3> motionIndices;
    std::array<std::vector<double>, 2> motionTimes;
    constexpr unsigned kMotionPhases = 8;
    for (size_t filterIndex = 0; filterIndex < 2; ++filterIndex) {
        const Options options{1, 0, filters[filterIndex], 1};
        const VoodkaEnhancedRendererOptions config = rendererOptions(options);
        if (!check(vk_enhanced_configure(&config) != 0,
                   "subpixel motion setup", "renderer configuration failed"))
            return false;
        Surface surface(0);
        for (unsigned phaseIndex = 0; phaseIndex < kMotionPhases; ++phaseIndex) {
            const double phase = static_cast<double>(phaseIndex) / kMotionPhases;
            const auto jobs = makeQualityQuad(checker, 0.0, 0.85, false, phase);
            const ReferenceImage reference = makeSupersampledReference(jobs, motionCube);
            if (filterIndex == 0) {
                motionColors[0].push_back(reference.rgb);
                motionIndices[0].push_back(reference.indexed);
            }
            const auto start = std::chrono::steady_clock::now();
            const bool rendered = render(jobs, {}, options, surface, false);
            const auto stop = std::chrono::steady_clock::now();
            if (!check(rendered, "subpixel motion", "phase render failed or damaged guards"))
                return false;
            const std::vector<uint8_t> pixels = surface.logicalPixels();
            const size_t mode = filterIndex + 1;
            motionColors[mode].push_back(decodeIndexed(pixels));
            motionIndices[mode].push_back(pixels);
            const QualityMetrics metrics = compareQuality(pixels, reference.rgb);
            if (!check(std::isfinite(metrics.psnr) && std::isfinite(metrics.ssim) &&
                       std::isfinite(metrics.deltaE76),
                       "subpixel motion metrics", "phase comparison produced invalid metrics"))
                return false;
            if (!reportDirectory.empty()) {
                motionTimes[filterIndex].push_back(
                    std::chrono::duration<double, std::milli>(stop - start).count());
            }
        }
    }

    const double referenceVariance = temporalVariance(motionColors[0]);
    const double nearestVariance = temporalVariance(motionColors[1]);
    const double bilinearVariance = temporalVariance(motionColors[2]);
    if (!check(std::isfinite(referenceVariance) && std::isfinite(nearestVariance) &&
               std::isfinite(bilinearVariance) && referenceVariance > 0.0 &&
               nearestVariance > 0.0 && bilinearVariance >= 0.0 &&
               bilinearVariance < nearestVariance,
               "subpixel motion", "phase sequence did not produce measurable image variation"))
        return false;
    if (!reportDirectory.empty()) {
        for (size_t filterIndex = 0; filterIndex < 2; ++filterIndex) {
            double psnr = 0.0, ssim = 0.0, deltaE = 0.0;
            double edge = 0.0, highPass = 0.0;
            for (unsigned phase = 0; phase < kMotionPhases; ++phase) {
                const auto jobs = makeQualityQuad(checker, 0.0, 0.85, false,
                    static_cast<double>(phase) / kMotionPhases);
                const ReferenceImage reference = makeSupersampledReference(jobs, motionCube);
                const QualityMetrics m = compareQuality(
                    motionIndices[filterIndex + 1][phase], reference.rgb);
                psnr += m.psnr;
                ssim += m.ssim;
                deltaE += m.deltaE76;
                edge += m.edgeContrast;
                highPass += m.highPassResidualMse;
            }
            const double phases = static_cast<double>(kMotionPhases);
            const QualityMetrics average{psnr / phases, ssim / phases,
                deltaE / phases, edge / phases, highPass / phases};
            const double motionP50 = percentile(motionTimes[filterIndex], 0.50);
            const double motionP95 = percentile(motionTimes[filterIndex], 0.95);
            writeQualityRow(csv, "subpixel_motion", 1, filterNames[filterIndex],
                            average, filterIndex == 0 ? nearestVariance : bilinearVariance,
                            motionP50, motionP95);
        }
        std::ofstream raw(reportPrefix + "subpixel_motion.raw", std::ios::binary);
        if (!check(static_cast<bool>(raw), "subpixel visual artifact",
                   "could not open subpixel_motion.raw"))
            return false;
        for (size_t mode = 0; mode < motionIndices.size(); ++mode)
            for (const auto& frame : motionIndices[mode])
                if (!writeRawFrame(raw, frame))
                    return check(false, "subpixel visual artifact",
                                 "could not write subpixel motion frames");
    }
    std::printf("[enhanced_renderer] synthetic SSIM/PSNR/DeltaE/edge/high-pass suite passed; "
                "subpixel luminance variance ref=%.4f nearest=%.4f bilinear=%.4f\n",
                referenceVariance, nearestVariance, bilinearVariance);
    return true;
}

bool testParallelDeterminism() {
    RendererStatsScope statsScope;
    setGrayPalette();
    std::vector<std::vector<uint8_t>> textures;
    textures.reserve(64);
    std::vector<TriangleJob> jobs;
    jobs.reserve(64);
    for (uint32_t i = 0; i < 64; ++i) {
        textures.push_back(solidTexture(static_cast<uint8_t>(60 + i * 2)));
        const int x = 5 + static_cast<int>(i % 8) * 38;
        const int y = 5 + static_cast<int>(i / 8) * 22;
        jobs.push_back({makeTriangle({x, y, 5550, 0, 0},
                                     {x + 28, y, 5550, 0, 0},
                                     {x + 14, y + 18, 5550, 0, 0}),
                        textures.back().data()});
    }
    constexpr uint32_t kScales[] = {1, 2, 4};
    constexpr uint32_t kWorkerCounts[] = {2, 4, 8, 0};
    for (const uint32_t scale : kScales) {
        Surface serial(0);
        const Options serialOptions{scale, 1, VK_ENHANCED_FILTER_NEAREST, 1};
        if (!check(render(jobs, {}, serialOptions, serial), "parallel tiles",
                   "serial reference render failed"))
            return false;
        VoodkaEnhancedRendererStats serialStats{};
        if (!check(vk_enhanced_get_last_stats(&serialStats) != 0,
                   "parallel statistics", "serial counters were unavailable"))
            return false;
        constexpr uint32_t serialTileSize = 16;
        if (!check(serialStats.tile_count ==
                       tileGridCount(scale, serialTileSize),
                   "serial tile policy",
                   "single-worker frame used an unexpected tile grid"))
            return false;
        const auto serialPixels = serial.logicalPixels();
        for (int frame = 0; frame < 3; ++frame) {
            if (!check(render(jobs, {}, serialOptions, serial, false),
                       "frame barrier", "serial follow-up frame failed"))
                return false;
            if (!check(vk_enhanced_test_active_tasks() == 0 &&
                       serial.guardsIntact(), "frame barrier",
                       "serial endFrame returned with unfinished tile work"))
                return false;
        }

        for (const uint32_t workers : kWorkerCounts) {
            Surface parallel(0);
            const Options parallelOptions{
                scale, 1, VK_ENHANCED_FILTER_NEAREST, workers};
            if (!check(render(jobs, {}, parallelOptions, parallel),
                       "parallel tiles", "worker render failed"))
                return false;
            VoodkaEnhancedRendererStats parallelStats{};
            if (!check(vk_enhanced_get_last_stats(&parallelStats) != 0 &&
                       sameRenderCounts(serialStats, parallelStats),
                       "parallel statistics",
                       "coverage or texture-fetch counts changed with worker count"))
                return false;
            const uint32_t selectedTileSize =
                scale == VK_ENHANCED_MAX_SCALE &&
                        parallelStats.worker_count > 1
                    ? 32u : 16u;
            if (!check(parallelStats.tile_count ==
                           tileGridCount(scale, selectedTileSize),
                       "parallel tile policy",
                       "worker count did not select the measured tile grid"))
                return false;
            if (!check(vk_enhanced_active_workers() >= 1 &&
                       vk_enhanced_active_workers() <= VK_ENHANCED_MAX_WORKERS,
                       "parallel workers", "effective worker count exceeded the bound"))
                return false;
            const auto expectedPixels = parallel.logicalPixels();
            if (!check(expectedPixels == serialPixels, "parallel tiles",
                       "worker scheduling changed rendered pixels"))
                return false;
            for (int frame = 0; frame < 3; ++frame) {
                if (!check(render(jobs, {}, parallelOptions, parallel, false),
                           "frame barrier", "parallel follow-up frame failed"))
                    return false;
                if (!check(vk_enhanced_test_active_tasks() == 0 &&
                           parallel.guardsIntact(), "frame barrier",
                           "parallel endFrame returned with unfinished tile work"))
                    return false;
            }
        }
    }

    Surface failedPool(0);
    Options failureOptions{1, 1, VK_ENHANCED_FILTER_NEAREST, 4};
    failureOptions.failWorkerStart = true;
    if (!check(render(jobs, {}, failureOptions, failedPool),
               "serial fallback", "renderer rejected worker startup failure"))
        return false;
    if (!check(vk_enhanced_active_workers() == 1,
               "serial fallback", "failed pool did not select serial tile execution"))
        return false;
    Surface expected(0);
    if (!check(render(jobs, {}, {1, 1, VK_ENHANCED_FILTER_NEAREST, 1}, expected),
               "serial fallback", "serial reference render failed"))
        return false;
    return check(failedPool.logicalPixels() == expected.logicalPixels(),
                 "serial fallback", "worker startup failure changed the frame");
}

bool testFilterKernelBackendParity(const std::string& reportDirectory) {
    struct BackendReset {
        ~BackendReset() {
            vk_enhanced_set_filter_backend(VK_ENHANCED_SIMD_BACKEND_AUTO);
        }
    } resetBackend;

    setGrayPalette();
    std::ofstream parityCapture;
    if (!reportDirectory.empty()) {
        parityCapture.open(reportDirectory + "/simd_filter_parity.raw",
                           std::ios::binary | std::ios::trunc);
        if (!parityCapture)
            return check(false, "SIMD visual capture",
                         "could not create parity capture");
    }

    std::vector<uint8_t> base(256u * 256u);
    for (uint32_t y = 0; y < 256; ++y) {
        for (uint32_t x = 0; x < 256; ++x) {
            base[y * 256u + x] = static_cast<uint8_t>(
                (x * 13u + y * 29u + (x ^ (y * 3u))) & 0xffu);
        }
    }
    std::vector<uint8_t> mip128(128u * 128u * 3u);
    std::vector<uint8_t> mip64(64u * 64u * 3u);
    for (uint32_t y = 0; y < 128; ++y) {
        for (uint32_t x = 0; x < 128; ++x) {
            const size_t offset = (static_cast<size_t>(y) * 128u + x) * 3u;
            mip128[offset + 0] = static_cast<uint8_t>(x * 2u);
            mip128[offset + 1] = static_cast<uint8_t>(y * 2u);
            mip128[offset + 2] = static_cast<uint8_t>((x * 7u + y * 11u) & 0xffu);
        }
    }
    for (uint32_t y = 0; y < 64; ++y) {
        for (uint32_t x = 0; x < 64; ++x) {
            const size_t offset = (static_cast<size_t>(y) * 64u + x) * 3u;
            mip64[offset + 0] = static_cast<uint8_t>(x * 4u);
            mip64[offset + 1] = static_cast<uint8_t>(y * 4u);
            mip64[offset + 2] = static_cast<uint8_t>((x * 13u + y * 19u) & 0xffu);
        }
    }
    const VoodkaEnhancedMipLevelV1 mipLevels[2] = {
        {mip128.data(), mip128.size(), 128, 128, 128u * 3u,
         VK_ENHANCED_TEXEL_RGB8},
        {mip64.data(), mip64.size(), 64, 64, 64u * 3u,
         VK_ENHANCED_TEXEL_RGB8},
    };
    VoodkaEnhancedTextureViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENHANCED_TEXTURE_VIEW_VERSION_1;
    view.pixels = base.data();
    view.byte_length = base.size();
    view.width = 256;
    view.height = 256;
    view.row_stride = 256;
    view.format = VK_ENHANCED_TEXEL_INDEX8;
    view.palette_identity = 0x53494d4450415249ull;
    view.palette_epoch = 1;
    view.mip_levels = mipLevels;
    view.mip_level_count = 2;

    TriangleJob job{};
    job.input = makeTriangle({58, 54, 3400, 4, 4},
                             {260, 66, 11200, 250, 12},
                             {132, 190, 5200, 36, 252});
    job.texture = base.data();

    const uint32_t backends[] = {
        VK_ENHANCED_SIMD_BACKEND_SSE2,
        VK_ENHANCED_SIMD_BACKEND_AVX2,
    };
    const uint32_t filters[] = {
        VK_ENHANCED_SAMPLER_FILTER_NEAREST,
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR,
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR,
        VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
        VK_ENHANCED_SAMPLER_FILTER_EWA,
    };
    const auto imageChecksum = [](const std::vector<uint8_t>& pixels) {
        uint64_t hash = 1469598103934665603ull;
        for (uint8_t byte : pixels) {
            hash ^= byte;
            hash *= 1099511628211ull;
        }
        return hash;
    };
    for (uint32_t colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
         colorSpace <= VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT; ++colorSpace) {
        Options options{1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false,
                        colorSpace};
        for (uint32_t filter : filters) {
            const VoodkaEnhancedSamplerStateV1 sampler{
                sizeof(VoodkaEnhancedSamplerStateV1),
                VK_ENHANCED_SAMPLER_STATE_VERSION_1,
                filter,
                VK_ENHANCED_WRAP_REPEAT,
                VK_ENHANCED_WRAP_REPEAT};
            if (!check(vk_enhanced_set_filter_backend(
                           VK_ENHANCED_SIMD_BACKEND_SCALAR) != 0,
                       "SIMD scalar selection", "scalar backend unavailable"))
                return false;
            Surface scalarSurface(0);
            if (!check(renderWithView({job}, view, &sampler, options,
                                      scalarSurface),
                       "SIMD scalar render", "scalar fixture failed to render"))
                return false;
            const std::vector<uint8_t> scalarPixels =
                scalarSurface.logicalPixels();
            const uint64_t scalarChecksum = imageChecksum(scalarPixels);
            const bool captureMode =
                colorSpace == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB &&
                filter == VK_ENHANCED_SAMPLER_FILTER_TRILINEAR;
            if (captureMode && parityCapture.is_open() &&
                !writeRawFrame(parityCapture, scalarPixels))
                return check(false, "SIMD visual capture",
                             "could not write scalar reference frame");

            for (uint32_t backend : backends) {
                if (!vk_enhanced_filter_backend_available(backend)) continue;
                if (!check(vk_enhanced_set_filter_backend(backend) != 0,
                           "SIMD backend selection", "available backend rejected"))
                    return false;
                const uint64_t batchesBefore =
                    vk_enhanced_test_perspective_pair_batches();
                Surface simdSurface(0);
                if (!check(renderWithView({job}, view, &sampler, options,
                                          simdSurface),
                           "SIMD render", "filter fixture failed to render"))
                    return false;
                if ((filter == VK_ENHANCED_SAMPLER_FILTER_TRILINEAR ||
                     filter == VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC ||
                     filter == VK_ENHANCED_SAMPLER_FILTER_EWA) &&
                    !check(vk_enhanced_test_perspective_pair_batches() >
                               batchesBefore,
                           "SIMD perspective batch",
                           "steep-perspective fixture did not exercise the pair kernel"))
                    return false;
                if (!check(vk_enhanced_get_filter_backend() == backend &&
                               simdSurface.logicalPixels() == scalarPixels &&
                               imageChecksum(simdSurface.logicalPixels()) ==
                                   scalarChecksum,
                           "SIMD scalar parity",
                           "backend changed indexed output or active dispatch"))
                    return false;
                if (captureMode && parityCapture.is_open() &&
                    !writeRawFrame(parityCapture,
                                   simdSurface.logicalPixels()))
                    return check(false, "SIMD visual capture",
                                 "could not write SIMD comparison frame");
            }
            if (colorSpace == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB &&
                (filter == VK_ENHANCED_SAMPLER_FILTER_TRILINEAR ||
                 filter == VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC ||
                 filter == VK_ENHANCED_SAMPLER_FILTER_EWA)) {
                for (uint32_t backend : backends) {
                    if (!vk_enhanced_filter_backend_available(backend)) continue;
                    if (!check(vk_enhanced_set_filter_backend(
                                   VK_ENHANCED_SIMD_BACKEND_SCALAR) &&
                                   vk_enhanced_set_perspective_backend(backend),
                               "perspective-only backend selection",
                               "could not isolate perspective kernel"))
                        return false;
                    const uint64_t batchesBefore =
                        vk_enhanced_test_perspective_pair_batches();
                    Surface perspectiveSurface(0);
                    if (!check(renderWithView({job}, view, &sampler, options,
                                              perspectiveSurface),
                               "perspective-only render",
                               "isolated perspective fixture failed"))
                        return false;
                    if (!check(vk_enhanced_get_filter_backend() ==
                                   VK_ENHANCED_SIMD_BACKEND_SCALAR &&
                                   vk_enhanced_test_perspective_pair_batches() >
                                       batchesBefore &&
                                   perspectiveSurface.logicalPixels() ==
                                       scalarPixels,
                               "perspective-only scalar parity",
                               "isolated perspective kernel changed output"))
                        return false;
                }
            }
        }
    }
    if (!check(vk_enhanced_set_filter_backend(
                   VK_ENHANCED_SIMD_BACKEND_AUTO) != 0,
               "SIMD auto selection", "automatic backend rejected"))
        return false;
    const VoodkaEnhancedRendererOptions autoOptions{
        VK_ENHANCED_RENDERER_TILED, 1, 0, VK_ENHANCED_FILTER_BILINEAR,
        1, VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};
    if (!check(vk_enhanced_configure(&autoOptions) != 0 &&
                   vk_enhanced_get_filter_backend() ==
                       VK_ENHANCED_SIMD_BACKEND_SCALAR,
               "SIMD auto dispatch", "unmeasured kernel was selected automatically"))
        return false;
    if (parityCapture.is_open() && !parityCapture)
        return check(false, "SIMD visual capture", "capture write failed");
    std::puts("[enhanced_renderer] scalar/SSE2/AVX2 perspective batches and filter outputs match for nearest, bilinear, trilinear, anisotropic, and EWA modes in all color spaces");
    return true;
}

} // namespace

extern "C" void vk_get_palette(uint8_t* rgb768) {
    std::memcpy(rgb768, g_palette.data(), g_palette.size());
}

extern "C" void vk_tm_face(VoodkaRenderWorkerContext*,
                            const VoodkaRenderTriangle*,
                            const VoodkaRenderMaterial*) {
    const uint32_t ordinal = static_cast<uint32_t>(g_exactFallbackCalls++);
    if (g_exactFallbackTarget.pixels &&
        g_exactFallbackTarget.width != 0 &&
        g_exactFallbackTarget.height != 0 &&
        g_exactFallbackTarget.pitch >= g_exactFallbackTarget.width) {
        const size_t pixel = static_cast<size_t>(ordinal) %
            (static_cast<size_t>(g_exactFallbackTarget.width) *
             g_exactFallbackTarget.height);
        g_exactFallbackTarget.pixels[
            (pixel / g_exactFallbackTarget.width) *
                g_exactFallbackTarget.pitch +
            pixel % g_exactFallbackTarget.width] =
                static_cast<uint8_t>((ordinal * 37u + 11u) & 0xffu);
    }
}

extern "C" void vk_p1_draw_triangle(VoodkaRenderWorkerContext* worker,
                                      const VoodkaRenderTriangle* triangle,
                                      const VoodkaRenderMaterial* material) {
    ++g_projectedFallbackCalls[0];
    g_projectedFallbackOrder.push_back(triangle->attr0[0]);
    vk_tm_face(worker, triangle, material);
}

extern "C" void vk_p3_draw_triangle(VoodkaRenderWorkerContext* worker,
                                      const VoodkaRenderTriangle* triangle,
                                      const VoodkaRenderMaterial* material) {
    ++g_projectedFallbackCalls[1];
    g_projectedFallbackOrder.push_back(triangle->attr0[0]);
    vk_tm_face(worker, triangle, material);
}

extern "C" void vk_p4_draw_triangle(VoodkaRenderWorkerContext* worker,
                                      const VoodkaRenderTriangle* triangle,
                                      const VoodkaRenderMaterial* material) {
    ++g_projectedFallbackCalls[2];
    g_projectedFallbackOrder.push_back(triangle->attr0[0]);
    vk_tm_face(worker, triangle, material);
}

extern "C" void vk_p8_draw_triangle(VoodkaRenderWorkerContext* worker,
                                      const VoodkaRenderTriangle* triangle,
                                      const VoodkaRenderMaterial* material) {
    ++g_projectedFallbackCalls[3];
    g_projectedFallbackOrder.push_back(triangle->attr0[0]);
    vk_tm_face(worker, triangle, material);
}

int main(int argc, char** argv) {
    setGrayPalette();
    bool parallelOnly = false;
    std::string reportDirectory;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--parallel") == 0) {
            parallelOnly = true;
        } else if (std::strcmp(argv[i], "--serial") == 0) {
            parallelOnly = false;
        } else if (std::strcmp(argv[i], "--quality-report") == 0 && i + 1 < argc) {
            reportDirectory = argv[++i];
        } else {
            std::fprintf(stderr,
                         "usage: enhanced_renderer_selftest [--serial|--parallel] "
                         "[--quality-report existing-directory]\n");
            return 2;
        }
    }
    const bool ok = parallelOnly
        ? testParallelDeterminism()
        : testDepthBufferAndPainterOrder() &&
          testExactModeRemainsSeparate() &&
          testNearAndFrustumClipping() &&
          testSixClipPlanesAgainstDoubleReference() &&
          testTopLeftCoverage() &&
          testPerspectiveCorrectUv() &&
          testTextureWrapSeam() &&
          testTextureViewDimensionsAndSamplers() &&
          testPaletteAwareMipGeneration() &&
          testTrilinearMipSampling(reportDirectory) &&
          testAnisotropicMipSampling(reportDirectory) &&
          testEwaMipSampling(reportDirectory) &&
          testAnisotropicQualityBudgets(reportDirectory) &&
          testInvalidTextureViewsFallBack() &&
          testPaletteNormalizationEpochAndQuantizer() &&
          testPerspectivePlaneRecovery() &&
          testPerspectiveBlockErrorBudget() &&
          testDisplayAndLinearFiltering() &&
          testRenderResourceAdapters() &&
          testSceneFrameContract() &&
          testAllScenePresentationAdapter() &&
          testProjectedSceneAdapters() &&
          testFloatingSceneTransformAndCameraInput() &&
          testDepthProjectionNumericLimits() &&
          testDepthReorderedSceneMaterials() &&
          testDitherAndRgbaOutput(reportDirectory) &&
          testLegacySpriteLayerComposition() &&
          testGenericSpriteCommandSubmission() &&
          testGenericSpriteDepthAgainstGeometry() &&
          testProjectiveCameraSpriteSubmission() &&
          testPaletteFilterAndShading() &&
          testSpriteGeometryPaletteEdgeAgreement() &&
          testRenderStatistics() &&
          testCoverageAA() &&
          testTileBinMemoryPreflightFallback() &&
          testInternalResolutionAndPoint() &&
          testSyntheticFilterQuality(reportDirectory) &&
          testFilterKernelBackendParity(reportDirectory) &&
          testPreparedTriangleSetupTileParity() &&
          testGeometryMathContracts() &&
          testClipOutcodeCacheParity() &&
          testP4SceneSubmitProfile();
    if (!ok) return 1;
    if (g_exactFallbackCalls != 0) {
        std::fprintf(stderr, "[enhanced_renderer] unexpected exact fallback in synthetic cases\n");
        return 2;
    }
    std::puts("[enhanced_renderer] clipping, coverage, UVs, texture views, mip generation/cache, trilinear/anisotropic/EWA sampling and budgets, samplers, depth, "
              "palette spaces/epochs/quantization, ordered dithering/RGBA output, coverage AA statistics/fallback, scale, synthetic quality, "
              "and workers passed");
    return 0;
}
