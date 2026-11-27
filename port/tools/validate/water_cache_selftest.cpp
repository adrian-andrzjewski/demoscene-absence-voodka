#include "water_field.h"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.cache: %s\n", message);
    return condition;
}

VoodkaWaterFieldConfigV1 makeConfig() {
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

uint64_t run(uint32_t workers) {
    VoodkaWaterFieldState* field = vk_water_field_create(&makeConfig());
    for (uint32_t frame = 0; frame < 40; ++frame) {
        vk_water_field_emit_drop(field, 20 + frame % 80, 20 + frame % 71,
                                 0.5f, 2);
        vk_water_field_advance_workers(field, 1, workers, nullptr);
    }
    const uint64_t hash = vk_water_field_hash(field);
    vk_water_field_destroy(field);
    return hash;
}

}  // namespace

int main() {
    VoodkaWaterFieldState* field = vk_water_field_create(&makeConfig());
    if (!expect(field != nullptr, "field creation failed")) return 1;
    const uint32_t stride = vk_water_field_row_stride(field);
    const uint64_t bytes = vk_water_field_memory_bytes(field);
    if (!expect(stride % 16u == 0 && stride >= 132u,
                "field row stride is not 64-byte aligned"))
        return 1;
    if (!expect(bytes == static_cast<uint64_t>(stride) * 132u * 3u * sizeof(float),
                "field memory footprint accounting mismatch"))
        return 1;
    vk_water_field_destroy(field);

    const uint64_t first = run(1);
    const uint64_t second = run(4);
    if (!expect(first == second, "aligned layout changed worker determinism"))
        return 1;

    LARGE_INTEGER frequency{};
    QueryPerformanceFrequency(&frequency);
    std::array<double, 20> samples{};
    for (double& sample : samples) {
        VoodkaWaterFieldState* timed = vk_water_field_create(&makeConfig());
        LARGE_INTEGER begin{};
        LARGE_INTEGER end{};
        QueryPerformanceCounter(&begin);
        for (uint32_t i = 0; i < 100; ++i)
            vk_water_field_advance_workers(timed, 1, 1, nullptr);
        QueryPerformanceCounter(&end);
        sample = static_cast<double>(end.QuadPart - begin.QuadPart) * 1.0e6 /
                 static_cast<double>(frequency.QuadPart);
        vk_water_field_destroy(timed);
    }
    std::sort(samples.begin(), samples.end());
    std::printf("water.cache: stride=%u floats footprint=%llu bytes hash=%016llx "
                "100-step median=%.1f us p95=%.1f us\n",
                stride, static_cast<unsigned long long>(bytes),
                static_cast<unsigned long long>(first), samples[10], samples[18]);
    return 0;
}
