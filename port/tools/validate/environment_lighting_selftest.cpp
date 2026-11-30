#include "environment_lighting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

namespace {

using voodka::render::lighting::EnvironmentMipSelection;
using voodka::render::lighting::EnvironmentSpecularMipOutput;
using voodka::render::lighting::MathResult;
using voodka::render::lighting::Rgb32fEnvironmentOutputView;
using voodka::render::lighting::Rgb32fEnvironmentView;
using voodka::render::lighting::Rgbd;
using voodka::render::lighting::Sh9Rgbd;
using voodka::render::lighting::Vec3d;

constexpr double kPi = voodka::render::lighting::kPi;
constexpr double kTwoPi = 2.0 * kPi;

bool check(bool condition, const char* label) {
    if (condition) return true;
    std::fprintf(stderr, "[environment_lighting] FAIL: %s\n", label);
    return false;
}

Rgb32fEnvironmentView view(const std::vector<float>& pixels,
                           uint32_t width, uint32_t height) {
    return {pixels.data(), pixels.size() * sizeof(float), width, height,
            width * 3u * static_cast<uint32_t>(sizeof(float))};
}

std::array<double, 3> directionAt(double u, double v) {
    const double theta = kPi * v;
    const double phi = kTwoPi * (u - 0.5);
    const double sine = std::sin(theta);
    return {sine * std::cos(phi), std::cos(theta), sine * std::sin(phi)};
}

std::vector<float> makeLowFrequencyEnvironment(uint32_t width,
                                               uint32_t height) {
    std::vector<float> pixels(static_cast<size_t>(width) * height * 3u);
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const auto d = directionAt(
                (static_cast<double>(x) + 0.5) / width,
                (static_cast<double>(y) + 0.5) / height);
            const double radiance[3]{
                0.8 + 0.22 * d[1] + 0.08 * d[0] * d[2],
                0.55 + 0.12 * d[1] - 0.06 * d[0] * d[1],
                0.3 + 0.1 * d[2] + 0.04 * d[1] * d[1]};
            const size_t offset =
                (static_cast<size_t>(y) * width + x) * 3u;
            for (size_t channel = 0; channel < 3; ++channel)
                pixels[offset + channel] =
                    static_cast<float>(radiance[channel]);
        }
    }
    return pixels;
}

Rgbd highSampleDiffuse(const Rgb32fEnvironmentView& environment,
                       Vec3d normal) {
    Rgbd result{};
    double length = std::sqrt(normal.x * normal.x + normal.y * normal.y +
                              normal.z * normal.z);
    normal = {normal.x / length, normal.y / length, normal.z / length};
    const double dPhi = kTwoPi / environment.width;
    for (uint32_t y = 0; y < environment.height; ++y) {
        const double theta0 = kPi * y / environment.height;
        const double theta1 = kPi * (y + 1u) / environment.height;
        const double solidAngle = dPhi * (std::cos(theta0) -
                                           std::cos(theta1));
        for (uint32_t x = 0; x < environment.width; ++x) {
            const size_t offset =
                (static_cast<size_t>(y) * environment.width + x) * 3u;
            const auto d = directionAt(
                (static_cast<double>(x) + 0.5) / environment.width,
                (static_cast<double>(y) + 0.5) / environment.height);
            const double cosine = std::max(
                0.0, normal.x * d[0] + normal.y * d[1] + normal.z * d[2]);
            result.r += environment.pixels[offset] * cosine * solidAngle;
            result.g += environment.pixels[offset + 1u] * cosine * solidAngle;
            result.b += environment.pixels[offset + 2u] * cosine * solidAngle;
        }
    }
    return result;
}

uint32_t reverseBits(uint32_t value) {
    value = (value << 16) | (value >> 16);
    value = ((value & 0x00ff00ffu) << 8) |
            ((value & 0xff00ff00u) >> 8);
    value = ((value & 0x0f0f0f0fu) << 4) |
            ((value & 0xf0f0f0f0u) >> 4);
    value = ((value & 0x33333333u) << 2) |
            ((value & 0xccccccccu) >> 2);
    value = ((value & 0x55555555u) << 1) |
            ((value & 0xaaaaaaaau) >> 1);
    return value;
}

double exactDfg(uint32_t samples, double noV, double roughness,
                double& bias) {
    const double alpha = std::max(roughness * roughness, 1.0e-4);
    const double alphaSquared = alpha * alpha;
    const Vec3d viewDirection{
        std::sqrt(std::max(0.0, 1.0 - noV * noV)), 0.0, noV};
    double scale = 0.0;
    bias = 0.0;
    for (uint32_t index = 0; index < samples; ++index) {
        const double xiX = static_cast<double>(index) / samples;
        const double xiY = static_cast<double>(reverseBits(index)) /
                           4294967296.0;
        const double cosTheta = std::sqrt(
            (1.0 - xiY) /
            (1.0 + (alphaSquared - 1.0) * xiY));
        const double sinTheta = std::sqrt(
            std::max(0.0, 1.0 - cosTheta * cosTheta));
        const double phi = kTwoPi * xiX;
        const Vec3d halfway{std::cos(phi) * sinTheta,
                            std::sin(phi) * sinTheta, cosTheta};
        const double voH = std::max(
            0.0, viewDirection.x * halfway.x +
                     viewDirection.y * halfway.y +
                     viewDirection.z * halfway.z);
        const Vec3d light{
            2.0 * voH * halfway.x - viewDirection.x,
            2.0 * voH * halfway.y - viewDirection.y,
            2.0 * voH * halfway.z - viewDirection.z};
        const double noL = std::max(light.z, 0.0);
        const double noH = std::max(halfway.z, 0.0);
        if (!(noL > 0.0) || !(noH > 0.0) || !(voH > 0.0)) continue;
        const double rootL = std::sqrt(
            alphaSquared + (1.0 - alphaSquared) * noL * noL);
        const double rootV = std::sqrt(
            alphaSquared + (1.0 - alphaSquared) * noV * noV);
        const double g2 = 2.0 * noL * noV /
            (noL * rootV + noV * rootL);
        const double visibility = g2 * voH /
            (noH * std::max(noV, 1.0e-12));
        const double fcBase = 1.0 - voH;
        const double fc = fcBase * fcBase * fcBase * fcBase * fcBase;
        scale += (1.0 - fc) * visibility;
        bias += fc * visibility;
    }
    scale /= samples;
    bias /= samples;
    return scale;
}

bool run() {
    constexpr uint32_t kWidth = 128;
    constexpr uint32_t kHeight = 64;
    std::vector<float> source = makeLowFrequencyEnvironment(kWidth, kHeight);
    const Rgb32fEnvironmentView sourceView = view(source, kWidth, kHeight);
    Sh9Rgbd coefficients{};
    if (!check(voodka::render::lighting::projectEnvironmentToSh9(
                   sourceView, coefficients) == MathResult::Success,
               "SH projection accepted the finite linear environment"))
        return false;

    double worstDiffuseError = 0.0;
    const std::array<Vec3d, 7> normals{{
        {0.0, 1.0, 0.0}, {0.0, -1.0, 0.0}, {0.0, 0.0, 1.0},
        {1.0, 0.0, 0.0}, {-0.3, 0.7, 0.6},
        {0.8, 0.4, -0.2}, {-0.7, -0.1, -0.7}}};
    for (const Vec3d n : normals) {
        Rgbd sh{};
        if (voodka::render::lighting::evaluateDiffuseIrradianceSh9(
                coefficients, n, sh) != MathResult::Success)
            return false;
        const Rgbd reference = highSampleDiffuse(sourceView, n);
        worstDiffuseError = std::max({
            worstDiffuseError, std::abs(sh.r - reference.r),
            std::abs(sh.g - reference.g), std::abs(sh.b - reference.b)});
    }
    if (!check(worstDiffuseError < 0.006,
               "SH9 irradiance matches high-sample convolution"))
        return false;

    constexpr size_t kMipCount = 4;
    const uint32_t mipWidth[kMipCount]{64, 32, 16, 8};
    const uint32_t mipHeight[kMipCount]{32, 16, 8, 4};
    const double mipRoughness[kMipCount]{0.0, 1.0 / 3.0, 2.0 / 3.0, 1.0};
    std::array<std::vector<float>, kMipCount> mipPixels{};
    std::array<EnvironmentSpecularMipOutput, kMipCount> outputMips{};
    for (size_t mip = 0; mip < kMipCount; ++mip) {
        mipPixels[mip].resize(static_cast<size_t>(mipWidth[mip]) *
                              mipHeight[mip] * 3u);
        outputMips[mip] = {
            {mipPixels[mip].data(),
             mipPixels[mip].size() * sizeof(float), mipWidth[mip],
             mipHeight[mip], mipWidth[mip] * 3u * sizeof(float)},
            mipRoughness[mip]};
    }
    if (!check(voodka::render::lighting::prefilterEnvironmentGgx(
                   sourceView, outputMips.data(), outputMips.size(), 128) ==
                   MathResult::Success,
               "deterministic GGX environment prefilter completed"))
        return false;
    auto overlappingMips = outputMips;
    overlappingMips[1].image.pixels = mipPixels[0].data();
    if (!check(voodka::render::lighting::prefilterEnvironmentGgx(
                   sourceView, overlappingMips.data(), overlappingMips.size(),
                   128) == MathResult::OutOfRange,
               "overlapping environment output levels are rejected"))
        return false;
    for (size_t mip = 0; mip < kMipCount; ++mip)
        for (float channel : mipPixels[mip])
            if (!check(std::isfinite(channel) && channel >= 0.0f,
                       "prefiltered environment stayed finite and nonnegative"))
                return false;

    double worstMipReferenceError = 0.0;
    for (uint32_t y = 0; y < mipHeight[0]; ++y) {
        for (uint32_t x = 0; x < mipWidth[0]; ++x) {
            const auto d = directionAt(
                (static_cast<double>(x) + 0.5) / mipWidth[0],
                (static_cast<double>(y) + 0.5) / mipHeight[0]);
            Rgbd reference{};
            if (voodka::render::lighting::sampleEnvironmentLatLong(
                    sourceView, {d[0], d[1], d[2]}, reference) !=
                MathResult::Success)
                return false;
            const size_t offset =
                (static_cast<size_t>(y) * mipWidth[0] + x) * 3u;
            worstMipReferenceError = std::max({
                worstMipReferenceError,
                std::abs(mipPixels[0][offset] - reference.r),
                std::abs(mipPixels[0][offset + 1u] - reference.g),
                std::abs(mipPixels[0][offset + 2u] - reference.b)});
        }
    }
    if (!check(worstMipReferenceError < 1.0e-6,
               "zero-roughness mip preserves environment reflection"))
        return false;

    EnvironmentMipSelection previous{};
    for (uint32_t step = 0; step <= 100; ++step) {
        const double roughness = static_cast<double>(step) / 100.0;
        EnvironmentMipSelection selection{};
        if (voodka::render::lighting::selectEnvironmentMip(
                mipRoughness, kMipCount, roughness, selection) !=
                MathResult::Success ||
            !check(selection.lower >= previous.lower &&
                       selection.upper >= previous.upper &&
                       selection.lower <= selection.upper &&
                       selection.blend >= 0.0 && selection.blend <= 1.0,
                   "roughness selection is monotonic and bounded"))
            return false;
        previous = selection;
    }
    double splitWorstError = 0.0;
    for (double roughness : {0.08, 0.2, 0.4, 0.65, 0.85, 1.0}) {
        for (double noV : {0.08, 0.2, 0.4, 0.65, 0.85, 1.0}) {
            double fitScale = 0.0;
            double fitBias = 0.0;
            double referenceBias = 0.0;
            if (voodka::render::lighting::evaluateGgxSplitSumBrdf(
                    noV, roughness, fitScale, fitBias) !=
                MathResult::Success)
                return false;
            const double referenceScale = exactDfg(
                32768, noV, roughness, referenceBias);
            splitWorstError = std::max({
                splitWorstError, std::abs(fitScale - referenceScale),
                std::abs(fitBias - referenceBias)});
            if (std::max(std::abs(fitScale - referenceScale),
                         std::abs(fitBias - referenceBias)) > 0.1)
                std::printf("[environment_lighting] dfg case NoV=%.3f rough=%.3f fit=(%.6f,%.6f) ref=(%.6f,%.6f)\n",
                            noV, roughness, fitScale, fitBias,
                            referenceScale, referenceBias);
            Rgbd specular{};
            if (voodka::render::lighting::evaluateSpecularIblSplitSum(
                    {1.0, 1.0, 1.0}, {0.04, 0.04, 0.04}, noV,
                    roughness, specular) != MathResult::Success ||
                !check(std::isfinite(specular.r) && specular.r >= 0.0 &&
                           specular.r <= 1.01,
                       "split-sum specular result is finite and energy bounded"))
                return false;
        }
    }
    std::printf("[environment_lighting] observed split-sum max coefficient error=%.8f\n",
                splitWorstError);
    if (!check(splitWorstError < 0.035,
               "split-sum DFG fit matches high-sample GGX integration"))
        return false;

    std::printf("[environment_lighting] SH9 worst irradiance error=%.7f; GGX prefilter samples/mip=128; split-sum max coefficient error=%.6f; all checks passed\n",
                worstDiffuseError, splitWorstError);
    return true;
}

}  // namespace

int main() { return run() ? 0 : 1; }
