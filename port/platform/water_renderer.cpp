#include "water_renderer.h"

#include "../demo/voodka/reference/water_scene_profiles.h"
#include "../engine/core/water/water_sampler.h"
#include "../engine/core/water/water_shading.h"
#include "../engine/core/water/water_reflection.h"
#include "../engine/core/water/water_caustics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>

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

double paletteChannel(const uint8_t palette[768], uint32_t index,
                      uint32_t channel) {
    const uint8_t value = palette[index * 3u + channel];
    return static_cast<double>((value * 255u + 31u) / 63u) / 255.0;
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
    if (paletteEpoch > 0xffffffffu || rasterScale == 0 ||
        frameWidth / rasterScale > 0xffffu ||
        frameHeight / rasterScale > 0xffffu)
        return 0;
    if (!command || command->version != VK_WATER_TYPES_VERSION_1 ||
        command->struct_size != VK_WATER_COMMAND_V1_SIZE ||
        command->palette_epoch != paletteEpoch ||
        !command->field || !command->source || !command->target)
        return 0;
    const bool worldPatch = command->scene_id == VK_WATER_SCENE_P5 &&
                            command->domain_kind == VK_WATER_DOMAIN_WORLD_PATCH;
    const bool screenRect =
        (command->scene_id == VK_WATER_SCENE_P2 ||
         command->scene_id == VK_WATER_SCENE_P7) &&
        command->domain_kind == VK_WATER_DOMAIN_SCREEN_RECT;
    if (!worldPatch && !screenRect) return 0;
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
    source.palette_epoch = static_cast<uint32_t>(paletteEpoch);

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

    VoodkaWaterShadingConfigV1 shading{};
    shading.version = VK_WATER_SHADING_CONFIG_VERSION_1;
    shading.struct_size = VK_WATER_SHADING_CONFIG_V1_SIZE;
    shading.color_space = VK_WATER_COLOR_SPACE_DISPLAY_RGB;
    shading.foam_enabled = 1;
    shading.fresnel_f0 = 0.02f;
    shading.absorption_r = 0.45f;
    shading.absorption_g = 0.12f;
    shading.absorption_b = 0.04f;
    shading.scatter = 0.12f;
    shading.foam_threshold = 0.3f;
    shading.foam_gain = 1.2f;
    shading.specular_power = 48.0f;
    shading.max_depth = 4.0f;

    VoodkaWaterSourceViewV1 sceneView{};
    sceneView.version = VK_WATER_TYPES_VERSION_1;
    sceneView.struct_size = VK_WATER_SOURCE_VIEW_V1_SIZE;
    sceneView.pixel_format = VK_WATER_PIXEL_FORMAT_INDEX8;
    sceneView.address_mode = VK_WATER_BORDER_CLAMP;
    sceneView.width = static_cast<uint16_t>(frameWidth / rasterScale);
    sceneView.height = static_cast<uint16_t>(frameHeight / rasterScale);
    sceneView.row_stride_bytes = framePitch;
    sceneView.allocation_bytes = static_cast<uint32_t>(
        static_cast<std::size_t>(frameHeight) * framePitch);
    sceneView.pixels = indexed;
    sceneView.palette_identity = 1;
    sceneView.palette_epoch = static_cast<uint32_t>(paletteEpoch);

    std::array<float, VK_WATER_ABSORPTION_LUT_ENTRIES> lutRed{};
    std::array<float, VK_WATER_ABSORPTION_LUT_ENTRIES> lutGreen{};
    std::array<float, VK_WATER_ABSORPTION_LUT_ENTRIES> lutBlue{};
    vk_water_build_absorption_lut(&shading, lutRed.data(), lutGreen.data(),
                                  lutBlue.data(),
                                  VK_WATER_ABSORPTION_LUT_ENTRIES);

    std::array<uint8_t, VK_WATER_REFLECTION_TARGET_BYTES> reflection{};
    bool reflectionReady = false;
    if ((command->flags & VK_WATER_COMMAND_FLAG_REFLECTION) != 0) {
        VoodkaWaterReflectionConfigV1 reflectionConfig{};
        reflectionConfig.version = VK_WATER_REFLECTION_CONFIG_VERSION_1;
        reflectionConfig.struct_size = VK_WATER_REFLECTION_CONFIG_V1_SIZE;
        reflectionConfig.source_width =
            static_cast<uint16_t>(frameWidth / rasterScale);
        reflectionConfig.source_height =
            static_cast<uint16_t>(frameHeight / rasterScale);
        reflectionConfig.source_stride = framePitch;
        reflectionConfig.source_allocation = static_cast<uint32_t>(
            static_cast<std::size_t>(frameHeight) * framePitch);
        reflectionConfig.horizon_row = reflectionConfig.source_height / 2u;
        reflectionReady = vk_water_reflection_generate(
                              &reflectionConfig, indexed, reflection.data()) == 1;
    }
    VoodkaWaterSourceViewV1 reflectionView{};
    reflectionView.version = VK_WATER_TYPES_VERSION_1;
    reflectionView.struct_size = VK_WATER_SOURCE_VIEW_V1_SIZE;
    reflectionView.pixel_format = VK_WATER_PIXEL_FORMAT_INDEX8;
    reflectionView.address_mode = VK_WATER_BORDER_CLAMP;
    reflectionView.width = VK_WATER_REFLECTION_TARGET_WIDTH;
    reflectionView.height = VK_WATER_REFLECTION_TARGET_HEIGHT;
    reflectionView.row_stride_bytes = VK_WATER_REFLECTION_TARGET_WIDTH;
    reflectionView.allocation_bytes = VK_WATER_REFLECTION_TARGET_BYTES;
    reflectionView.pixels = reflection.data();
    reflectionView.palette_identity = 1;
    reflectionView.palette_epoch = static_cast<uint32_t>(paletteEpoch);

    VoodkaWaterCausticsConfigV1 causticConfig{};
    causticConfig.version = VK_WATER_CAUSTICS_CONFIG_VERSION_1;
    causticConfig.struct_size = VK_WATER_CAUSTICS_CONFIG_V1_SIZE;
    causticConfig.field_width = profile->field_width;
    causticConfig.field_height = profile->field_height;
    causticConfig.update_period = 4u;
    causticConfig.gain = 0.5f;
    const bool causticsEnabled =
        (command->flags & VK_WATER_COMMAND_FLAG_CAUSTICS) != 0;
    std::unique_ptr<VoodkaWaterCausticsState,
                    decltype(&vk_water_caustics_destroy)>
        caustics(causticsEnabled ? vk_water_caustics_create(&causticConfig)
                                 : nullptr,
                 &vk_water_caustics_destroy);
    if (causticsEnabled && !caustics) return 0;
    if (caustics && !vk_water_caustics_update(
                         caustics.get(),
                         static_cast<const float*>(command->field),
                         command->phase))
        return 0;

    const uint32_t left = command->clip_left;
    const uint32_t top = command->clip_top;
    const uint32_t right = command->clip_right;
    const uint32_t bottom = command->clip_bottom;
    if (rasterScale == 0 || left >= right || top >= bottom ||
        right > frameWidth / rasterScale || bottom > frameHeight / rasterScale)
        return 0;

    uint32_t fieldScaleX = 1u;
    uint32_t fieldScaleY = 1u;
    if (screenRect) {
        if (profile->source_width == 0 || profile->source_height == 0 ||
            profile->target_width == 0 || profile->target_height == 0)
            return 0;
        fieldScaleX = profile->target_width / profile->source_width;
        fieldScaleY = profile->target_height / profile->source_height;
        if (fieldScaleX == 0 || fieldScaleY == 0 ||
            profile->target_width % profile->source_width != 0 ||
            profile->target_height % profile->source_height != 0)
            return 0;
        const uint32_t logicalWidth = frameWidth / rasterScale;
        const uint32_t logicalHeight = frameHeight / rasterScale;
        if (left != 0u || top != 0u || right != logicalWidth ||
            bottom != logicalHeight)
            return 0;
    }

    const float* field = static_cast<const float*>(command->field);
    const double gradientScale = profile->gradient_scale > 0
                                     ? 1.0 / static_cast<double>(profile->gradient_scale)
                                     : 0.0;
    for (uint32_t y = top; y < bottom; ++y) {
        for (uint32_t x = left; x < right; ++x) {
            const uint32_t fx = worldPatch
                                    ? std::min(x, profile->field_width - 1u)
                                    : std::min((x - left) / fieldScaleX,
                                               profile->field_width - 1u);
            const uint32_t fy = worldPatch
                                    ? std::min(y, profile->field_height - 1u)
                                    : std::min((y - top) / fieldScaleY,
                                               profile->field_height - 1u);
            const uint32_t sceneBaseX = worldPatch ? fx : x;
            const uint32_t sceneBaseY = worldPatch ? fy : y;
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
            VoodkaWaterColorV1 sourceColor{};
            if (!vk_water_sample_index8(&source, palette, &sampler, u, v,
                                        &sourceColor))
                return 0;
            const double sceneU =
                std::clamp(static_cast<double>(sceneBaseX) + hgrad * 0.02, 0.0,
                           static_cast<double>(sceneView.width - 1u));
            const double sceneV =
                std::clamp(static_cast<double>(sceneBaseY) + vgrad * 0.02, 0.0,
                           static_cast<double>(sceneView.height - 1u));
            VoodkaWaterColorV1 sceneColor{};
            if (!vk_water_sample_index8(&sceneView, palette, &sampler, sceneU,
                                        sceneV, &sceneColor))
                return 0;
            VoodkaWaterShadingInputV1 input{};
            input.normal_x = static_cast<float>(-hgrad * 0.25);
            input.normal_y = 1.0f;
            input.normal_z = static_cast<float>(-vgrad * 0.25);
            input.view_x = 0.0f;
            input.view_y = 0.0f;
            input.view_z = 1.0f;
            input.scene_r = sceneColor.r;
            input.scene_g = sceneColor.g;
            input.scene_b = sceneColor.b;
            VoodkaWaterColorV1 reflectionColor{};
            if (reflectionReady) {
                const double reflectionU =
                    std::clamp(static_cast<double>(sceneBaseX) / 2.0, 0.0,
                               static_cast<double>(reflectionView.width - 1u));
                const double reflectionV =
                    std::clamp(static_cast<double>(sceneBaseY) / 2.0, 0.0,
                               static_cast<double>(reflectionView.height - 1u));
                if (!vk_water_sample_index8(&reflectionView, palette, &sampler,
                                            reflectionU, reflectionV,
                                            &reflectionColor))
                    return 0;
            } else {
                reflectionColor = {
                    static_cast<float>(paletteChannel(palette, 255u, 0)),
                    static_cast<float>(paletteChannel(palette, 255u, 1)),
                    static_cast<float>(paletteChannel(palette, 255u, 2)),
                };
            }
            input.reflection_r = reflectionColor.r;
            input.reflection_g = reflectionColor.g;
            input.reflection_b = reflectionColor.b;
            const float surfaceDepth = static_cast<float>(
                std::clamp(1.0 + center * 0.02, 0.1, 4.0));
            input.depth =
                (command->flags & VK_WATER_COMMAND_FLAG_UNDERWATER) != 0
                    ? -surfaceDepth
                    : surfaceDepth;
            const double slope =
                std::sqrt(vgrad * vgrad + hgrad * hgrad);
            input.slope = static_cast<float>(slope);
            input.jacobian = static_cast<float>(
                std::clamp(1.0 - slope / 8.0, 0.0, 1.0));
            input.caustic =
                caustics ? vk_water_caustics_sample(
                               caustics.get(),
                               static_cast<double>(fx) /
                                   std::max(1u, profile->field_width - 1u),
                               static_cast<double>(fy) /
                                   std::max(1u, profile->field_height - 1u)) -
                               1.0f
                         : 0.0f;
            VoodkaWaterColorV1 shaded{};
            if (!vk_water_shade_pixel_lut(&shading, &input, lutRed.data(),
                                          lutGreen.data(), lutBlue.data(),
                                          VK_WATER_ABSORPTION_LUT_ENTRIES,
                                          &shaded))
                return 0;
            const double channels[3] = {
                shaded.r * (0.8 + 0.2 * sourceColor.r),
                shaded.g * (0.8 + 0.2 * sourceColor.g),
                shaded.b * (0.8 + 0.2 * sourceColor.b),
            };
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
