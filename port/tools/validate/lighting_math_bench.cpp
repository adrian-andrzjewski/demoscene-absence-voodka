#include "area_light_math.h"
#include "lighting_math.h"
#include "surface_mapping_math.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

using namespace voodka::render::lighting;
using Clock = std::chrono::steady_clock;
constexpr uint32_t kTrialCount = 9;
constexpr uint32_t kGgxIterations = 200000;
constexpr uint32_t kCoAlignedGgxIterations = 200000;
constexpr uint32_t kAttenuationIterations = 1000000;
constexpr uint32_t kLocalLightIterations = 500000;
constexpr uint32_t kShIterations = 500000;
constexpr uint32_t kColorIterations = 1000000;
constexpr uint32_t kAreaLtcIterations = 100000;
constexpr uint32_t kSurfaceMapIterations = 250000;

template <typename Function>
bool benchmark(const char* name, uint32_t iterations, Function&& function) {
    std::array<double, kTrialCount> milliseconds{};
    double totalChecksum = 0.0;
    double warmupChecksum = 0.0;
    for (uint32_t i = 0; i < std::min(iterations, 10000u); ++i) {
        if (!function(i, warmupChecksum))
            return false;
    }
    for (uint32_t trial = 0; trial < kTrialCount; ++trial) {
        double checksum = 0.0;
        const auto start = Clock::now();
        for (uint32_t i = 0; i < iterations; ++i) {
            if (!function(i, checksum))
                return false;
        }
        const auto end = Clock::now();
        milliseconds[trial] =
            std::chrono::duration<double, std::milli>(end - start).count();
        totalChecksum += checksum;
    }
    std::sort(milliseconds.begin(), milliseconds.end());
    const double medianNanoseconds = milliseconds[kTrialCount / 2] *
                                    1000000.0 / iterations;
    const double p95Nanoseconds = milliseconds[kTrialCount - 1] *
                                  1000000.0 / iterations;
    std::printf("%s iterations=%u trials=%u p50=%0.2f ns p95=%0.2f ns "
                "checksum=%0.12f\n",
                name, iterations, kTrialCount, medianNanoseconds,
                p95Nanoseconds, totalChecksum);
    return std::isfinite(totalChecksum);
}

template <bool Fast>
bool runAreaLtc(const PreparedGgxMaterial& preparedMaterial,
                const Rgbd& baseColor,
                const RectangleAreaLight& rectangle,
                uint32_t iterations, double& checksum) {
    for (uint32_t i = 0; i < iterations; ++i) {
        const double x = static_cast<double>(i & 255u) / 512.0 - 0.25;
        const double y = static_cast<double>((i >> 8u) & 127u) / 512.0 - 0.125;
        Rgbd output{};
        const MathResult result = Fast
            ? evaluateRectangleGgxLtc(
                  preparedMaterial, baseColor, {x, y, 0.0},
                  {0.0, 0.0, 1.0}, {-x * 0.1, -y * 0.1, 1.0},
                  rectangle, output)
            : evaluateRectangleGgxLtcReference(
                  preparedMaterial, baseColor, {x, y, 0.0},
                  {0.0, 0.0, 1.0}, {-x * 0.1, -y * 0.1, 1.0},
                  rectangle, output);
        if (result != MathResult::Success) return false;
        checksum += output.r + output.g + output.b;
    }
    return true;
}

template <bool Fused>
bool runLocalPointSpot(uint32_t iterations, double& checksum) {
    for (uint32_t i = 0; i < iterations; ++i) {
        const double offset = static_cast<double>(i & 4095u) / 4096.0;
        const Vec3d delta{0.25 + offset, 0.4, 1.0 + offset * 0.5};
        UnitVec3d direction{};
        double distance = 0.0;
        double attenuation = 0.0;
        if constexpr (Fused) {
            if (evaluatePointSpotLightSample(
                    delta, 0.12, 80.0, direction, distance,
                    attenuation) != MathResult::Success)
                return false;
        } else {
            if (makeUnitDirectionWithLength(delta, direction, distance) !=
                MathResult::Success ||
                pointSpotAttenuation(distance, 0.12, 80.0, attenuation) !=
                    MathResult::Success)
                return false;
        }
        checksum += direction.value.x + direction.value.y +
                    direction.value.z + attenuation;
    }
    return true;
}

bool benchmarkLocalPointSpotPair() {
    std::array<double, kTrialCount> fusedMilliseconds{};
    std::array<double, kTrialCount> referenceMilliseconds{};
    double fusedTotalChecksum = 0.0;
    double referenceTotalChecksum = 0.0;
    double warmupChecksum = 0.0;
    if (!runLocalPointSpot<true>(10000, warmupChecksum) ||
        !runLocalPointSpot<false>(10000, warmupChecksum)) {
        std::fprintf(stderr, "local point/spot warmup failed\n");
        return false;
    }
    const auto time = [](bool fused, double& checksum, double& milliseconds) {
        const auto start = Clock::now();
        const bool ok = fused
            ? runLocalPointSpot<true>(kLocalLightIterations, checksum)
            : runLocalPointSpot<false>(kLocalLightIterations, checksum);
        const auto end = Clock::now();
        milliseconds =
            std::chrono::duration<double, std::milli>(end - start).count();
        return ok;
    };
    for (uint32_t trial = 0; trial < kTrialCount; ++trial) {
        if ((trial & 1u) == 0) {
            if (!time(true, fusedTotalChecksum, fusedMilliseconds[trial]) ||
                !time(false, referenceTotalChecksum,
                      referenceMilliseconds[trial]))
                return false;
        } else if (!time(false, referenceTotalChecksum,
                         referenceMilliseconds[trial]) ||
                   !time(true, fusedTotalChecksum,
                         fusedMilliseconds[trial])) {
            return false;
        }
    }
    std::sort(fusedMilliseconds.begin(), fusedMilliseconds.end());
    std::sort(referenceMilliseconds.begin(), referenceMilliseconds.end());
    const double checksumDifference =
        std::abs(fusedTotalChecksum - referenceTotalChecksum);
    if (checksumDifference > 2.0e-12 *
            std::max(1.0, std::abs(referenceTotalChecksum))) {
        std::fprintf(stderr,
            "local point/spot checksum mismatch: fused=%.12f reference=%.12f\n",
            fusedTotalChecksum, referenceTotalChecksum);
        return false;
    }
    const double fusedMedian = fusedMilliseconds[kTrialCount / 2];
    const double referenceMedian = referenceMilliseconds[kTrialCount / 2];
    std::printf(
        "point_spot_vector_attenuation calls=%u trials=%u fused_p50=%.2f ns "
        "fused_p95=%.2f ns reference_p50=%.2f ns reference_p95=%.2f ns "
        "paired_ratio=%.4f checksum_fused=%.12f checksum_reference=%.12f\n",
        kLocalLightIterations, kTrialCount,
        fusedMedian * 1000000.0 / kLocalLightIterations,
        fusedMilliseconds.back() * 1000000.0 / kLocalLightIterations,
        referenceMedian * 1000000.0 / kLocalLightIterations,
        referenceMilliseconds.back() * 1000000.0 / kLocalLightIterations,
        fusedMedian / referenceMedian, fusedTotalChecksum,
        referenceTotalChecksum);
    return true;
}

bool benchmarkPointSpotSamplePair() {
    constexpr uint32_t iterations = 500000;
    constexpr size_t pairCount = 128;
    std::array<Vec3d, pairCount * 2u> deltas{};
    for (size_t sample = 0; sample < pairCount; ++sample) {
        const double offset = static_cast<double>(sample) / 512.0;
        deltas[sample * 2u] = {0.25 + offset, 0.4, 1.0 + offset * 0.5};
        deltas[sample * 2u + 1u] =
            {-0.75 - offset * 0.25, 0.3 + offset, 0.8};
    }

    std::array<double, kTrialCount> pairedMilliseconds{};
    std::array<double, kTrialCount> scalarMilliseconds{};
    double pairedChecksum = 0.0;
    double scalarChecksum = 0.0;
    const auto time = [&](bool paired, double& checksum,
                          double& milliseconds) {
        const auto start = Clock::now();
        for (uint32_t iteration = 0; iteration < iterations; ++iteration) {
            const Vec3d* pair =
                deltas.data() + (static_cast<size_t>(iteration & 127u) * 2u);
            UnitVec3d directions[2]{};
            double distances[2]{};
            double attenuations[2]{};
            MathResult results[2]{};
            if (paired) {
                evaluatePointSpotLightSamplePair(
                    pair, 0.12, 80.0, directions, distances, attenuations,
                    results);
            } else {
                for (size_t lane = 0; lane < 2; ++lane) {
                    results[lane] = evaluatePointSpotLightSample(
                        pair[lane], 0.12, 80.0, directions[lane],
                        distances[lane], attenuations[lane]);
                }
            }
            for (size_t lane = 0; lane < 2; ++lane) {
                if (results[lane] != MathResult::Success) return false;
                checksum += directions[lane].value.x +
                            directions[lane].value.y +
                            directions[lane].value.z + distances[lane] +
                            attenuations[lane];
            }
        }
        milliseconds = std::chrono::duration<double, std::milli>(
            Clock::now() - start).count();
        return true;
    };

    double warmupChecksum = 0.0;
    double warmupMilliseconds = 0.0;
    if (!time(true, warmupChecksum, warmupMilliseconds) ||
        !time(false, warmupChecksum, warmupMilliseconds)) {
        std::fprintf(stderr, "paired point/spot warmup failed\n");
        return false;
    }
    for (uint32_t trial = 0; trial < kTrialCount; ++trial) {
        if ((trial & 1u) == 0) {
            if (!time(true, pairedChecksum, pairedMilliseconds[trial]) ||
                !time(false, scalarChecksum, scalarMilliseconds[trial]))
                return false;
        } else if (!time(false, scalarChecksum, scalarMilliseconds[trial]) ||
                   !time(true, pairedChecksum,
                         pairedMilliseconds[trial])) {
            return false;
        }
    }
    const double checksumDifference =
        std::abs(pairedChecksum - scalarChecksum);
    if (checksumDifference > 2.0e-12 *
            std::max(1.0, std::abs(scalarChecksum))) {
        std::fprintf(stderr,
            "paired point/spot checksum mismatch: paired=%.12f scalar=%.12f\n",
            pairedChecksum, scalarChecksum);
        return false;
    }
    std::sort(pairedMilliseconds.begin(), pairedMilliseconds.end());
    std::sort(scalarMilliseconds.begin(), scalarMilliseconds.end());
    const double pairedMedian = pairedMilliseconds[kTrialCount / 2];
    const double scalarMedian = scalarMilliseconds[kTrialCount / 2];
    std::printf(
        "point_spot_sample_pair samples=%u trials=%u paired_p50=%.2f ns/sample "
        "paired_max=%.2f ns/sample scalar_p50=%.2f ns/sample "
        "scalar_max=%.2f ns/sample paired_ratio=%.4f checksum_paired=%.12f "
        "checksum_scalar=%.12f\n",
        iterations * 2u, kTrialCount,
        pairedMedian * 1000000.0 / (iterations * 2u),
        pairedMilliseconds.back() * 1000000.0 / (iterations * 2u),
        scalarMedian * 1000000.0 / (iterations * 2u),
        scalarMilliseconds.back() * 1000000.0 / (iterations * 2u),
        pairedMedian / scalarMedian, pairedChecksum, scalarChecksum);
    return true;
}

bool benchmarkCoAlignedGgxPair(const PreparedGgxMaterial& material) {
    constexpr uint32_t iterations = 500000;
    std::array<double, kTrialCount> pairMilliseconds{};
    std::array<double, kTrialCount> scalarMilliseconds{};
    double pairChecksum = 0.0;
    double scalarChecksum = 0.0;
    std::array<CoAlignedGgxSample, 256> samples{};
    for (uint32_t sample = 0; sample < samples.size(); ++sample) {
        const double offset = static_cast<double>(sample) / 512.0;
        if (makeUnitDirection({0.25 + offset, 0.4, 1.0},
                samples[sample].unit_light_and_view_direction) !=
            MathResult::Success)
            return false;
        samples[sample].normal = {0.1 + offset, -0.2 + offset * 0.1, 0.96};
        samples[sample].base_color_linear = {
            0.72 - offset * 0.1, 0.48 + offset * 0.1, 0.22};
    }
    const auto time = [&](bool paired, double& checksum, double& elapsed) {
        const auto start = Clock::now();
        for (uint32_t index = 0; index < iterations; ++index) {
            const CoAlignedGgxSample* pairSamples =
                samples.data() + (static_cast<size_t>(index & 127u) * 2u);
            Rgbd output[2]{};
            double cosine[2]{};
            MathResult result[2]{};
            if (paired) {
                evaluateCookTorranceGgxPreparedCoAlignedPair(
                    material, pairSamples, output, cosine, result);
            } else {
                for (uint32_t lane = 0; lane < 2; ++lane) {
                    result[lane] = evaluateCookTorranceGgxPreparedCoAligned(
                        material, pairSamples[lane].base_color_linear,
                        pairSamples[lane].normal,
                        pairSamples[lane].unit_light_and_view_direction,
                        output[lane], &cosine[lane]);
                }
            }
            for (uint32_t lane = 0; lane < 2; ++lane) {
                if (result[lane] != MathResult::Success) return false;
                checksum += output[lane].r + output[lane].g +
                            output[lane].b + cosine[lane];
            }
        }
        elapsed = std::chrono::duration<double, std::milli>(
            Clock::now() - start).count();
        return true;
    };
    double warmup = 0.0;
    double ignored = 0.0;
    if (!time(true, warmup, ignored) || !time(false, warmup, ignored))
        return false;
    for (uint32_t trial = 0; trial < kTrialCount; ++trial) {
        if ((trial & 1u) == 0) {
            if (!time(true, pairChecksum, pairMilliseconds[trial]) ||
                !time(false, scalarChecksum, scalarMilliseconds[trial]))
                return false;
        } else if (!time(false, scalarChecksum, scalarMilliseconds[trial]) ||
                   !time(true, pairChecksum, pairMilliseconds[trial])) {
            return false;
        }
    }
    std::sort(pairMilliseconds.begin(), pairMilliseconds.end());
    std::sort(scalarMilliseconds.begin(), scalarMilliseconds.end());
    double maximumAbsoluteError = 0.0;
    for (uint32_t sample = 0; sample < samples.size(); sample += 2) {
        const CoAlignedGgxSample* pairSamples = samples.data() + sample;
        Rgbd pairOutput[2]{};
        double pairCosine[2]{};
        MathResult pairResult[2]{};
        evaluateCookTorranceGgxPreparedCoAlignedPair(
            material, pairSamples, pairOutput, pairCosine, pairResult);
        for (uint32_t lane = 0; lane < 2; ++lane) {
            Rgbd scalarOutput{};
            double scalarCosine = 0.0;
            const MathResult scalarResult = evaluateCookTorranceGgxPreparedCoAligned(
                material, pairSamples[lane].base_color_linear,
                pairSamples[lane].normal,
                pairSamples[lane].unit_light_and_view_direction, scalarOutput,
                &scalarCosine);
            if (pairResult[lane] != scalarResult) return false;
            maximumAbsoluteError = std::max({maximumAbsoluteError,
                std::abs(pairOutput[lane].r - scalarOutput.r),
                std::abs(pairOutput[lane].g - scalarOutput.g),
                std::abs(pairOutput[lane].b - scalarOutput.b),
                std::abs(pairCosine[lane] - scalarCosine)});
        }
    }
    if (maximumAbsoluteError > 1.0e-6) {
        std::fprintf(stderr,
            "paired co-aligned GGX error exceeds tolerance: %.12g\n",
            maximumAbsoluteError);
        return false;
    }
    const double pairMedian = pairMilliseconds[kTrialCount / 2];
    const double scalarMedian = scalarMilliseconds[kTrialCount / 2];
    std::printf(
        "ggx_co_aligned_pair samples=%u trials=%u pair_p50=%.2f ns/sample "
        "pair_max=%.2f ns/sample scalar_p50=%.2f ns/sample "
        "scalar_max=%.2f ns/sample paired_ratio=%.4f max_abs_error=%.9g\n",
        iterations * 2u, kTrialCount,
        pairMedian * 1000000.0 / (iterations * 2u),
        pairMilliseconds.back() * 1000000.0 / (iterations * 2u),
        scalarMedian * 1000000.0 / (iterations * 2u),
        scalarMilliseconds.back() * 1000000.0 / (iterations * 2u),
        pairMedian / scalarMedian, maximumAbsoluteError);
    return true;
}

bool benchmarkAreaLtcPair(const PreparedGgxMaterial& preparedMaterial,
                          const Rgbd& baseColor,
                          const RectangleAreaLight& rectangle) {
    std::array<double, kTrialCount> fastMilliseconds{};
    std::array<double, kTrialCount> referenceMilliseconds{};
    double fastTotalChecksum = 0.0;
    double referenceTotalChecksum = 0.0;
    double warmupChecksum = 0.0;
    if (!runAreaLtc<true>(preparedMaterial, baseColor, rectangle,
                          10000, warmupChecksum) ||
        !runAreaLtc<false>(preparedMaterial, baseColor, rectangle,
                           10000, warmupChecksum)) {
        std::fprintf(stderr, "rectangle LTC warmup failed\n");
        return false;
    }
    const auto time = [&](bool fast, double& checksum, double& milliseconds) {
        const auto start = Clock::now();
        const bool ok = fast
            ? runAreaLtc<true>(preparedMaterial, baseColor, rectangle,
                               kAreaLtcIterations, checksum)
            : runAreaLtc<false>(preparedMaterial, baseColor, rectangle,
                                kAreaLtcIterations, checksum);
        const auto end = Clock::now();
        milliseconds =
            std::chrono::duration<double, std::milli>(end - start).count();
        return ok;
    };
    for (uint32_t trial = 0; trial < kTrialCount; ++trial) {
        if ((trial & 1u) == 0) {
            if (!time(true, fastTotalChecksum, fastMilliseconds[trial]) ||
                !time(false, referenceTotalChecksum,
                      referenceMilliseconds[trial])) {
                std::fprintf(stderr, "rectangle LTC trial failed at %u\n",
                             trial);
                return false;
            }
        } else if (!time(false, referenceTotalChecksum,
                         referenceMilliseconds[trial]) ||
                   !time(true, fastTotalChecksum,
                         fastMilliseconds[trial])) {
            std::fprintf(stderr, "rectangle LTC trial failed at %u\n",
                         trial);
            return false;
        }
    }
    std::sort(fastMilliseconds.begin(), fastMilliseconds.end());
    std::sort(referenceMilliseconds.begin(), referenceMilliseconds.end());
    const double checksumDifference =
        std::abs(fastTotalChecksum - referenceTotalChecksum);
    if (checksumDifference > 2.0e-5 *
            std::max(1.0, std::abs(referenceTotalChecksum))) {
        std::fprintf(stderr,
            "rectangle LTC checksum mismatch: fast=%.12f exact=%.12f\n",
            fastTotalChecksum, referenceTotalChecksum);
        return false;
    }
    const double fastMedian = fastMilliseconds[kTrialCount / 2];
    const double referenceMedian = referenceMilliseconds[kTrialCount / 2];
    std::printf(
        "rectangle_ggx_ltc calls=%u trials=%u fast_p50=%.2f ns "
        "fast_p95=%.2f ns exact_p50=%.2f ns exact_p95=%.2f ns "
        "paired_ratio=%.4f checksum_fast=%.12f checksum_exact=%.12f\n",
        kAreaLtcIterations, kTrialCount,
        fastMedian * 1000000.0 / kAreaLtcIterations,
        fastMilliseconds.back() * 1000000.0 / kAreaLtcIterations,
        referenceMedian * 1000000.0 / kAreaLtcIterations,
        referenceMilliseconds.back() * 1000000.0 / kAreaLtcIterations,
        fastMedian / referenceMedian, fastTotalChecksum,
        referenceTotalChecksum);
    return true;
}

}  // namespace

int main() {
    const BrdfMaterial material{{0.72, 0.48, 0.22}, 0.18, 0.37, 1.5};
    const BrdfMaterial cameraSourceMaterial{
        {0.72, 0.48, 0.22}, 0.0, 0.76, 1.5};
    PreparedGgxMaterial preparedCameraSourceMaterial{};
    if (prepareCookTorranceGgx(
            cameraSourceMaterial, preparedCameraSourceMaterial) !=
        MathResult::Success)
        return 1;
    std::array<UnitVec3d, 256> cameraSourceDirections{};
    for (uint32_t index = 0; index < cameraSourceDirections.size(); ++index) {
        const double offset = static_cast<double>(index) / 32768.0;
        if (makeUnitDirection(
                {0.25 + offset, 0.4, 1.0},
                cameraSourceDirections[index]) != MathResult::Success)
            return 1;
    }
    const Sh9Rgbd coefficients = {{
        {3.544907701811032, 3.544907701811032, 3.544907701811032},
        {0.0, 0.0, 0.0},
        {0.0, 0.0, 0.0},
        {0.0, 0.0, 0.0},
        {0.0, 0.0, 0.0},
        {0.0, 0.0, 0.0},
        {0.0, 0.0, 0.0},
        {0.0, 0.0, 0.0},
        {0.0, 0.0, 0.0},
    }};
    BrdfMaterial areaMaterial{{0.72, 0.48, 0.22}, 0.18, 0.37, 1.5};
    PreparedGgxMaterial preparedAreaMaterial{};
    if (prepareCookTorranceGgx(areaMaterial, preparedAreaMaterial) !=
        MathResult::Success)
        return 1;
    const RectangleAreaLight rectangle{
        {0.0, 0.0, 3.0}, {1.0, 0.0, 0.0}, {0.0, -1.0, 0.0},
        2.0, 1.5, {80.0, 72.0, 64.0}};

    constexpr uint32_t kMapExtent = 64;
    std::vector<uint8_t> normalPixels(
        static_cast<size_t>(kMapExtent) * kMapExtent * 3u);
    std::vector<uint8_t> heightPixels(
        static_cast<size_t>(kMapExtent) * kMapExtent);
    for (uint32_t y = 0; y < kMapExtent; ++y) {
        for (uint32_t x = 0; x < kMapExtent; ++x) {
            const double tangentX =
                0.35 * std::sin(static_cast<double>(x) * 0.17);
            const double tangentY =
                0.35 * std::cos(static_cast<double>(y) * 0.13);
            const double tangentZ = std::sqrt(std::max(
                0.0, 1.0 - tangentX * tangentX - tangentY * tangentY));
            const size_t index =
                (static_cast<size_t>(y) * kMapExtent + x) * 3u;
            normalPixels[index] = static_cast<uint8_t>(std::clamp(
                std::lround((tangentX * 0.5 + 0.5) * 255.0), 0l, 255l));
            normalPixels[index + 1u] = static_cast<uint8_t>(std::clamp(
                std::lround((tangentY * 0.5 + 0.5) * 255.0), 0l, 255l));
            normalPixels[index + 2u] = static_cast<uint8_t>(std::clamp(
                std::lround((tangentZ * 0.5 + 0.5) * 255.0), 0l, 255l));
            heightPixels[static_cast<size_t>(y) * kMapExtent + x] =
                static_cast<uint8_t>((x * 7u + y * 3u) & 255u);
        }
    }
    const SurfaceMapBinding surfaceMaps{
        {normalPixels.data(), normalPixels.size(), kMapExtent, kMapExtent,
         kMapExtent * 3u, DataTextureFormat::RGB8,
         DataTextureWrap::Repeat, DataTextureWrap::Repeat,
         DataTextureFilter::Bilinear},
        {heightPixels.data(), heightPixels.size(), kMapExtent, kMapExtent,
         kMapExtent, DataTextureFormat::R8,
         DataTextureWrap::Repeat, DataTextureWrap::Repeat,
         DataTextureFilter::Bilinear},
        0.8, 0.12};

    const bool ggxOk = benchmark("ggx", kGgxIterations,
        [&material](uint32_t i, double& checksum) {
            const double offset = static_cast<double>(i & 255u) / 32768.0;
            Rgbd output{};
            const MathResult result = evaluateCookTorranceGgx(
                material, {0, 0, 1}, {0.25 + offset, 0.4, 1.0},
                {-0.15, 0.35 + offset, 1.0}, output);
            if (result != MathResult::Success)
                return false;
            checksum += output.r + output.g + output.b;
            return true;
        });
    const bool coAlignedGgxGeneralOk = benchmark(
        "ggx_camera_source_general", kCoAlignedGgxIterations,
        [&preparedCameraSourceMaterial, &cameraSourceMaterial,
         &cameraSourceDirections](
            uint32_t i, double& checksum) {
            Rgbd output{};
            const UnitVec3d direction = cameraSourceDirections[i & 255u];
            const MathResult result = evaluateCookTorranceGgxPrepared(
                preparedCameraSourceMaterial,
                cameraSourceMaterial.base_color_linear,
                {0.0, 0.0, 1.0}, direction, direction.value, output);
            if (result != MathResult::Success) return false;
            checksum += output.r + output.g + output.b;
            return true;
        });
    const bool coAlignedGgxSpecializedOk = benchmark(
        "ggx_camera_source_co_aligned", kCoAlignedGgxIterations,
        [&preparedCameraSourceMaterial, &cameraSourceMaterial,
         &cameraSourceDirections](
            uint32_t i, double& checksum) {
            Rgbd output{};
            const MathResult result =
                evaluateCookTorranceGgxPreparedCoAligned(
                    preparedCameraSourceMaterial,
                    cameraSourceMaterial.base_color_linear,
                    {0.0, 0.0, 1.0}, cameraSourceDirections[i & 255u],
                    output);
            if (result != MathResult::Success) return false;
            checksum += output.r + output.g + output.b;
            return true;
        });
    const bool dielectricResponseOk = benchmark(
        "ggx_camera_source_palette_response_fused", kCoAlignedGgxIterations,
        [&preparedCameraSourceMaterial, &cameraSourceMaterial,
         &cameraSourceDirections](uint32_t i, double& checksum) {
            Rgbd shaded{};
            DielectricGgxResponse response{};
            const Rgbd& albedo = cameraSourceMaterial.base_color_linear;
            if (evaluateCookTorranceGgxPreparedDielectricResponseWithAlbedoCoAligned(
                    preparedCameraSourceMaterial, albedo, {0.0, 0.0, 1.0},
                    cameraSourceDirections[i & 255u], shaded, response) !=
                MathResult::Success)
                return false;
            checksum +=
                response.base_independent.r +
                response.diffuse_per_unit_albedo.r * albedo.r +
                response.base_independent.g +
                response.diffuse_per_unit_albedo.g * albedo.g +
                response.base_independent.b +
                response.diffuse_per_unit_albedo.b * albedo.b;
            return true;
        });
    const bool attenuationOk = benchmark(
        "point_spot_attenuation", kAttenuationIterations,
        [](uint32_t i, double& checksum) {
            const double distance = 0.5 + static_cast<double>(i & 4095u) / 64.0;
            double output = 0.0;
            const MathResult result = pointSpotAttenuation(
                distance, 0.12, 80.0, output);
            if (result != MathResult::Success)
                return false;
            checksum += output;
            return true;
        });
    const bool localLightPairOk = benchmarkLocalPointSpotPair();
    const bool localLightSamplePairOk = benchmarkPointSpotSamplePair();
    const bool coAlignedGgxPairOk =
        benchmarkCoAlignedGgxPair(preparedCameraSourceMaterial);
    const bool shOk = benchmark("diffuse_sh9", kShIterations,
        [&coefficients](uint32_t i, double& checksum) {
            const double offset = static_cast<double>(i & 1023u) / 2048.0;
            Rgbd output{};
            const MathResult result = evaluateDiffuseIrradianceSh9(
                coefficients, {offset, 0.25, 1.0}, output);
            if (result != MathResult::Success)
                return false;
            checksum += output.r;
            return true;
        });
    const bool srgbOk = benchmark("srgb_decode_reference", kColorIterations,
        [](uint32_t i, double& checksum) {
            double output = 0.0;
            const MathResult result = decodeSrgb8Reference(
                static_cast<uint8_t>(i & 255u), output);
            if (result != MathResult::Success)
                return false;
            checksum += output;
            return true;
        });
    const bool areaLtcOk = benchmarkAreaLtcPair(
        preparedAreaMaterial, areaMaterial.base_color_linear, rectangle);
    const bool surfaceMapOk = benchmark(
        "normal_height_map", kSurfaceMapIterations,
        [&surfaceMaps](uint32_t i, double& checksum) {
            const double u = static_cast<double>(i & 4095u) / 1024.0;
            const double v = static_cast<double>((i >> 12u) & 4095u) / 1024.0;
            Vec3d normal{};
            if (evaluateMappedSurfaceNormal(
                    &surfaceMaps, u, v, {0.0, 0.0, 1.0},
                    {1.0, 0.0, 0.0}, 1.0, normal) != MathResult::Success)
                return false;
            checksum += normal.x + normal.y + normal.z;
            return true;
        });
    return ggxOk && coAlignedGgxGeneralOk && coAlignedGgxSpecializedOk &&
           dielectricResponseOk &&
           attenuationOk && localLightPairOk && localLightSamplePairOk &&
           coAlignedGgxPairOk &&
           shOk && srgbOk && areaLtcOk &&
           surfaceMapOk ? 0 : 1;
}
