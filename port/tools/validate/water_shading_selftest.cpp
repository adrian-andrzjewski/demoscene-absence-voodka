#include "water_shading.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.shading: %s\n", message);
    return condition;
}

VoodkaWaterShadingConfigV1 makeConfig() {
    VoodkaWaterShadingConfigV1 config{};
    config.version = VK_WATER_SHADING_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_SHADING_CONFIG_V1_SIZE;
    config.color_space = VK_WATER_COLOR_SPACE_DISPLAY_RGB;
    config.foam_enabled = 1;
    config.fresnel_f0 = 0.02f;
    config.absorption_r = 0.45f;
    config.absorption_g = 0.12f;
    config.absorption_b = 0.04f;
    config.scatter = 0.12f;
    config.foam_threshold = 0.3f;
    config.foam_gain = 1.2f;
    config.specular_power = 48.0f;
    config.max_depth = 4.0f;
    return config;
}

bool testConfigAndLut() {
    const VoodkaWaterShadingConfigV1 config = makeConfig();
    if (!expect(vk_water_shading_valid(&config) == 1, "valid config rejected"))
        return false;
    VoodkaWaterShadingConfigV1 bad = config;
    bad.absorption_r = -1.0f;
    if (!expect(vk_water_shading_valid(&bad) == 0, "negative absorption accepted"))
        return false;
    bad = config;
    bad.specular_power = 0.0f;
    if (!expect(vk_water_shading_valid(&bad) == 0, "zero specular power accepted"))
        return false;

    std::array<float, VK_WATER_ABSORPTION_LUT_ENTRIES> red{};
    std::array<float, VK_WATER_ABSORPTION_LUT_ENTRIES> green{};
    std::array<float, VK_WATER_ABSORPTION_LUT_ENTRIES> blue{};
    vk_water_build_absorption_lut(&config, red.data(), green.data(), blue.data(),
                                  static_cast<uint32_t>(red.size()));
    if (!expect(std::fabs(red.front() - 1.0f) < 1e-6f &&
                    std::fabs(blue.back() - std::exp(-0.04f * 4.0f)) < 1e-6f,
                "absorption LUT endpoints wrong"))
        return false;
    for (std::size_t i = 1; i < red.size(); ++i) {
        if (!expect(red[i] <= red[i - 1] && green[i] <= green[i - 1] &&
                        blue[i] <= blue[i - 1],
                    "absorption LUT is not monotonic"))
            return false;
    }
    if (!expect(red.back() < blue.back(), "red should attenuate fastest"))
        return false;
    return true;
}

bool testFresnel() {
    const VoodkaWaterShadingConfigV1 config = makeConfig();
    const float grazing = vk_water_fresnel_schlick(&config, 0.0);
    const float normal = vk_water_fresnel_schlick(&config, 1.0);
    if (!expect(std::fabs(grazing - 1.0f) < 1e-6f,
                "grazing Fresnel should be one") ||
        !expect(std::fabs(normal - config.fresnel_f0) < 1e-6f,
                "normal Fresnel should be F0"))
        return false;
    float previous = grazing;
    for (uint32_t i = 1; i <= 100; ++i) {
        const float value =
            vk_water_fresnel_schlick(&config, static_cast<double>(i) / 100.0);
        if (!expect(value <= previous + 1e-6f, "Fresnel is not monotonic"))
            return false;
        previous = value;
    }
    if (!expect(std::fabs(vk_water_fresnel_schlick(&config, 0.5) - 1.0f) < 1e-6f,
                "total internal reflection was not applied"))
        return false;
    return true;
}

VoodkaWaterShadingInputV1 makeInput() {
    VoodkaWaterShadingInputV1 input{};
    input.normal_x = 0.0f;
    input.normal_y = 0.0f;
    input.normal_z = 1.0f;
    input.view_x = 0.0f;
    input.view_y = 0.0f;
    input.view_z = 1.0f;
    input.scene_r = 0.6f;
    input.scene_g = 0.4f;
    input.scene_b = 0.2f;
    input.reflection_r = 0.8f;
    input.reflection_g = 0.85f;
    input.reflection_b = 0.9f;
    input.depth = 1.0f;
    input.jacobian = 1.0f;
    input.slope = 0.0f;
    return input;
}

bool testPixelShading() {
    VoodkaWaterShadingConfigV1 config = makeConfig();
    config.scatter = 0.0f;
    VoodkaWaterShadingInputV1 input = makeInput();
    VoodkaWaterColorV1 shallow{};
    VoodkaWaterColorV1 deep{};
    if (!expect(vk_water_shade_pixel(&config, &input, &shallow) == 1,
                "shallow shading rejected"))
        return false;
    std::array<float, VK_WATER_ABSORPTION_LUT_ENTRIES> red{};
    std::array<float, VK_WATER_ABSORPTION_LUT_ENTRIES> green{};
    std::array<float, VK_WATER_ABSORPTION_LUT_ENTRIES> blue{};
    vk_water_build_absorption_lut(&config, red.data(), green.data(), blue.data(),
                                  VK_WATER_ABSORPTION_LUT_ENTRIES);
    VoodkaWaterColorV1 lutResult{};
    if (!expect(vk_water_shade_pixel_lut(&config, &input, red.data(), green.data(),
                                         blue.data(), VK_WATER_ABSORPTION_LUT_ENTRIES,
                                         &lutResult) == 1,
                "LUT shading rejected") ||
        !expect(lutResult.r == shallow.r && lutResult.g == shallow.g &&
                    lutResult.b == shallow.b,
                "LUT path differs from the convenience wrapper"))
        return false;
    input.depth = 4.0f;
    if (!expect(vk_water_shade_pixel(&config, &input, &deep) == 1,
                "deep shading rejected"))
        return false;
    if (!expect(deep.r < shallow.r && deep.g < shallow.g && deep.b < shallow.b,
                "deeper water did not darken"))
        return false;

    input = makeInput();
    input.jacobian = 0.0f;
    input.slope = 8.0f;
    VoodkaWaterColorV1 foam{};
    if (!expect(vk_water_shade_pixel(&config, &input, &foam) == 1,
                "foam shading rejected"))
        return false;
    if (!expect(foam.r > shallow.r && foam.g > shallow.g && foam.b > shallow.b,
                "foam did not brighten crests"))
        return false;

    const float channels[3] = {shallow.r, shallow.g, shallow.b};
    for (float value : channels)
        if (!expect(std::isfinite(value) && value >= 0.0f && value <= 1.0f,
                    "shaded channel out of range"))
            return false;
    VoodkaWaterColorV1 repeat{};
    vk_water_shade_pixel(&config, &input, &repeat);
    if (!expect(repeat.r == foam.r && repeat.g == foam.g && repeat.b == foam.b,
                "shading is not deterministic"))
        return false;
    return true;
}

}  // namespace

int main() {
    if (!testConfigAndLut()) return 1;
    if (!testFresnel()) return 1;
    if (!testPixelShading()) return 1;
    std::printf("water.shading: config/LUT, Fresnel/TIR, absorption depth, "
                "foam crest, and determinism checks passed\n");
    return 0;
}
