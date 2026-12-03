#include "enhanced_renderer_test_support.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace voodka {
namespace test {
namespace enhanced_renderer {

std::array<uint8_t, 768> g_palette{};
int g_exactFallbackCalls = 0;
bool g_exactFallbackWriteFrameTarget = false;
std::array<int, 4> g_projectedFallbackCalls{};
std::vector<uint32_t> g_projectedFallbackOrder;
ExactFallbackTarget g_exactFallbackTarget{};

ScalarUvOracleScope::ScalarUvOracleScope(bool enabled) {
    vk_enhanced_test_set_scalar_uv_oracle(enabled ? 1 : 0);
}

ScalarUvOracleScope::~ScalarUvOracleScope() {
    vk_enhanced_test_set_scalar_uv_oracle(0);
}

ScalarLightingPairOracleScope::ScalarLightingPairOracleScope(bool enabled) {
    vk_enhanced_test_set_scalar_lighting_pair_oracle(enabled ? 1 : 0);
}

ScalarLightingPairOracleScope::~ScalarLightingPairOracleScope() {
    vk_enhanced_test_set_scalar_lighting_pair_oracle(0);
}

RendererStatsScope::RendererStatsScope() {
    vk_enhanced_set_stats_enabled(1);
}

RendererStatsScope::~RendererStatsScope() {
    vk_enhanced_set_stats_enabled(0);
}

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

bool check(bool condition, const char* name, const char* message) {
    if (condition) return true;
    std::fprintf(stderr, "[enhanced_renderer] %s: %s\n", name, message);
    return false;
}

Surface::Surface(uint8_t background)
    : storage(kGuardBytes + static_cast<size_t>(kPitch) * kHeight + kGuardBytes,
              kGuardValue),
      pixels(storage.data() + kGuardBytes),
      worker(std::make_unique<VoodkaRenderWorkerContext>()) {
    for (uint32_t y = 0; y < kHeight; ++y)
        std::fill_n(pixels + static_cast<size_t>(y) * kPitch, kWidth, background);
    frame.backbuffer = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(pixels));
    frame.palette = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(g_palette.data()));
    frame.width = kWidth;
    frame.height = kHeight;
    frame.pitch = kPitch;
    worker->frame = &frame;
    worker->scratch_bytes = VK_RENDER_WORKER_SCRATCH_BYTES;
}

uint8_t Surface::at(uint32_t x, uint32_t y) const {
    return pixels[static_cast<size_t>(y) * kPitch + x];
}

bool Surface::guardsIntact() const {
    if (!std::all_of(storage.begin(), storage.begin() + kGuardBytes,
                     [](uint8_t value) { return value == kGuardValue; }))
        return false;
    for (uint32_t y = 0; y < kHeight; ++y) {
        const uint8_t* padding = pixels + static_cast<size_t>(y) * kPitch + kWidth;
        if (!std::all_of(padding, padding + (kPitch - kWidth),
                         [](uint8_t value) { return value == kGuardValue; }))
            return false;
    }
    const uint8_t* tail = pixels + static_cast<size_t>(kPitch) * kHeight;
    return std::all_of(tail, storage.data() + storage.size(),
                       [](uint8_t value) { return value == kGuardValue; });
}

std::vector<uint8_t> Surface::logicalPixels() const {
    std::vector<uint8_t> result(static_cast<size_t>(kWidth) * kHeight);
    for (uint32_t y = 0; y < kHeight; ++y)
        std::memcpy(result.data() + static_cast<size_t>(y) * kWidth,
                    pixels + static_cast<size_t>(y) * kPitch, kWidth);
    return result;
}

VoodkaEnhancedRendererOptions rendererOptions(const Options& options) {
    return {VK_ENHANCED_RENDERER_TILED, options.scale, options.zbuffer,
            options.filter, options.workers, options.colorSpace};
}

bool render(const std::vector<TriangleJob>& triangles,
            const std::vector<PointJob>& points, const Options& options,
            Surface& surface, bool configureRenderer, uint32_t aaMode,
            uint32_t refinementBudget) {
    ScalarUvOracleScope scalarOracleScope(options.scalarUvOracle);
    ScalarLightingPairOracleScope scalarLightingPairOracleScope(
        options.scalarLightingPairOracle);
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

VoodkaEnhancedVertexInput makeVertex(const ProjectedVertex& vertex) {
    const int32_t x = static_cast<int32_t>(std::lround(
        (vertex.screenX - 160.0) * vertex.depth / 185.0));
    const int32_t y = static_cast<int32_t>(std::lround(
        (vertex.screenY - 100.0) * vertex.depth / 185.0));
    const uint32_t u = static_cast<uint32_t>(std::lround(vertex.u * 256.0)) & 0xffffu;
    const uint32_t v = static_cast<uint32_t>(std::lround(vertex.v * 256.0)) & 0xffffu;
    return {x, y, static_cast<int32_t>(vertex.depth - kDepthOffset), u | (v << 16)};
}

VoodkaEnhancedTriangleInput makeTriangle(const ProjectedVertex& a,
                                         const ProjectedVertex& b,
                                         const ProjectedVertex& c) {
    VoodkaEnhancedTriangleInput result{};
    result.vertex[0] = makeVertex(a);
    result.vertex[1] = makeVertex(b);
    result.vertex[2] = makeVertex(c);
    return result;
}

VoodkaEnhancedTriangleInput simpleTriangle(int depth, double u, double v) {
    return makeTriangle({kSimpleX[0], kSimpleY[0], depth, u, v},
                        {kSimpleX[1], kSimpleY[1], depth, u, v},
                        {kSimpleX[2], kSimpleY[2], depth, u, v});
}

} // namespace enhanced_renderer
} // namespace test
} // namespace voodka
