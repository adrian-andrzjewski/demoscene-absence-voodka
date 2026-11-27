#include "water_renderer.h"

#include "../demo/voodka/reference/water_scene_profiles.h"
#include "../engine/core/water/water_sampler.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {

uint8_t nearestPaletteIndex(const uint8_t palette[768], float r, float g, float b) {
    const double target[3] = {r * 255.0, g * 255.0, b * 255.0};
    double best = 1.0e30;
    uint32_t bestIndex = 0;
    for (uint32_t index = 0; index < 256; ++index) {
        const uint8_t* entry = palette + index * 3u;
        const double dr = static_cast<double>((entry[0] * 255u + 31u) / 63u) - target[0];
        const double dg = static_cast<double>((entry[1] * 255u + 31u) / 63u) - target[1];
        const double db = static_cast<double>((entry[2] * 255u + 31u) / 63u) - target[2];
        const double distance = dr * dr + dg * dg + db * db;
        if (distance < best) {
            best = distance;
            bestIndex = index;
        }
    }
    return static_cast<uint8_t>(bestIndex);
}

float fieldAt(const float* field, uint32_t width, uint32_t height,
              uint32_t x, uint32_t y) {
    const uint32_t cx = std::min(x, width - 1u);
    const uint32_t cy = std::min(y, height - 1u);
    return field[static_cast<std::size_t>(cy) * width + cx];
}

uint32_t renderCommand(const VoodkaWaterSurfaceCommandV1* command,
                       uint8_t* indexed, uint16_t* working,
                       uint32_t frameWidth, uint32_t frameHeight,
                       uint32_t framePitch, uint32_t rasterScale,
                       const uint8_t palette[768], uint64_t paletteEpoch) {
    if (!command || command->version != VK_WATER_TYPES_VERSION_1 ||
        command->struct_size != VK_WATER_COMMAND_V1_SIZE ||
        command->scene_id != VK_WATER_SCENE_P5 ||
        command->domain_kind != VK_WATER_DOMAIN_WORLD_PATCH ||
        command->palette_epoch != paletteEpoch ||
        !command->field || !command->source || !command->target)
        return 0;
    const VoodkaWaterEffectProfileV1* profile =
        vk_water_scene_profile(command->scene_id);
    if (!profile || profile->field_width == 0 || profile->field_height == 0 ||
        profile->source_width == 0 || profile->source_height == 0)
        return 0;

    VoodkaWaterSourceViewV1 source{};
    source.version = VK_WATER_TYPES_VERSION_1;
    source.struct_size = VK_WATER_SOURCE_VIEW_V1_SIZE;
    source.pixel_format = VK_WATER_PIXEL_FORMAT_INDEX8;
    source.address_mode = VK_WATER_BORDER_CLAMP;
    source.width = profile->source_width;
    source.height = profile->source_height;
    source.row_stride_bytes = profile->source_stride_bytes;
    source.allocation_bytes = profile->source_allocation_bytes;
    source.pixels = command->source;
    source.palette_identity = 1;
    source.palette_epoch = paletteEpoch;

    VoodkaWaterSamplerConfigV1 sampler{};
    sampler.version = VK_WATER_SAMPLER_CONFIG_VERSION_1;
    sampler.struct_size = VK_WATER_SAMPLER_CONFIG_V1_SIZE;
    sampler.filter = VK_WATER_FILTER_BILINEAR;
    sampler.color_space = VK_WATER_COLOR_SPACE_DISPLAY_RGB;
    sampler.u_address = VK_WATER_BORDER_CLAMP;
    sampler.v_address = VK_WATER_BORDER_CLAMP;
    sampler.border_r = 0.0f;
    sampler.border_g = 0.0f;
    sampler.border_b = 0.0f;

    const uint32_t left = command->clip_left;
    const uint32_t top = command->clip_top;
    const uint32_t right = command->clip_right;
    const uint32_t bottom = command->clip_bottom;
    if (rasterScale == 0 || left >= right || top >= bottom ||
        right > frameWidth / rasterScale || bottom > frameHeight / rasterScale)
        return 0;

    const float* field = static_cast<const float*>(command->field);
    const double gradientScale = profile->gradient_scale > 0
                                     ? 1.0 / static_cast<double>(profile->gradient_scale)
                                     : 0.0;
    for (uint32_t y = top; y < bottom; ++y) {
        for (uint32_t x = left; x < right; ++x) {
            const uint32_t fx = std::min(x, profile->field_width - 1u);
            const uint32_t fy = std::min(y, profile->field_height - 1u);
            const double center = fieldAt(field, profile->field_width,
                                          profile->field_height, fx, fy);
            const double below = fieldAt(field, profile->field_width,
                                         profile->field_height, fx, fy + 1u);
            const double rightSample = fieldAt(field, profile->field_width,
                                               profile->field_height, fx + 1u, fy);
            const double vgrad = center - below;
            const double hgrad = center - rightSample;
            const double u = std::clamp(static_cast<double>(fx) + hgrad * gradientScale,
                                        0.0, static_cast<double>(source.width - 1u));
            const double v = std::clamp(static_cast<double>(fy) + vgrad * gradientScale,
                                        0.0, static_cast<double>(source.height - 1u));
            VoodkaWaterColorV1 color{};
            if (!vk_water_sample_index8(&source, palette, &sampler, u, v, &color))
                return 0;
            const double shade =
                std::clamp(1.0 + vgrad / 256.0, 0.5, 1.5);
            const double channels[3] = {color.r * shade, color.g * shade, color.b * shade};
            const uint8_t paletteIndex = nearestPaletteIndex(
                palette, static_cast<float>(channels[0]),
                static_cast<float>(channels[1]), static_cast<float>(channels[2]));
            for (uint32_t sy = 0; sy < rasterScale; ++sy) {
                for (uint32_t sx = 0; sx < rasterScale; ++sx) {
                    const std::size_t pixel =
                        static_cast<std::size_t>(y * rasterScale + sy) * framePitch +
                        x * rasterScale + sx;
                    for (uint32_t channel = 0; channel < 3; ++channel) {
                        working[pixel * 3u + channel] = static_cast<uint16_t>(
                            std::clamp(std::lround(channels[channel] * 255.0), 0L, 255L));
                    }
                    indexed[pixel] = paletteIndex;
                }
            }
        }
    }
    return 1;
}

}  // namespace

extern "C" uint32_t vk_water_render_commands(
    const VoodkaWaterSurfaceCommandV1* commands, uint32_t commandCount,
    uint8_t* indexedFrame, uint16_t* workingColor, uint32_t frameWidth,
    uint32_t frameHeight, uint32_t framePitch, uint32_t rasterScale,
    const uint8_t paletteRgb6[768], uint64_t paletteEpoch) {
    if (!commands || !indexedFrame || !workingColor || !paletteRgb6 ||
        commandCount == 0 || frameWidth == 0 || frameHeight == 0 ||
        framePitch < frameWidth)
        return 0;
    for (uint32_t i = 0; i < commandCount; ++i) {
        if (!renderCommand(commands + i, indexedFrame, workingColor, frameWidth,
                           frameHeight, framePitch, rasterScale, paletteRgb6,
                           paletteEpoch))
            return 0;
    }
    return 1;
}
