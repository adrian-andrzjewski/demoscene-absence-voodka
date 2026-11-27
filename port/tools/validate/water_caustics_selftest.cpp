#include "water_caustics.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.caustics: %s\n", message);
    return condition;
}

VoodkaWaterCausticsConfigV1 makeConfig() {
    VoodkaWaterCausticsConfigV1 config{};
    config.version = VK_WATER_CAUSTICS_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_CAUSTICS_CONFIG_V1_SIZE;
    config.field_width = 128;
    config.field_height = 128;
    config.update_period = 4;
    config.gain = 0.5f;
    return config;
}

std::vector<float> makeHeights(double phase) {
    std::vector<float> heights(128u * 128u);
    for (uint32_t y = 0; y < 128; ++y) {
        for (uint32_t x = 0; x < 128; ++x)
            heights[y * 128u + x] = static_cast<float>(
                std::sin(x * 0.09 + phase) + std::cos(y * 0.07 + phase));
    }
    return heights;
}

}  // namespace

int main() {
    const auto config = makeConfig();
    if (!expect(vk_water_caustics_valid(&config) == 1, "valid config rejected"))
        return 1;
    VoodkaWaterCausticsConfigV1 bad = config;
    bad.update_period = 0;
    if (!expect(vk_water_caustics_valid(&bad) == 0, "zero period accepted"))
        return 1;

    VoodkaWaterCausticsState* state = vk_water_caustics_create(&config);
    if (!expect(state != nullptr, "caustic state creation failed")) return 1;
    const auto first = makeHeights(0.0);
    if (!expect(vk_water_caustics_update(state, first.data(), 0) == 1,
                "initial caustic update failed"))
        return 1;
    const uint64_t initialHash = vk_water_caustics_hash(state);
    const float before = vk_water_caustics_sample(state, 32.0, 16.0);
    if (!expect(vk_water_caustics_update(state, first.data(), 1) == 1 &&
                    vk_water_caustics_hash(state) == initialHash,
                "caustic field updated before its period"))
        return 1;
    const auto next = makeHeights(0.02);
    if (!expect(vk_water_caustics_update(state, next.data(), 4) == 1 &&
                    vk_water_caustics_hash(state) != initialHash,
                "amortized caustic update did not occur"))
        return 1;
    const float after = vk_water_caustics_sample(state, 32.0, 16.0);
    if (!expect(std::isfinite(after) && std::fabs(after - before) < 0.2,
                "consecutive caustic frames are not coherent"))
        return 1;
    if (!expect(vk_water_caustics_sample(state, -10.0, 999.0) ==
                    vk_water_caustics_sample(state, 0.0, 39.0),
                "caustic clamped sampling mismatch"))
        return 1;
    std::printf("water.caustics: period=4 initial=%016llx coherent_delta=%.4f "
                "clamped sampling passed\n",
                static_cast<unsigned long long>(initialHash),
                std::fabs(after - before));
    vk_water_caustics_destroy(state);
    return 0;
}
