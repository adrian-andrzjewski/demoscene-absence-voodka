#include "ambient_occlusion.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace voodka::render::lighting {
namespace {

constexpr uint32_t kDirectionCount = 8;
constexpr uint32_t kMinimumSampleCount = 16;
constexpr uint32_t kMaximumSampleCount = 64;
constexpr double kDiagonalDirection = 0.70710678118654752440;
constexpr double kByteScale = 1.0 / 255.0;
constexpr double kMaximumNormalLengthError = 1.0e-3;
constexpr std::array<std::array<double, 2>, kDirectionCount> kDirections{{
    {{1.0, 0.0}},
    {{kDiagonalDirection, kDiagonalDirection}},
    {{0.0, 1.0}},
    {{-kDiagonalDirection, kDiagonalDirection}},
    {{-1.0, 0.0}},
    {{-kDiagonalDirection, -kDiagonalDirection}},
    {{0.0, -1.0}},
    {{kDiagonalDirection, -kDiagonalDirection}},
}};

struct Vec3 {
    double x;
    double y;
    double z;
};

Vec3 position(const GtaoSurfacePoint& point) noexcept {
    return {point.position_relative_to_camera[0],
            point.position_relative_to_camera[1],
            point.position_relative_to_camera[2]};
}
Vec3 normal(const GtaoSurfacePoint& point) noexcept {
    return {point.normal_world[0], point.normal_world[1],
            point.normal_world[2]};
}
double dot(Vec3 a, Vec3 b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
bool finite(Vec3 value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) &&
           std::isfinite(value.z);
}
bool validPoint(const GtaoSurfacePoint& point) noexcept {
    if (point.valid == 0 || !finite(position(point)) ||
        !finite(normal(point)) || !std::isfinite(point.view_depth_m) ||
        !(point.view_depth_m > 0.0f))
        return false;
    const Vec3 n = normal(point);
    const double normalLength = std::sqrt(dot(n, n));
    return std::isfinite(normalLength) &&
           std::abs(normalLength - 1.0) <= kMaximumNormalLengthError;
}
bool validPositionAndDepth(const GtaoSurfacePoint& point) noexcept {
    return point.valid != 0 && finite(position(point)) &&
           std::isfinite(point.view_depth_m) &&
           point.view_depth_m > 0.0f;
}
bool validSettings(const GtaoSettings& settings) noexcept {
    return std::isfinite(settings.radius_m) && settings.radius_m > 0.0 &&
        std::isfinite(settings.intensity) && settings.intensity >= 0.0 &&
        settings.intensity <= 2.0 && std::isfinite(settings.bias_m) &&
        settings.bias_m >= 0.0 && settings.bias_m < settings.radius_m &&
        std::isfinite(settings.depth_sigma_m) &&
        settings.depth_sigma_m > 0.0 &&
        std::isfinite(settings.normal_power) &&
        settings.normal_power >= 1.0 && settings.normal_power <= 16.0 &&
        std::isfinite(settings.focal_x) && settings.focal_x > 0.0 &&
        std::isfinite(settings.focal_y) && settings.focal_y > 0.0 &&
        settings.sample_count >= kMinimumSampleCount &&
        settings.sample_count <= kMaximumSampleCount &&
        settings.sample_count % kDirectionCount == 0;
}

int32_t sampleOffset(double direction, double pixelRadius,
                    uint32_t extent) noexcept {
    if (extent <= 1) return 0;
    const double maximumOffset = std::min(
        static_cast<double>(extent - 1u),
        static_cast<double>(std::numeric_limits<int32_t>::max()));
    const double offset = std::clamp(
        direction * pixelRadius, -maximumOffset, maximumOffset);
    return static_cast<int32_t>(offset >= 0.0 ? offset + 0.5 : offset - 0.5);
}

}  // namespace

bool computeHalfResolutionGtao(
    const GtaoSurfacePoint* surfaces, uint32_t halfWidth,
    uint32_t halfHeight, uint32_t fullWidth, uint32_t fullHeight,
    const GtaoSettings& settings, uint8_t* outputFactors,
    GtaoStats* stats) noexcept {
    if (halfHeight != 0 &&
        static_cast<size_t>(halfWidth) >
            std::numeric_limits<size_t>::max() / halfHeight) {
        if (stats) *stats = {};
        return false;
    }
    return computeHalfResolutionGtaoRange(
        surfaces, halfWidth, halfHeight, fullWidth, fullHeight, settings,
        outputFactors, 0, static_cast<size_t>(halfWidth) * halfHeight, stats);
}

bool computeHalfResolutionGtaoRange(
    const GtaoSurfacePoint* surfaces, uint32_t halfWidth,
    uint32_t halfHeight, uint32_t fullWidth, uint32_t fullHeight,
    const GtaoSettings& settings, uint8_t* outputFactors,
    size_t first, size_t end, GtaoStats* stats) noexcept {
    if (stats) *stats = {};
    if (halfHeight != 0 &&
        static_cast<size_t>(halfWidth) >
            std::numeric_limits<size_t>::max() / halfHeight)
        return false;
    const size_t totalPixels = static_cast<size_t>(halfWidth) * halfHeight;
    if (!surfaces || !outputFactors || halfWidth == 0 || halfHeight == 0 ||
        fullWidth == 0 || fullHeight == 0 ||
        halfWidth != fullWidth / 2u + fullWidth % 2u ||
        halfHeight != fullHeight / 2u + fullHeight % 2u ||
        !validSettings(settings) || first > end || end > totalPixels)
        return false;
    const uint32_t stepsPerDirection =
        settings.sample_count / kDirectionCount;
    const double halfPixelScaleX =
        static_cast<double>(halfWidth) / fullWidth;
    const double halfPixelScaleY =
        static_cast<double>(halfHeight) / fullHeight;
    for (size_t pixel = first; pixel < end; ++pixel) {
            const uint32_t x = static_cast<uint32_t>(pixel % halfWidth);
            const uint32_t y = static_cast<uint32_t>(pixel / halfWidth);
            const GtaoSurfacePoint& surface = surfaces[pixel];
            if (!validPoint(surface)) {
                outputFactors[pixel] = 255;
                continue;
            }
            if (stats) ++stats->surface_samples;
            const double depth = surface.view_depth_m;
            const double radiusPixelsX = settings.focal_x *
                settings.radius_m / depth * halfPixelScaleX;
            const double radiusPixelsY = settings.focal_y *
                settings.radius_m / depth * halfPixelScaleY;
            if (!std::isfinite(radiusPixelsX) ||
                !std::isfinite(radiusPixelsY))
                return false;

            const Vec3 p = position(surface);
            const Vec3 n = normal(surface);
            double obscurance = 0.0;
            for (uint32_t directionIndex = 0;
                 directionIndex < kDirectionCount; ++directionIndex) {
                double directionHorizon = 0.0;
                const double directionX =
                    kDirections[directionIndex][0] * radiusPixelsX;
                const double directionY =
                    kDirections[directionIndex][1] * radiusPixelsY;
                for (uint32_t step = 0; step < stepsPerDirection; ++step) {
                    if (stats) ++stats->horizon_samples;
                    const double radialFraction =
                        static_cast<double>(step + 1u) /
                        stepsPerDirection;
                    const int32_t offsetX = sampleOffset(
                        directionX * radialFraction, 1.0, halfWidth);
                    const int32_t offsetY = sampleOffset(
                        directionY * radialFraction, 1.0, halfHeight);
                    if (offsetX == 0 && offsetY == 0) continue;
                    const int64_t sampleX = static_cast<int64_t>(x) + offsetX;
                    const int64_t sampleY = static_cast<int64_t>(y) + offsetY;
                    if (sampleX < 0 || sampleY < 0 ||
                        sampleX >= halfWidth || sampleY >= halfHeight)
                        continue;
                    const GtaoSurfacePoint& sample = surfaces[
                        static_cast<size_t>(sampleY) * halfWidth +
                        static_cast<size_t>(sampleX)];
                    if (!validPositionAndDepth(sample)) continue;
                    const Vec3 samplePosition = position(sample);
                    const Vec3 delta{samplePosition.x - p.x,
                                     samplePosition.y - p.y,
                                     samplePosition.z - p.z};
                    const double heightAboveReceiver = dot(n, delta);
                    if (!(heightAboveReceiver > settings.bias_m) && !stats)
                        continue;
                    const double distanceSquared = dot(delta, delta);
                    if (!(distanceSquared >
                          settings.bias_m * settings.bias_m) ||
                        !(distanceSquared <
                          settings.radius_m * settings.radius_m) ||
                        !std::isfinite(distanceSquared))
                        continue;
                    if (stats) ++stats->accepted_horizon_samples;
                    if (!(heightAboveReceiver > settings.bias_m)) continue;
                    const double distance = std::sqrt(distanceSquared);
                    if (!(distance > 0.0) || !std::isfinite(distance))
                        continue;
                    const double elevation = std::max(
                        0.0, (heightAboveReceiver - settings.bias_m) / distance);
                    const double range = 1.0 - distance / settings.radius_m;
                    directionHorizon = std::max(
                        directionHorizon, elevation * range * range);
                }
                obscurance += directionHorizon;
            }
            const double factor = std::clamp(
                1.0 - settings.intensity * obscurance / kDirectionCount,
                0.0, 1.0);
            outputFactors[pixel] = static_cast<uint8_t>(std::lround(
                factor * 255.0));
    }
    return true;
}

bool upsampleGtaoAtPixel(
    const GtaoSurfacePoint& fullSurface,
    const GtaoSurfacePoint* halfSurfaces,
    const uint8_t* halfFactors, uint32_t halfWidth, uint32_t halfHeight,
    uint32_t fullX, uint32_t fullY, const GtaoSettings& settings,
    double& outputFactor) noexcept {
    outputFactor = 1.0;
    if (!halfSurfaces || !halfFactors || halfWidth == 0 || halfHeight == 0 ||
        !validSettings(settings))
        return false;
    if (!validPoint(fullSurface)) return true;

    const double halfX = std::clamp(
        (static_cast<double>(fullX) - 1.0) * 0.5, 0.0,
        static_cast<double>(halfWidth - 1u));
    const double halfY = std::clamp(
        (static_cast<double>(fullY) - 1.0) * 0.5, 0.0,
        static_cast<double>(halfHeight - 1u));
    const uint32_t x0 = static_cast<uint32_t>(std::floor(halfX));
    const uint32_t y0 = static_cast<uint32_t>(std::floor(halfY));
    const uint32_t x1 = std::min(x0 + 1u, halfWidth - 1u);
    const uint32_t y1 = std::min(y0 + 1u, halfHeight - 1u);
    const double fractionX = halfX - x0;
    const double fractionY = halfY - y0;
    const uint32_t sampleX[4]{x0, x1, x0, x1};
    const uint32_t sampleY[4]{y0, y0, y1, y1};
    const double spatial[4]{(1.0 - fractionX) * (1.0 - fractionY),
                            fractionX * (1.0 - fractionY),
                            (1.0 - fractionX) * fractionY,
                            fractionX * fractionY};
    const Vec3 fullNormal = normal(fullSurface);
    double weightSum = 0.0;
    double aoSum = 0.0;
    for (uint32_t tap = 0; tap < 4; ++tap) {
        const size_t index = static_cast<size_t>(sampleY[tap]) * halfWidth +
                             sampleX[tap];
        const GtaoSurfacePoint& halfSurface = halfSurfaces[index];
        if (!(spatial[tap] > 0.0) || !validPoint(halfSurface)) continue;
        const double depthDifference = std::abs(
            static_cast<double>(fullSurface.view_depth_m) -
            halfSurface.view_depth_m);
        const double normalAgreement = std::clamp(
            dot(fullNormal, normal(halfSurface)), 0.0, 1.0);
        const double depthWeight = std::exp(
            -depthDifference / settings.depth_sigma_m);
        const double normalWeight = std::pow(
            normalAgreement, settings.normal_power);
        const double weight = spatial[tap] * depthWeight * normalWeight;
        weightSum += weight;
        aoSum += weight * halfFactors[index] * kByteScale;
    }
    if (weightSum > std::numeric_limits<double>::min())
        outputFactor = std::clamp(aoSum / weightSum, 0.0, 1.0);
    return true;
}

}  // namespace voodka::render::lighting
