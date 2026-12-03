#ifndef VOODKA_ENHANCED_RENDERER_TEST_SUPPORT_H
#define VOODKA_ENHANCED_RENDERER_TEST_SUPPORT_H

#include "enhanced_renderer.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace voodka {
namespace test {
namespace enhanced_renderer {

constexpr uint32_t kWidth = VK_RENDER_WIDTH;
constexpr uint32_t kHeight = VK_RENDER_HEIGHT;
constexpr uint32_t kPitch = kWidth + 16;
constexpr size_t kGuardBytes = 32;
constexpr uint8_t kGuardValue = 0xa5;
constexpr double kDepthOffset = 185.0 * 16.0;
constexpr std::array<int, 3> kSimpleX{60, 260, 160};
constexpr std::array<int, 3> kSimpleY{60, 60, 160};

extern std::array<uint8_t, 768> g_palette;
extern int g_exactFallbackCalls;
extern bool g_exactFallbackWriteFrameTarget;
extern std::array<int, 4> g_projectedFallbackCalls;
extern std::vector<uint32_t> g_projectedFallbackOrder;

struct ExactFallbackTarget {
    uint8_t* pixels = nullptr;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t pitch = 0;
};

extern ExactFallbackTarget g_exactFallbackTarget;

void setGrayPalette();
void setFilterPalette();
void setVgaPalette();
std::vector<uint8_t> solidTexture(uint8_t color);
bool check(bool condition, const char* name, const char* message);

struct Surface {
    explicit Surface(uint8_t background);

    uint8_t at(uint32_t x, uint32_t y) const;
    bool guardsIntact() const;
    std::vector<uint8_t> logicalPixels() const;

    std::vector<uint8_t> storage;
    uint8_t* pixels = nullptr;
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
    bool scalarUvOracle = false;
    uint32_t colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
    bool scalarLightingPairOracle = false;
};

struct ScalarUvOracleScope {
    explicit ScalarUvOracleScope(bool enabled);
    ~ScalarUvOracleScope();
};

struct ScalarLightingPairOracleScope {
    explicit ScalarLightingPairOracleScope(bool enabled);
    ~ScalarLightingPairOracleScope();
};

struct RendererStatsScope {
    RendererStatsScope();
    ~RendererStatsScope();
};

bool sameRenderCounts(const VoodkaEnhancedRendererStats& a,
                      const VoodkaEnhancedRendererStats& b);
VoodkaEnhancedRendererOptions rendererOptions(const Options& options);
bool render(const std::vector<TriangleJob>& triangles,
            const std::vector<PointJob>& points, const Options& options,
            Surface& surface, bool configureRenderer = true,
            uint32_t aaMode = VK_ENHANCED_AA_NONE,
            uint32_t refinementBudget = 0);
bool renderWithView(const std::vector<TriangleJob>& triangles,
                    const VoodkaEnhancedTextureViewV1& textureView,
                    const VoodkaEnhancedSamplerStateV1* samplerState,
                    const Options& options, Surface& surface);
bool renderWithQualityPolicy(
    const std::vector<TriangleJob>& triangles,
    const std::vector<VoodkaEnhancedSamplerStateV2>& samplers,
    const VoodkaEnhancedTextureViewV1& textureView, uint64_t probeBudget,
    const Options& options, Surface& surface);
VoodkaEnhancedTextureViewV1 makeTextureView(
    const uint8_t* pixels, uint64_t byteLength, uint32_t width,
    uint32_t height, uint32_t rowStride);
VoodkaEnhancedSamplerStateV1 makeSampler(uint32_t filter, uint32_t wrapU,
                                         uint32_t wrapV);
VoodkaEnhancedSamplerStateV2 makeSamplerV2(uint32_t filter, uint32_t wrapU,
                                           uint32_t wrapV,
                                           uint32_t materialHint);
VoodkaEnhancedVertexInput makeVertex(const ProjectedVertex& vertex);
VoodkaEnhancedTriangleInput makeTriangle(const ProjectedVertex& a,
                                         const ProjectedVertex& b,
                                         const ProjectedVertex& c);
VoodkaEnhancedTriangleInput simpleTriangle(int depth, double u = 0.0,
                                           double v = 0.0);

bool runSpriteSelfTests();
bool runMipSamplingSelfTests(const std::string& reportDirectory);
bool runSceneAdapterSelfTests();
bool runSceneDepthSelfTests();
bool runLightingAaSelfTests();

} // namespace enhanced_renderer
} // namespace test
} // namespace voodka

#endif
