#include "water_shading.h"

#include <algorithm>
#include <cmath>

namespace {

void normalize3(double& x, double& y, double& z) {
    const double length = std::sqrt(x * x + y * y + z * z);
    if (length <= 1e-12) {
        x = 0.0;
        y = 1.0;
        z = 0.0;
        return;
    }
    x /= length;
    y /= length;
    z /= length;
}

double smoothstep(double value) {
    const double t = std::clamp(value, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

double lutLookup(const float* lut, uint32_t count, double depth,
                 double maxDepth) {
    if (count == 0 || maxDepth <= 0.0) return 1.0;
    const double position = std::clamp(depth / maxDepth, 0.0, 1.0) *
                            static_cast<double>(count - 1u);
    const uint32_t low = static_cast<uint32_t>(std::floor(position));
    const uint32_t high = std::min(low + 1u, count - 1u);
    const double fraction = position - static_cast<double>(low);
    return static_cast<double>(lut[low]) * (1.0 - fraction) +
           static_cast<double>(lut[high]) * fraction;
}

}  // namespace

extern "C" uint32_t vk_water_shading_valid(
    const VoodkaWaterShadingConfigV1* config) {
    if (!config || config->version != VK_WATER_SHADING_CONFIG_VERSION_1 ||
        config->struct_size != VK_WATER_SHADING_CONFIG_V1_SIZE)
        return 0;
    if (config->color_space != VK_WATER_COLOR_SPACE_DISPLAY_RGB &&
        config->color_space != VK_WATER_COLOR_SPACE_LINEAR_SRGB)
        return 0;
    if (!std::isfinite(config->fresnel_f0) || config->fresnel_f0 < 0.0f ||
        config->fresnel_f0 > 1.0f)
        return 0;
    const float absorption[3] = {config->absorption_r, config->absorption_g,
                                 config->absorption_b};
    for (float value : absorption)
        if (!std::isfinite(value) || value < 0.0f) return 0;
    if (!std::isfinite(config->scatter) || config->scatter < 0.0f ||
        config->scatter > 1.0f)
        return 0;
    if (!std::isfinite(config->foam_threshold) || config->foam_threshold < 0.0f ||
        !std::isfinite(config->foam_gain) || config->foam_gain < 0.0f ||
        !std::isfinite(config->specular_power) || config->specular_power <= 0.0f ||
        !std::isfinite(config->max_depth) || config->max_depth <= 0.0f)
        return 0;
    return 1;
}

extern "C" uint32_t vk_water_shade_pixel(
    const VoodkaWaterShadingConfigV1* config,
    const VoodkaWaterShadingInputV1* input,
    VoodkaWaterColorV1* output) {
    if (!vk_water_shading_valid(config) || !input || !output) return 0;
    float lutRed[VK_WATER_ABSORPTION_LUT_ENTRIES] = {};
    float lutGreen[VK_WATER_ABSORPTION_LUT_ENTRIES] = {};
    float lutBlue[VK_WATER_ABSORPTION_LUT_ENTRIES] = {};
    vk_water_build_absorption_lut(config, lutRed, lutGreen, lutBlue,
                                  VK_WATER_ABSORPTION_LUT_ENTRIES);
    return vk_water_shade_pixel_lut(config, input, lutRed, lutGreen, lutBlue,
                                    VK_WATER_ABSORPTION_LUT_ENTRIES, output);
}

extern "C" void vk_water_build_absorption_lut(
    const VoodkaWaterShadingConfigV1* config, float* red, float* green,
    float* blue, uint32_t count) {
    if (!vk_water_shading_valid(config) || !red || !green || !blue || count == 0)
        return;
    const double coefficients[3] = {config->absorption_r, config->absorption_g,
                                    config->absorption_b};
    for (uint32_t i = 0; i < count; ++i) {
        const double depth = static_cast<double>(i) /
                             static_cast<double>(count - 1u) * config->max_depth;
        red[i] = static_cast<float>(std::exp(-coefficients[0] * depth));
        green[i] = static_cast<float>(std::exp(-coefficients[1] * depth));
        blue[i] = static_cast<float>(std::exp(-coefficients[2] * depth));
    }
}

extern "C" float vk_water_fresnel_schlick(
    const VoodkaWaterShadingConfigV1* config, double cosTheta) {
    if (!vk_water_shading_valid(config)) return 0.0f;
    const double c = std::clamp(cosTheta, 0.0, 1.0);
    const double inverse = 1.0 - c;
    const double fifth = inverse * inverse * inverse * inverse * inverse;
    const double f0 = config->fresnel_f0;
    const double sinT2 = 1.777 * (1.0 - c * c);
    if (sinT2 > 1.0) return 1.0f;
    return static_cast<float>(f0 + (1.0 - f0) * fifth);
}

extern "C" uint32_t vk_water_shade_pixel_lut(
    const VoodkaWaterShadingConfigV1* config,
    const VoodkaWaterShadingInputV1* input,
    const float* absorption_red,
    const float* absorption_green,
    const float* absorption_blue,
    uint32_t lut_entries,
    VoodkaWaterColorV1* output) {
    if (!vk_water_shading_valid(config) || !input || !output ||
        !absorption_red || !absorption_green || !absorption_blue ||
        lut_entries < 2u)
        return 0;
    double nx = input->normal_x;
    double ny = input->normal_y;
    double nz = input->normal_z;
    double vx = input->view_x;
    double vy = input->view_y;
    double vz = input->view_z;
    normalize3(nx, ny, nz);
    normalize3(vx, vy, vz);
    const bool underwater = input->depth < 0.0f;
    const double cosTheta = std::clamp(nx * vx + ny * vy + nz * vz, 0.0, 1.0);
    const double fresnel =
        underwater ? 0.0 : vk_water_fresnel_schlick(config, cosTheta);
    const double sinT2 = 1.777 * (1.0 - cosTheta * cosTheta);
    const double transmission =
        underwater ? 1.0 : (sinT2 > 1.0 ? 0.0 : 1.0 - fresnel);

    const double depth = std::clamp(
        std::fabs(static_cast<double>(input->depth)), 0.0,
        static_cast<double>(config->max_depth));
    const double attenuation[3] = {
        lutLookup(absorption_red, lut_entries, depth, config->max_depth),
        lutLookup(absorption_green, lut_entries, depth, config->max_depth),
        lutLookup(absorption_blue, lut_entries, depth, config->max_depth),
    };
    const double scatterTerm = config->scatter * (1.0 - attenuation[1]);
    const double scene[3] = {input->scene_r, input->scene_g, input->scene_b};
    const double reflected[3] = {input->reflection_r, input->reflection_g,
                                 input->reflection_b};
    double channels[3] = {};
    for (uint32_t channel = 0; channel < 3; ++channel) {
        const double causticGain =
            std::clamp(1.0 + static_cast<double>(input->caustic), 0.0, 2.0);
        const double refracted =
            (scene[channel] * attenuation[channel] + scatterTerm) * causticGain;
        channels[channel] = fresnel * reflected[channel] + transmission * refracted;
    }

    if (underwater) {
        channels[0] *= 0.65;
        channels[1] *= 0.9;
        channels[2] = std::min(1.0, channels[2] * 1.05 + 0.02);
    }

    const double lx = 0.4;
    const double ly = 0.7;
    const double lz = 0.6;
    double hx = lx + vx;
    double hy = ly + vy;
    double hz = lz + vz;
    normalize3(hx, hy, hz);
    const double specular =
        0.2 * std::pow(std::clamp(nx * hx + ny * hy + nz * hz, 0.0, 1.0),
                       static_cast<double>(config->specular_power));
    for (double& channel : channels) channel += specular;

    if (config->foam_enabled) {
        const double crest = 1.0 - std::clamp(static_cast<double>(input->jacobian),
                                              0.0, 1.0);
        const double slope = std::clamp(static_cast<double>(input->slope) / 8.0,
                                        0.0, 1.0);
        const double drive = std::max(crest, slope);
        const double threshold = std::clamp(static_cast<double>(config->foam_threshold),
                                            0.0, 0.99);
        const double normalized = (drive - threshold) / (1.0 - threshold);
        const double foam = smoothstep(normalized *
                                       static_cast<double>(config->foam_gain));
        const double foamColor[3] = {0.9, 0.95, 0.95};
        for (uint32_t channel = 0; channel < 3; ++channel)
            channels[channel] = channels[channel] * (1.0 - foam) +
                                foamColor[channel] * foam;
    }

    *output = {
        static_cast<float>(std::clamp(channels[0], 0.0, 1.0)),
        static_cast<float>(std::clamp(channels[1], 0.0, 1.0)),
        static_cast<float>(std::clamp(channels[2], 0.0, 1.0)),
    };
    return 1;
}
