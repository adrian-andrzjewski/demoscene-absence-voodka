#include "enhanced_renderer.h"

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
constexpr uint32_t kPitch = kWidth + 16;
constexpr size_t kGuardBytes = 32;
constexpr uint8_t kGuardValue = 0xa5;
constexpr double kDepthOffset = 185.0 * 16.0;
constexpr std::array<int, 3> kSimpleX{60, 260, 160};
constexpr std::array<int, 3> kSimpleY{60, 60, 160};

std::array<uint8_t, 768> g_palette{};
int g_exactFallbackCalls = 0;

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

struct Options {
    uint32_t scale = 1;
    uint32_t zbuffer = 0;
    uint32_t filter = VK_ENHANCED_FILTER_NEAREST;
    uint32_t workers = 1;
    bool failWorkerStart = false;
};

struct RendererStatsScope {
    RendererStatsScope() { vk_enhanced_set_stats_enabled(1); }
    ~RendererStatsScope() { vk_enhanced_set_stats_enabled(0); }
};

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

VoodkaEnhancedRendererOptions rendererOptions(const Options& options) {
    return {VK_ENHANCED_RENDERER_TILED, options.scale, options.zbuffer,
            options.filter, options.workers};
}

bool render(const std::vector<TriangleJob>& triangles,
            const std::vector<PointJob>& points,
            const Options& options, Surface& surface,
            bool configureRenderer = true) {
    if (configureRenderer) {
        if (options.failWorkerStart)
            vk_enhanced_test_fail_next_worker_start();
        const VoodkaEnhancedRendererOptions config = rendererOptions(options);
        if (!vk_enhanced_configure(&config)) return false;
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

bool testDepthBufferAndPainterOrder() {
    const auto nearTexture = solidTexture(180);
    const auto farTexture = solidTexture(60);
    const TriangleJob nearJob{simpleTriangle(3960), nearTexture.data()};
    const TriangleJob farJob{simpleTriangle(7960), farTexture.data()};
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
    const auto painter = drawOrder(nearThenFar, false);
    return check(painter.first && painter.second < depthA.second,
                 "painter order", "disabled z-buffer did not preserve last draw");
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

bool testInternalResolutionAndPoint() {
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
        pixels = surface.logicalPixels();
        return ok;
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

    Surface pointSurface(0);
    const std::vector<PointJob> points{
        {{0, 0, 2590}, {160, 100}, 64},
        {{0, 0, -2000}, {160, 100}, 64}, // behind the near plane
        {{200000, 0, 2590}, {400, 100}, 64}, // outside the right plane
    };
    if (!check(render({}, points, {}, pointSurface), "point path",
               "point render touched a framebuffer guard"))
        return false;
    return check(pointSurface.at(160, 100) == 64, "point path",
                 "camera-space point was not projected into the framebuffer");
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

} // namespace

extern "C" void vk_get_palette(uint8_t* rgb768) {
    std::memcpy(rgb768, g_palette.data(), g_palette.size());
}

extern "C" void vk_tm_face(VoodkaRenderWorkerContext*,
                            const VoodkaRenderTriangle*,
                            const VoodkaRenderMaterial*) {
    ++g_exactFallbackCalls;
}

int main(int argc, char** argv) {
    setGrayPalette();
    const bool parallelOnly = argc == 2 && std::strcmp(argv[1], "--parallel") == 0;
    const bool ok = parallelOnly
        ? testParallelDeterminism()
        : testExactModeRemainsSeparate() &&
          testNearAndFrustumClipping() &&
          testTopLeftCoverage() &&
          testPerspectiveCorrectUv() &&
          testTextureWrapSeam() &&
          testDepthBufferAndPainterOrder() &&
          testPaletteFilterAndShading() &&
          testRenderStatistics() &&
          testInternalResolutionAndPoint();
    if (!ok) return 1;
    if (g_exactFallbackCalls != 0) {
        std::fprintf(stderr, "[enhanced_renderer] unexpected exact fallback in synthetic cases\n");
        return 2;
    }
    std::puts("[enhanced_renderer] clipping, coverage, UVs, depth, palette, statistics, scale, and workers passed");
    return 0;
}
