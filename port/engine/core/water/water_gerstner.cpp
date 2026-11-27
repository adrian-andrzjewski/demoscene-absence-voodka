#include "water_gerstner.h"

#include <cmath>
#include <cstring>
#include <vector>

struct VoodkaWaterGerstnerState {
    VoodkaWaterGerstnerConfigV1 config{};
    uint32_t count = 0;
    std::vector<double> amplitude;
    std::vector<double> kx;
    std::vector<double> kz;
    std::vector<double> qax;
    std::vector<double> qaz;
    std::vector<double> phase;
    std::vector<double> omega;
    std::vector<double> cos_theta;
    std::vector<double> sin_theta;
    double steepness_sum = 0.0;
};

extern "C" uint32_t vk_water_gerstner_valid(
    const VoodkaWaterGerstnerConfigV1* config) {
    if (!config || config->version != VK_WATER_GERSTNER_CONFIG_VERSION_1 ||
        config->struct_size != VK_WATER_GERSTNER_CONFIG_V1_SIZE)
        return 0;
    if (config->component_count == 0 ||
        config->component_count > VK_WATER_GERSTNER_MAX_COMPONENTS)
        return 0;
    if (!std::isfinite(config->steepness_limit) ||
        config->steepness_limit <= 0.0f || config->steepness_limit > 1.0f)
        return 0;
    if (!std::isfinite(config->gravity) || config->gravity <= 0.0f)
        return 0;
    return 1;
}

extern "C" VoodkaWaterGerstnerState* vk_water_gerstner_create(
    const VoodkaWaterGerstnerConfigV1* config,
    const VoodkaWaterWaveComponentV1* components) {
    if (!vk_water_gerstner_valid(config) || !components) return nullptr;
    auto* state = new VoodkaWaterGerstnerState();
    state->config = *config;
    state->count = config->component_count;
    const std::size_t count = state->count;
    state->amplitude.resize(count);
    state->kx.resize(count);
    state->kz.resize(count);
    state->qax.resize(count);
    state->qaz.resize(count);
    state->phase.resize(count);
    state->omega.resize(count);
    state->cos_theta.resize(count);
    state->sin_theta.resize(count);

    for (std::size_t i = 0; i < count; ++i) {
        const VoodkaWaterWaveComponentV1& wave = components[i];
        if (!std::isfinite(wave.direction_x) || !std::isfinite(wave.direction_z) ||
            !std::isfinite(wave.wavenumber) || wave.wavenumber <= 0.0f ||
            !std::isfinite(wave.amplitude) || wave.amplitude <= 0.0f ||
            !std::isfinite(wave.steepness) || wave.steepness < 0.0f ||
            !std::isfinite(wave.phase)) {
            delete state;
            return nullptr;
        }
        const double norm = std::sqrt(static_cast<double>(wave.direction_x) *
                                          wave.direction_x +
                                      static_cast<double>(wave.direction_z) *
                                          wave.direction_z);
        if (norm <= 1e-9) {
            delete state;
            return nullptr;
        }
        const double dx = wave.direction_x / norm;
        const double dz = wave.direction_z / norm;
        const double k = wave.wavenumber;
        state->amplitude[i] = wave.amplitude;
        state->kx[i] = k * dx;
        state->kz[i] = k * dz;
        state->qax[i] = static_cast<double>(wave.steepness) * wave.amplitude * dx;
        state->qaz[i] = static_cast<double>(wave.steepness) * wave.amplitude * dz;
        state->phase[i] = wave.phase;
        state->omega[i] = std::sqrt(static_cast<double>(config->gravity) * k);
        state->cos_theta[i] = std::cos(wave.phase);
        state->sin_theta[i] = std::sin(wave.phase);
        state->steepness_sum += static_cast<double>(wave.steepness) * k * wave.amplitude;
    }

    const double limit = config->steepness_limit;
    if (state->steepness_sum > limit) {
        const double scale = limit / state->steepness_sum;
        for (std::size_t i = 0; i < count; ++i) {
            state->qax[i] *= scale;
            state->qaz[i] *= scale;
        }
        state->steepness_sum = limit;
    }
    return state;
}

extern "C" void vk_water_gerstner_destroy(VoodkaWaterGerstnerState* state) {
    delete state;
}

extern "C" void vk_water_gerstner_prepare(VoodkaWaterGerstnerState* state,
                                          double time_seconds) {
    if (!state) return;
    for (std::size_t i = 0; i < state->count; ++i) {
        const double temporal =
            state->phase[i] - state->omega[i] * time_seconds;
        state->cos_theta[i] = std::cos(temporal);
        state->sin_theta[i] = std::sin(temporal);
    }
}

extern "C" void vk_water_gerstner_evaluate(const VoodkaWaterGerstnerState* state,
                                           double x, double z,
                                           VoodkaWaterGerstnerSampleV1* sample) {
    if (!state || !sample) return;
    VoodkaWaterGerstnerSampleV1 result{};
    for (std::size_t i = 0; i < state->count; ++i) {
        const double spatial = state->kx[i] * x + state->kz[i] * z;
        const double cosSpatial = std::cos(spatial);
        const double sinSpatial = std::sin(spatial);
        const double cosine = cosSpatial * state->cos_theta[i] -
                              sinSpatial * state->sin_theta[i];
        const double sine = sinSpatial * state->cos_theta[i] +
                            cosSpatial * state->sin_theta[i];
        const double amplitude = state->amplitude[i];
        const double qax = state->qax[i];
        const double qaz = state->qaz[i];
        result.height += static_cast<float>(amplitude * sine);
        result.displacement_x += static_cast<float>(qax * cosine);
        result.displacement_z += static_cast<float>(qaz * cosine);
        result.d_height_dx += static_cast<float>(amplitude * state->kx[i] * cosine);
        result.d_height_dz += static_cast<float>(amplitude * state->kz[i] * cosine);
        const double factor = -sine;
        result.d_displacement_x_dx += static_cast<float>(qax * state->kx[i] * factor);
        result.d_displacement_x_dz += static_cast<float>(qax * state->kz[i] * factor);
        result.d_displacement_z_dx += static_cast<float>(qaz * state->kx[i] * factor);
        result.d_displacement_z_dz += static_cast<float>(qaz * state->kz[i] * factor);
    }
    const double a = 1.0 + result.d_displacement_x_dx;
    const double d = 1.0 + result.d_displacement_z_dz;
    const double b = result.d_displacement_x_dz;
    const double c = result.d_displacement_z_dx;
    result.jacobian = static_cast<float>(a * d - b * c);
    *sample = result;
}

extern "C" double vk_water_gerstner_steepness_sum(
    const VoodkaWaterGerstnerState* state) {
    return state ? state->steepness_sum : 0.0;
}

extern "C" uint32_t vk_water_gerstner_component_count(
    const VoodkaWaterGerstnerState* state) {
    return state ? state->count : 0;
}

extern "C" uint64_t vk_water_gerstner_hash(const VoodkaWaterGerstnerState* state) {
    if (!state) return 0;
    uint64_t hash = 1469598103934665603ull;
    const double* arrays[] = {state->amplitude.data(), state->kx.data(),
                              state->kz.data(), state->qax.data(),
                              state->qaz.data(), state->phase.data(),
                              state->omega.data(), state->cos_theta.data(),
                              state->sin_theta.data()};
    for (const double* array : arrays) {
        for (std::size_t i = 0; i < state->count; ++i) {
            uint64_t bits = 0;
            std::memcpy(&bits, &array[i], sizeof bits);
            hash ^= bits;
            hash *= 1099511628211ull;
        }
    }
    return hash;
}
