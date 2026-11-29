#include "enhanced_renderer_test_support.h"
#include "software_sprite_compositor.h"
#include "demo_render_contract.h"
#include "demo_compatibility_abi.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {
using namespace voodka::test::enhanced_renderer;

bool testLegacySpriteLayerComposition() {
    g_palette.fill(0);
    g_palette[1u * 3u + 0u] = 63;
    g_palette[243u * 3u + 1u] = 63;
    const Options options{1, 0, VK_ENHANCED_FILTER_NEAREST, 1, false, false,
                          VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               "legacy sprite composition setup",
               "could not select tiled linear RGBA output"))
        return false;

    Surface surface(1);
    if (!check(vk_enhanced_begin_frame(&surface.frame, surface.worker.get()) != 0,
               "legacy sprite composition setup", "frame begin failed"))
        return false;
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());

    const std::array<uint8_t, 4> source{0, 2, 3, 0};
    VoodkaLegacyIndexedSpriteV1 sprite{};
    sprite.struct_size = sizeof(sprite);
    sprite.version = 1;
    sprite.source = source.data();
    sprite.source_byte_length = source.size();
    sprite.target = surface.pixels;
    sprite.target_byte_length = static_cast<uint64_t>(kPitch) * kHeight;
    sprite.source_width = 2;
    sprite.source_height = 2;
    sprite.source_row_stride_bytes = 2;
    sprite.target_width = kWidth;
    sprite.target_height = kHeight;
    sprite.target_row_stride_bytes = kPitch;
    sprite.destination_x = static_cast<int32_t>(kWidth) - 1;
    sprite.destination_y = static_cast<int32_t>(kHeight) - 2;
    sprite.key_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
    sprite.key_index = 0;
    sprite.index_operation = VOODKA_SPRITE_INDEX_ADD_OFFSET;
    sprite.index_offset = 240;
    const VoodkaRenderIndexedCompatibilityProfileV1 p1Profile{
        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE,
        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1,
        VK_RENDER_SCENE_P1,
        VK_RENDER_BACKEND_CAP_EXACT |
            VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION,
        VK_RENDER_OUTPUT_CAP_INDEXED | VK_RENDER_OUTPUT_CAP_RGBA8_SRGB,
        VK_RENDER_PIXEL_FORMAT_INDEX8,
        VK_RENDER_PALETTE_FORMAT_DAC_RGB6,
        VK_RENDER_INDEXED_EFFECT_MASK_FADE |
            VK_RENDER_INDEXED_EFFECT_LOGO_OVERLAY |
            VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
        0};
    if (!check(vk_submit_legacy_indexed_sprite_v1(&sprite) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "legacy sprite composition submit",
               "shared clipped INDEX8 operation rejected a valid sprite") ||
        !check(surface.at(kWidth - 1, kHeight - 2) == 1 &&
                   surface.at(kWidth - 1, kHeight - 1) == 243,
               "legacy sprite composition indexed result",
               "key, index offset, or bottom-right clipping changed"))
        return false;

    if (!check(vk_enhanced_prepare_present_frame_v1(
                   surface.pixels, kPitch, g_palette.data(), &p1Profile) ==
                   VK_ENHANCED_PRESENTATION_GEOMETRY,
               "legacy sprite composition layer",
               "enhanced geometry presentation did not accept the sprite layer"))
        return false;
    VoodkaEnhancedRgbaFrameV1 frame{};
    if (!check(vk_enhanced_take_rgba_frame(&frame) != 0 && frame.pixels,
               "legacy sprite composition layer",
               "linear RGBA frame was unavailable after composition"))
        return false;
    const size_t spriteOffset =
        static_cast<size_t>(kHeight - 1) * frame.row_stride +
        static_cast<size_t>(kWidth - 1) * 4u;
    const size_t untouchedOffset =
        static_cast<size_t>(kHeight - 1) * frame.row_stride +
        static_cast<size_t>(kWidth - 2) * 4u;
    const bool colorsMatch =
        frame.pixels[spriteOffset + 0] == 0 &&
        frame.pixels[spriteOffset + 1] == 255 &&
        frame.pixels[spriteOffset + 2] == 0 &&
        frame.pixels[spriteOffset + 3] == 255 &&
        frame.pixels[untouchedOffset + 0] == 255 &&
        frame.pixels[untouchedOffset + 1] == 0 &&
        frame.pixels[untouchedOffset + 2] == 0 &&
        frame.pixels[untouchedOffset + 3] == 255;
    if (!check(colorsMatch, "legacy sprite composition color",
               "palette resolve, linear source-over, or neighboring pixels differ") ||
        !check(surface.guardsIntact(), "legacy sprite composition bounds",
               "sprite kernel touched row padding or guard bytes"))
        return false;

    // Force the parallel 32x32 sprite-tile path with overlapping keyed
    // commands. Resolving the final exact INDEX8 buffer is the independent
    // oracle for stable per-tile painter order and disjoint worker ownership.
    for (uint32_t index = 0; index < 256; ++index) {
        g_palette[index * 3u + 0] = static_cast<uint8_t>(index & 63u);
        g_palette[index * 3u + 1] = static_cast<uint8_t>((index * 17u) & 63u);
        g_palette[index * 3u + 2] = static_cast<uint8_t>((index * 31u) & 63u);
    }
    std::vector<uint8_t> tileSource(64u * 50u);
    for (size_t i = 0; i < tileSource.size(); ++i) {
        tileSource[i] = static_cast<uint8_t>((i * 23u + i / 11u) & 0xffu);
        if ((i % 5u) == 0) tileSource[i] = 0;
    }
    constexpr size_t tileBenchmarkSamples = 7;
    std::array<double, tileBenchmarkSamples> directMicroseconds{};
    std::array<double, tileBenchmarkSamples> tiledMicroseconds{};
    std::vector<uint8_t> directOutput;
    std::vector<uint8_t> tiledOutput;
    const auto runSpriteBatch = [&](uint32_t workers,
                                    std::vector<uint8_t>& output,
                                    double& elapsedMicroseconds) {
        const Options batchOptions{
            1, 0, VK_ENHANCED_FILTER_NEAREST, workers, false, false,
            VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
        const VoodkaEnhancedRendererOptions batchConfig =
            rendererOptions(batchOptions);
        if (!vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) ||
            !vk_enhanced_configure(&batchConfig))
            return false;
        Surface batchSurface(1);
        if (!vk_enhanced_begin_frame(
                &batchSurface.frame, batchSurface.worker.get()))
            return false;
        vk_enhanced_end_frame(&batchSurface.frame, batchSurface.worker.get());
        VoodkaLegacyIndexedSpriteV1 tileSprite = sprite;
        tileSprite.source = tileSource.data();
        tileSprite.source_byte_length = tileSource.size();
        tileSprite.target = batchSurface.pixels;
        tileSprite.target_byte_length =
            static_cast<uint64_t>(kPitch) * kHeight;
        tileSprite.source_width = 64;
        tileSprite.source_height = 50;
        tileSprite.source_row_stride_bytes = 64;
        tileSprite.target_width = kWidth;
        tileSprite.target_height = kHeight;
        tileSprite.target_row_stride_bytes = kPitch;
        tileSprite.key_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
        tileSprite.key_index = 0;
        for (uint32_t ordinal = 0; ordinal < 16; ++ordinal) {
            tileSprite.destination_x =
                static_cast<int32_t>(ordinal % 4u) * 60;
            tileSprite.destination_y =
                static_cast<int32_t>(ordinal / 4u) * 40;
            tileSprite.index_operation = ordinal & 1u
                ? VOODKA_SPRITE_INDEX_ADD_OFFSET : VOODKA_SPRITE_INDEX_COPY;
            tileSprite.index_offset = static_cast<int32_t>(ordinal * 7u);
            if (vk_submit_legacy_indexed_sprite_v1(&tileSprite) !=
                VOODKA_SPRITE_STATUS_DRAWN)
                return false;
        }
        const auto start = std::chrono::steady_clock::now();
        const uint32_t route = vk_enhanced_prepare_present_frame_v1(
            batchSurface.pixels, kPitch, g_palette.data(), &p1Profile);
        const auto end = std::chrono::steady_clock::now();
        elapsedMicroseconds = std::chrono::duration<double, std::micro>(
            end - start).count();
        if (route != VK_ENHANCED_PRESENTATION_GEOMETRY) return false;
        VoodkaEnhancedRgbaFrameV1 rgba{};
        if (!vk_enhanced_take_rgba_frame(&rgba) || !rgba.pixels ||
            rgba.width != kWidth || rgba.height != kHeight ||
            rgba.row_stride < kWidth * 4u)
            return false;
        output.resize(static_cast<size_t>(kWidth) * kHeight * 4u);
        bool matchesIndexedResolve = true;
        for (uint32_t y = 0; y < kHeight; ++y) {
            for (uint32_t x = 0; x < kWidth; ++x) {
                const uint8_t paletteIndex = batchSurface.at(x, y);
                const size_t paletteOffset =
                    static_cast<size_t>(paletteIndex) * 3u;
                const size_t outputOffset =
                    (static_cast<size_t>(y) * kWidth + x) * 4u;
                const size_t rgbaOffset = static_cast<size_t>(y) *
                    rgba.row_stride + static_cast<size_t>(x) * 4u;
                for (uint32_t channel = 0; channel < 3; ++channel) {
                    const uint8_t component =
                        g_palette[paletteOffset + channel];
                    const uint8_t expanded = static_cast<uint8_t>(
                        (static_cast<uint32_t>(component) * 255u + 31u) / 63u);
                    output[outputOffset + channel] = rgba.pixels[
                        rgbaOffset + channel];
                    if (output[outputOffset + channel] != expanded)
                        matchesIndexedResolve = false;
                }
                output[outputOffset + 3u] = rgba.pixels[rgbaOffset + 3u];
                if (output[outputOffset + 3u] != 255)
                    matchesIndexedResolve = false;
            }
        }
        return matchesIndexedResolve && batchSurface.guardsIntact();
    };
    for (size_t sampleIndex = 0; sampleIndex < tileBenchmarkSamples;
         ++sampleIndex) {
        const bool directFirst = (sampleIndex & 1u) == 0;
        const bool firstOk = directFirst
            ? runSpriteBatch(1, directOutput, directMicroseconds[sampleIndex])
            : runSpriteBatch(4, tiledOutput, tiledMicroseconds[sampleIndex]);
        const bool secondOk = directFirst
            ? runSpriteBatch(4, tiledOutput, tiledMicroseconds[sampleIndex])
            : runSpriteBatch(1, directOutput, directMicroseconds[sampleIndex]);
        if (!check(firstOk && secondOk,
                   "legacy sprite direct/tile benchmark",
                   "a batch failed output, clipping, or palette correctness"))
            return false;
        if (!check(directOutput == tiledOutput,
                   "legacy sprite direct/tile parity",
                   "parallel tiles differ from serial ordered composition"))
            return false;
    }
    std::sort(directMicroseconds.begin(), directMicroseconds.end());
    std::sort(tiledMicroseconds.begin(), tiledMicroseconds.end());
    const double tileSpeedup = directMicroseconds[tileBenchmarkSamples / 2] /
                               tiledMicroseconds[tileBenchmarkSamples / 2];
    std::printf(
        "[enhanced_renderer] 16x64x50 sprite batch direct/tiled median=%.1f/%.1f us speedup=%.2fx; palette-resolve parity passed\n",
        directMicroseconds[tileBenchmarkSamples / 2],
        tiledMicroseconds[tileBenchmarkSamples / 2], tileSpeedup);

    g_palette.fill(0);
    g_palette[1u * 3u + 0u] = 63;
    g_palette[243u * 3u + 1u] = 63;
    Surface effectSurface(1);
    sprite.target = effectSurface.pixels;
    sprite.target_byte_length = static_cast<uint64_t>(kPitch) * kHeight;
    if (!check(vk_enhanced_begin_frame(
                   &effectSurface.frame, effectSurface.worker.get()) != 0,
               "legacy sprite compatibility fallback", "frame begin failed"))
        return false;
    vk_enhanced_end_frame(&effectSurface.frame, effectSurface.worker.get());
    if (!check(vk_submit_legacy_indexed_sprite_v1(&sprite) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "legacy sprite compatibility fallback",
               "sprite command failed before the compatibility effect"))
        return false;
    effectSurface.pixels[10u * kPitch + 10u] = 2;
    if (!check(vk_enhanced_prepare_present_frame_v1(
                   effectSurface.pixels, kPitch, g_palette.data(), &p1Profile) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "legacy sprite compatibility fallback",
               "unrecorded indexed effect was not preserved"))
        return false;
    VoodkaEnhancedRgbaFrameV1 effectFrame{};
    if (!check(vk_enhanced_take_rgba_frame(&effectFrame) != 0 &&
                   effectFrame.pixels &&
                   effectFrame.pixels[
                       10u * effectFrame.row_stride + 10u * 4u] == 0 &&
                   effectFrame.pixels[
                       10u * effectFrame.row_stride + 10u * 4u + 1u] == 0,
               "legacy sprite compatibility fallback",
               "compatibility resolve omitted the indexed effect"))
        return false;

    Surface paletteSurface(1);
    VoodkaLegacyIndexedSpriteV1 paletteSprite = sprite;
    const std::array<uint8_t, 1> palettePixel{1};
    paletteSprite.source = palettePixel.data();
    paletteSprite.source_byte_length = palettePixel.size();
    paletteSprite.target = paletteSurface.pixels;
    paletteSprite.target_byte_length =
        static_cast<uint64_t>(kPitch) * kHeight;
    paletteSprite.source_width = 1;
    paletteSprite.source_height = 1;
    paletteSprite.source_row_stride_bytes = 1;
    paletteSprite.target_width = kWidth;
    paletteSprite.target_height = kHeight;
    paletteSprite.target_row_stride_bytes = kPitch;
    paletteSprite.destination_x = 5;
    paletteSprite.destination_y = 5;
    paletteSprite.key_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
    paletteSprite.key_index = 0;
    paletteSprite.index_operation = VOODKA_SPRITE_INDEX_COPY;
    if (!check(vk_enhanced_begin_frame(
                   &paletteSurface.frame, paletteSurface.worker.get()) != 0,
               "legacy sprite palette epoch fallback",
               "frame begin failed"))
        return false;
    vk_enhanced_end_frame(&paletteSurface.frame, paletteSurface.worker.get());
    g_palette[1u * 3u + 0u] = 0;
    g_palette[1u * 3u + 1u] = 63;
    if (!check(vk_submit_legacy_indexed_sprite_v1(&paletteSprite) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "legacy sprite palette epoch fallback",
               "sprite submit failed under the intermediate palette"))
        return false;
    g_palette[1u * 3u + 0u] = 63;
    g_palette[1u * 3u + 1u] = 0;
    if (!check(vk_enhanced_prepare_present_frame_v1(
                   paletteSurface.pixels, kPitch, g_palette.data(), &p1Profile) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "legacy sprite palette epoch fallback",
               "intermediate sprite palette was composed as a late RGBA layer"))
        return false;
    VoodkaEnhancedRgbaFrameV1 paletteFrame{};
    if (!check(vk_enhanced_take_rgba_frame(&paletteFrame) != 0 &&
                   paletteFrame.pixels,
               "legacy sprite palette epoch fallback",
               "final palette resolve was not available"))
        return false;
    const size_t palettePixelOffset =
        static_cast<size_t>(5) * paletteFrame.row_stride + 5u * 4u;
    if (!check(paletteFrame.pixels[palettePixelOffset + 0] == 255 &&
                   paletteFrame.pixels[palettePixelOffset + 1] == 0 &&
                   paletteFrame.pixels[palettePixelOffset + 2] == 0,
               "legacy sprite palette epoch fallback",
               "final VGA palette did not resolve the indexed sprite"))
        return false;

    return check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
                 "legacy sprite composition cleanup",
                 "could not restore indexed output mode");
}

bool testGenericSpriteCommandSubmission() {
    g_palette.fill(0);
    g_palette[2u * 3u + 1u] = 63;
    g_palette[3u * 3u + 2u] = 63;
    const Options options{1, 0, VK_ENHANCED_FILTER_NEAREST, 1, false, false,
                          VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               "generic sprite setup", "could not select tiled RGBA output"))
        return false;

    Surface surface(0);
    if (!check(vk_enhanced_begin_frame(&surface.frame,
                                      surface.worker.get()) != 0,
               "generic sprite setup", "frame begin failed"))
        return false;
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());

    const std::array<uint8_t, 1> indexedSource{2};
    VoodkaLegacyIndexedSpriteV1 legacy{};
    legacy.struct_size = sizeof(legacy);
    legacy.version = 1;
    legacy.source = indexedSource.data();
    legacy.source_byte_length = indexedSource.size();
    legacy.target = surface.pixels;
    legacy.target_byte_length =
        static_cast<uint64_t>(kPitch) * kHeight;
    legacy.source_width = 1;
    legacy.source_height = 1;
    legacy.source_row_stride_bytes = 1;
    legacy.target_width = kWidth;
    legacy.target_height = kHeight;
    legacy.target_row_stride_bytes = kPitch;
    legacy.destination_x = 20;
    legacy.destination_y = 20;
    legacy.key_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
    legacy.key_index = 0;

    const std::array<uint8_t, 4> rgbaSource{255, 0, 0, 128};
    VoodkaSpriteAssetViewV1 asset{};
    asset.struct_size = sizeof(asset);
    asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    asset.pixels = rgbaSource.data();
    asset.byte_length = rgbaSource.size();
    asset.content_identity = 0x4753505249540001ull;
    asset.width = 1;
    asset.height = 1;
    asset.row_stride_bytes = 4;
    asset.pixel_format = VOODKA_SPRITE_PIXEL_RGBA8;
    asset.alpha_mode = VOODKA_SPRITE_ALPHA_STRAIGHT;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_SRGB;

    VoodkaSpriteCommandV1 command{};
    command.struct_size = sizeof(command);
    command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
    command.transform[0] = 1.0;
    command.transform[2] = 20.0;
    command.transform[4] = 1.0;
    command.transform[5] = 20.0;
    command.clip_right = kWidth;
    command.clip_bottom = kHeight;
    command.source_width = 1;
    command.source_height = 1;
    command.sampler = VOODKA_SPRITE_FILTER_NEAREST;
    command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
    command.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
    command.depth_policy = VOODKA_SPRITE_DEPTH_DISABLED;
    command.tint_linear_rgba[0] = 65535;
    command.tint_linear_rgba[1] = 65535;
    command.tint_linear_rgba[2] = 65535;
    command.tint_linear_rgba[3] = 65535;

    if (!check(vk_submit_legacy_indexed_sprite_v1(&legacy) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "generic sprite mixed order", "legacy sprite submit failed") ||
        !check(vk_submit_sprite_v1(&asset, &command) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "generic sprite submit", "valid RGBA command was rejected"))
        return false;

    VoodkaSpriteCommandV1 invalidCommand = command;
    invalidCommand.source_width = 0;
    if (!check(vk_submit_sprite_v1(&asset, &invalidCommand) ==
                   VOODKA_SPRITE_STATUS_INVALID,
               "generic sprite validation",
               "invalid metadata was accepted or modified the batch"))
        return false;

    if (!check(vk_enhanced_prepare_present_frame(
                   surface.pixels, kPitch, g_palette.data()) ==
                   VK_ENHANCED_PRESENTATION_GEOMETRY,
               "generic sprite enhanced route",
               "validated sprite batch did not compose with enhanced output"))
        return false;
    VoodkaEnhancedRgbaFrameV1 enhancedFrame{};
    if (!check(vk_enhanced_take_rgba_frame(&enhancedFrame) != 0 &&
                   enhancedFrame.pixels,
               "generic sprite enhanced route",
               "enhanced RGBA frame was not available"))
        return false;
    const size_t enhancedMixedOffset =
        20u * enhancedFrame.row_stride + 20u * 4u;
    if (!check(std::abs(static_cast<int>(
                           enhancedFrame.pixels[enhancedMixedOffset + 0]) - 188) <= 1 &&
                   std::abs(static_cast<int>(
                           enhancedFrame.pixels[enhancedMixedOffset + 1]) - 188) <= 1 &&
                   enhancedFrame.pixels[enhancedMixedOffset + 2] == 0 &&
                   enhancedFrame.pixels[enhancedMixedOffset + 3] == 255,
               "generic sprite mixed order",
               "legacy then generic sprites differed from linear source-over"))
        return false;

    // Force indexed compatibility fallback with a write that was not submitted
    // through the legacy adapter. Generic color sprites must still compose on
    // top of that resolved frame, after the earlier legacy indexed command.
    Surface fallbackSurface(0);
    if (!check(vk_enhanced_begin_frame(&fallbackSurface.frame,
                                      fallbackSurface.worker.get()) != 0,
               "generic sprite fallback", "frame begin failed"))
        return false;
    vk_enhanced_end_frame(&fallbackSurface.frame,
                          fallbackSurface.worker.get());
    legacy.target = fallbackSurface.pixels;
    legacy.target_byte_length =
        static_cast<uint64_t>(kPitch) * kHeight;
    if (!check(vk_submit_legacy_indexed_sprite_v1(&legacy) ==
                   VOODKA_SPRITE_STATUS_DRAWN &&
                   vk_submit_sprite_v1(&asset, &command) ==
                       VOODKA_SPRITE_STATUS_DRAWN,
               "generic sprite fallback", "mixed sprite submit failed"))
        return false;
    fallbackSurface.pixels[30u * kPitch + 30u] = 3;
    if (!check(vk_enhanced_prepare_present_frame(
                   fallbackSurface.pixels, kPitch, g_palette.data()) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "generic sprite fallback",
               "unrecorded indexed write did not select compatibility resolve"))
        return false;
    VoodkaEnhancedRgbaFrameV1 frame{};
    if (!check(vk_enhanced_take_rgba_frame(&frame) != 0 && frame.pixels,
               "generic sprite fallback", "RGBA frame was not available"))
        return false;
    const size_t mixedOffset = 20u * frame.row_stride + 20u * 4u;
    const size_t indexedOffset = 30u * frame.row_stride + 30u * 4u;
    if (!check(std::abs(static_cast<int>(frame.pixels[mixedOffset + 0]) - 188) <= 1 &&
                   std::abs(static_cast<int>(frame.pixels[mixedOffset + 1]) - 188) <= 1 &&
                   frame.pixels[mixedOffset + 2] == 0 &&
                   frame.pixels[mixedOffset + 3] == 255,
               "generic sprite linear source-over",
               "ordered mixed sprites were not composed in linear light") ||
        !check(frame.pixels[indexedOffset + 0] == 0 &&
                   frame.pixels[indexedOffset + 1] == 0 &&
                   frame.pixels[indexedOffset + 2] == 255 &&
                   frame.pixels[indexedOffset + 3] == 255,
               "generic sprite fallback preservation",
               "compatibility indexed write was lost under generic composition") ||
        !check(fallbackSurface.guardsIntact(), "generic sprite bounds",
               "generic composition touched indexed target guards"))
        return false;

    std::vector<uint8_t> batchPixels(64u * 50u * 4u);
    for (size_t pixel = 0; pixel < 64u * 50u; ++pixel) {
        batchPixels[pixel * 4u + 0] = static_cast<uint8_t>(pixel * 13u);
        batchPixels[pixel * 4u + 1] = static_cast<uint8_t>(pixel * 29u);
        batchPixels[pixel * 4u + 2] = static_cast<uint8_t>(pixel * 7u);
        batchPixels[pixel * 4u + 3] =
            static_cast<uint8_t>((pixel * 17u) & 255u);
    }
    const auto runGenericBatch = [&](uint32_t workers,
                                     std::vector<uint8_t>& output) {
        const Options batchOptions{
            1, 1, VK_ENHANCED_FILTER_NEAREST, workers, false, false,
            VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
        const VoodkaEnhancedRendererOptions batchConfig =
            rendererOptions(batchOptions);
        if (!vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) ||
            !vk_enhanced_configure(&batchConfig))
            return false;
        Surface batchSurface(0);
        if (!vk_enhanced_begin_frame(&batchSurface.frame,
                                     batchSurface.worker.get())) {
            std::printf("[enhanced_renderer] generic batch begin failed workers=%u\n", workers);
            return false;
        }
        VoodkaSpriteAssetViewV1 batchAsset = asset;
        batchAsset.pixels = batchPixels.data();
        batchAsset.byte_length = batchPixels.size();
        batchAsset.content_identity = 0x4753505249540064ull;
        batchAsset.width = 64;
        batchAsset.height = 50;
        batchAsset.row_stride_bytes = 64u * 4u;
        for (uint32_t ordinal = 0; ordinal < 16; ++ordinal) {
            VoodkaSpriteCommandV1 batchCommand = command;
            batchCommand.source_width = 64;
            batchCommand.source_height = 50;
            batchCommand.transform[2] =
                static_cast<double>(ordinal % 4u) * 56.0;
            batchCommand.transform[5] =
                static_cast<double>(ordinal / 4u) * 36.0;
            batchCommand.depth_policy = VOODKA_SPRITE_DEPTH_TEST_WRITE;
            batchCommand.depth_value = 9000.0f - ordinal * 100.0f;
            const uint32_t submitStatus =
                vk_submit_sprite_v1(&batchAsset, &batchCommand);
            if (submitStatus != VOODKA_SPRITE_STATUS_DRAWN) {
                std::printf("[enhanced_renderer] generic batch submit failed workers=%u ordinal=%u status=%u\n", workers, ordinal, submitStatus);
                return false;
            }
        }
        vk_enhanced_end_frame(&batchSurface.frame,
                              batchSurface.worker.get());
        const uint32_t route = vk_enhanced_prepare_present_frame(
            batchSurface.pixels, kPitch, g_palette.data());
        if (route != VK_ENHANCED_PRESENTATION_GEOMETRY) {
            std::printf("[enhanced_renderer] generic batch present failed workers=%u route=%u\n", workers, route);
            return false;
        }
        VoodkaEnhancedRgbaFrameV1 batchFrame{};
        if (!vk_enhanced_take_rgba_frame(&batchFrame) || !batchFrame.pixels ||
            batchFrame.width != kWidth || batchFrame.height != kHeight ||
            batchFrame.row_stride < kWidth * 4u)
            return false;
        output.resize(static_cast<size_t>(kWidth) * kHeight * 4u);
        for (uint32_t y = 0; y < kHeight; ++y)
            std::memcpy(output.data() + static_cast<size_t>(y) * kWidth * 4u,
                        batchFrame.pixels + static_cast<size_t>(y) *
                                               batchFrame.row_stride,
                        kWidth * 4u);
        return batchSurface.guardsIntact();
    };
    std::vector<uint8_t> serialBatch;
    std::vector<uint8_t> tiledBatch;
    if (!check(runGenericBatch(1, serialBatch) &&
                   runGenericBatch(4, tiledBatch),
               "generic sprite tile execution",
               "serial or multiworker generic batch did not render") ||
        !check(serialBatch == tiledBatch,
               "generic sprite tile determinism",
               "stable per-tile painter order differs from serial output"))
        return false;
    return check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
                 "generic sprite cleanup", "could not restore indexed output");
}

bool testGenericSpriteDepthAgainstGeometry() {
    setGrayPalette();
    const Options options{1, 1, VK_ENHANCED_FILTER_NEAREST, 1, false, false,
                          VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               "generic sprite depth setup",
               "could not enable scale-1 enhanced RGBA output"))
        return false;

    Surface surface(0);
    if (!check(vk_enhanced_begin_frame(&surface.frame,
                                      surface.worker.get()) != 0,
               "generic sprite depth setup",
               "enhanced frame did not begin"))
        return false;
    const std::vector<uint8_t> geometryTexture = solidTexture(5);
    const TriangleJob geometryJob{simpleTriangle(8500),
                                  geometryTexture.data()};
    VoodkaRenderTriangle geometryTriangle{};
    geometryTriangle.flags = 1;
    VoodkaRenderMaterial geometryMaterial{};
    geometryMaterial.texture0 = geometryJob.texture;
    vk_enhanced_submit_triangle(surface.worker.get(), &geometryTriangle,
                                &geometryMaterial, &geometryJob.input);

    const std::array<uint8_t, 4> farBlue{0, 0, 255, 255};
    const std::array<uint8_t, 4> nearRed{255, 0, 0, 255};
    const std::array<uint8_t, 4> behindGreen{0, 255, 0, 255};
    const auto makeAsset = [](const std::array<uint8_t, 4>& pixels,
                              uint64_t identity) {
        VoodkaSpriteAssetViewV1 asset{};
        asset.struct_size = sizeof(asset);
        asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
        asset.pixels = pixels.data();
        asset.byte_length = pixels.size();
        asset.content_identity = identity;
        asset.width = 1;
        asset.height = 1;
        asset.row_stride_bytes = 4;
        asset.pixel_format = VOODKA_SPRITE_PIXEL_RGBA8;
        asset.alpha_mode = VOODKA_SPRITE_ALPHA_STRAIGHT;
        asset.color_encoding = VOODKA_SPRITE_ENCODING_SRGB;
        return asset;
    };
    const auto makeDepthCommand = [](float value, double x) {
        VoodkaSpriteCommandV1 command{};
        command.struct_size = sizeof(command);
        command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
        command.transform[0] = 1.0;
        command.transform[2] = x;
        command.transform[4] = 1.0;
        command.transform[5] = 100.0;
        command.clip_right = kWidth;
        command.clip_bottom = kHeight;
        command.source_width = 1;
        command.source_height = 1;
        command.sampler = VOODKA_SPRITE_FILTER_NEAREST;
        command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
        command.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
        command.depth_policy = VOODKA_SPRITE_DEPTH_TEST_WRITE;
        command.depth_value = value;
        command.tint_linear_rgba[0] = 65535;
        command.tint_linear_rgba[1] = 65535;
        command.tint_linear_rgba[2] = 65535;
        command.tint_linear_rgba[3] = 65535;
        return command;
    };
    const VoodkaSpriteAssetViewV1 blueAsset = makeAsset(farBlue, 0x424c5545);
    const VoodkaSpriteAssetViewV1 redAsset = makeAsset(nearRed, 0x52454400);
    const VoodkaSpriteAssetViewV1 greenAsset =
        makeAsset(behindGreen, 0x47524545);
    const VoodkaSpriteCommandV1 farCommand = makeDepthCommand(9000.0f, 150.0);
    const VoodkaSpriteCommandV1 nearCommand = makeDepthCommand(8000.0f, 160.0);
    const VoodkaSpriteCommandV1 behindRedCommand =
        makeDepthCommand(8100.0f, 160.0);
    const VoodkaSpriteCommandV1 behindGeometryCommand =
        makeDepthCommand(9000.0f, 170.0);
    const uint32_t blueStatus = vk_submit_sprite_v1(&blueAsset, &farCommand);
    const uint32_t redStatus = vk_submit_sprite_v1(&redAsset, &nearCommand);
    const uint32_t greenStatus =
        vk_submit_sprite_v1(&greenAsset, &behindRedCommand);
    const uint32_t behindGeometryStatus =
        vk_submit_sprite_v1(&blueAsset, &behindGeometryCommand);
    if (blueStatus != VOODKA_SPRITE_STATUS_DRAWN ||
        redStatus != VOODKA_SPRITE_STATUS_DRAWN ||
        greenStatus != VOODKA_SPRITE_STATUS_DRAWN ||
        behindGeometryStatus != VOODKA_SPRITE_STATUS_DRAWN) {
        return check(false, "generic sprite depth ordering",
                     "valid depth-tested sprites were rejected");
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    const uint32_t presentationRoute = vk_enhanced_prepare_present_frame(
        surface.pixels, kPitch, g_palette.data());
    if (!check(presentationRoute == VK_ENHANCED_PRESENTATION_GEOMETRY,
               "generic sprite depth ordering",
               "depth-aware sprite layer did not prepare on the enhanced route"))
        return false;
    VoodkaEnhancedRgbaFrameV1 frame{};
    if (!check(vk_enhanced_take_rgba_frame(&frame) != 0 && frame.pixels,
               "generic sprite depth ordering", "RGBA frame was unavailable"))
        return false;
    const size_t pixel = 100u * frame.row_stride + 160u * 4u;
    const size_t farPixel = 100u * frame.row_stride + 150u * 4u;
    const size_t behindPixel = 100u * frame.row_stride + 170u * 4u;
    const size_t geometryPixel = 100u * frame.row_stride + 180u * 4u;
    if (!check(frame.pixels[pixel + 0] == 255 &&
                   frame.pixels[pixel + 1] == 0 &&
                   frame.pixels[pixel + 2] == 0 &&
                   frame.pixels[pixel + 3] == 255,
               "generic sprite depth ordering",
               "near sprite failed the geometry depth test"))
        return false;
    if (!check(std::memcmp(frame.pixels + farPixel,
                           frame.pixels + geometryPixel, 4u) == 0 &&
                   std::memcmp(frame.pixels + behindPixel,
                               frame.pixels + geometryPixel, 4u) == 0,
               "generic sprite geometry depth",
               "sprites behind opaque geometry were not rejected"))
        return false;
    return check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
                 "generic sprite depth cleanup",
                 "could not restore indexed output");
}

bool testProjectiveCameraSpriteSubmission() {
    setGrayPalette();
    const Options options{1, 1, VK_ENHANCED_FILTER_NEAREST, 1, false, false,
                          VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedRendererOptions config = rendererOptions(options);
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0,
               "camera sprite setup",
               "could not configure the camera-space RGBA route"))
        return false;

    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1,
        0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    const std::array<uint8_t, 8> perspectivePixels{
        0, 255, 0, 255, 0, 0, 255, 255};
    VoodkaSpriteAssetViewV1 asset{};
    asset.struct_size = sizeof(asset);
    asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    asset.pixels = perspectivePixels.data();
    asset.byte_length = perspectivePixels.size();
    asset.content_identity = 0x43414d5350524954ull;
    asset.width = 2;
    asset.height = 1;
    asset.row_stride_bytes = 8;
    asset.pixel_format = VOODKA_SPRITE_PIXEL_RGBA8;
    asset.alpha_mode = VOODKA_SPRITE_ALPHA_STRAIGHT;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_SRGB;

    VoodkaSpriteCommandV1 command{};
    command.struct_size = sizeof(command);
    command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
    command.transform[0] = 1.0;
    command.transform[4] = 1.0;
    command.clip_right = kWidth;
    command.clip_bottom = kHeight;
    command.source_width = 2;
    command.source_height = 1;
    command.sampler = VOODKA_SPRITE_FILTER_NEAREST;
    command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
    command.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
    command.depth_policy = VOODKA_SPRITE_DEPTH_TEST_WRITE;
    command.tint_linear_rgba[0] = 65535;
    command.tint_linear_rgba[1] = 65535;
    command.tint_linear_rgba[2] = 65535;
    command.tint_linear_rgba[3] = 65535;

    Surface occlusionSurface(0);
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &occlusionSurface.frame, occlusionSurface.worker.get(),
                   &projection) == 2,
               "camera sprite frame",
               "the camera-space scene frame was not selected"))
        return false;

    const std::vector<uint8_t> geometryTexture = solidTexture(5);
    VoodkaRenderMaterial geometryMaterial{};
    geometryMaterial.texture0 = geometryTexture.data();
    VoodkaRenderTriangle geometryTriangle{};
    geometryTriangle.flags = 1;
    VoodkaEnhancedCameraTriangleInputV2 geometryInput{};
    geometryInput.struct_size = sizeof(geometryInput);
    geometryInput.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
    geometryInput.vertex[0] = { -5.0, -5.0, 50.0, 0.0, 0.0, 0.0, 0.0};
    geometryInput.vertex[1] = {  5.0, -5.0, 50.0, 0.0, 0.0, 0.0, 0.0};
    geometryInput.vertex[2] = {  0.0,  5.0, 50.0, 0.0, 0.0, 0.0, 0.0};
    vk_enhanced_submit_camera_triangle_v2(
        occlusionSurface.worker.get(), &geometryTriangle, &geometryMaterial,
        &geometryInput);

    VoodkaEnhancedCameraSpriteQuadV1 quad{};
    quad.struct_size = sizeof(quad);
    quad.version = VK_ENHANCED_CAMERA_SPRITE_QUAD_VERSION_1;
    quad.vertex[0] = {-50.0, -40.0, 100.0, 0.0, 0.0};
    quad.vertex[1] = {100.0, -80.0, 200.0, 2.0, 0.0};
    quad.vertex[2] = {100.0,  80.0, 200.0, 2.0, 1.0};
    quad.vertex[3] = {-50.0,  40.0, 100.0, 0.0, 1.0};
    const uint32_t submitStatus =
        vk_submit_camera_sprite_quad_v1(&asset, &command, &quad);
    VoodkaEnhancedCameraSpriteQuadV1 malformedQuad = quad;
    malformedQuad.struct_size -= 1;
    const uint32_t malformedStatus =
        vk_submit_camera_sprite_quad_v1(&asset, &command, &malformedQuad);
    if (!check(submitStatus == VOODKA_SPRITE_STATUS_DRAWN &&
                   malformedStatus == VOODKA_SPRITE_STATUS_INVALID,
               "camera sprite validation",
               "valid projective quad or malformed ABI handling failed"))
        return false;

    vk_enhanced_end_frame(&occlusionSurface.frame,
                          occlusionSurface.worker.get());
    const uint32_t route = vk_enhanced_prepare_present_frame(
        occlusionSurface.pixels, kPitch, g_palette.data());
    VoodkaEnhancedRgbaFrameV1 occlusionFrame{};
    if (!check(route == VK_ENHANCED_PRESENTATION_GEOMETRY &&
                   vk_enhanced_take_rgba_frame(&occlusionFrame) != 0 &&
                   occlusionFrame.pixels &&
                   occlusionSurface.at(160, 100) == 5 &&
                   occlusionSurface.guardsIntact(),
               "camera sprite geometry depth",
               "geometry setup or enhanced composition failed"))
        return false;
    const size_t visible = 100u * occlusionFrame.row_stride + 168u * 4u;
    const size_t occluded = 100u * occlusionFrame.row_stride + 160u * 4u;
    if (!check(occlusionFrame.pixels[visible + 0] == 0 &&
                   occlusionFrame.pixels[visible + 1] == 255 &&
                   occlusionFrame.pixels[visible + 2] == 0 &&
                   occlusionFrame.pixels[occluded + 1] != 255 &&
                   occlusionFrame.pixels[occluded + 2] != 255,
               "camera sprite perspective and depth",
               "perspective UV interpolation or imported geometry depth ordering failed"))
        return false;

    const size_t referenceBytes = static_cast<size_t>(occlusionFrame.row_stride) *
                                  occlusionFrame.height;
    const std::vector<uint8_t> serialReference(
        occlusionFrame.pixels, occlusionFrame.pixels + referenceBytes);
    const Options threadedOptions{1, 1, VK_ENHANCED_FILTER_NEAREST, 4,
                                  false, false,
                                  VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedRendererOptions threadedConfig =
        rendererOptions(threadedOptions);
    if (!check(vk_enhanced_configure(&threadedConfig) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0,
               "projective sprite tile setup",
               "could not configure the multiworker sprite queue"))
        return false;
    Surface threadedSurface(0);
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &threadedSurface.frame, threadedSurface.worker.get(),
                   &projection) == 2,
               "projective sprite tile setup",
               "multiworker camera frame did not begin"))
        return false;
    vk_enhanced_submit_camera_triangle_v2(
        threadedSurface.worker.get(), &geometryTriangle, &geometryMaterial,
        &geometryInput);
    bool allProjectiveCommandsQueued = true;
    for (uint32_t i = 0; i < 8; ++i)
        allProjectiveCommandsQueued &=
            vk_submit_camera_sprite_quad_v1(&asset, &command, &quad) ==
            VOODKA_SPRITE_STATUS_DRAWN;
    if (!check(allProjectiveCommandsQueued,
               "projective sprite tile submission",
               "one or more projective commands were rejected"))
        return false;
    vk_enhanced_end_frame(&threadedSurface.frame, threadedSurface.worker.get());
    const uint32_t threadedRoute = vk_enhanced_prepare_present_frame(
        threadedSurface.pixels, kPitch, g_palette.data());
    VoodkaEnhancedRgbaFrameV1 threadedFrame{};
    if (!check(threadedRoute == VK_ENHANCED_PRESENTATION_GEOMETRY &&
                   vk_enhanced_take_rgba_frame(&threadedFrame) != 0 &&
                   threadedFrame.pixels &&
                   threadedSurface.guardsIntact() &&
                   threadedFrame.row_stride == occlusionFrame.row_stride &&
                   threadedFrame.height == occlusionFrame.height &&
                   std::memcmp(threadedFrame.pixels, serialReference.data(),
                               referenceBytes) == 0,
               "projective sprite serial/tile determinism",
               "stable tile replay differed from single-command serial composition"))
        return false;

    Surface clippedSurface(0);
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &clippedSurface.frame, clippedSurface.worker.get(),
                   &projection) == 2,
               "camera sprite frustum clipping",
               "could not begin the clipped camera frame"))
        return false;
    const std::array<uint8_t, 4> redPixel{255, 0, 0, 255};
    VoodkaSpriteAssetViewV1 redAsset = asset;
    redAsset.pixels = redPixel.data();
    redAsset.byte_length = redPixel.size();
    redAsset.content_identity = 0x43414d5245440001ull;
    redAsset.width = 1;
    redAsset.row_stride_bytes = 4;
    command.source_width = 1;
    command.depth_policy = VOODKA_SPRITE_DEPTH_DISABLED;
    command.coverage_mode = VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2;
    VoodkaEnhancedCameraSpriteQuadV1 clippedQuad{};
    clippedQuad.struct_size = sizeof(clippedQuad);
    clippedQuad.version = VK_ENHANCED_CAMERA_SPRITE_QUAD_VERSION_1;
    clippedQuad.vertex[0] = {-0.4, -0.4, 0.5, 0.0, 0.0};
    clippedQuad.vertex[1] = { 0.4, -0.4, 2.0, 1.0, 0.0};
    clippedQuad.vertex[2] = { 0.4,  0.4, 2.0, 1.0, 1.0};
    clippedQuad.vertex[3] = {-0.4,  0.4, 0.5, 0.0, 1.0};
    const uint32_t clippedSubmit =
        vk_submit_camera_sprite_quad_v1(&redAsset, &command, &clippedQuad);
    VoodkaEnhancedCameraSpriteQuadV1 behindNearPlane = clippedQuad;
    for (auto& vertex : behindNearPlane.vertex) vertex.camera_z = 0.5;
    const uint32_t rejectedSubmit =
        vk_submit_camera_sprite_quad_v1(&redAsset, &command, &behindNearPlane);
    if (!check(clippedSubmit == VOODKA_SPRITE_STATUS_DRAWN &&
                   rejectedSubmit == VOODKA_SPRITE_STATUS_CLIPPED,
               "camera sprite near-plane clipping",
               "straddling quad was not clipped or fully hidden quad was queued"))
        return false;
    vk_enhanced_end_frame(&clippedSurface.frame, clippedSurface.worker.get());
    const uint32_t clippedRoute = vk_enhanced_prepare_present_frame(
        clippedSurface.pixels, kPitch, g_palette.data());
    VoodkaEnhancedRgbaFrameV1 clippedFrame{};
    if (!check(clippedRoute == VK_ENHANCED_PRESENTATION_GEOMETRY &&
                   vk_enhanced_take_rgba_frame(&clippedFrame) != 0 &&
                   clippedFrame.pixels && clippedSurface.guardsIntact(),
               "camera sprite frustum clipping",
               "clipped sprite did not complete on the enhanced route"))
        return false;
    const size_t clippedCenter = 100u * clippedFrame.row_stride + 160u * 4u;
    return check(clippedFrame.pixels[clippedCenter + 0] == 255 &&
                     clippedFrame.pixels[clippedCenter + 1] == 0 &&
                     clippedFrame.pixels[clippedCenter + 2] == 0 &&
                     vk_enhanced_set_output_mode(
                         VK_ENHANCED_OUTPUT_INDEXED) != 0,
                 "camera sprite near-plane clipping",
                 "frustum-clipped sprite did not cover its center pixel");
}


} // namespace

namespace voodka {
namespace test {
namespace enhanced_renderer {
bool runSpriteSelfTests() {
    return testLegacySpriteLayerComposition() &&
           testGenericSpriteCommandSubmission() &&
           testGenericSpriteDepthAgainstGeometry() &&
           testProjectiveCameraSpriteSubmission();
}
} // namespace enhanced_renderer
} // namespace test
} // namespace voodka
