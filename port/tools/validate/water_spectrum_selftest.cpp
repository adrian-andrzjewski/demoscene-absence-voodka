#include "water_spectrum.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.spectrum: %s\n", message);
    return condition;
}

VoodkaWaterSpectrumConfigV1 makeConfig(uint16_t resolution) {
    VoodkaWaterSpectrumConfigV1 config{};
    config.version = VK_WATER_SPECTRUM_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_SPECTRUM_CONFIG_V1_SIZE;
    config.resolution = resolution;
    config.seed = 0x5eed1234u;
    config.gravity = 9.81f;
    return config;
}

}  // namespace

int main() {
    const auto config = makeConfig(64);
    if (!expect(vk_water_spectrum_valid(&config) == 1, "valid config rejected"))
        return 1;
    VoodkaWaterSpectrumConfigV1 bad = config;
    bad.resolution = 60;
    if (!expect(vk_water_spectrum_valid(&bad) == 0, "non-power-of-two accepted"))
        return 1;

    const std::size_t count = 64u * 64u;
    std::mt19937 generator(1234);
    std::vector<float> real(count);
    std::vector<float> imag(count);
    for (std::size_t i = 0; i < count; ++i) {
        real[i] = static_cast<float>(generator() & 0xffffu) / 65535.0f;
        imag[i] = static_cast<float>(generator() & 0xffffu) / 65535.0f;
    }
    std::vector<float> outReal(count);
    std::vector<float> outImag(count);
    if (!expect(vk_water_spectrum_roundtrip(&config, real.data(), imag.data(),
                                             outReal.data(), outImag.data()) == 1,
                "round-trip rejected"))
        return 1;
    float worst = 0.0f;
    for (std::size_t i = 0; i < count; ++i)
        worst = std::max(worst, std::fabs(outReal[i] - real[i]));
    if (!expect(worst < 1e-3f, "round-trip error too large")) return 1;

    VoodkaWaterSpectrumState* state = vk_water_spectrum_create(&config);
    if (!expect(state != nullptr, "spectrum creation failed")) return 1;
    vk_water_spectrum_evolve(state, 0.0);
    const float* height = vk_water_spectrum_height(state);
    const float* slopeX = vk_water_spectrum_slope_x(state);
    const float* slopeZ = vk_water_spectrum_slope_z(state);
    double heightEnergy = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        if (!expect(std::isfinite(height[i]) && std::isfinite(slopeX[i]) &&
                        std::isfinite(slopeZ[i]),
                    "non-finite spectrum output"))
            return 1;
        heightEnergy += static_cast<double>(height[i]) * height[i];
    }
    heightEnergy /= static_cast<double>(count);
    const double spectralEnergy = vk_water_spectrum_energy(state);
    const double ratio = heightEnergy > 0.0 ? spectralEnergy / heightEnergy : 0.0;
    if (!expect(ratio > 0.5 && ratio < 2.0, "Parseval energy mismatch"))
        return 1;

    const auto start = std::chrono::steady_clock::now();
    for (uint32_t tick = 1; tick <= 20; ++tick)
        vk_water_spectrum_evolve(state, tick * 0.016);
    const auto stop = std::chrono::steady_clock::now();
    const double medianUs =
        std::chrono::duration<double, std::micro>(stop - start).count() / 20.0;
    std::printf("water.spectrum: roundtrip=%.6f parseval=%.3f "
                "evolve_64_median=%.1f us\n",
                worst, ratio, medianUs);
    vk_water_spectrum_destroy(state);
    return 0;
}
