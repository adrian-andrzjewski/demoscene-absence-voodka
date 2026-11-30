#include "ambient_occlusion.h"
#include "environment_lighting.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

namespace lighting = voodka::render::lighting;
using Clock = std::chrono::steady_clock;
constexpr uint32_t kTrialCount = 15;
constexpr uint32_t kEnvironmentWidth = 128;
constexpr uint32_t kEnvironmentHeight = 64;
constexpr uint32_t kGtaoFullWidth = 320;
constexpr uint32_t kGtaoFullHeight = 200;
constexpr size_t kIblPixelIterations = 100000;

struct TimingSummary {
    double p50_ms;
    double p95_ms;
};

template <typename Function>
bool measureTrials(Function&& function, TimingSummary& output,
                   double& checksum) {
    std::array<double, kTrialCount> elapsed{};
    checksum = 0.0;
    for (uint32_t trial = 0; trial < kTrialCount; ++trial) {
        double trialChecksum = 0.0;
        const auto start = Clock::now();
        if (!function(trialChecksum)) return false;
        const auto end = Clock::now();
        elapsed[trial] =
            std::chrono::duration<double, std::milli>(end - start).count();
        checksum += trialChecksum;
    }
    std::sort(elapsed.begin(), elapsed.end());
    output.p50_ms = elapsed[kTrialCount / 2u];
    output.p95_ms = elapsed.back();
    return std::isfinite(checksum);
}

std::vector<float> makeEnvironment() {
    std::vector<float> pixels(
        static_cast<size_t>(kEnvironmentWidth) * kEnvironmentHeight * 3u);
    for (uint32_t y = 0; y < kEnvironmentHeight; ++y) {
        const double latitude =
            (static_cast<double>(y) + 0.5) / kEnvironmentHeight;
        for (uint32_t x = 0; x < kEnvironmentWidth; ++x) {
            const double longitude =
                (static_cast<double>(x) + 0.5) / kEnvironmentWidth;
            const double pattern = 0.5 +
                0.25 * std::sin(longitude * 6.283185307179586) +
                0.2 * std::cos(latitude * 3.141592653589793);
            const size_t index =
                (static_cast<size_t>(y) * kEnvironmentWidth + x) * 3u;
            pixels[index] = static_cast<float>(pattern * 1.1);
            pixels[index + 1u] = static_cast<float>(pattern * 0.8);
            pixels[index + 2u] = static_cast<float>(pattern * 0.5);
        }
    }
    return pixels;
}

bool run() {
    std::vector<float> sourcePixels = makeEnvironment();
    const lighting::Rgb32fEnvironmentView source{
        sourcePixels.data(), sourcePixels.size() * sizeof(float),
        kEnvironmentWidth, kEnvironmentHeight,
        kEnvironmentWidth * 3u * sizeof(float)};

    TimingSummary projectionTiming{};
    double projectionChecksum = 0.0;
    if (!measureTrials([&](double& checksum) {
            lighting::Sh9Rgbd coefficients{};
            if (lighting::projectEnvironmentToSh9(source, coefficients) !=
                lighting::MathResult::Success)
                return false;
            checksum = coefficients[0].r + coefficients[0].g +
                       coefficients[0].b;
            return true;
        }, projectionTiming, projectionChecksum))
        return false;

    constexpr size_t kMipCount = 6;
    const uint32_t mipWidths[kMipCount]{64, 32, 16, 8, 4, 2};
    const uint32_t mipHeights[kMipCount]{32, 16, 8, 4, 2, 1};
    const double roughness[kMipCount]{0.0, 0.2, 0.4, 0.6, 0.8, 1.0};
    std::array<std::vector<float>, kMipCount> mipPixels{};
    std::array<lighting::EnvironmentSpecularMipOutput, kMipCount> mipOutputs{};
    for (size_t mip = 0; mip < kMipCount; ++mip) {
        mipPixels[mip].resize(
            static_cast<size_t>(mipWidths[mip]) * mipHeights[mip] * 3u);
        mipOutputs[mip] = {
            {mipPixels[mip].data(), mipPixels[mip].size() * sizeof(float),
             mipWidths[mip], mipHeights[mip],
             mipWidths[mip] * 3u * sizeof(float)},
            roughness[mip]};
    }
    TimingSummary prefilterTiming{};
    double prefilterChecksum = 0.0;
    if (!measureTrials([&](double& checksum) {
            if (lighting::prefilterEnvironmentGgx(
                    source, mipOutputs.data(), mipOutputs.size(), 128) !=
                lighting::MathResult::Success)
                return false;
            checksum = mipPixels.back()[0] + mipPixels.back()[1] +
                       mipPixels.back()[2];
            return true;
        }, prefilterTiming, prefilterChecksum))
        return false;

    const auto dfgStart = Clock::now();
    lighting::prewarmGgxSplitSumTable();
    const auto dfgEnd = Clock::now();
    const double dfgPrewarmMs =
        std::chrono::duration<double, std::milli>(dfgEnd - dfgStart).count();

    const lighting::Sh9Rgbd sh{{
        {3.544907701811032, 3.544907701811032, 3.544907701811032},
        {}, {}, {}, {}, {}, {}, {}, {}}};
    TimingSummary iblTiming{};
    double iblChecksum = 0.0;
    uint32_t sampleIndex = 0;
    if (!measureTrials([&](double& checksum) {
            checksum = 0.0;
            for (size_t pixel = 0; pixel < kIblPixelIterations; ++pixel) {
                const double u = static_cast<double>(
                    (pixel + sampleIndex * 13u) % 997u) / 997.0;
                const double v = static_cast<double>(
                    (pixel * 7u + sampleIndex * 3u) % 991u) / 991.0;
                const double z = 2.0 * v - 1.0;
                const double radius = std::sqrt(std::max(0.0, 1.0 - z * z));
                const double phi = u * 6.283185307179586;
                const lighting::Vec3d normal{
                    radius * std::cos(phi), z, radius * std::sin(phi)};
                lighting::Rgbd diffuse{};
                if (lighting::evaluateDiffuseIrradianceSh9(
                        sh, normal, diffuse) != lighting::MathResult::Success)
                    return false;
                const lighting::Vec3d view{
                    -normal.x * 0.25, -normal.y * 0.25,
                    std::sqrt(1.0 - 0.25 * 0.25) - normal.z * 0.25};
                lighting::UnitVec3d unitView{};
                if (lighting::makeUnitDirection(view, unitView) !=
                    lighting::MathResult::Success)
                    return false;
                const double noV = std::clamp(
                    normal.x * unitView.value.x +
                    normal.y * unitView.value.y +
                    normal.z * unitView.value.z, 0.0, 1.0);
                const lighting::Vec3d reflection{
                    2.0 * noV * normal.x - unitView.value.x,
                    2.0 * noV * normal.y - unitView.value.y,
                    2.0 * noV * normal.z - unitView.value.z};
                lighting::Rgbd reflected{};
                if (lighting::sampleEnvironmentLatLong(
                        source, reflection, reflected) !=
                    lighting::MathResult::Success)
                    return false;
                lighting::Rgbd specular{};
                if (lighting::evaluateSpecularIblSplitSum(
                        reflected, {0.04, 0.04, 0.04}, noV,
                        0.45, specular) != lighting::MathResult::Success)
                    return false;
                checksum += diffuse.r + diffuse.g + diffuse.b +
                            specular.r + specular.g + specular.b;
            }
            ++sampleIndex;
            return true;
        }, iblTiming, iblChecksum))
        return false;

    constexpr uint32_t halfWidth =
        kGtaoFullWidth / 2u + kGtaoFullWidth % 2u;
    constexpr uint32_t halfHeight =
        kGtaoFullHeight / 2u + kGtaoFullHeight % 2u;
    std::vector<lighting::GtaoSurfacePoint> surfaces(
        static_cast<size_t>(halfWidth) * halfHeight);
    std::vector<uint8_t> factors(surfaces.size());
    for (uint32_t y = 0; y < halfHeight; ++y) {
        for (uint32_t x = 0; x < halfWidth; ++x) {
            const float worldX = (static_cast<float>(x) - 80.0f) * 0.05f;
            const float worldY = (static_cast<float>(y) - 50.0f) * 0.05f;
            surfaces[static_cast<size_t>(y) * halfWidth + x] = {
                {worldX, worldY, 5.0f}, {0.0f, 0.0f, -1.0f}, 5.0f, 1};
            if (x >= 74 && x <= 80 && y >= 30 && y <= 70)
                surfaces[static_cast<size_t>(y) * halfWidth + x] = {
                    {worldX, worldY, 4.0f}, {0.0f, 0.0f, -1.0f}, 4.0f, 1};
        }
    }
    constexpr std::array<uint32_t, 3> gtaoSampleCounts{16, 32, 64};
    std::array<TimingSummary, gtaoSampleCounts.size()> gtaoTimings{};
    std::array<double, gtaoSampleCounts.size()> gtaoChecksums{};
    std::array<lighting::GtaoStats, gtaoSampleCounts.size()> gtaoStats{};
    for (size_t profile = 0; profile < gtaoSampleCounts.size(); ++profile) {
        const lighting::GtaoSettings gtao{
            1.5, 1.0, 0.02, 0.1, 8.0, 160.0, 160.0,
            gtaoSampleCounts[profile]};
        if (!measureTrials([&](double& checksum) {
                if (!lighting::computeHalfResolutionGtao(
                        surfaces.data(), halfWidth, halfHeight,
                        kGtaoFullWidth, kGtaoFullHeight, gtao,
                        factors.data(), &gtaoStats[profile]))
                    return false;
                checksum = 0.0;
                for (uint8_t factor : factors) checksum += factor;
                return true;
            }, gtaoTimings[profile], gtaoChecksums[profile]))
            return false;
    }

    std::printf(
        "environment_projection_128x64 p50=%.3f ms p95=%.3f ms "
        "checksum=%.6f\n",
        projectionTiming.p50_ms, projectionTiming.p95_ms,
        projectionChecksum);
    std::printf(
        "ggx_prefilter_6_mips_128_samples p50=%.3f ms p95=%.3f ms "
        "checksum=%.6f\n",
        prefilterTiming.p50_ms, prefilterTiming.p95_ms,
        prefilterChecksum);
    std::printf("ggx_dfg_table_prewarm=%.3f ms (once per process)\n",
                dfgPrewarmMs);
    std::printf(
        "ibl_sh_plus_specular pixels=%zu p50=%.3f ms p95=%.3f ms "
        "ns_per_pixel=%.2f checksum=%.6f\n",
        kIblPixelIterations, iblTiming.p50_ms, iblTiming.p95_ms,
        iblTiming.p50_ms * 1000000.0 / kIblPixelIterations, iblChecksum);
    for (size_t profile = 0; profile < gtaoSampleCounts.size(); ++profile) {
        std::printf(
            "gtao_%ux%u_samples=%u horizon_samples=%llu storage=%zu bytes "
            "p50=%.3f ms p95=%.3f ms checksum=%.0f\n",
            kGtaoFullWidth, kGtaoFullHeight, gtaoSampleCounts[profile],
            static_cast<unsigned long long>(
                gtaoStats[profile].horizon_samples),
            surfaces.size() * (sizeof(surfaces[0]) + sizeof(factors[0])),
            gtaoTimings[profile].p50_ms, gtaoTimings[profile].p95_ms,
            gtaoChecksums[profile]);
    }
    return std::isfinite(dfgPrewarmMs) && std::isfinite(iblChecksum) &&
           std::all_of(gtaoChecksums.begin(), gtaoChecksums.end(),
                       [](double value) { return std::isfinite(value); });
}

}  // namespace

int main() { return run() ? 0 : 1; }
