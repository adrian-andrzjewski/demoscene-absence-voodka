#ifndef VOODKA_ENHANCED_RENDERER_TEST_SUPPORT_H
#define VOODKA_ENHANCED_RENDERER_TEST_SUPPORT_H

#include "enhanced_renderer.h"

#include <array>
#include <cstdint>
#include <memory>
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
};

VoodkaEnhancedRendererOptions rendererOptions(const Options& options);
VoodkaEnhancedVertexInput makeVertex(const ProjectedVertex& vertex);
VoodkaEnhancedTriangleInput makeTriangle(const ProjectedVertex& a,
                                         const ProjectedVertex& b,
                                         const ProjectedVertex& c);
VoodkaEnhancedTriangleInput simpleTriangle(int depth, double u = 0.0,
                                           double v = 0.0);

bool runSpriteSelfTests();

} // namespace enhanced_renderer
} // namespace test
} // namespace voodka

#endif
