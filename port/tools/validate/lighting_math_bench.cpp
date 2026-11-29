#include "lighting_math.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {

using namespace voodka::render::lighting;
using Clock = std::chrono::steady_clock;
constexpr uint32_t kTrialCount = 9;
constexpr uint32_t kGgxIterations = 200000;
constexpr uint32_t kAttenuationIterations = 1000000;
constexpr uint32_t kShIterations = 500000;
constexpr uint32_t kColorIterations = 1000000;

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

}  // namespace

int main() {
    const BrdfMaterial material{{0.72, 0.48, 0.22}, 0.18, 0.37, 1.5};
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
    return ggxOk && attenuationOk && shOk && srgbOk ? 0 : 1;
}
