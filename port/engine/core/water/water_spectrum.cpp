#include "water_spectrum.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace {

using Complex = std::complex<double>;

void fft1d(Complex* data, std::size_t n, bool inverse) {
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        while (j & bit) {
            j ^= bit;
            bit >>= 1;
        }
        j ^= bit;
        if (i < j) std::swap(data[i], data[j]);
    }
    for (std::size_t length = 2; length <= n; length <<= 1) {
        const double angle =
            (inverse ? 2.0 : -2.0) * 3.141592653589793 / static_cast<double>(length);
        const Complex step(std::cos(angle), std::sin(angle));
        for (std::size_t start = 0; start < n; start += length) {
            Complex root(1.0, 0.0);
            for (std::size_t offset = 0; offset < length / 2; ++offset) {
                const Complex even = data[start + offset];
                const Complex odd = data[start + offset + length / 2] * root;
                data[start + offset] = even + odd;
                data[start + offset + length / 2] = even - odd;
                root *= step;
            }
        }
    }
    if (inverse)
        for (std::size_t i = 0; i < n; ++i)
            data[i] /= static_cast<double>(n);
}

void fft2d(std::vector<Complex>& data, uint32_t n, bool inverse,
           Complex* line) {
    for (uint32_t row = 0; row < n; ++row) {
        const std::size_t offset = static_cast<std::size_t>(row) * n;
        std::copy_n(data.data() + offset, n, line);
        fft1d(line, n, inverse);
        std::copy_n(line, n, data.data() + offset);
    }
    for (uint32_t column = 0; column < n; ++column) {
        for (uint32_t row = 0; row < n; ++row)
            line[row] = data[static_cast<std::size_t>(row) * n + column];
        fft1d(line, n, inverse);
        for (uint32_t row = 0; row < n; ++row)
            data[static_cast<std::size_t>(row) * n + column] = line[row];
    }
}

uint32_t nextRandom(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

double waveNumber(uint32_t index, uint32_t n) {
    const int32_t wrapped = index <= n / 2
                                ? static_cast<int32_t>(index)
                                : static_cast<int32_t>(index) - static_cast<int32_t>(n);
    return 2.0 * 3.141592653589793 * static_cast<double>(wrapped) /
           static_cast<double>(n);
}

}  // namespace

struct VoodkaWaterSpectrumState {
    VoodkaWaterSpectrumConfigV1 config{};
    std::vector<Complex> initial;
    std::vector<Complex> working;
    std::vector<Complex> transform;
    std::vector<float> height;
    std::vector<float> slopeX;
    std::vector<float> slopeZ;
};

extern "C" uint32_t vk_water_spectrum_valid(
    const VoodkaWaterSpectrumConfigV1* config) {
    if (!config || config->version != VK_WATER_SPECTRUM_CONFIG_VERSION_1 ||
        config->struct_size != VK_WATER_SPECTRUM_CONFIG_V1_SIZE)
        return 0;
    if (config->resolution < VK_WATER_SPECTRUM_MIN_SIZE ||
        config->resolution > VK_WATER_SPECTRUM_MAX_SIZE ||
        (config->resolution & (config->resolution - 1u)) != 0)
        return 0;
    if (!std::isfinite(config->gravity) || config->gravity <= 0.0f) return 0;
    return 1;
}

extern "C" VoodkaWaterSpectrumState* vk_water_spectrum_create(
    const VoodkaWaterSpectrumConfigV1* config) {
    if (!vk_water_spectrum_valid(config)) return nullptr;
    auto* state = new VoodkaWaterSpectrumState();
    state->config = *config;
    const std::size_t count = static_cast<std::size_t>(config->resolution) *
                              config->resolution;
    state->initial.assign(count, Complex(0.0, 0.0));
    state->working.assign(count, Complex(0.0, 0.0));
    state->transform.resize(count);
    state->height.assign(count, 0.0f);
    state->slopeX.assign(count, 0.0f);
    state->slopeZ.assign(count, 0.0f);
    uint32_t seed = config->seed;
    for (uint32_t z = 0; z < config->resolution; ++z) {
        for (uint32_t x = 0; x < config->resolution; ++x) {
            const double kx = waveNumber(x, config->resolution);
            const double kz = waveNumber(z, config->resolution);
            const double k = std::sqrt(kx * kx + kz * kz);
            const double amplitude =
                std::exp(-k * k * 0.02) * static_cast<double>(config->gravity) * 0.01;
            const double phase = static_cast<double>(nextRandom(seed) & 0xffffu) /
                                 65535.0 * 2.0 * 3.141592653589793;
            state->initial[static_cast<std::size_t>(z) * config->resolution + x] =
                Complex(amplitude * std::cos(phase), amplitude * std::sin(phase));
        }
    }
    for (uint32_t z = 0; z < config->resolution; ++z) {
        for (uint32_t x = 0; x < config->resolution; ++x) {
            const bool conjugateHalf =
                x > config->resolution / 2u ||
                (x == config->resolution / 2u && z > config->resolution / 2u);
            if (!conjugateHalf) continue;
            const uint32_t sx = (config->resolution - x) % config->resolution;
            const uint32_t sz = (config->resolution - z) % config->resolution;
            const std::size_t index =
                static_cast<std::size_t>(z) * config->resolution + x;
            const std::size_t source =
                static_cast<std::size_t>(sz) * config->resolution + sx;
            state->initial[index] = std::conj(state->initial[source]);
        }
    }
    for (uint32_t axis = 0; axis < 2; ++axis) {
        const uint32_t index = axis == 0 ? 0 : config->resolution / 2u;
        for (uint32_t other = 0; other < config->resolution; ++other) {
            const std::size_t a =
                static_cast<std::size_t>(other) * config->resolution + index;
            const std::size_t b =
                static_cast<std::size_t>(index) * config->resolution + other;
            state->initial[a] = Complex(state->initial[a].real(), 0.0);
            state->initial[b] = Complex(state->initial[b].real(), 0.0);
        }
    }
    vk_water_spectrum_evolve(state, 0.0);
    return state;
}

extern "C" void vk_water_spectrum_destroy(VoodkaWaterSpectrumState* state) {
    delete state;
}

extern "C" void vk_water_spectrum_evolve(VoodkaWaterSpectrumState* state,
                                         double timeSeconds) {
    if (!state) return;
    const uint32_t n = state->config.resolution;
    std::array<Complex, VK_WATER_SPECTRUM_MAX_SIZE> line{};
    for (uint32_t z = 0; z < n; ++z) {
        for (uint32_t x = 0; x < n; ++x) {
            const double kx = waveNumber(x, n);
            const double kz = waveNumber(z, n);
            const double omega =
                std::sqrt(state->config.gravity *
                          std::sqrt(kx * kx + kz * kz));
            const double phase = omega * timeSeconds;
            state->working[static_cast<std::size_t>(z) * n + x] =
                state->initial[static_cast<std::size_t>(z) * n + x] *
                Complex(std::cos(phase), std::sin(phase));
        }
    }
    std::vector<Complex>& buffer = state->transform;
    std::copy(state->working.begin(), state->working.end(), buffer.begin());
    fft2d(buffer, n, true, line.data());
    for (std::size_t i = 0; i < buffer.size(); ++i)
        state->height[i] = static_cast<float>(buffer[i].real());

    for (uint32_t z = 0; z < n; ++z) {
        for (uint32_t x = 0; x < n; ++x) {
            const double kx = waveNumber(x, n);
            const double kz = waveNumber(z, n);
            const std::size_t index = static_cast<std::size_t>(z) * n + x;
            buffer[index] = state->working[index] * Complex(0.0, kx);
        }
    }
    fft2d(buffer, n, true, line.data());
    for (std::size_t i = 0; i < buffer.size(); ++i)
        state->slopeX[i] = static_cast<float>(buffer[i].real());

    for (uint32_t z = 0; z < n; ++z) {
        for (uint32_t x = 0; x < n; ++x) {
            const double kz = waveNumber(z, n);
            const std::size_t index = static_cast<std::size_t>(z) * n + x;
            buffer[index] = state->working[index] * Complex(0.0, kz);
        }
    }
    fft2d(buffer, n, true, line.data());
    for (std::size_t i = 0; i < buffer.size(); ++i)
        state->slopeZ[i] = static_cast<float>(buffer[i].real());
}

extern "C" const float* vk_water_spectrum_height(
    const VoodkaWaterSpectrumState* state) {
    return state ? state->height.data() : nullptr;
}

extern "C" const float* vk_water_spectrum_slope_x(
    const VoodkaWaterSpectrumState* state) {
    return state ? state->slopeX.data() : nullptr;
}

extern "C" const float* vk_water_spectrum_slope_z(
    const VoodkaWaterSpectrumState* state) {
    return state ? state->slopeZ.data() : nullptr;
}

extern "C" double vk_water_spectrum_energy(
    const VoodkaWaterSpectrumState* state) {
    if (!state) return 0.0;
    double energy = 0.0;
    for (const Complex& value : state->working)
        energy += value.real() * value.real() + value.imag() * value.imag();
    return energy / static_cast<double>(state->working.size() *
                                        state->working.size());
}

extern "C" uint32_t vk_water_spectrum_roundtrip(
    const VoodkaWaterSpectrumConfigV1* config,
    const float* inputReal, const float* inputImag,
    float* outputReal, float* outputImag) {
    if (!vk_water_spectrum_valid(config) || !inputReal || !inputImag ||
        !outputReal || !outputImag)
        return 0;
    const std::size_t count = static_cast<std::size_t>(config->resolution) *
                              config->resolution;
    std::array<Complex, VK_WATER_SPECTRUM_MAX_SIZE> line{};
    std::vector<Complex> data(count);
    for (std::size_t i = 0; i < count; ++i)
        data[i] = Complex(inputReal[i], inputImag[i]);
    fft2d(data, config->resolution, false, line.data());
    fft2d(data, config->resolution, true, line.data());
    for (std::size_t i = 0; i < count; ++i) {
        outputReal[i] = static_cast<float>(data[i].real());
        outputImag[i] = static_cast<float>(data[i].imag());
    }
    return 1;
}
