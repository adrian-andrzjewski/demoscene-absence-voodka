#include "water_sampler.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.sampler: %s\n", message);
    return condition;
}

VoodkaWaterSourceViewV1 makeSource(std::vector<uint8_t>& storage) {
    VoodkaWaterSourceViewV1 source{};
    source.version = VK_WATER_TYPES_VERSION_1;
    source.struct_size = VK_WATER_SOURCE_VIEW_V1_SIZE;
    source.pixel_format = VK_WATER_PIXEL_FORMAT_INDEX8;
    source.address_mode = VK_WATER_BORDER_CLAMP;
    source.width = 4;
    source.height = 4;
    source.row_stride_bytes = 6;
    source.allocation_bytes = 3u * 6u + 4u;
    storage.assign(source.allocation_bytes + 8u, 0xa5u);
    for (uint32_t row = 0; row < 4; ++row) {
        for (uint32_t column = 0; column < 4; ++column)
            storage[row * 6u + column] = static_cast<uint8_t>((row * 4u + column) * 3u);
        if (row < 3u) {
            storage[row * 6u + 4u] = 0xffu;
            storage[row * 6u + 5u] = 0xffu;
        }
    }
    source.pixels = storage.data();
    source.palette_identity = 1;
    source.palette_epoch = 1;
    return source;
}

void makePalette(std::vector<uint8_t>& palette) {
    palette.resize(768);
    for (uint32_t index = 0; index < 256; ++index) {
        palette[index * 3u] = static_cast<uint8_t>(index % 64u);
        palette[index * 3u + 1u] = static_cast<uint8_t>((index / 4u) % 64u);
        palette[index * 3u + 2u] = static_cast<uint8_t>((index / 16u) % 64u);
    }
}

VoodkaWaterSamplerConfigV1 makeConfig(uint16_t filter, uint16_t colorSpace,
                                      uint16_t uMode, uint16_t vMode) {
    VoodkaWaterSamplerConfigV1 config{};
    config.version = VK_WATER_SAMPLER_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_SAMPLER_CONFIG_V1_SIZE;
    config.filter = filter;
    config.color_space = colorSpace;
    config.u_address = uMode;
    config.v_address = vMode;
    config.border_r = 0.125f;
    config.border_g = 0.25f;
    config.border_b = 0.5f;
    return config;
}

double resolveChannel(uint32_t index, uint32_t channel) {
    const uint32_t value = channel == 0 ? index % 64u
                                        : (channel == 1 ? (index / 4u) % 64u
                                                        : (index / 16u) % 64u);
    return static_cast<double>((value * 255u + 31u) / 63u) / 255.0;
}

bool close(float actual, double expected, double tolerance = 2e-6) {
    return std::fabs(static_cast<double>(actual) - expected) <= tolerance;
}

bool testBilinearResolveBeforeFilter() {
    std::vector<uint8_t> storage;
    std::vector<uint8_t> palette;
    const VoodkaWaterSourceViewV1 source = makeSource(storage);
    makePalette(palette);
    const auto config = makeConfig(VK_WATER_FILTER_BILINEAR,
                                   VK_WATER_COLOR_SPACE_DISPLAY_RGB,
                                   VK_WATER_BORDER_CLAMP, VK_WATER_BORDER_CLAMP);
    VoodkaWaterColorV1 output{};
    if (!expect(vk_water_sample_index8(&source, palette.data(), &config,
                                       1.25, 1.5, &output) == 1,
                "bilinear sample rejected"))
        return false;
    const uint32_t indices[2][2] = {{storage[1u * 6u + 1u], storage[1u * 6u + 2u]},
                                    {storage[2u * 6u + 1u], storage[2u * 6u + 2u]}};
    for (uint32_t channel = 0; channel < 3; ++channel) {
        const double top = resolveChannel(indices[0][0], channel) * 0.75 +
                           resolveChannel(indices[0][1], channel) * 0.25;
        const double bottom = resolveChannel(indices[1][0], channel) * 0.75 +
                              resolveChannel(indices[1][1], channel) * 0.25;
        const double expected = top * 0.5 + bottom * 0.5;
        const float value = channel == 0 ? output.r : (channel == 1 ? output.g : output.b);
        if (!expect(close(value, expected), "bilinear color mismatch"))
            return false;
    }
    const double meanIndex = (indices[0][0] * 0.75 + indices[0][1] * 0.25 +
                              indices[1][0] * 0.25 * 2.0 + indices[1][1] * 0.25) / 2.0;
    const double indexThenPalette = resolveChannel(static_cast<uint32_t>(meanIndex), 0);
    if (!expect(std::fabs(static_cast<double>(output.r) - indexThenPalette) > 1e-6,
                "sampling interpolated indices instead of colors"))
        return false;
    return true;
}

bool testAddressModes() {
    std::vector<uint8_t> storage;
    std::vector<uint8_t> palette;
    const VoodkaWaterSourceViewV1 source = makeSource(storage);
    makePalette(palette);
    const uint16_t modes[5] = {VK_WATER_BORDER_CLAMP, VK_WATER_BORDER_WRAP,
                               VK_WATER_BORDER_MIRROR, VK_WATER_BORDER_ZERO,
                               VK_WATER_BORDER_WRAP_MODULO_ASSET};
    const uint32_t expectedX[5] = {0, 3, 0, 0, 3};
    for (uint32_t i = 0; i < 5; ++i) {
        const auto config = makeConfig(VK_WATER_FILTER_NEAREST,
                                       VK_WATER_COLOR_SPACE_DISPLAY_RGB,
                                       modes[i], VK_WATER_BORDER_CLAMP);
        VoodkaWaterColorV1 output{};
        if (!expect(vk_water_sample_index8(&source, palette.data(), &config,
                                           -0.5, 1.0, &output) == 1,
                    "address-mode sample rejected"))
            return false;
        if (modes[i] == VK_WATER_BORDER_ZERO) {
            if (!expect(close(output.r, 0.125) && close(output.g, 0.25) &&
                            close(output.b, 0.5),
                        "zero border color mismatch"))
                return false;
            continue;
        }
        const uint32_t index = storage[1u * 6u + expectedX[i]];
        if (!expect(close(output.r, resolveChannel(index, 0)) &&
                        close(output.g, resolveChannel(index, 1)) &&
                        close(output.b, resolveChannel(index, 2)),
                    "address mode mapped to the wrong texel"))
            return false;
    }
    return true;
}

bool testColorSpaceAndGuard() {
    std::vector<uint8_t> storage;
    std::vector<uint8_t> palette;
    const VoodkaWaterSourceViewV1 source = makeSource(storage);
    makePalette(palette);
    const auto display = makeConfig(VK_WATER_FILTER_NEAREST,
                                    VK_WATER_COLOR_SPACE_DISPLAY_RGB,
                                    VK_WATER_BORDER_CLAMP, VK_WATER_BORDER_CLAMP);
    const auto linear = makeConfig(VK_WATER_FILTER_NEAREST,
                                   VK_WATER_COLOR_SPACE_LINEAR_SRGB,
                                   VK_WATER_BORDER_CLAMP, VK_WATER_BORDER_CLAMP);
    VoodkaWaterColorV1 a{};
    VoodkaWaterColorV1 b{};
    vk_water_sample_index8(&source, palette.data(), &display, 0, 0, &a);
    vk_water_sample_index8(&source, palette.data(), &linear, 0, 0, &b);
    if (!expect(close(a.r, 0.0) && close(a.g, 0.0) && close(a.b, 0.0),
                "display palette origin mismatch") ||
        !expect(close(b.r, 0.0) && close(b.g, 0.0) && close(b.b, 0.0),
                "linear palette origin mismatch"))
        return false;
    vk_water_sample_index8(&source, palette.data(), &display, 1, 1, &a);
    vk_water_sample_index8(&source, palette.data(), &linear, 1, 1, &b);
    if (!expect(b.r <= a.r && b.g <= a.g && b.b <= a.b,
                "linear decode did not darken midrange colors"))
        return false;
    for (std::size_t i = source.allocation_bytes; i < storage.size(); ++i)
        if (!expect(storage[i] == 0xa5u, "guard byte beyond allocation changed"))
            return false;
    for (uint32_t row = 0; row < 3; ++row)
        for (uint32_t column = 4; column < 6; ++column)
            if (!expect(storage[row * 6u + column] == 0xffu,
                        "row padding was read or modified"))
                return false;
    return true;
}

bool testValidation() {
    std::vector<uint8_t> storage;
    std::vector<uint8_t> palette;
    const VoodkaWaterSourceViewV1 source = makeSource(storage);
    makePalette(palette);
    auto config = makeConfig(VK_WATER_FILTER_BILINEAR,
                             VK_WATER_COLOR_SPACE_DISPLAY_RGB,
                             VK_WATER_BORDER_CLAMP, VK_WATER_BORDER_CLAMP);
    VoodkaWaterColorV1 output{42.0f, 43.0f, 44.0f};
    config.filter = 9;
    if (!expect(vk_water_sampler_valid(&config) == 0 &&
                vk_water_sample_index8(&source, palette.data(), &config, 0, 0,
                                       &output) == 0 &&
                close(output.r, 42.0),
                "invalid filter was accepted"))
        return false;
    config = makeConfig(VK_WATER_FILTER_NEAREST, VK_WATER_COLOR_SPACE_DISPLAY_RGB,
                        VK_WATER_BORDER_CLAMP, VK_WATER_BORDER_CLAMP);
    VoodkaWaterSourceViewV1 bad = source;
    bad.row_stride_bytes = 3;
    if (!expect(vk_water_sample_index8(&bad, palette.data(), &config, 0, 0,
                                       &output) == 0,
                "short row stride was accepted"))
        return false;
    bad = source;
    bad.allocation_bytes = 4;
    if (!expect(vk_water_sample_index8(&bad, palette.data(), &config, 0, 0,
                                       &output) == 0,
                "short allocation was accepted"))
        return false;
    return true;
}

}  // namespace

int main() {
    if (!testBilinearResolveBeforeFilter()) return 1;
    if (!testAddressModes()) return 1;
    if (!testColorSpaceAndGuard()) return 1;
    if (!testValidation()) return 1;
    std::printf("water.sampler: resolve-before-filter, address modes, "
                "linear color, allocation guards, and validation passed\n");
    return 0;
}
