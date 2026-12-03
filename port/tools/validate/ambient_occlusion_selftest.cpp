#include "ambient_occlusion.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

using voodka::render::lighting::GtaoSettings;
using voodka::render::lighting::GtaoStats;
using voodka::render::lighting::GtaoSurfacePoint;

bool check(bool condition, const char* label) {
    if (condition) return true;
    std::fprintf(stderr, "[ambient_occlusion] FAIL: %s\n", label);
    return false;
}

GtaoSurfacePoint point(float x, float y, float z, float nx, float ny,
                       float nz, float depth) {
    return {{x, y, z}, {nx, ny, nz}, depth, 1};
}

GtaoSettings settings() {
    return {1.5, 2.0, 0.02, 0.1, 8.0, 80.0, 80.0, 32};
}

bool run() {
    constexpr uint32_t kFullWidth = 64;
    constexpr uint32_t kFullHeight = 48;
    constexpr uint32_t kHalfWidth = kFullWidth / 2u;
    constexpr uint32_t kHalfHeight = kFullHeight / 2u;
    std::vector<GtaoSurfacePoint> surfaces(
        static_cast<size_t>(kHalfWidth) * kHalfHeight);
    std::vector<uint8_t> factors(surfaces.size());
    for (uint32_t y = 0; y < kHalfHeight; ++y) {
        for (uint32_t x = 0; x < kHalfWidth; ++x) {
            surfaces[static_cast<size_t>(y) * kHalfWidth + x] = point(
                (static_cast<float>(x) - kHalfWidth * 0.5f) * 0.1f,
                0.0f,
                (static_cast<float>(y) - kHalfHeight * 0.5f) * 0.1f,
                0.0f, 1.0f, 0.0f, 5.0f);
        }
    }
    GtaoStats planeStats{};
    if (!check(voodka::render::lighting::computeHalfResolutionGtao(
                   surfaces.data(), kHalfWidth, kHalfHeight, kFullWidth,
                   kFullHeight, settings(), factors.data(), &planeStats),
               "flat plane AO evaluation completed"))
        return false;
    for (uint8_t factor : factors)
        if (!check(factor == 255,
                   "a flat plane does not self-occlude"))
            return false;
    if (!check(planeStats.surface_samples == surfaces.size() &&
                   planeStats.horizon_samples == surfaces.size() * 32u &&
                   planeStats.accepted_horizon_samples > 0,
               "AO work counters match the selected deterministic kernel"))
        return false;
    std::vector<uint8_t> rangedFactors(surfaces.size(), 0);
    GtaoStats firstRangeStats{};
    GtaoStats secondRangeStats{};
    const size_t split = surfaces.size() / 2u;
    if (!check(voodka::render::lighting::computeHalfResolutionGtaoRange(
                   surfaces.data(), kHalfWidth, kHalfHeight, kFullWidth,
                   kFullHeight, settings(), rangedFactors.data(), 0, split,
                   &firstRangeStats) &&
                   voodka::render::lighting::computeHalfResolutionGtaoRange(
                       surfaces.data(), kHalfWidth, kHalfHeight, kFullWidth,
                       kFullHeight, settings(), rangedFactors.data(), split,
                       surfaces.size(), &secondRangeStats) &&
                   rangedFactors == factors &&
                   firstRangeStats.surface_samples +
                           secondRangeStats.surface_samples ==
                       planeStats.surface_samples &&
                   firstRangeStats.horizon_samples +
                           secondRangeStats.horizon_samples ==
                       planeStats.horizon_samples,
               "disjoint AO ranges reproduce a serial render exactly"))
        return false;

    const uint32_t wallX = kHalfWidth / 2u + 3u;
    for (uint32_t y = kHalfHeight / 3u;
         y < (kHalfHeight * 2u) / 3u; ++y) {
        GtaoSurfacePoint& wall =
            surfaces[static_cast<size_t>(y) * kHalfWidth + wallX];
            wall.position_relative_to_camera[1] = 1.0f;
    }
    GtaoStats wallStats{};
    if (!check(voodka::render::lighting::computeHalfResolutionGtao(
                   surfaces.data(), kHalfWidth, kHalfHeight, kFullWidth,
                   kFullHeight, settings(), factors.data(), &wallStats),
               "occluder AO evaluation completed"))
        return false;
    const uint32_t receiverX = wallX - 3u;
    const uint32_t receiverY = kHalfHeight / 2u;
    const uint8_t receiverAo = factors[
        static_cast<size_t>(receiverY) * kHalfWidth + receiverX];
    std::printf("[ambient_occlusion] receiver AO=%u accepted=%llu\n",
                receiverAo,
                static_cast<unsigned long long>(
                    wallStats.accepted_horizon_samples));
    if (!check(receiverAo < 250 && receiverAo > 0 &&
                   wallStats.accepted_horizon_samples > 0,
               "a nearby elevated occluder darkens only the diffuse horizon"))
        return false;

    const std::array<GtaoSurfacePoint, 2> edgeSurfaces{
        point(0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 5.0f),
        point(0.0f, 0.0f, 50.0f, 0.0f, 1.0f, 0.0f, 50.0f)};
    const std::array<uint8_t, 2> edgeFactors{64, 255};
    double upsampled = 1.0;
    const GtaoSettings edgeSettings = settings();
    if (!check(voodka::render::lighting::upsampleGtaoAtPixel(
                   edgeSurfaces[0], edgeSurfaces.data(), edgeFactors.data(),
                   2, 1, 2, 0, edgeSettings, upsampled) &&
                   std::abs(upsampled - 64.0 / 255.0) < 1.0e-6,
               "depth-aware upsample preserves the near-side AO edge"))
        return false;
    if (!check(voodka::render::lighting::upsampleGtaoAtPixel(
                   edgeSurfaces[1], edgeSurfaces.data(), edgeFactors.data(),
                   2, 1, 2, 0, edgeSettings, upsampled) &&
                   upsampled == 1.0,
               "depth-aware upsample does not bleed AO across a depth edge"))
        return false;

    const std::array<GtaoSurfacePoint, 2> normalEdgeSurfaces{
        point(0.0f, 0.0f, 5.0f, 0.0f, 1.0f, 0.0f, 5.0f),
        point(0.0f, 0.0f, 5.0f, 0.0f, -1.0f, 0.0f, 5.0f)};
    const std::array<uint8_t, 2> normalEdgeFactors{64, 255};
    if (!check(voodka::render::lighting::upsampleGtaoAtPixel(
                   normalEdgeSurfaces[0], normalEdgeSurfaces.data(),
                   normalEdgeFactors.data(), 2, 1, 2, 0,
                   edgeSettings, upsampled) &&
                   std::abs(upsampled - 64.0 / 255.0) < 1.0e-6,
               "normal-aware upsample does not bleed across a normal edge"))
        return false;

    const std::array<GtaoSurfacePoint, 2> squaredWeightSurfaces{
        point(0.0f, 0.0f, 5.0f, 0.0f, 1.0f, 0.0f, 5.0f),
        point(0.0f, 0.0f, 5.0f, 0.8660254037844386f, 0.5f, 0.0f, 5.0f)};
    const std::array<uint8_t, 2> squaredWeightFactors{0, 255};
    GtaoSettings squaredWeightSettings = edgeSettings;
    squaredWeightSettings.normal_power = 2.0;
    const double squaredNormalAgreement = std::pow(0.5, 2.0);
    const double expectedSquaredWeight =
        (0.5 * squaredNormalAgreement) /
        (0.5 + 0.5 * squaredNormalAgreement);
    if (!check(voodka::render::lighting::upsampleGtaoAtPixel(
                   squaredWeightSurfaces[0], squaredWeightSurfaces.data(),
                   squaredWeightFactors.data(), 2, 1, 2, 0,
                   squaredWeightSettings, upsampled) &&
                   std::abs(upsampled - expectedSquaredWeight) < 1.0e-15,
               "normal-power-two reconstruction matches pow oracle"))
        return false;

    std::puts("[ambient_occlusion] flat-plane self-occlusion, elevated blocker, deterministic ranges, depth/normal-aware upsample, and squared-weight oracle checks passed");
    return true;
}

}  // namespace

int main() { return run() ? 0 : 1; }
