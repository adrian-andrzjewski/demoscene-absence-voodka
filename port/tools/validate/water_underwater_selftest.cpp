#include "water_underwater.h"

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.underwater: %s\n", message);
    return condition;
}

}  // namespace

int main() {
    VoodkaWaterUnderwaterConfigV1 config{};
    config.version = VK_WATER_UNDERWATER_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_UNDERWATER_CONFIG_V1_SIZE;
    config.hysteresis = 0.25f;
    config.transition_band = 0.5f;

    float factor = 0.0f;
    for (uint32_t i = 0; i < 20; ++i)
        factor = vk_water_underwater_factor(&config, -2.0f, 0.0f, factor);
    if (!expect(factor > 0.95f, "camera-below-plane state not reached"))
        return 1;
    const float held = vk_water_underwater_factor(&config, -0.1f, 0.0f, factor);
    if (!expect(held > 0.9f, "hysteresis released too early")) return 1;
    for (uint32_t i = 0; i < 20; ++i)
        factor = vk_water_underwater_factor(&config, 2.0f, 0.0f, factor);
    if (!expect(factor < 0.05f, "camera-above-plane state not reached"))
        return 1;
    const float above =
        vk_water_underwater_factor(&config, 0.05f, 0.0f, factor);
    if (!expect(above < 0.5f, "near-surface state inverted")) return 1;
    if (!expect(vk_water_underwater_factor(&config, NAN, 0.0f, above) == above,
                "non-finite camera height changed the state"))
        return 1;
    std::printf("water.underwater: below/above transitions, hysteresis, and "
                "invalid-input hold passed\n");
    return 0;
}
