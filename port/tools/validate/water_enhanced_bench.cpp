#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <intrin.h>

#include "water_caustics.h"
#include "water_field.h"
#include "water_gerstner.h"
#include "water_reflection.h"
#include "water_sampler.h"
#include "water_spectrum.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

LARGE_INTEGER g_frequency{};

double elapsedUs(const LARGE_INTEGER& begin, const LARGE_INTEGER& end) {
    return static_cast<double>(end.QuadPart - begin.QuadPart) * 1.0e6 /
           static_cast<double>(g_frequency.QuadPart);
}

void cpuBrand(char* output, std::size_t capacity) {
    std::array<int, 4> registers{};
    __cpuid(registers.data(), 0x80000000);
    if (static_cast<uint32_t>(registers[0]) < 0x80000004u) {
        std::snprintf(output, capacity, "unknown");
        return;
    }
    char brand[49]{};
    for (int leaf = 0; leaf < 3; ++leaf) {
        __cpuid(registers.data(), 0x80000002 + leaf);
        std::memcpy(brand + leaf * 16, registers.data(), 16);
    }
    brand[48] = '\0';
    const char* first = brand;
    while (*first == ' ') ++first;
    std::snprintf(output, capacity, "%s", first);
}

uint64_t hashBytes(const void* data, std::size_t size, uint64_t seed = 0x811c9dc5ull) {
    const auto* bytes = static_cast<const uint8_t*>(data);
    uint64_t hash = seed;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

struct Result {
    const char* name;
    std::array<double, 20> samples{};
    uint64_t hash = 0;
    double median = 0.0;
    double p95 = 0.0;
};

void summarize(Result& result) {
    std::sort(result.samples.begin(), result.samples.end());
    result.median = result.samples[10];
    result.p95 = result.samples[18];
}

template <typename Function>
void measure(Result& result, Function&& function) {
    for (int i = 0; i < 2; ++i) function();
    for (std::size_t i = 0; i < result.samples.size(); ++i) {
        LARGE_INTEGER begin{};
        LARGE_INTEGER end{};
        QueryPerformanceCounter(&begin);
        const uint64_t hash = function();
        QueryPerformanceCounter(&end);
        result.samples[i] = elapsedUs(begin, end);
        result.hash = hash;
    }
    summarize(result);
}

VoodkaWaterFieldConfigV1 fieldConfig() {
    VoodkaWaterFieldConfigV1 config{};
    config.version = VK_WATER_FIELD_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_FIELD_CONFIG_V1_SIZE;
    config.width = 128;
    config.height = 128;
    config.halo = 2;
    config.c2 = 0.25f;
    config.damping = 0.999f;
    config.max_steps_per_call = 8;
    return config;
}

uint64_t fieldWorkload() {
    VoodkaWaterFieldState* field = vk_water_field_create(&fieldConfig());
    for (uint32_t tick = 0; tick < 200; ++tick) {
        vk_water_field_emit_drop(field, 40 + tick % 48, 40 + tick % 53, 0.5f, 2);
        vk_water_field_advance(field, 1, nullptr);
    }
    const uint64_t hash = vk_water_field_hash(field);
    vk_water_field_destroy(field);
    return hash;
}

std::vector<VoodkaWaterWaveComponentV1> waves() {
    std::vector<VoodkaWaterWaveComponentV1> result(8);
    for (uint32_t i = 0; i < 8; ++i) {
        const double angle = 2.399963 * i;
        result[i].direction_x = static_cast<float>(std::cos(angle));
        result[i].direction_z = static_cast<float>(std::sin(angle));
        result[i].wavenumber = static_cast<float>(2.0 * 3.141592653589793 /
                                                  (64.0 / (i + 1u)));
        result[i].amplitude = 0.05f;
        result[i].steepness = 0.7f;
        result[i].phase = static_cast<float>(i);
    }
    return result;
}

uint64_t gerstnerWorkload() {
    VoodkaWaterGerstnerConfigV1 config{};
    config.version = VK_WATER_GERSTNER_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_GERSTNER_CONFIG_V1_SIZE;
    config.component_count = 8;
    config.steepness_limit = 1.0f;
    config.gravity = 9.81f;
    const auto components = waves();
    VoodkaWaterGerstnerState* state =
        vk_water_gerstner_create(&config, components.data());
    vk_water_gerstner_prepare(state, 1.25);
    VoodkaWaterGerstnerSampleV1 sample{};
    uint64_t hash = 0x811c9dc5ull;
    for (uint32_t i = 0; i < 4096; ++i) {
        vk_water_gerstner_evaluate(state, i % 128, i / 32, &sample);
        hash ^= static_cast<uint64_t>(sample.height * 1000.0f);
        hash *= 1099511628211ull;
    }
    vk_water_gerstner_destroy(state);
    return hash;
}

uint64_t samplerWorkload() {
    VoodkaWaterSourceViewV1 source{};
    source.version = VK_WATER_TYPES_VERSION_1;
    source.struct_size = VK_WATER_SOURCE_VIEW_V1_SIZE;
    source.pixel_format = VK_WATER_PIXEL_FORMAT_INDEX8;
    source.address_mode = VK_WATER_BORDER_CLAMP;
    source.width = 320;
    source.height = 200;
    source.row_stride_bytes = 320;
    source.allocation_bytes = 64000;
    std::vector<uint8_t> pixels(64000);
    std::vector<uint8_t> palette(768);
    for (std::size_t i = 0; i < pixels.size(); ++i)
        pixels[i] = static_cast<uint8_t>((i * 13u + 7u) & 0xffu);
    for (std::size_t i = 0; i < palette.size(); ++i)
        palette[i] = static_cast<uint8_t>((i * 31u) & 63u);
    source.pixels = pixels.data();
    VoodkaWaterSamplerConfigV1 config{};
    config.version = VK_WATER_SAMPLER_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_SAMPLER_CONFIG_V1_SIZE;
    config.filter = VK_WATER_FILTER_BILINEAR;
    config.color_space = VK_WATER_COLOR_SPACE_DISPLAY_RGB;
    config.u_address = VK_WATER_BORDER_CLAMP;
    config.v_address = VK_WATER_BORDER_CLAMP;
    VoodkaWaterColorV1 color{};
    uint64_t hash = 0x811c9dc5ull;
    for (uint32_t i = 0; i < 4096; ++i) {
        vk_water_sample_index8(&source, palette.data(), &config,
                               (i * 17u) % 320u, (i * 29u) % 200u, &color);
        hash ^= static_cast<uint64_t>(color.r * 255.0f);
        hash *= 1099511628211ull;
    }
    return hash;
}

uint64_t spectrumWorkload() {
    VoodkaWaterSpectrumConfigV1 config{};
    config.version = VK_WATER_SPECTRUM_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_SPECTRUM_CONFIG_V1_SIZE;
    config.resolution = 64;
    config.seed = 0x1234u;
    config.gravity = 9.81f;
    VoodkaWaterSpectrumState* state = vk_water_spectrum_create(&config);
    for (uint32_t tick = 0; tick < 20; ++tick)
        vk_water_spectrum_evolve(state, tick * 0.016);
    const uint64_t hash = hashBytes(vk_water_spectrum_height(state),
                                    64u * 64u * sizeof(float));
    vk_water_spectrum_destroy(state);
    return hash;
}

}  // namespace

int main(int argc, char** argv) {
    QueryPerformanceFrequency(&g_frequency);
    char cpu[128]{};
    cpuBrand(cpu, sizeof cpu);
    SYSTEM_INFO systemInfo{};
    GetSystemInfo(&systemInfo);
    std::printf("water_enhanced_bench: cpu=%s logical_processors=%lu "
                "backend=scalar-cpp warmups=2 samples=20 uncertainty=median+p95 "
                "qpc_hz=%lld\n",
                cpu, static_cast<unsigned long>(systemInfo.dwNumberOfProcessors),
                static_cast<long long>(g_frequency.QuadPart));

    Result field{"field_200steps"};
    Result gerstner{"gerstner_4096"};
    Result sampler{"sampler_4096"};
    Result spectrum{"spectrum_64_20"};
    if (argc == 2 && std::strcmp(argv[1], "--spectrum-only") == 0) {
        measure(spectrum, spectrumWorkload);
        std::printf("  %-18s median=%9.3f us p95=%9.3f us hash=%016llx\n",
                    spectrum.name, spectrum.median, spectrum.p95,
                    static_cast<unsigned long long>(spectrum.hash));
        return 0;
    }
    measure(field, fieldWorkload);
    measure(gerstner, gerstnerWorkload);
    measure(sampler, samplerWorkload);
    measure(spectrum, spectrumWorkload);
    for (const Result* result : {&field, &gerstner, &sampler, &spectrum})
        std::printf("  %-18s median=%9.3f us p95=%9.3f us hash=%016llx\n",
                    result->name, result->median, result->p95,
                    static_cast<unsigned long long>(result->hash));
    return 0;
}
