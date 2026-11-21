#include "enhanced_renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kWidth = VK_RENDER_WIDTH;
constexpr uint32_t kHeight = VK_RENDER_HEIGHT;
constexpr uint32_t kReferenceGrid = 32;
constexpr int32_t kDepthOffset = 185 * 16;
constexpr int32_t kDepth = 5550;
constexpr uint8_t kGuard = 0xa5;

std::array<uint8_t, 768> g_palette{};
int g_fallbackCalls = 0;

void setGrayPalette() {
    for (uint32_t i = 0; i < 256; ++i) {
        g_palette[i * 3 + 0] = static_cast<uint8_t>(i);
        g_palette[i * 3 + 1] = static_cast<uint8_t>(i);
        g_palette[i * 3 + 2] = static_cast<uint8_t>(i);
    }
}

struct Surface {
    explicit Surface(uint8_t background = 0)
        : storage(32 + static_cast<size_t>(kWidth) * kHeight + 32, kGuard),
          pixels(storage.data() + 32), worker(std::make_unique<VoodkaRenderWorkerContext>()) {
        std::fill_n(pixels, static_cast<size_t>(kWidth) * kHeight, background);
        frame.backbuffer = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(pixels));
        frame.palette = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(g_palette.data()));
        frame.width = kWidth;
        frame.height = kHeight;
        frame.pitch = kWidth;
        worker->frame = &frame;
        worker->scratch_bytes = VK_RENDER_WORKER_SCRATCH_BYTES;
    }

    bool guardsIntact() const {
        return std::all_of(storage.begin(), storage.begin() + 32,
                           [](uint8_t value) { return value == kGuard; }) &&
               std::all_of(storage.end() - 32, storage.end(),
                           [](uint8_t value) { return value == kGuard; });
    }

    uint8_t at(uint32_t x, uint32_t y) const {
        return pixels[static_cast<size_t>(y) * kWidth + x];
    }

    std::vector<uint8_t> image() const {
        return std::vector<uint8_t>(pixels, pixels +
                                    static_cast<size_t>(kWidth) * kHeight);
    }

    std::vector<uint8_t> storage;
    uint8_t* pixels;
    VoodkaRenderFrameContext frame{};
    std::unique_ptr<VoodkaRenderWorkerContext> worker;
};

struct ScreenPoint {
    double x = 0.0;
    double y = 0.0;
};

struct Triangle {
    VoodkaEnhancedTriangleInput input{};
    std::array<ScreenPoint, 3> projected{};
};

struct TriangleJob {
    VoodkaEnhancedTriangleInput input{};
    const uint8_t* texture = nullptr;
};

struct Fixture {
    const char* name;
    std::array<ScreenPoint, 3> points;
};

struct PerspectiveVertex {
    double x;
    double y;
    double depth;
    double u;
    double v;
};

struct FixedPoint {
    int64_t x = 0;
    int64_t y = 0;
};

struct QualityMetrics {
    double boundaryCoverageMae = 0.0;
    double boundaryColorMae = 0.0;
    double psnr = 0.0;
    double ssim = 0.0;
    double meanDeltaE76 = 0.0;
    double edgeContrastRatio = 0.0;
    double thinFeatureRecall = 0.0;
    uint64_t boundaryPixels = 0;
    uint64_t thinReferencePixels = 0;
};

Triangle makeTriangle(const std::array<ScreenPoint, 3>& points,
                      int32_t depth = kDepth) {
    Triangle result{};
    for (uint32_t i = 0; i < 3; ++i) {
        const int32_t cameraX = static_cast<int32_t>(std::llround(
            (points[i].x - 160.0) * depth / 185.0));
        const int32_t cameraY = static_cast<int32_t>(std::llround(
            (points[i].y - 100.0) * depth / 185.0));
        result.input.vertex[i] = {
            cameraX, cameraY, depth - kDepthOffset, 0};
        const double projectedDepth =
            static_cast<double>(result.input.vertex[i].camera_z) + kDepthOffset;
        result.projected[i] = {
            160.0 + 185.0 * cameraX / projectedDepth,
            100.0 + 185.0 * cameraY / projectedDepth};
    }
    return result;
}

Triangle makePerspectiveTriangle(
    const std::array<PerspectiveVertex, 3>& vertices) {
    Triangle result{};
    for (size_t i = 0; i < vertices.size(); ++i) {
        const PerspectiveVertex& source = vertices[i];
        const int32_t cameraX = static_cast<int32_t>(std::llround(
            (source.x - 160.0) * source.depth / 185.0));
        const int32_t cameraY = static_cast<int32_t>(std::llround(
            (source.y - 100.0) * source.depth / 185.0));
        const int32_t cameraZ = static_cast<int32_t>(std::llround(
            source.depth - kDepthOffset));
        const uint32_t u = static_cast<uint32_t>(std::llround(
            source.u * 256.0)) & 0xffffu;
        const uint32_t v = static_cast<uint32_t>(std::llround(
            source.v * 256.0)) & 0xffffu;
        result.input.vertex[i] = {
            cameraX, cameraY, cameraZ, u | (v << 16)};
        const double depth = static_cast<double>(cameraZ) + kDepthOffset;
        result.projected[i] = {
            160.0 + 185.0 * cameraX / depth,
            100.0 + 185.0 * cameraY / depth};
    }
    return result;
}

TriangleJob makeJob(const Triangle& triangle, const uint8_t* texture) {
    TriangleJob job{};
    job.input = triangle.input;
    job.texture = texture;
    return job;
}

VoodkaEnhancedRendererOptions optionsForScale(uint32_t scale,
                                              uint32_t zbuffer = 0,
                                              uint32_t workers = 1) {
    return {VK_ENHANCED_RENDERER_TILED, scale, zbuffer,
            VK_ENHANCED_FILTER_NEAREST, workers,
            VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
}

bool render(const std::vector<TriangleJob>& jobs, uint32_t scale,
            uint32_t zbuffer, Surface& surface, bool configure = true,
            uint32_t workers = 1,
            uint32_t aaMode = VK_ENHANCED_AA_NONE,
            uint32_t colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY,
            uint32_t refinementBudget = 0) {
    if (configure) {
        const VoodkaEnhancedAAConfigV1 aaConfig{
            sizeof(VoodkaEnhancedAAConfigV1),
            VK_ENHANCED_AA_CONFIG_VERSION_1,
            aaMode,
            VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
                VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
            refinementBudget, 0};
        VoodkaEnhancedRendererOptions options =
            optionsForScale(scale, zbuffer, workers);
        options.color_space = colorSpace;
        const bool configured =
            aaMode == VK_ENHANCED_AA_COVERAGE4 ||
                    aaMode == VK_ENHANCED_AA_ADAPTIVE
            ? vk_enhanced_configure(&options) &&
                  vk_enhanced_configure_aa_v1(&aaConfig)
            : vk_enhanced_configure_aa_v1(&aaConfig) &&
                  vk_enhanced_configure(&options);
        if (!configured) return false;
    }
    if (!vk_enhanced_begin_frame(&surface.frame, surface.worker.get()))
        return false;
    for (const TriangleJob& job : jobs) {
        VoodkaRenderTriangle exact{};
        exact.flags = 1;
        VoodkaRenderMaterial material{};
        material.texture0 = job.texture;
        vk_enhanced_submit_triangle(surface.worker.get(), &exact,
                                    &material, &job.input);
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    return surface.guardsIntact();
}

int64_t edge(const FixedPoint& a, const FixedPoint& b,
             int64_t px, int64_t py) {
    return (b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x);
}

bool topLeft(const FixedPoint& a, const FixedPoint& b) {
    const int64_t dx = b.x - a.x;
    const int64_t dy = b.y - a.y;
    return dy < 0 || (dy == 0 && dx > 0);
}

std::array<FixedPoint, 3> fixedTriangle(const Triangle& triangle) {
    std::array<FixedPoint, 3> result{};
    for (size_t i = 0; i < 3; ++i) {
        // The enhanced rasterizer stores projected positions in 24.8 form at
        // the internal scale. A 512-unit logical pixel preserves scale 2's
        // exact vertex quantization for this independent oracle.
        result[i].x = std::llround(triangle.projected[i].x * 512.0);
        result[i].y = std::llround(triangle.projected[i].y * 512.0);
    }
    int64_t area = edge(result[0], result[1], result[2].x, result[2].y);
    if (area < 0) std::swap(result[1], result[2]);
    return result;
}

bool covered(const std::array<FixedPoint, 3>& p,
             int64_t x, int64_t y) {
    const bool tl0 = topLeft(p[1], p[2]);
    const bool tl1 = topLeft(p[2], p[0]);
    const bool tl2 = topLeft(p[0], p[1]);
    const int64_t e0 = edge(p[1], p[2], x, y);
    const int64_t e1 = edge(p[2], p[0], x, y);
    const int64_t e2 = edge(p[0], p[1], x, y);
    return (e0 > 0 || (e0 == 0 && tl0)) &&
           (e1 > 0 || (e1 == 0 && tl1)) &&
           (e2 > 0 || (e2 == 0 && tl2));
}

std::vector<double> supersampledCoverage(const Triangle& triangle) {
    const auto fixed = fixedTriangle(triangle);
    std::vector<double> result(static_cast<size_t>(kWidth) * kHeight, 0.0);
    const int64_t minX = std::max<int64_t>(0,
        std::min({fixed[0].x, fixed[1].x, fixed[2].x}) / 512 - 1);
    const int64_t maxX = std::min<int64_t>(kWidth - 1,
        std::max({fixed[0].x, fixed[1].x, fixed[2].x}) / 512 + 1);
    const int64_t minY = std::max<int64_t>(0,
        std::min({fixed[0].y, fixed[1].y, fixed[2].y}) / 512 - 1);
    const int64_t maxY = std::min<int64_t>(kHeight - 1,
        std::max({fixed[0].y, fixed[1].y, fixed[2].y}) / 512 + 1);
    if (edge(fixed[0], fixed[1], fixed[2].x, fixed[2].y) <= 0 ||
        minX > maxX || minY > maxY)
        return result;

    constexpr int64_t sampleStep = 512 / kReferenceGrid;
    constexpr int64_t sampleOffset = sampleStep / 2;
    constexpr uint32_t sampleCount = kReferenceGrid * kReferenceGrid;
    for (int64_t y = minY; y <= maxY; ++y) {
        for (int64_t x = minX; x <= maxX; ++x) {
            uint32_t count = 0;
            for (uint32_t sy = 0; sy < kReferenceGrid; ++sy) {
                const int64_t py = y * 512 + sampleOffset + sy * sampleStep;
                for (uint32_t sx = 0; sx < kReferenceGrid; ++sx) {
                    const int64_t px = x * 512 + sampleOffset + sx * sampleStep;
                    count += covered(fixed, px, py) ? 1u : 0u;
                }
            }
            result[static_cast<size_t>(y) * kWidth + x] =
                static_cast<double>(count) / sampleCount;
        }
    }
    return result;
}

double grayToLabL(double gray) {
    const double encoded = std::clamp(gray, 0.0, 1.0);
    const double linear = encoded <= 0.04045
        ? encoded / 12.92
        : std::pow((encoded + 0.055) / 1.055, 2.4);
    const double f = linear > 0.008856451679035631
        ? std::cbrt(linear)
        : (7.787037037037037 * linear + 16.0 / 116.0);
    return 116.0 * f - 16.0;
}

uint8_t independentFlatShade(const VoodkaEnhancedTriangleInput& input);

uint8_t expectedInteriorIntensity(
    const VoodkaEnhancedTriangleInput& input) {
    const uint8_t shade = independentFlatShade(input);
    const double factor = 0.25 + 0.75 * shade / 15.0;
    return static_cast<uint8_t>(std::lround(255.0 * factor));
}

QualityMetrics compare(const std::vector<uint8_t>& candidate,
                       const std::vector<double>& reference,
                       uint8_t knownInterior = 0) {
    QualityMetrics metrics{};
    uint8_t interior = 0;
    for (size_t i = 0; i < reference.size(); ++i)
        if (reference[i] >= 0.999)
            interior = std::max(interior, candidate[i]);
    if (interior == 0) interior = knownInterior;
    if (interior == 0)
        interior = *std::max_element(candidate.begin(), candidate.end());
    if (interior == 0) return metrics;

    std::vector<double> actual(reference.size());
    std::vector<double> expected(reference.size());
    double boundaryError = 0.0;
    double boundaryColorError = 0.0;
    double deltaE = 0.0;
    double squaredError = 0.0;
    uint64_t matchedThin = 0;
    double actualGradient = 0.0;
    double expectedGradient = 0.0;
    for (size_t i = 0; i < reference.size(); ++i) {
        actual[i] = std::clamp(static_cast<double>(candidate[i]) / interior,
                               0.0, 1.0);
        expected[i] = reference[i];
        const double error = std::abs(actual[i] - expected[i]);
        squaredError += error * error;
        if (reference[i] > 0.0 && candidate[i] != 0) ++matchedThin;
        if (reference[i] > 0.0 && reference[i] < 1.0) {
            ++metrics.boundaryPixels;
            boundaryError += error;
            boundaryColorError += std::abs(candidate[i] - interior * reference[i]);
            deltaE += std::abs(grayToLabL(actual[i]) - grayToLabL(expected[i]));
        }
    }
    const double boundaryCount = std::max<uint64_t>(metrics.boundaryPixels, 1);
    metrics.boundaryCoverageMae = boundaryError / boundaryCount;
    metrics.boundaryColorMae = boundaryColorError / boundaryCount;
    metrics.meanDeltaE76 = deltaE / boundaryCount;
    metrics.thinReferencePixels = static_cast<uint64_t>(std::count_if(
        reference.begin(), reference.end(), [](double value) { return value > 0.0; }));
    metrics.thinFeatureRecall = metrics.thinReferencePixels == 0 ? 1.0
        : static_cast<double>(matchedThin) / metrics.thinReferencePixels;
    const double mse = squaredError / reference.size();
    metrics.psnr = mse <= 1.0e-16 ? 100.0 : 20.0 * std::log10(1.0 / std::sqrt(mse));

    constexpr uint32_t block = 8;
    constexpr double c1 = 0.01 * 0.01;
    constexpr double c2 = 0.03 * 0.03;
    double ssimSum = 0.0;
    uint64_t ssimWindows = 0;
    for (uint32_t y0 = 0; y0 < kHeight; y0 += block) {
        for (uint32_t x0 = 0; x0 < kWidth; x0 += block) {
            double meanA = 0.0, meanB = 0.0;
            uint32_t n = 0;
            for (uint32_t y = y0; y < std::min(y0 + block, kHeight); ++y)
                for (uint32_t x = x0; x < std::min(x0 + block, kWidth); ++x) {
                    const size_t i = static_cast<size_t>(y) * kWidth + x;
                    meanA += actual[i];
                    meanB += expected[i];
                    ++n;
                }
            meanA /= n;
            meanB /= n;
            double varA = 0.0, varB = 0.0, covariance = 0.0;
            for (uint32_t y = y0; y < std::min(y0 + block, kHeight); ++y)
                for (uint32_t x = x0; x < std::min(x0 + block, kWidth); ++x) {
                    const size_t i = static_cast<size_t>(y) * kWidth + x;
                    const double da = actual[i] - meanA;
                    const double db = expected[i] - meanB;
                    varA += da * da;
                    varB += db * db;
                    covariance += da * db;
                }
            const double divisor = std::max<uint32_t>(n - 1, 1);
            varA /= divisor;
            varB /= divisor;
            covariance /= divisor;
            ssimSum += ((2.0 * meanA * meanB + c1) *
                        (2.0 * covariance + c2)) /
                       ((meanA * meanA + meanB * meanB + c1) *
                        (varA + varB + c2));
            ++ssimWindows;
        }
    }
    metrics.ssim = ssimWindows == 0 ? 1.0 : ssimSum / ssimWindows;

    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x) {
            const size_t i = static_cast<size_t>(y) * kWidth + x;
            if (x + 1 < kWidth) {
                const size_t right = i + 1;
                actualGradient += std::abs(actual[right] - actual[i]);
                expectedGradient += std::abs(expected[right] - expected[i]);
            }
            if (y + 1 < kHeight) {
                const size_t below = i + kWidth;
                actualGradient += std::abs(actual[below] - actual[i]);
                expectedGradient += std::abs(expected[below] - expected[i]);
            }
        }
    }
    metrics.edgeContrastRatio = expectedGradient == 0.0 ? 1.0
        : actualGradient / expectedGradient;
    return metrics;
}

uint8_t independentFlatShade(const VoodkaEnhancedTriangleInput& input) {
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
    if (length < 1.0) return 15;
    const double diffuse = std::abs((-0.20 * nx + 0.30 * ny - 0.93 * nz) /
                                    length);
    return static_cast<uint8_t>(std::lround((0.25 + 0.75 * diffuse) * 15.0));
}

std::vector<double> supersampledPerspectiveColor(
    const Triangle& triangle, const std::vector<uint8_t>& texture,
    std::vector<double>& coverage) {
    const auto fixed = fixedTriangle(triangle);
    coverage = supersampledCoverage(triangle);
    std::vector<double> result(coverage.size(), 0.0);
    const int64_t minX = std::max<int64_t>(0,
        std::min({fixed[0].x, fixed[1].x, fixed[2].x}) / 512 - 1);
    const int64_t maxX = std::min<int64_t>(kWidth - 1,
        std::max({fixed[0].x, fixed[1].x, fixed[2].x}) / 512 + 1);
    const int64_t minY = std::max<int64_t>(0,
        std::min({fixed[0].y, fixed[1].y, fixed[2].y}) / 512 - 1);
    const int64_t maxY = std::min<int64_t>(kHeight - 1,
        std::max({fixed[0].y, fixed[1].y, fixed[2].y}) / 512 + 1);
    constexpr int64_t sampleStep = 512 / kReferenceGrid;
    constexpr int64_t sampleOffset = sampleStep / 2;
    constexpr uint32_t sampleCount = kReferenceGrid * kReferenceGrid;
    const std::array<FixedPoint, 3> projectedFixed{{
        {static_cast<int64_t>(std::llround(triangle.projected[0].x * 512.0)),
         static_cast<int64_t>(std::llround(triangle.projected[0].y * 512.0))},
        {static_cast<int64_t>(std::llround(triangle.projected[1].x * 512.0)),
         static_cast<int64_t>(std::llround(triangle.projected[1].y * 512.0))},
        {static_cast<int64_t>(std::llround(triangle.projected[2].x * 512.0)),
         static_cast<int64_t>(std::llround(triangle.projected[2].y * 512.0))},
    }};
    const double area = static_cast<double>(edge(
        projectedFixed[0], projectedFixed[1], projectedFixed[2].x,
        projectedFixed[2].y));
    if (area == 0.0 || minX > maxX || minY > maxY) return result;
    const uint8_t shade = independentFlatShade(triangle.input);
    const double shadeFactor = 0.25 + 0.75 * shade / 15.0;

    for (int64_t y = minY; y <= maxY; ++y) {
        for (int64_t x = minX; x <= maxX; ++x) {
            double colorSum = 0.0;
            for (uint32_t sy = 0; sy < kReferenceGrid; ++sy) {
                const int64_t py = y * 512 + sampleOffset + sy * sampleStep;
                for (uint32_t sx = 0; sx < kReferenceGrid; ++sx) {
                    const int64_t px = x * 512 + sampleOffset + sx * sampleStep;
                    if (!covered(fixed, px, py)) continue;
                    const double w0 = static_cast<double>(edge(
                        projectedFixed[1], projectedFixed[2], px, py)) / area;
                    const double w1 = static_cast<double>(edge(
                        projectedFixed[2], projectedFixed[0], px, py)) / area;
                    const double w2 = 1.0 - w0 - w1;
                    double reciprocalDepth = 0.0;
                    double uOverDepth = 0.0;
                    double vOverDepth = 0.0;
                    const std::array<double, 3> weights{w0, w1, w2};
                    for (size_t i = 0; i < 3; ++i) {
                        const auto& vertex = triangle.input.vertex[i];
                        const double depth = vertex.camera_z + kDepthOffset;
                        const double u =
                            static_cast<double>(vertex.uv_8_8 & 0xffffu) / 256.0;
                        const double v =
                            static_cast<double>(vertex.uv_8_8 >> 16) / 256.0;
                        reciprocalDepth += weights[i] / depth;
                        uOverDepth += weights[i] * u / depth;
                        vOverDepth += weights[i] * v / depth;
                    }
                    if (reciprocalDepth <= 0.0) continue;
                    const uint32_t tx = static_cast<uint32_t>(std::clamp(
                        std::floor(uOverDepth / reciprocalDepth), 0.0, 255.0));
                    const uint32_t ty = static_cast<uint32_t>(std::clamp(
                        std::floor(vOverDepth / reciprocalDepth), 0.0, 255.0));
                    const uint8_t texel = texture[ty * 256u + tx];
                    colorSum += std::lround(texel * shadeFactor);
                }
            }
            result[static_cast<size_t>(y) * kWidth + x] = colorSum / sampleCount;
        }
    }
    return result;
}

QualityMetrics comparePerspectiveColor(
    const std::vector<uint8_t>& candidate,
    const std::vector<double>& expectedColor,
    const std::vector<double>& coverage) {
    QualityMetrics metrics{};
    std::vector<double> actual(candidate.size());
    std::vector<double> expected(expectedColor.size());
    double squaredError = 0.0;
    double boundaryColorError = 0.0;
    double deltaE = 0.0;
    double actualGradient = 0.0;
    double expectedGradient = 0.0;
    for (size_t i = 0; i < candidate.size(); ++i) {
        actual[i] = static_cast<double>(candidate[i]) / 255.0;
        expected[i] = expectedColor[i] / 255.0;
        const double error = actual[i] - expected[i];
        squaredError += error * error;
        if (coverage[i] > 0.0 && coverage[i] < 1.0) {
            ++metrics.boundaryPixels;
            boundaryColorError += std::abs(candidate[i] - expectedColor[i]);
            deltaE += std::abs(grayToLabL(actual[i]) -
                               grayToLabL(expected[i]));
        }
        if (coverage[i] > 0.0 && candidate[i] != 0) ++metrics.thinReferencePixels;
    }
    const double boundaryCount = std::max<uint64_t>(metrics.boundaryPixels, 1);
    metrics.boundaryColorMae = boundaryColorError / boundaryCount;
    metrics.meanDeltaE76 = deltaE / boundaryCount;
    const double mse = squaredError / candidate.size();
    metrics.psnr = mse <= 1.0e-16 ? 100.0
        : 20.0 * std::log10(1.0 / std::sqrt(mse));

    constexpr uint32_t block = 8;
    constexpr double c1 = 0.01 * 0.01;
    constexpr double c2 = 0.03 * 0.03;
    double ssimSum = 0.0;
    uint64_t ssimWindows = 0;
    for (uint32_t y0 = 0; y0 < kHeight; y0 += block) {
        for (uint32_t x0 = 0; x0 < kWidth; x0 += block) {
            double meanA = 0.0, meanB = 0.0;
            uint32_t n = 0;
            for (uint32_t y = y0; y < std::min(y0 + block, kHeight); ++y)
                for (uint32_t x = x0; x < std::min(x0 + block, kWidth); ++x) {
                    const size_t i = static_cast<size_t>(y) * kWidth + x;
                    meanA += actual[i];
                    meanB += expected[i];
                    ++n;
                }
            meanA /= n;
            meanB /= n;
            double varA = 0.0, varB = 0.0, covariance = 0.0;
            for (uint32_t y = y0; y < std::min(y0 + block, kHeight); ++y)
                for (uint32_t x = x0; x < std::min(x0 + block, kWidth); ++x) {
                    const size_t i = static_cast<size_t>(y) * kWidth + x;
                    const double da = actual[i] - meanA;
                    const double db = expected[i] - meanB;
                    varA += da * da;
                    varB += db * db;
                    covariance += da * db;
                }
            const double divisor = std::max<uint32_t>(n - 1, 1);
            varA /= divisor;
            varB /= divisor;
            covariance /= divisor;
            ssimSum += ((2.0 * meanA * meanB + c1) *
                        (2.0 * covariance + c2)) /
                       ((meanA * meanA + meanB * meanB + c1) *
                        (varA + varB + c2));
            ++ssimWindows;
        }
    }
    metrics.ssim = ssimWindows == 0 ? 1.0 : ssimSum / ssimWindows;
    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x) {
            const size_t i = static_cast<size_t>(y) * kWidth + x;
            if (x + 1 < kWidth) {
                actualGradient += std::abs(actual[i + 1] - actual[i]);
                expectedGradient += std::abs(expected[i + 1] - expected[i]);
            }
            if (y + 1 < kHeight) {
                actualGradient += std::abs(actual[i + kWidth] - actual[i]);
                expectedGradient += std::abs(expected[i + kWidth] - expected[i]);
            }
        }
    }
    metrics.edgeContrastRatio = expectedGradient == 0.0 ? 1.0
        : actualGradient / expectedGradient;
    return metrics;
}

void writeRecord(const std::string& path, const std::vector<uint8_t>& pixels) {
    std::ofstream output(path, std::ios::binary);
    output.write(reinterpret_cast<const char*>(pixels.data()), pixels.size());
    output.write(reinterpret_cast<const char*>(g_palette.data()), g_palette.size());
}

bool renderAtScale(const Triangle& triangle, uint32_t scale,
                   std::vector<uint8_t>& output) {
    auto texture = std::vector<uint8_t>(256u * 256u, 255);
    Surface surface;
    if (!render({makeJob(triangle, texture.data())}, scale, 0, surface))
        return false;
    output = surface.image();
    return true;
}

bool renderCoverage4Texture(const Triangle& triangle, const uint8_t* texture,
                            std::vector<uint8_t>& output,
                            uint32_t workers = 1,
                            uint32_t colorSpace =
                                VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) {
    Surface surface;
    // Keep scale=1 here to assert that geometry AA policy is independent of
    // the public supersampling option.
    if (!render({makeJob(triangle, texture)}, 1, 0, surface, true,
                workers, VK_ENHANCED_AA_COVERAGE4, colorSpace))
        return false;
    output = surface.image();
    return true;
}

bool renderAtCoverage4(const Triangle& triangle,
                       std::vector<uint8_t>& output,
                       uint32_t workers = 1,
                       uint32_t colorSpace =
                           VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) {
    const std::vector<uint8_t> texture(256u * 256u, 255);
    return renderCoverage4Texture(triangle, texture.data(), output, workers,
                                  colorSpace);
}

bool renderAtAdaptive(const Triangle& triangle,
                      std::vector<uint8_t>& output,
                      uint32_t workers = 1,
                      uint32_t colorSpace =
                          VK_ENHANCED_COLOR_SPACE_COMPATIBILITY,
                      uint32_t refinementBudget = 262144) {
    const std::vector<uint8_t> texture(256u * 256u, 255);
    Surface surface;
    if (!render({makeJob(triangle, texture.data())}, 1, 0, surface, true,
                workers, VK_ENHANCED_AA_ADAPTIVE, colorSpace,
                refinementBudget))
        return false;
    output = surface.image();
    return true;
}

bool renderCoverageJobs(const std::vector<TriangleJob>& jobs,
                        uint32_t zbuffer, Surface& surface,
                        uint32_t workers = 1) {
    return render(jobs, 1, zbuffer, surface, true, workers,
                  VK_ENHANCED_AA_COVERAGE4);
}

bool testPerspectiveAttributes() {
    std::vector<uint8_t> gradient(256u * 256u);
    for (uint32_t y = 0; y < 256; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            gradient[y * 256 + x] = static_cast<uint8_t>(x);
    const std::array<PerspectiveVertex, 3> vertices{{
        {20, 20, 2000, 0, 0},
        {300, 20, 8000, 200, 0},
        {160, 190, 4000, 200, 0},
    }};
    const Triangle triangle = makePerspectiveTriangle(vertices);
    Surface surface;
    if (!render({makeJob(triangle, gradient.data())}, 2, 0, surface))
        return false;

    const double px = 160.5;
    const double py = 90.5;
    const auto& p = triangle.projected;
    const double area = (p[1].x - p[0].x) * (p[2].y - p[0].y) -
                        (p[1].y - p[0].y) * (p[2].x - p[0].x);
    const double w0 = ((p[1].x - px) * (p[2].y - py) -
                       (p[1].y - py) * (p[2].x - px)) / area;
    const double w1 = ((p[2].x - px) * (p[0].y - py) -
                       (p[2].y - py) * (p[0].x - px)) / area;
    const double w2 = 1.0 - w0 - w1;
    double reciprocalDepth = 0.0;
    double uOverDepth = 0.0;
    double affineU = 0.0;
    for (size_t i = 0; i < 3; ++i) {
        const auto& vertex = triangle.input.vertex[i];
        const double depth = vertex.camera_z + kDepthOffset;
        const double u = static_cast<double>(vertex.uv_8_8 & 0xffffu) / 256.0;
        const double weight = i == 0 ? w0 : i == 1 ? w1 : w2;
        reciprocalDepth += weight / depth;
        uOverDepth += weight * u / depth;
        affineU += weight * u;
    }
    const double perspectiveU = uOverDepth / reciprocalDepth;
    const double rendered = surface.at(160, 90);
    return std::isfinite(perspectiveU) && perspectiveU >= 55.0 &&
           perspectiveU <= 110.0 && std::abs(rendered - perspectiveU) < 45.0 &&
           std::abs(rendered - affineU) > 20.0;
}

bool runPerspectiveColorOracle(const std::string& reportDirectory) {
    std::vector<uint8_t> gradient(256u * 256u);
    for (uint32_t y = 0; y < 256; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            gradient[y * 256 + x] = static_cast<uint8_t>(x);
    const std::array<PerspectiveVertex, 3> vertices{{
        {20, 20, 2000, 0, 0},
        {300, 20, 8000, 200, 0},
        {160, 190, 4000, 200, 0},
    }};
    const Triangle triangle = makePerspectiveTriangle(vertices);
    std::vector<double> coverage;
    const std::vector<double> expected = supersampledPerspectiveColor(
        triangle, gradient, coverage);
    std::array<QualityMetrics, 3> metrics{};
    std::array<std::vector<uint8_t>, 3> outputs;
    std::vector<uint8_t> coverage4Output;
    QualityMetrics coverage4Metrics{};
    const std::array<uint32_t, 3> scales{1, 2, 4};
    for (size_t i = 0; i < scales.size(); ++i) {
        Surface surface;
        if (!render({makeJob(triangle, gradient.data())}, scales[i], 0,
                    surface))
            return false;
        outputs[i] = surface.image();
        metrics[i] = comparePerspectiveColor(outputs[i], expected, coverage);
        if (!std::isfinite(metrics[i].psnr) ||
            !std::isfinite(metrics[i].ssim) || metrics[i].boundaryPixels == 0)
            return false;
    }
    if (!renderCoverage4Texture(triangle, gradient.data(), coverage4Output))
        return false;
    coverage4Metrics = comparePerspectiveColor(
        coverage4Output, expected, coverage);
    if (!std::isfinite(coverage4Metrics.psnr) ||
        !std::isfinite(coverage4Metrics.ssim) ||
        coverage4Metrics.boundaryPixels == 0)
        return false;
    std::printf("[aa_geometry] perspective-color PSNR s1=%.3f s2=%.3f s4=%.3f coverage4=%.3f SSIM s1=%.6f s2=%.6f s4=%.6f coverage4=%.6f\n",
                metrics[0].psnr, metrics[1].psnr, metrics[2].psnr,
                coverage4Metrics.psnr, metrics[0].ssim, metrics[1].ssim,
                metrics[2].ssim, coverage4Metrics.ssim);
    if (!reportDirectory.empty()) {
        std::ofstream csv(reportDirectory + "\\aa_perspective_color.csv",
                          std::ios::trunc);
        if (!csv) return false;
        csv << "mode,psnr_db,ssim,boundary_color_mae,mean_delta_e76,"
               "edge_contrast_ratio,boundary_pixels\n";
        for (size_t i = 0; i < scales.size(); ++i) {
            const QualityMetrics& m = metrics[i];
            csv << "ssaa" << scales[i] << ',' << m.psnr << ',' << m.ssim << ','
                << m.boundaryColorMae << ',' << m.meanDeltaE76 << ','
                << m.edgeContrastRatio << ',' << m.boundaryPixels << '\n';
        }
        csv << "coverage4," << coverage4Metrics.psnr << ','
            << coverage4Metrics.ssim << ','
            << coverage4Metrics.boundaryColorMae << ','
            << coverage4Metrics.meanDeltaE76 << ','
            << coverage4Metrics.edgeContrastRatio << ','
            << coverage4Metrics.boundaryPixels << '\n';
        std::vector<uint8_t> referenceIndex(expected.size());
        for (size_t i = 0; i < expected.size(); ++i)
            referenceIndex[i] = static_cast<uint8_t>(std::clamp(
                std::lround(expected[i]), 0l, 255l));
        writeRecord(reportDirectory + "\\aa_perspective_scale2.raw",
                    outputs[1]);
        writeRecord(reportDirectory + "\\aa_perspective_coverage4.raw",
                    coverage4Output);
        writeRecord(reportDirectory + "\\aa_perspective_reference32x.raw",
                    referenceIndex);
    }
    return metrics[2].psnr + 0.01 >= metrics[0].psnr;
}

bool renderTopologyChecks() {
    auto leftTexture = std::vector<uint8_t>(256u * 256u, 100);
    auto rightTexture = std::vector<uint8_t>(256u * 256u, 200);
    const Triangle a = makeTriangle({{{60, 60}, {120, 60}, {120, 120}}});
    const Triangle b = makeTriangle({{{60, 60}, {120, 120}, {60, 120}}});
    const auto fixedA = fixedTriangle(a);
    const auto fixedB = fixedTriangle(b);
    const int colorA = std::lround(100.0 *
        (0.25 + 0.75 * independentFlatShade(a.input) / 15.0));
    const int colorB = std::lround(200.0 *
        (0.25 + 0.75 * independentFlatShade(b.input) / 15.0));
    const std::vector<TriangleJob> splitJobs{
        makeJob(a, leftTexture.data()), makeJob(b, rightTexture.data())};
    Surface coverageSplit, coverageSplitParallel;
    if (!renderCoverageJobs(splitJobs, 0, coverageSplit) ||
        !renderCoverageJobs(splitJobs, 0, coverageSplitParallel, 4) ||
        coverageSplit.image() != coverageSplitParallel.image())
        return false;
    uint64_t coverageSplitError = 0;
    uint64_t coverageSplitPixels = 0;
    for (uint32_t scale : {2u, 4u}) {
        Surface split;
        if (!render({makeJob(a, leftTexture.data()),
                     makeJob(b, rightTexture.data())}, scale, 0, split))
            return false;
        uint64_t referenceError = 0;
        uint64_t referencePixels = 0;
        for (uint32_t y = 60; y < 120; ++y)
            for (uint32_t x = 60; x < 120; ++x) {
                if (split.at(x, y) == 0) return false;
                uint64_t colorSum = 0;
                for (uint32_t sy = 0; sy < kReferenceGrid; ++sy) {
                    const int64_t py = y * 512 + 8 + sy * 16;
                    for (uint32_t sx = 0; sx < kReferenceGrid; ++sx) {
                        const int64_t px = x * 512 + 8 + sx * 16;
                        const bool coveredA = covered(fixedA, px, py);
                        const bool coveredB = covered(fixedB, px, py);
                        // Every sample inside the rectangle must have exactly
                        // one owner, including samples on the shared diagonal.
                        if (coveredA == coveredB) return false;
                        colorSum += coveredB ? colorB : colorA;
                    }
                }
                const int expected = static_cast<int>(std::lround(
                    static_cast<double>(colorSum) /
                    (kReferenceGrid * kReferenceGrid)));
                if (coverageSplit.at(x, y) == 0) return false;
                coverageSplitError += static_cast<uint64_t>(std::abs(
                    static_cast<int>(coverageSplit.at(x, y)) - expected));
                ++coverageSplitPixels;
                referenceError += static_cast<uint64_t>(
                    std::abs(static_cast<int>(split.at(x, y)) - expected));
                ++referencePixels;
            }
        const double meanError = static_cast<double>(referenceError) /
                                 referencePixels;
        if (meanError > 6.0) return false;
    }
    if (coverageSplitPixels == 0 ||
        static_cast<double>(coverageSplitError) / coverageSplitPixels > 12.0)
        return false;

    // Painter order is intentional for projected scene adapters.
    Surface orderAB, orderBA;
    if (!render({makeJob(a, leftTexture.data()), makeJob(a, rightTexture.data())},
                2, 0, orderAB) ||
        !render({makeJob(a, rightTexture.data()), makeJob(a, leftTexture.data())},
                2, 0, orderBA) ||
        orderAB.at(90, 90) == orderBA.at(90, 90))
        return false;
    Surface coverageOrderAB, coverageOrderBA;
    if (!renderCoverageJobs(
            {makeJob(a, leftTexture.data()), makeJob(a, rightTexture.data())},
            0, coverageOrderAB) ||
        !renderCoverageJobs(
            {makeJob(a, rightTexture.data()), makeJob(a, leftTexture.data())},
            0, coverageOrderBA) ||
        coverageOrderAB.at(90, 90) == coverageOrderBA.at(90, 90))
        return false;

    // World adapters use per-pixel depth and must be order independent.
    const Triangle farTriangle = makeTriangle(
        {{{70, 50}, {250, 60}, {150, 175}}}, 8000);
    const Triangle nearTriangle = makeTriangle(
        {{{70, 50}, {250, 60}, {150, 175}}}, 4000);
    Surface depthFarNear, depthNearFar;
    if (!render({makeJob(farTriangle, leftTexture.data()),
                 makeJob(nearTriangle, rightTexture.data())},
                2, 1, depthFarNear) ||
        !render({makeJob(nearTriangle, rightTexture.data()),
                 makeJob(farTriangle, leftTexture.data())},
                2, 1, depthNearFar) ||
        depthFarNear.image() != depthNearFar.image())
        return false;
    Surface coverageDepthFarNear, coverageDepthNearFar;
    if (!renderCoverageJobs(
            {makeJob(farTriangle, leftTexture.data()),
             makeJob(nearTriangle, rightTexture.data())},
            1, coverageDepthFarNear) ||
        !renderCoverageJobs(
            {makeJob(nearTriangle, rightTexture.data()),
             makeJob(farTriangle, leftTexture.data())},
            1, coverageDepthNearFar) ||
        coverageDepthFarNear.image() != coverageDepthNearFar.image())
        return false;

    const Triangle clipped = makeTriangle(
        {{{-20.0, 35.25}, {125.5, -12.75}, {230.125, 155.5}}});
    Surface clipSurface;
    if (!render({makeJob(clipped, leftTexture.data())}, 2, 0, clipSurface) ||
        !clipSurface.guardsIntact())
        return false;
    const std::vector<uint8_t> clippedImage = clipSurface.image();
    Surface coverageClip;
    if (!renderCoverageJobs({makeJob(clipped, leftTexture.data())}, 0,
                            coverageClip) || !coverageClip.guardsIntact())
        return false;
    const std::vector<uint8_t> coverageClippedImage = coverageClip.image();
    return std::any_of(clippedImage.begin(), clippedImage.end(),
                       [](uint8_t value) { return value != 0; }) &&
           std::any_of(coverageClippedImage.begin(),
                       coverageClippedImage.end(),
                       [](uint8_t value) { return value != 0; });
}

bool runQualityOracle(const std::string& reportDirectory) {
    vk_enhanced_set_stats_enabled(1);
    setGrayPalette();
    const std::array<Fixture, 5> fixtures{{
        {"shallow", {{{24.125, 34.25}, {302.25, 42.375}, {45.75, 184.5}}}},
        {"steep", {{{84.25, 12.125}, {98.5, 190.25}, {224.375, 105.625}}}},
        {"vertical", {{{80.25, 16.125}, {80.75, 184.375}, {244.5, 101.25}}}},
        {"horizontal", {{{18.25, 82.125}, {303.375, 83.0}, {155.5, 84.25}}}},
        {"sliver", {{{35.125, 120.0}, {288.25, 121.0}, {180.75, 121.375}}}},
    }};
    std::ofstream csv;
    if (!reportDirectory.empty()) {
        csv.open(reportDirectory + "\\aa_geometry_quality.csv",
                 std::ios::trunc);
        if (!csv) return false;
        csv << "fixture,mode,boundary_coverage_mae,boundary_color_mae,psnr_db,"
               "ssim,mean_delta_e76,edge_contrast_ratio,thin_feature_recall,"
               "boundary_pixels,thin_reference_pixels\n";
    }

    double scale1Error = 0.0;
    double scale2Error = 0.0;
    double scale4Error = 0.0;
    double coverage4Error = 0.0;
    double adaptiveError = 0.0;
    double scale2ThinRecall = 0.0;
    double scale1ThinRecall = 0.0;
    double coverage4ThinRecall = 0.0;
    double adaptiveThinRecall = 0.0;
    uint64_t fixtureCount = 0;
    std::vector<std::vector<uint8_t>> phaseImages;
    std::vector<std::vector<uint8_t>> coveragePhaseImages;
    std::vector<std::vector<uint8_t>> adaptivePhaseImages;
    for (const Fixture& fixture : fixtures) {
        const Triangle triangle = makeTriangle(fixture.points);
        const std::vector<double> reference = supersampledCoverage(triangle);
        const uint8_t knownInterior = expectedInteriorIntensity(triangle.input);
        std::array<std::vector<uint8_t>, 3> outputs;
        for (uint32_t scale : {1u, 2u, 4u}) {
            if (!renderAtScale(triangle, scale, outputs[scale == 1 ? 0 : scale == 2 ? 1 : 2])) {
                std::fprintf(stderr, "[aa_geometry] render failed fixture=%s scale=%u\n",
                             fixture.name, scale);
                return false;
            }
        }
        std::vector<uint8_t> coverage4Output;
        std::vector<uint8_t> coverage4Repeat;
        if (!renderAtCoverage4(triangle, coverage4Output) ||
            !renderAtCoverage4(triangle, coverage4Repeat) ||
            coverage4Output != coverage4Repeat) {
            std::fprintf(stderr,
                         "[aa_geometry] coverage4 render/repeat failed fixture=%s\n",
                         fixture.name);
            return false;
        }
        std::vector<uint8_t> adaptiveOutput;
        std::vector<uint8_t> adaptiveRepeat;
        std::vector<uint8_t> adaptiveParallel;
        if (!renderAtAdaptive(triangle, adaptiveOutput) ||
            !renderAtAdaptive(triangle, adaptiveRepeat) ||
            !renderAtAdaptive(triangle, adaptiveParallel, 4) ||
            adaptiveOutput != adaptiveRepeat ||
            adaptiveOutput != adaptiveParallel) {
            std::fprintf(stderr,
                         "[aa_geometry] adaptive render/repeat/worker parity failed fixture=%s\n",
                         fixture.name);
            return false;
        }
        VoodkaEnhancedRefinementStatsV1 refinementStats{};
        if (!vk_enhanced_get_last_refinement_stats_v1(&refinementStats) ||
            refinementStats.granted_work > refinementStats.work_budget) {
            std::fprintf(stderr,
                         "[aa_geometry] adaptive stats invalid fixture=%s\n",
                         fixture.name);
            return false;
        }
        std::printf("[aa_geometry] %s adaptive refinement: selected=%llu "
                    "work=%llu/%llu saturated=%u\n",
                    fixture.name,
                    static_cast<unsigned long long>(
                        refinementStats.selected_pixels),
                    static_cast<unsigned long long>(
                        refinementStats.granted_work),
                    static_cast<unsigned long long>(
                        refinementStats.work_budget),
                    refinementStats.budget_saturated);
        const auto repeated = [&]() {
            std::vector<uint8_t> pixels;
            return renderAtScale(triangle, 2, pixels) && pixels == outputs[1];
        };
        if (!repeated()) {
            std::fprintf(stderr, "[aa_geometry] repeated render differed fixture=%s\n",
                         fixture.name);
            return false;
        }

        const QualityMetrics m1 = compare(outputs[0], reference, knownInterior);
        const QualityMetrics m2 = compare(outputs[1], reference, knownInterior);
        const QualityMetrics m4 = compare(outputs[2], reference, knownInterior);
        const QualityMetrics mCoverage4 =
            compare(coverage4Output, reference, knownInterior);
        const QualityMetrics mAdaptive =
            compare(adaptiveOutput, reference, knownInterior);
        std::printf("[aa_geometry] %s boundary coverage mae: s1=%.6f s2=%.6f s4=%.6f coverage4=%.6f adaptive=%.6f thin: s1=%.4f s2=%.4f coverage4=%.4f adaptive=%.4f pixels=%llu\n",
                    fixture.name, m1.boundaryCoverageMae,
                    m2.boundaryCoverageMae, m4.boundaryCoverageMae,
                    mCoverage4.boundaryCoverageMae,
                    mAdaptive.boundaryCoverageMae, m1.thinFeatureRecall,
                    m2.thinFeatureRecall, mCoverage4.thinFeatureRecall,
                    mAdaptive.thinFeatureRecall,
                    static_cast<unsigned long long>(m2.thinReferencePixels));
        if (m2.boundaryPixels == 0 || m2.thinReferencePixels == 0 ||
            !std::isfinite(m2.ssim) || !std::isfinite(m4.psnr) ||
            !std::isfinite(mAdaptive.boundaryCoverageMae)) {
            std::fprintf(stderr, "[aa_geometry] invalid metrics fixture=%s\n",
                         fixture.name);
            return false;
        }
        scale1Error += m1.boundaryCoverageMae;
        scale2Error += m2.boundaryCoverageMae;
        scale4Error += m4.boundaryCoverageMae;
        coverage4Error += mCoverage4.boundaryCoverageMae;
        adaptiveError += mAdaptive.boundaryCoverageMae;
        scale1ThinRecall += m1.thinFeatureRecall;
        scale2ThinRecall += m2.thinFeatureRecall;
        coverage4ThinRecall += mCoverage4.thinFeatureRecall;
        adaptiveThinRecall += mAdaptive.thinFeatureRecall;
        ++fixtureCount;
        if (csv) {
            const std::array<QualityMetrics, 5> metrics{
                m1, m2, m4, mCoverage4, mAdaptive};
            const std::array<const char*, 5> modes{
                "ssaa1", "ssaa2", "ssaa4", "coverage4", "adaptive"};
            for (size_t i = 0; i < metrics.size(); ++i) {
                const QualityMetrics& m = metrics[i];
                csv << fixture.name << ',' << modes[i] << ','
                    << m.boundaryCoverageMae << ',' << m.boundaryColorMae << ','
                    << m.psnr << ',' << m.ssim << ',' << m.meanDeltaE76 << ','
                    << m.edgeContrastRatio << ',' << m.thinFeatureRecall << ','
                    << m.boundaryPixels << ',' << m.thinReferencePixels << '\n';
            }
        }

        // A fixed spatial pattern must respond deterministically to subpixel
        // phase changes. Repeat every phase and ensure the sweep explores more
        // than one coverage result over the full fixture set.
        constexpr std::array<ScreenPoint, 8> phases{{
            {0.0, 0.0}, {0.125, 0.0}, {0.25, 0.125}, {0.375, 0.25},
            {0.5, 0.375}, {0.625, 0.5}, {0.75, 0.625}, {0.875, 0.75},
        }};
        for (size_t phaseIndex = 0; phaseIndex < phases.size(); ++phaseIndex) {
            std::array<ScreenPoint, 3> shifted = fixture.points;
            for (ScreenPoint& point : shifted) {
                point.x += phases[phaseIndex].x;
                point.y += phases[phaseIndex].y;
            }
            const Triangle phaseTriangle = makeTriangle(shifted);
            const std::vector<double> phaseReference =
                supersampledCoverage(phaseTriangle);
            const uint8_t phaseInterior =
                expectedInteriorIntensity(phaseTriangle.input);
            std::vector<uint8_t> phaseImage;
            std::vector<uint8_t> repeatedPhase;
            std::vector<uint8_t> coveragePhase;
            std::vector<uint8_t> coveragePhaseRepeat;
            std::vector<uint8_t> adaptivePhase;
            std::vector<uint8_t> adaptivePhaseRepeat;
            if (!renderAtScale(phaseTriangle, 2, phaseImage) ||
                !renderAtScale(phaseTriangle, 2, repeatedPhase) ||
                phaseImage != repeatedPhase ||
                !renderAtCoverage4(phaseTriangle, coveragePhase) ||
                !renderAtCoverage4(phaseTriangle, coveragePhaseRepeat) ||
                coveragePhase != coveragePhaseRepeat ||
                !renderAtAdaptive(phaseTriangle, adaptivePhase) ||
                !renderAtAdaptive(phaseTriangle, adaptivePhaseRepeat) ||
                adaptivePhase != adaptivePhaseRepeat)
                return false;
            phaseImages.push_back(phaseImage);
            coveragePhaseImages.push_back(coveragePhase);
            adaptivePhaseImages.push_back(adaptivePhase);
            if (csv) {
                const QualityMetrics phaseMetrics =
                    compare(phaseImage, phaseReference, phaseInterior);
                csv << fixture.name << "_phase" << phaseIndex << ",ssaa2,"
                    << phaseMetrics.boundaryCoverageMae << ','
                    << phaseMetrics.boundaryColorMae << ','
                    << phaseMetrics.psnr << ',' << phaseMetrics.ssim << ','
                    << phaseMetrics.meanDeltaE76 << ','
                    << phaseMetrics.edgeContrastRatio << ','
                    << phaseMetrics.thinFeatureRecall << ','
                    << phaseMetrics.boundaryPixels << ','
                    << phaseMetrics.thinReferencePixels << '\n';
                const QualityMetrics coveragePhaseMetrics =
                    compare(coveragePhase, phaseReference, phaseInterior);
                csv << fixture.name << "_phase" << phaseIndex
                    << ",coverage4,"
                    << coveragePhaseMetrics.boundaryCoverageMae << ','
                    << coveragePhaseMetrics.boundaryColorMae << ','
                    << coveragePhaseMetrics.psnr << ','
                    << coveragePhaseMetrics.ssim << ','
                    << coveragePhaseMetrics.meanDeltaE76 << ','
                    << coveragePhaseMetrics.edgeContrastRatio << ','
                    << coveragePhaseMetrics.thinFeatureRecall << ','
                    << coveragePhaseMetrics.boundaryPixels << ','
                    << coveragePhaseMetrics.thinReferencePixels << '\n';
                const QualityMetrics adaptivePhaseMetrics =
                    compare(adaptivePhase, phaseReference, phaseInterior);
                csv << fixture.name << "_phase" << phaseIndex
                    << ",adaptive,"
                    << adaptivePhaseMetrics.boundaryCoverageMae << ','
                    << adaptivePhaseMetrics.boundaryColorMae << ','
                    << adaptivePhaseMetrics.psnr << ','
                    << adaptivePhaseMetrics.ssim << ','
                    << adaptivePhaseMetrics.meanDeltaE76 << ','
                    << adaptivePhaseMetrics.edgeContrastRatio << ','
                    << adaptivePhaseMetrics.thinFeatureRecall << ','
                    << adaptivePhaseMetrics.boundaryPixels << ','
                    << adaptivePhaseMetrics.thinReferencePixels << '\n';
            }
        }
        if (!reportDirectory.empty() && std::strcmp(fixture.name, "shallow") == 0) {
            const uint8_t interior = *std::max_element(outputs[1].begin(),
                                                       outputs[1].end());
            std::vector<uint8_t> referenceIndex(reference.size());
            for (size_t i = 0; i < reference.size(); ++i)
                referenceIndex[i] = static_cast<uint8_t>(std::lround(
                    reference[i] * interior));
            writeRecord(reportDirectory + "\\aa_geometry_scale2.raw", outputs[1]);
            writeRecord(reportDirectory + "\\aa_geometry_reference32x.raw",
                        referenceIndex);
        }
    }
    if (fixtureCount == 0) return false;
    scale1Error /= fixtureCount;
    scale2Error /= fixtureCount;
    scale4Error /= fixtureCount;
    coverage4Error /= fixtureCount;
    adaptiveError /= fixtureCount;
    scale1ThinRecall /= fixtureCount;
    scale2ThinRecall /= fixtureCount;
    coverage4ThinRecall /= fixtureCount;
    adaptiveThinRecall /= fixtureCount;
    std::printf("[aa_geometry] fixtures=%llu boundary_mae scale1=%.6f scale2=%.6f scale4=%.6f coverage4=%.6f adaptive=%.6f thin_recall scale1=%.6f scale2=%.6f coverage4=%.6f adaptive=%.6f\n",
                static_cast<unsigned long long>(fixtureCount),
                scale1Error, scale2Error, scale4Error, coverage4Error,
                adaptiveError, scale1ThinRecall, scale2ThinRecall,
                coverage4ThinRecall, adaptiveThinRecall);
    bool phaseChanged = false;
    for (size_t i = 1; i < phaseImages.size(); ++i)
        phaseChanged |= phaseImages[i] != phaseImages[0];
    bool coveragePhaseChanged = false;
    for (size_t i = 1; i < coveragePhaseImages.size(); ++i)
        coveragePhaseChanged |= coveragePhaseImages[i] != coveragePhaseImages[0];
    bool adaptivePhaseChanged = false;
    for (size_t i = 1; i < adaptivePhaseImages.size(); ++i)
        adaptivePhaseChanged |= adaptivePhaseImages[i] != adaptivePhaseImages[0];
    return phaseChanged && coveragePhaseChanged && testPerspectiveAttributes() &&
           runPerspectiveColorOracle(reportDirectory) &&
           scale2Error <= scale1Error + 1.0e-6 &&
           scale4Error <= scale1Error + 1.0e-6 &&
           scale2ThinRecall + 1.0e-6 >= scale1ThinRecall &&
           adaptivePhaseChanged &&
           (adaptiveError + 1.0e-6 < coverage4Error ||
            adaptiveThinRecall > coverage4ThinRecall + 1.0e-6);
}

} // namespace

extern "C" void vk_get_palette(uint8_t* rgb768) {
    std::memcpy(rgb768, g_palette.data(), g_palette.size());
}

extern "C" void vk_tm_face(VoodkaRenderWorkerContext*,
                            const VoodkaRenderTriangle*,
                            const VoodkaRenderMaterial*) {
    ++g_fallbackCalls;
}

extern "C" void vk_p1_draw_triangle(VoodkaRenderWorkerContext* worker,
                                     const VoodkaRenderTriangle* triangle,
                                     const VoodkaRenderMaterial* material) {
    vk_tm_face(worker, triangle, material);
}
extern "C" void vk_p3_draw_triangle(VoodkaRenderWorkerContext* worker,
                                     const VoodkaRenderTriangle* triangle,
                                     const VoodkaRenderMaterial* material) {
    vk_tm_face(worker, triangle, material);
}
extern "C" void vk_p4_draw_triangle(VoodkaRenderWorkerContext* worker,
                                     const VoodkaRenderTriangle* triangle,
                                     const VoodkaRenderMaterial* material) {
    vk_tm_face(worker, triangle, material);
}
extern "C" void vk_p8_draw_triangle(VoodkaRenderWorkerContext* worker,
                                     const VoodkaRenderTriangle* triangle,
                                     const VoodkaRenderMaterial* material) {
    vk_tm_face(worker, triangle, material);
}

int main(int argc, char** argv) {
    std::string reportDirectory;
    if (argc == 3 && std::strcmp(argv[1], "--quality-report") == 0)
        reportDirectory = argv[2];
    else if (argc != 1) {
        std::fprintf(stderr,
                     "usage: aa_geometry_selftest [--quality-report existing-directory]\n");
        return 2;
    }
    if (!reportDirectory.empty()) {
        std::error_code error;
        if (!std::filesystem::is_directory(reportDirectory, error) || error) {
            std::fprintf(stderr, "quality report directory must already exist: %s\n",
                         reportDirectory.c_str());
            return 2;
        }
    }
    setGrayPalette();
    if (!runQualityOracle(reportDirectory)) {
        std::fprintf(stderr,
                     "[aa_geometry] supersampled coverage, quality trend, or repeatability check failed\n");
        return 1;
    }
    if (!renderTopologyChecks()) {
        std::fprintf(stderr,
                     "[aa_geometry] shared-edge, painter-order, depth, or clipping check failed\n");
        return 1;
    }
    if (g_fallbackCalls != 0) {
        std::fprintf(stderr, "[aa_geometry] unexpected exact fallback: %d\n",
                     g_fallbackCalls);
        return 1;
    }
    std::puts("[aa_geometry] 32x geometric reference, quality metrics, subpixel repeatability, shared edges, clipping, painter order, and depth overlap passed");
    return 0;
}
