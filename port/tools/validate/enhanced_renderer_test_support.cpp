#include "enhanced_renderer_test_support.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace voodka {
namespace test {
namespace enhanced_renderer {

std::array<uint8_t, 768> g_palette{};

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
