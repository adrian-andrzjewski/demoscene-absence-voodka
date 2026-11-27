#include "water_gerstner.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.gerstner: %s\n", message);
    return condition;
}

std::vector<VoodkaWaterWaveComponentV1> makeComponents(uint32_t count) {
    std::vector<VoodkaWaterWaveComponentV1> waves(count);
    const double lengths[8] = {64.0, 32.0, 16.0, 8.0, 4.0, 2.0, 1.0, 0.5};
    for (uint32_t i = 0; i < count; ++i) {
        const double angle = 2.399963229728653 * static_cast<double>(i);
        const double wavelength = lengths[i];
        const double k = 2.0 * 3.141592653589793 / wavelength;
        waves[i].direction_x = static_cast<float>(std::cos(angle));
        waves[i].direction_z = static_cast<float>(std::sin(angle));
        waves[i].wavenumber = static_cast<float>(k);
        waves[i].angular_frequency = static_cast<float>(std::sqrt(9.81 * k));
        waves[i].amplitude = static_cast<float>(wavelength * 0.01);
        waves[i].steepness = 0.9f;
        waves[i].phase = static_cast<float>(i) * 1.7f;
        waves[i].reserved0 = 0;
    }
    return waves;
}

VoodkaWaterGerstnerConfigV1 makeConfig(uint32_t count, float limit) {
    VoodkaWaterGerstnerConfigV1 config{};
    config.version = VK_WATER_GERSTNER_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_GERSTNER_CONFIG_V1_SIZE;
    config.component_count = static_cast<uint16_t>(count);
    config.steepness_limit = limit;
    config.gravity = 9.81f;
    return config;
}

bool testConfigAndScaling() {
    const auto waves = makeComponents(8);
    VoodkaWaterGerstnerConfigV1 invalid = makeConfig(8, 1.0f);
    invalid.component_count = 9;
    if (!expect(vk_water_gerstner_valid(&invalid) == 0, "oversized component count accepted"))
        return false;
    invalid = makeConfig(8, 1.0f);
    invalid.gravity = 0.0f;
    if (!expect(vk_water_gerstner_valid(&invalid) == 0, "zero gravity accepted"))
        return false;

    VoodkaWaterGerstnerState* state =
        vk_water_gerstner_create(&makeConfig(8, 1.0f), waves.data());
    if (!expect(state != nullptr, "valid Gerstner state creation failed")) return false;
    const double sum = vk_water_gerstner_steepness_sum(state);
    if (!expect(sum > 0.0 && sum <= 1.0, "steepness sum violates the guard"))
        return false;
    vk_water_gerstner_destroy(state);

    state = vk_water_gerstner_create(&makeConfig(8, 0.2f), waves.data());
    if (!expect(state != nullptr, "scaled state creation failed")) return false;
    const double scaled = vk_water_gerstner_steepness_sum(state);
    if (!expect(std::fabs(scaled - static_cast<double>(0.2f)) < 1e-6,
                "steepness scaling is inaccurate"))
        return false;
    vk_water_gerstner_destroy(state);

    auto bad = waves;
    bad[0].wavenumber = 0.0f;
    if (!expect(vk_water_gerstner_create(&makeConfig(8, 1.0f), bad.data()) == nullptr,
                "invalid component accepted"))
        return false;
    return true;
}

bool close(double actual, double expected, double tolerance) {
    return std::isfinite(actual) && std::fabs(actual - expected) <= tolerance;
}

bool testDerivativesAndInvariants() {
    const auto waves = makeComponents(8);
    VoodkaWaterGerstnerState* state =
        vk_water_gerstner_create(&makeConfig(8, 1.0f), waves.data());
    if (!expect(state != nullptr, "derivative state creation failed")) return false;
    const double times[3] = {0.0, 0.37, 2.1};
    const double points[5][2] = {{-30, -7}, {-7, 13}, {0, 0}, {13, 42}, {42, -30}};

    for (double time : times) {
        vk_water_gerstner_prepare(state, time);
        for (const auto& point : points) {
            VoodkaWaterGerstnerSampleV1 sample{};
            vk_water_gerstner_evaluate(state, point[0], point[1], &sample);
            const double jacobian = (1.0 + sample.d_displacement_x_dx) *
                                        (1.0 + sample.d_displacement_z_dz) -
                                    sample.d_displacement_x_dz *
                                        sample.d_displacement_z_dx;
            if (!expect(close(sample.jacobian, jacobian, 1e-4),
                        "Jacobian field is inconsistent") ||
                !expect(sample.jacobian > 0.05, "Jacobian indicates folding"))
                return false;
            for (float value : {sample.height, sample.displacement_x,
                                sample.displacement_z, sample.d_height_dx,
                                sample.d_height_dz})
                if (!expect(std::isfinite(value), "non-finite sample value"))
                    return false;

            constexpr double eps = 1e-3;
            VoodkaWaterGerstnerSampleV1 plusX{};
            VoodkaWaterGerstnerSampleV1 minusX{};
            VoodkaWaterGerstnerSampleV1 plusZ{};
            VoodkaWaterGerstnerSampleV1 minusZ{};
            vk_water_gerstner_evaluate(state, point[0] + eps, point[1], &plusX);
            vk_water_gerstner_evaluate(state, point[0] - eps, point[1], &minusX);
            vk_water_gerstner_evaluate(state, point[0], point[1] + eps, &plusZ);
            vk_water_gerstner_evaluate(state, point[0], point[1] - eps, &minusZ);
            const double inv = 1.0 / (2.0 * eps);
            if (!expect(close(sample.d_height_dx,
                              (plusX.height - minusX.height) * inv, 2e-3),
                        "height x derivative mismatch") ||
                !expect(close(sample.d_height_dz,
                              (plusZ.height - minusZ.height) * inv, 2e-3),
                        "height z derivative mismatch") ||
                !expect(close(sample.d_displacement_x_dx,
                              (plusX.displacement_x - minusX.displacement_x) * inv,
                              2e-3),
                        "displacement x derivative mismatch") ||
                !expect(close(sample.d_displacement_z_dz,
                              (plusZ.displacement_z - minusZ.displacement_z) * inv,
                              2e-3),
                        "displacement z derivative mismatch"))
                return false;
        }
    }
    vk_water_gerstner_destroy(state);
    return true;
}

bool testDeterminism() {
    const auto waves = makeComponents(4);
    VoodkaWaterGerstnerState* first =
        vk_water_gerstner_create(&makeConfig(4, 1.0f), waves.data());
    VoodkaWaterGerstnerState* second =
        vk_water_gerstner_create(&makeConfig(4, 1.0f), waves.data());
    vk_water_gerstner_prepare(first, 3.25);
    vk_water_gerstner_prepare(second, 3.25);
    if (!expect(vk_water_gerstner_hash(first) == vk_water_gerstner_hash(second),
                "Gerstner preparation is not deterministic"))
        return false;
    vk_water_gerstner_prepare(second, 3.5);
    if (!expect(vk_water_gerstner_hash(first) != vk_water_gerstner_hash(second),
                "time does not change prepared coefficients"))
        return false;
    vk_water_gerstner_destroy(first);
    vk_water_gerstner_destroy(second);
    return true;
}

}  // namespace

int main() {
    if (!testConfigAndScaling()) return 1;
    if (!testDerivativesAndInvariants()) return 1;
    if (!testDeterminism()) return 1;
    std::printf("water.gerstner: config/scaling, finite-difference derivatives, "
                "positive Jacobian grid, and determinism checks passed\n");
    return 0;
}
