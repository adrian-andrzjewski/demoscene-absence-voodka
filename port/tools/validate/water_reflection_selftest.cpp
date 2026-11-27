#include "water_reflection.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.reflection: %s\n", message);
    return condition;
}

VoodkaWaterReflectionConfigV1 makeConfig() {
    VoodkaWaterReflectionConfigV1 config{};
    config.version = VK_WATER_REFLECTION_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_REFLECTION_CONFIG_V1_SIZE;
    config.source_width = 320;
    config.source_height = 200;
    config.source_stride = 320;
    config.source_allocation = 64000;
    config.horizon_row = 100;
    return config;
}

}  // namespace

int main() {
    const VoodkaWaterReflectionConfigV1 config = makeConfig();
    if (!expect(vk_water_reflection_valid(&config) == 1, "valid config rejected"))
        return 1;
    VoodkaWaterReflectionConfigV1 bad = config;
    bad.horizon_row = 200;
    if (!expect(vk_water_reflection_valid(&bad) == 0, "bad horizon accepted"))
        return 1;
    bad = config;
    bad.source_allocation = 100;
    if (!expect(vk_water_reflection_valid(&bad) == 0, "short source accepted"))
        return 1;

    std::vector<uint8_t> source(64000);
    for (std::size_t i = 0; i < source.size(); ++i)
        source[i] = static_cast<uint8_t>((i * 13u + 7u) & 0xffu);
    std::vector<uint8_t> target(VK_WATER_REFLECTION_TARGET_BYTES + 16u, 0xa5u);
    if (!expect(vk_water_reflection_generate(&config, source.data(),
                                             target.data()) == 1,
                "reflection generation failed"))
        return 1;
    for (uint32_t y = 0; y < VK_WATER_REFLECTION_TARGET_HEIGHT; ++y) {
        const int32_t mirrored = 100 - (static_cast<int32_t>(y) * 2 - 100);
        const std::size_t sourceY = static_cast<std::size_t>(
            std::clamp<int32_t>(mirrored, 0, 199));
        for (uint32_t x = 0; x < VK_WATER_REFLECTION_TARGET_WIDTH; ++x) {
            const uint8_t expected = source[sourceY * 320u + x * 2u];
            if (!expect(target[y * VK_WATER_REFLECTION_TARGET_WIDTH + x] ==
                            expected,
                        "reflection sample mismatch"))
                return 1;
        }
    }
    for (std::size_t i = VK_WATER_REFLECTION_TARGET_BYTES; i < target.size(); ++i)
        if (!expect(target[i] == 0xa5u, "reflection wrote past its target"))
            return 1;
    std::vector<uint8_t> repeat(VK_WATER_REFLECTION_TARGET_BYTES);
    vk_water_reflection_generate(&config, source.data(), repeat.data());
    if (!expect(std::memcmp(repeat.data(), target.data(), repeat.size()) == 0,
                "reflection is not deterministic"))
        return 1;
    std::printf("water.reflection: 160x100 mirrored half-res pass, bounds, and "
                "determinism passed\n");
    return 0;
}
