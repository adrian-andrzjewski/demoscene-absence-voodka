#include "water_sampler.h"

#include <cmath>
#include <cstdint>

namespace {

struct AddressResult {
    uint32_t index;
    double fraction;
    bool valid;
};

AddressResult mapCoordinate(double value, uint32_t size, uint16_t mode) {
    AddressResult result{0, 0.0, true};
    if (mode == VK_WATER_BORDER_ZERO) {
        if (value < 0.0 || value >= static_cast<double>(size))
            return {0, 0.0, false};
    }
    double mapped = value;
    if (mode == VK_WATER_BORDER_WRAP ||
        mode == VK_WATER_BORDER_WRAP_MODULO_ASSET ||
        mode == VK_WATER_BORDER_MIRROR) {
        const double period = mode == VK_WATER_BORDER_MIRROR
                                  ? 2.0 * static_cast<double>(size)
                                  : static_cast<double>(size);
        mapped = std::fmod(value, period);
        if (mapped < 0.0) mapped += period;
        if (mode == VK_WATER_BORDER_MIRROR && mapped > static_cast<double>(size))
            mapped = period - mapped;
        if (mapped >= static_cast<double>(size)) {
            mapped = static_cast<double>(size - 1);
        }
    } else {
        if (mapped < 0.0) mapped = 0.0;
        if (mapped > static_cast<double>(size - 1))
            mapped = static_cast<double>(size - 1);
    }
    const double base = std::floor(mapped);
    result.index = static_cast<uint32_t>(base);
    result.fraction = mapped - base;
    return result;
}

double srgbDecode(double value) {
    if (value <= 0.04045) return value / 12.92;
    return std::pow((value + 0.055) / 1.055, 2.4);
}

VoodkaWaterColorV1 resolveIndex(const uint8_t* palette, uint32_t index,
                                uint16_t colorSpace) {
    const uint8_t* entry = palette + static_cast<std::size_t>(index) * 3;
    const double channels[3] = {
        static_cast<double>((entry[0] * 255u + 31u) / 63u) / 255.0,
        static_cast<double>((entry[1] * 255u + 31u) / 63u) / 255.0,
        static_cast<double>((entry[2] * 255u + 31u) / 63u) / 255.0,
    };
    VoodkaWaterColorV1 color{};
    const double values[3] = {
        colorSpace == VK_WATER_COLOR_SPACE_LINEAR_SRGB ? srgbDecode(channels[0]) : channels[0],
        colorSpace == VK_WATER_COLOR_SPACE_LINEAR_SRGB ? srgbDecode(channels[1]) : channels[1],
        colorSpace == VK_WATER_COLOR_SPACE_LINEAR_SRGB ? srgbDecode(channels[2]) : channels[2],
    };
    color.r = static_cast<float>(values[0]);
    color.g = static_cast<float>(values[1]);
    color.b = static_cast<float>(values[2]);
    return color;
}

VoodkaWaterColorV1 tapColor(const VoodkaWaterSourceViewV1* source,
                            const uint8_t* palette,
                            const VoodkaWaterSamplerConfigV1* config,
                            uint32_t x, uint32_t y, bool valid) {
    if (!valid) return {config->border_r, config->border_g, config->border_b};
    const std::size_t byteOffset = static_cast<std::size_t>(y) * source->row_stride_bytes + x;
    if (byteOffset >= source->allocation_bytes)
        return {config->border_r, config->border_g, config->border_b};
    const uint32_t index =
        static_cast<const uint8_t*>(source->pixels)[byteOffset];
    return resolveIndex(palette, index, config->color_space);
}

}  // namespace

extern "C" uint32_t vk_water_sampler_valid(
    const VoodkaWaterSamplerConfigV1* config) {
    if (!config || config->version != VK_WATER_SAMPLER_CONFIG_VERSION_1 ||
        config->struct_size != VK_WATER_SAMPLER_CONFIG_V1_SIZE)
        return 0;
    if (config->filter != VK_WATER_FILTER_NEAREST &&
        config->filter != VK_WATER_FILTER_BILINEAR)
        return 0;
    if (config->color_space != VK_WATER_COLOR_SPACE_DISPLAY_RGB &&
        config->color_space != VK_WATER_COLOR_SPACE_LINEAR_SRGB)
        return 0;
    const uint16_t modes[2] = {config->u_address, config->v_address};
    for (uint16_t mode : modes) {
        if (mode != VK_WATER_BORDER_ZERO && mode != VK_WATER_BORDER_CLAMP &&
            mode != VK_WATER_BORDER_WRAP && mode != VK_WATER_BORDER_MIRROR &&
            mode != VK_WATER_BORDER_WRAP_MODULO_ASSET)
            return 0;
    }
    return 1;
}

extern "C" uint32_t vk_water_sample_index8(
    const VoodkaWaterSourceViewV1* source,
    const uint8_t* palette_rgb6,
    const VoodkaWaterSamplerConfigV1* config,
    double u, double v,
    VoodkaWaterColorV1* output) {
    if (!vk_water_sampler_valid(config) || !source || !palette_rgb6 || !output)
        return 0;
    if (source->version != VK_WATER_TYPES_VERSION_1 ||
        source->struct_size != VK_WATER_SOURCE_VIEW_V1_SIZE ||
        source->pixel_format != VK_WATER_PIXEL_FORMAT_INDEX8 ||
        source->width == 0 || source->height == 0 || !source->pixels ||
        source->row_stride_bytes < source->width)
        return 0;
    const std::uint64_t needed = static_cast<std::uint64_t>(source->height - 1) *
                                     source->row_stride_bytes +
                                 source->width;
    if (needed > source->allocation_bytes) return 0;
    if (!std::isfinite(u) || !std::isfinite(v)) return 0;

    const AddressResult x0 = mapCoordinate(u, source->width, config->u_address);
    const AddressResult y0 = mapCoordinate(v, source->height, config->v_address);
    if (!x0.valid || !y0.valid) {
        *output = {config->border_r, config->border_g, config->border_b};
        return 1;
    }

    if (config->filter == VK_WATER_FILTER_NEAREST) {
        *output = tapColor(source, palette_rgb6, config,
                           x0.index, y0.index, true);
        return 1;
    }

    const uint32_t x1 = x0.index + 1u < source->width ? x0.index + 1u : x0.index;
    const uint32_t y1 = y0.index + 1u < source->height ? y0.index + 1u : y0.index;
    const VoodkaWaterColorV1 topLeft =
        tapColor(source, palette_rgb6, config, x0.index, y0.index, true);
    const VoodkaWaterColorV1 topRight =
        tapColor(source, palette_rgb6, config, x1, y0.index, true);
    const VoodkaWaterColorV1 bottomLeft =
        tapColor(source, palette_rgb6, config, x0.index, y1, true);
    const VoodkaWaterColorV1 bottomRight =
        tapColor(source, palette_rgb6, config, x1, y1, true);
    const double wx = x0.fraction;
    const double wy = y0.fraction;
    const double top[3] = {
        topLeft.r * (1.0 - wx) + topRight.r * wx,
        topLeft.g * (1.0 - wx) + topRight.g * wx,
        topLeft.b * (1.0 - wx) + topRight.b * wx,
    };
    const double bottom[3] = {
        bottomLeft.r * (1.0 - wx) + bottomRight.r * wx,
        bottomLeft.g * (1.0 - wx) + bottomRight.g * wx,
        bottomLeft.b * (1.0 - wx) + bottomRight.b * wx,
    };
    *output = {
        static_cast<float>(top[0] * (1.0 - wy) + bottom[0] * wy),
        static_cast<float>(top[1] * (1.0 - wy) + bottom[1] * wy),
        static_cast<float>(top[2] * (1.0 - wy) + bottom[2] * wy),
    };
    return 1;
}
