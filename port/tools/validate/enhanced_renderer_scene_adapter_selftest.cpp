#include "enhanced_renderer_test_support.h"
#include "geometry_pipeline.h"
#include "enhanced_tile_binner.h"
#include "render_resource_adapter.h"
#include "scene_geometry_policy.h"
#include "demo_render_contract.h"
#include "demo_compatibility_abi.h"
#include "software_sprite_compositor.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace voodka::test::enhanced_renderer {
namespace {
// BEGIN unchanged scene-adapter test bodies
bool testRenderResourceAdapters() {
    std::vector<uint8_t> pixels(11u * 20u + 16u, 37);
    VoodkaRenderTextureViewV1 resourceView{};
    if (!check(voodka::render::makeLegacyIndexedTextureViewV1(
                   pixels.data(), pixels.size(), 16, 12, 20, 0x1234, 0x55,
                   &resourceView),
               "legacy texture adapter", "valid indexed storage was rejected") ||
        !check(resourceView.struct_size == VK_RENDER_TEXTURE_VIEW_V1_SIZE &&
                   resourceView.version == VK_RENDER_TEXTURE_VIEW_VERSION_1 &&
                   resourceView.pixels == pixels.data() &&
                   resourceView.byte_length == pixels.size() &&
                   resourceView.width == 16 && resourceView.height == 12 &&
                   resourceView.row_stride_bytes == 20 &&
                   resourceView.format == VK_RENDER_PIXEL_FORMAT_INDEX8 &&
                   resourceView.flags == VK_RENDER_VIEW_FLAG_PALETTE_DEPENDENT &&
                   resourceView.content_identity == 0x1234 &&
                   resourceView.palette_epoch == 0x55,
               "legacy texture adapter", "resource metadata was not preserved"))
        return false;

    VoodkaEnhancedTextureViewV1 enhancedView{};
    if (!check(voodka::render::toEnhancedTextureViewV1(
                   &resourceView, &enhancedView),
               "enhanced texture adapter", "valid INDEX8 view was rejected") ||
        !check(enhancedView.struct_size == sizeof(enhancedView) &&
                   enhancedView.version ==
                       VK_ENHANCED_TEXTURE_VIEW_VERSION_1 &&
                   enhancedView.pixels == pixels.data() &&
                   enhancedView.byte_length == pixels.size() &&
                   enhancedView.width == 16 && enhancedView.height == 12 &&
                   enhancedView.row_stride == 20 &&
                   enhancedView.format == VK_ENHANCED_TEXEL_INDEX8 &&
                   enhancedView.palette_identity == 0x1234 &&
                   enhancedView.palette_epoch == 0x55 &&
                   enhancedView.mip_levels == nullptr &&
                   enhancedView.mip_level_count == 0,
               "enhanced texture adapter", "enhanced view mapping differs"))
        return false;

    VoodkaEnhancedSamplerStateV1 sampler{};
    if (!check(voodka::render::toEnhancedSamplerStateV1(
                   VK_RENDER_SAMPLER_FILTER_EWA, VK_RENDER_WRAP_CLAMP,
                   VK_RENDER_WRAP_REPEAT, &sampler),
               "enhanced sampler adapter", "valid sampler policy was rejected") ||
        !check(sampler.struct_size == sizeof(sampler) &&
                   sampler.version == VK_ENHANCED_SAMPLER_STATE_VERSION_1 &&
                   sampler.filter == VK_ENHANCED_SAMPLER_FILTER_EWA &&
                   sampler.wrap_u == VK_ENHANCED_WRAP_CLAMP &&
                   sampler.wrap_v == VK_ENHANCED_WRAP_REPEAT,
               "enhanced sampler adapter", "sampler IDs were not mapped"))
        return false;

    VoodkaRenderTextureViewV1 unchangedResource{};
    unchangedResource.struct_size = 91;
    unchangedResource.version = 27;
    unchangedResource.pixels = pixels.data();
    const VoodkaRenderTextureViewV1 resourceBeforeFailure = unchangedResource;
    if (!check(!voodka::render::makeLegacyIndexedTextureViewV1(
                   pixels.data(), pixels.size() - 1, 16, 12, 20, 7, 9,
                   &unchangedResource) &&
                   unchangedResource.struct_size ==
                       resourceBeforeFailure.struct_size &&
                   unchangedResource.version == resourceBeforeFailure.version &&
                   unchangedResource.pixels == resourceBeforeFailure.pixels,
               "legacy texture adapter validation",
               "short storage was accepted or output was modified") ||
        !check(!voodka::render::makeLegacyIndexedTextureViewV1(
                   pixels.data(), pixels.size(), 16, 12, 15, 7, 9,
                   &unchangedResource),
               "legacy texture adapter validation",
               "a stride shorter than the row was accepted"))
        return false;

    VoodkaEnhancedTextureViewV1 unchangedEnhanced{};
    unchangedEnhanced.version = 73;
    unchangedEnhanced.width = 91;
    const VoodkaEnhancedTextureViewV1 enhancedBeforeFailure = unchangedEnhanced;
    VoodkaRenderTextureViewV1 unsupported = resourceView;
    unsupported.format = VK_RENDER_PIXEL_FORMAT_RGB8;
    if (!check(!voodka::render::toEnhancedTextureViewV1(
                   &unsupported, &unchangedEnhanced) &&
                   unchangedEnhanced.version == enhancedBeforeFailure.version &&
                   unchangedEnhanced.width == enhancedBeforeFailure.width,
               "enhanced texture adapter validation",
               "unsupported RGB storage was accepted or output changed"))
        return false;

    VoodkaEnhancedSamplerStateV1 unchangedSampler{};
    unchangedSampler.version = 74;
    unchangedSampler.filter = 92;
    if (!check(!voodka::render::toEnhancedSamplerStateV1(
                   UINT32_MAX, VK_RENDER_WRAP_REPEAT, VK_RENDER_WRAP_REPEAT,
                   &unchangedSampler) && unchangedSampler.version == 74 &&
                   unchangedSampler.filter == 92,
               "enhanced sampler adapter validation",
               "invalid filter was accepted or output changed"))
        return false;

    std::puts("[enhanced_renderer] legacy indexed resource metadata and enhanced texture/sampler adapters preserve storage and reject invalid views");
    return true;
}

bool testSceneFrameContract() {
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
               "scene contract output", "indexed output mode rejected"))
        return false;
    setVgaPalette();
    Surface surface(0x23);
    constexpr uint32_t targetPitch = kPitch + 4;
    std::vector<uint8_t> currentTarget(
        static_cast<size_t>(targetPitch) * kHeight, 0x66);
    surface.frame.pitch = targetPitch;
    surface.frame.current_target =
        reinterpret_cast<uintptr_t>(currentTarget.data());
    const std::vector<uint8_t> texture1 = solidTexture(29);
    std::array<uint64_t, VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY> textureBases{};
    textureBases[3] = reinterpret_cast<uintptr_t>(texture1.data());
    VoodkaVrWorldProfileV1 profile{};
    profile.size = VK_VR_WORLD_PROFILE_V1_SIZE;
    profile.version = VK_VR_WORLD_PROFILE_VERSION_1;
    profile.sort_depth_shift = 4;
    profile.sort_direction = VK_VR_WORLD_SORT_FAR_TO_NEAR;
    profile.texture_table_stride_bytes = sizeof(uint16_t);
    profile.texture_slot_count = VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY;
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 0, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!check(vk_enhanced_configure(&config) != 0,
               "scene contract configure", "renderer configuration rejected") ||
        !check(vk_enhanced_begin_scene_frame_v1(
                   &surface.frame, surface.worker.get(), VK_RENDER_SCENE_P5,
                   0x1600, 3, textureBases.data(),
                   static_cast<uint32_t>(textureBases.size()), &profile) != 0,
               "scene contract begin", "valid P5 frame was rejected"))
        return false;

    RendererStatsScope statsScope;

    const VoodkaRenderFrameDescV1* descriptor =
        vk_enhanced_test_scene_frame_desc_v1();
    if (!check(descriptor != nullptr,
               "scene contract lifetime", "descriptor was not retained") ||
        !check(descriptor->struct_size == VK_RENDER_FRAME_DESC_V1_SIZE &&
                   descriptor->version == VK_RENDER_FRAME_DESC_VERSION_1 &&
                   descriptor->frame_id != 0 &&
                   descriptor->mod_pos == 0x1600 &&
                   descriptor->retrace_delta == 3,
               "scene contract metadata", "frame timing/version fields differ") ||
        !check(descriptor->logical_width == VK_RENDER_WIDTH &&
                   descriptor->logical_height == VK_RENDER_HEIGHT &&
                   descriptor->logical_pitch_bytes == VK_RENDER_PITCH &&
                   descriptor->backend == VK_RENDER_BACKEND_ENHANCED_GEOMETRY &&
                   descriptor->output_mode == VK_RENDER_OUTPUT_INDEXED,
               "scene contract output", "logical output contract differs") ||
        !check(descriptor->target &&
                   descriptor->target->pixels == currentTarget.data() &&
                   descriptor->target->row_stride_bytes == targetPitch &&
                   descriptor->target->format == VK_RENDER_PIXEL_FORMAT_INDEX8 &&
                   descriptor->target->byte_length ==
                       static_cast<uint64_t>(kHeight - 1) * targetPitch + kWidth &&
                   descriptor->target->flags == VK_RENDER_TARGET_FLAG_WRITABLE,
               "scene contract target", "current target view differs") ||
        !check(descriptor->palette &&
                   descriptor->palette->entry_count == 256 &&
                   descriptor->palette->format ==
                       VK_RENDER_PALETTE_FORMAT_DAC_RGB6 &&
                   descriptor->palette_epoch != 0 &&
                   descriptor->palette->content_identity ==
                       descriptor->palette_epoch &&
                   std::memcmp(descriptor->palette->entries, g_palette.data(),
                               g_palette.size()) == 0,
               "scene contract palette", "palette snapshot or epoch differs") ||
        !check(descriptor->profile &&
                   descriptor->profile->scene_id == VK_RENDER_SCENE_P5 &&
                   descriptor->profile->sort_depth_shift == 4 &&
                   descriptor->profile->sort_direction ==
                       VK_VR_WORLD_SORT_FAR_TO_NEAR &&
                   descriptor->profile->clip_right == VK_RENDER_WIDTH &&
                   descriptor->profile->clip_bottom == VK_RENDER_HEIGHT,
               "scene contract profile", "scene policy view differs") ||
        !check(descriptor->material_count == textureBases.size() &&
                   descriptor->materials && descriptor->materials[0].texture0 &&
                   descriptor->materials[0].texture0->pixels == nullptr &&
                   descriptor->materials[0].texture0->byte_length == 0 &&
                   descriptor->materials[3].texture0 &&
                   descriptor->materials[3].texture0->pixels == texture1.data() &&
                   descriptor->materials[3].texture0->byte_length ==
                       texture1.size() &&
                   descriptor->materials[3].texture0->width == 256 &&
                   descriptor->materials[3].texture0->height == 256 &&
                   descriptor->materials[3].texture0->row_stride_bytes == 256 &&
                   descriptor->materials[3].texture0->format ==
                       VK_RENDER_PIXEL_FORMAT_INDEX8 &&
                   descriptor->materials[3].texture0->flags ==
                       VK_RENDER_VIEW_FLAG_PALETTE_DEPENDENT &&
                   descriptor->materials[3].texture0->palette_epoch ==
                       descriptor->palette_epoch &&
                   descriptor->materials[3].shading_operation ==
                       VK_RENDER_MATERIAL_OP_SCENE_LEGACY &&
                   descriptor->materials[1].texture0 &&
                   descriptor->materials[1].texture0->pixels == nullptr &&
                   descriptor->materials[1].texture0->byte_length == 0 &&
                   descriptor->materials[3].sampler_filter ==
                       VK_RENDER_SAMPLER_FILTER_INHERIT &&
                   descriptor->materials[3].wrap_u == VK_RENDER_WRAP_REPEAT &&
                   descriptor->materials[3].wrap_v == VK_RENDER_WRAP_REPEAT,
               "scene contract materials", "resolved texture/sampler views differ"))
        return false;

    const VoodkaEnhancedTextureViewV1* enhancedTexture =
        vk_enhanced_test_scene_texture_view_v1(3);
    if (!check(enhancedTexture && enhancedTexture->pixels == texture1.data() &&
                   enhancedTexture->width == 256 &&
                   enhancedTexture->height == 256 &&
                   enhancedTexture->row_stride == 256 &&
                   enhancedTexture->palette_epoch == descriptor->palette_epoch &&
                   vk_enhanced_test_scene_texture_view_v1(0) != nullptr &&
                   vk_enhanced_test_scene_texture_view_v1(
                       VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY) == nullptr &&
                   vk_enhanced_test_scene_frame_desc_v1() == descriptor,
               "scene contract stable storage",
               "adapted texture or descriptor lifetime differs"))
        return false;

    VoodkaRenderTriangle exactTriangle{};
    exactTriangle.material_index = 3;
    exactTriangle.flags = 1;
    VoodkaRenderMaterial material{};
    material.texture0 = texture1.data();
    const VoodkaEnhancedTriangleInput input = simpleTriangle(5550, 17.0, 31.0);
    vk_enhanced_submit_triangle(surface.worker.get(), &exactTriangle,
                                &material, &input);
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    VoodkaEnhancedRendererStats sceneStats{};
    if (!check(vk_enhanced_test_scene_frame_desc_v1() == nullptr &&
                   vk_enhanced_test_scene_texture_view_v1(3) == nullptr,
               "scene contract end lifetime", "descriptor outlived its frame"))
        return false;
    if (!check(vk_enhanced_get_last_stats(&sceneStats) != 0 &&
                   sceneStats.primitive_count == 1 &&
                   sceneStats.indexed_texel_reads != 0 &&
                   sceneStats.fallback == 0,
               "scene texture material selection",
               "slot 3 was not consumed as an enhanced indexed texture"))
        return false;

    Surface legacySurface(0x66);
    if (!check(vk_enhanced_begin_frame(&legacySurface.frame,
                                      legacySurface.worker.get()) != 0,
               "scene texture material parity",
               "legacy indexed adapter frame did not begin"))
        return false;
    vk_enhanced_submit_triangle(legacySurface.worker.get(), &exactTriangle,
                                &material, &input);
    vk_enhanced_end_frame(&legacySurface.frame, legacySurface.worker.get());
    for (uint32_t y = 0; y < kHeight; ++y) {
        if (!std::equal(currentTarget.begin() +
                            static_cast<size_t>(y) * targetPitch,
                        currentTarget.begin() +
                            static_cast<size_t>(y) * targetPitch + kWidth,
                        legacySurface.pixels + static_cast<size_t>(y) * kPitch))
            return check(false, "scene texture material parity",
                         "frame resource adapter changed indexed output");
    }

    const auto rejectSceneSetup = [&](const char* label, uint32_t sceneId,
                                      uint32_t textureCount,
                                      const VoodkaVrWorldProfileV1& candidate) {
        const bool rejected = vk_enhanced_begin_scene_frame_v1(
            &surface.frame, surface.worker.get(), sceneId, 0x1601, 4,
            textureBases.data(), textureCount, &candidate) == 0;
        if (!check(rejected &&
                       vk_enhanced_test_scene_frame_desc_v1() == nullptr,
                   label, "invalid setup was accepted or retained a descriptor"))
            return false;

        // A rejected setup must leave the renderer reusable; this also proves
        // rejection happened before frame activation or command collection.
        Surface recoverySurface(0x66);
        if (!check(vk_enhanced_begin_frame(&recoverySurface.frame,
                                          recoverySurface.worker.get()) != 0,
                   label, "rejected setup left a frame active"))
            return false;
        vk_enhanced_end_frame(&recoverySurface.frame,
                              recoverySurface.worker.get());
        return check(recoverySurface.guardsIntact(), label,
                     "recovery frame damaged its target guards");
    };

    VoodkaVrWorldProfileV1 invalidProfile = profile;
    invalidProfile.version = VK_VR_WORLD_PROFILE_VERSION_1 + 1;
    if (!rejectSceneSetup("scene contract version rejection", VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.size = VK_VR_WORLD_PROFILE_V1_SIZE - 1;
    if (!rejectSceneSetup("scene contract size rejection", VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.texture_slot_count =
        VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY + 1;
    if (!rejectSceneSetup("scene contract capacity rejection", VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY + 1,
                          invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.texture_slot_count -= 1;
    if (!rejectSceneSetup("scene contract slot mismatch rejection",
                          VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY,
                          invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.texture_table_stride_bytes = 1;
    if (!rejectSceneSetup("scene contract stride rejection", VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.sort_depth_shift += 1;
    if (!rejectSceneSetup("scene contract scene range rejection",
                          VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY,
                          invalidProfile))
        return false;
    invalidProfile = profile;
    invalidProfile.sort_direction = 0;
    if (!rejectSceneSetup("scene contract enum rejection", VK_RENDER_SCENE_P5,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, invalidProfile))
        return false;
    if (!rejectSceneSetup("scene contract scene ID rejection", 99,
                          VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, profile))
        return false;
    constexpr std::array<uint32_t, 6> kCompatibilityOnlyScenes = {
        VK_RENDER_SCENE_P1, VK_RENDER_SCENE_P3, VK_RENDER_SCENE_P4,
        VK_RENDER_SCENE_P6, VK_RENDER_SCENE_P7, VK_RENDER_SCENE_P8,
    };
    for (uint32_t sceneId : kCompatibilityOnlyScenes) {
        if (!rejectSceneSetup("compatibility-only scene geometry rejection",
                              sceneId,
                              VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, profile))
            return false;
    }
    std::puts("[enhanced_renderer] P5 scene entry adapts slot-indexed legacy views and consumes the selected enhanced material for one frame");
    return surface.guardsIntact();
}

bool testAllScenePresentationAdapter() {
    setVgaPalette();
    constexpr uint8_t guard = 0xcd;
    std::vector<uint8_t> indexedFrame(static_cast<size_t>(kPitch) * kHeight,
                                      guard);
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x)
            indexedFrame[static_cast<size_t>(y) * kPitch + x] =
                static_cast<uint8_t>((x * 5u + y * 13u) & 0xffu);
    const std::vector<uint8_t> originalFrame = indexedFrame;

    const VoodkaEnhancedRendererOptions options{
        VK_ENHANCED_RENDERER_TILED, 2, 1, VK_ENHANCED_FILTER_BILINEAR, 1,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaRenderIndexedCompatibilityProfileV1 p1CompatibilityProfile{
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
    const VoodkaRenderIndexedCompatibilityProfileV1 p7CompatibilityProfile{
        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE,
        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1,
        VK_RENDER_SCENE_P7,
        VK_RENDER_BACKEND_CAP_EXACT |
            VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION,
        VK_RENDER_OUTPUT_CAP_INDEXED | VK_RENDER_OUTPUT_CAP_RGBA8_SRGB,
        VK_RENDER_PIXEL_FORMAT_INDEX8,
        VK_RENDER_PALETTE_FORMAT_DAC_RGB6,
        VK_RENDER_INDEXED_EFFECT_PHASE_IMAGE_MIX |
            VK_RENDER_INDEXED_EFFECT_WATER_SIMULATION |
            VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
        0};
    if (!check(vk_enhanced_configure(&options) != 0,
               "legacy frame adapter setup", "could not select tiled renderer") ||
        !check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0,
               "legacy frame adapter setup", "could not select RGBA output"))
        return false;

    if (!check(vk_enhanced_prepare_present_frame(
                   indexedFrame.data(), kPitch, g_palette.data()) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "legacy frame adapter", "legacy frame did not enter compatibility route"))
        return false;
    VoodkaEnhancedRgbaFrameV1 rgba{};
    if (!check(vk_enhanced_take_rgba_frame(&rgba) != 0 &&
                   rgba.width == kWidth && rgba.height == kHeight &&
                   rgba.row_stride == kWidth * 4u &&
                   rgba.byte_length ==
                       static_cast<uint64_t>(kWidth) * kHeight * 4u,
               "legacy frame adapter", "RGBA frame contract was not produced"))
        return false;

    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x) {
            const uint8_t index = originalFrame[static_cast<size_t>(y) * kPitch + x];
            const size_t out = (static_cast<size_t>(y) * kWidth + x) * 4u;
            for (uint32_t channel = 0; channel < 3; ++channel) {
                const uint32_t raw = std::min<uint32_t>(
                    g_palette[static_cast<size_t>(index) * 3u + channel], 63u);
                const uint8_t expected = static_cast<uint8_t>(
                    (raw * 255u + 31u) / 63u);
                if (rgba.pixels[out + channel] != expected)
                    return check(false, "legacy frame adapter",
                                 "palette expansion changed a source pixel");
            }
            if (rgba.pixels[out + 3u] != 255)
                return check(false, "legacy frame adapter",
                             "RGBA alpha was not opaque");
        }
        const size_t padding = static_cast<size_t>(y) * kPitch + kWidth;
        if (!std::all_of(indexedFrame.begin() + padding,
                         indexedFrame.begin() + padding + (kPitch - kWidth),
                         [guard](uint8_t value) { return value == guard; }))
            return check(false, "legacy frame adapter",
                         "adapter wrote past the indexed row width");
    }
    if (!check(indexedFrame == originalFrame,
               "legacy frame adapter", "adapter modified the legacy source frame"))
        return false;

    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
               "indexed effect adapter benchmark",
               "could not select indexed output for boundary timing"))
        return false;
    constexpr size_t kBoundaryBatches = 50;
    constexpr uint32_t kCallsPerBatch = 10000;
    std::array<uint64_t, kBoundaryBatches> legacySamples{};
    std::array<uint64_t, kBoundaryBatches> profileSamples{};
    for (size_t i = 0; i < kBoundaryBatches; ++i) {
        auto start = std::chrono::steady_clock::now();
        for (uint32_t call = 0; call < kCallsPerBatch; ++call) {
            if (vk_enhanced_prepare_present_frame(
                    indexedFrame.data(), kPitch, g_palette.data()) !=
                VK_ENHANCED_PRESENTATION_COMPATIBILITY)
                return check(false, "legacy frame adapter benchmark",
                             "repeated legacy frame handoff failed");
        }
        auto finish = std::chrono::steady_clock::now();
        legacySamples[i] = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                finish - start).count()) / kCallsPerBatch;

        start = std::chrono::steady_clock::now();
        for (uint32_t call = 0; call < kCallsPerBatch; ++call) {
            if (vk_enhanced_prepare_present_frame_v1(
                    indexedFrame.data(), kPitch, g_palette.data(),
                    &p1CompatibilityProfile) !=
                VK_ENHANCED_PRESENTATION_COMPATIBILITY)
                return check(false, "indexed effect adapter benchmark",
                             "repeated profile frame handoff failed");
        }
        finish = std::chrono::steady_clock::now();
        profileSamples[i] = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                finish - start).count()) / kCallsPerBatch;
    }
    std::sort(legacySamples.begin(), legacySamples.end());
    std::sort(profileSamples.begin(), profileSamples.end());
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0,
               "indexed effect adapter benchmark",
               "could not restore RGBA output after boundary timing"))
        return false;
    std::printf("[enhanced_renderer] indexed output handoff p50/p95 legacy=%llu/%llu ns profile=%llu/%llu ns\n",
                static_cast<unsigned long long>(legacySamples[24]),
                static_cast<unsigned long long>(legacySamples[47]),
                static_cast<unsigned long long>(profileSamples[24]),
                static_cast<unsigned long long>(profileSamples[47]));

    Surface geometrySurface(7);
    if (!check(vk_enhanced_begin_frame(&geometrySurface.frame,
                                       geometrySurface.worker.get()) != 0,
               "enhanced geometry route", "could not begin synthetic frame"))
        return false;
    vk_enhanced_end_frame(&geometrySurface.frame, geometrySurface.worker.get());
    if (!check(vk_enhanced_prepare_present_frame(
                   geometrySurface.pixels, kPitch, g_palette.data()) ==
                   VK_ENHANCED_PRESENTATION_GEOMETRY,
               "enhanced geometry route", "completed geometry frame was misrouted") ||
        !check(vk_enhanced_take_rgba_frame(&rgba) != 0,
               "enhanced geometry route", "completed RGBA geometry frame was lost"))
        return false;

    if (!check(vk_enhanced_begin_frame(&geometrySurface.frame,
                                       geometrySurface.worker.get()) != 0,
               "indexed effect compatibility route",
               "could not stage a pending geometry frame"))
        return false;
    vk_enhanced_end_frame(&geometrySurface.frame, geometrySurface.worker.get());
    if (!check(vk_enhanced_prepare_present_frame_v1(
                   indexedFrame.data(), kPitch, g_palette.data(),
                   &p1CompatibilityProfile) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "indexed effect compatibility route",
               "P1 indexed effects were routed through pending geometry") ||
        !check(vk_enhanced_take_rgba_frame(&rgba) != 0,
               "indexed effect compatibility route",
               "compatibility RGBA output was not produced"))
        return false;
    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x) {
            const uint8_t index = originalFrame[
                static_cast<size_t>(y) * kPitch + x];
            const size_t output =
                (static_cast<size_t>(y) * kWidth + x) * 4u;
            for (uint32_t channel = 0; channel < 3; ++channel) {
                const uint32_t raw = std::min<uint32_t>(
                    g_palette[static_cast<size_t>(index) * 3u + channel], 63u);
                const uint8_t expected = static_cast<uint8_t>(
                    (raw * 255u + 31u) / 63u);
                if (rgba.pixels[output + channel] != expected)
                    return check(false, "indexed effect compatibility route",
                                 "scene profile changed indexed palette expansion");
            }
            if (rgba.pixels[output + 3u] != 255)
                return check(false, "indexed effect compatibility route",
                             "scene profile changed opaque output alpha");
        }
    }

    VoodkaRenderIndexedCompatibilityProfileV1 invalidProfile =
        p1CompatibilityProfile;
    invalidProfile.reserved = 1;
    if (!check(vk_enhanced_prepare_present_frame_v1(
                   indexedFrame.data(), kPitch, g_palette.data(),
                   &invalidProfile) == VK_ENHANCED_PRESENTATION_FALLBACK,
               "indexed effect compatibility validation",
               "reserved profile bits were accepted"))
        return false;

    if (!check(vk_enhanced_prepare_present_frame_v1(
                   indexedFrame.data(), kPitch, g_palette.data(),
                   &p7CompatibilityProfile) ==
                   VK_ENHANCED_PRESENTATION_COMPATIBILITY,
               "P7 ripple compatibility route",
               "water simulation profile did not retain indexed output") ||
        !check(vk_enhanced_take_rgba_frame(&rgba) != 0,
               "P7 ripple compatibility route",
               "water simulation profile did not produce compatibility output"))
        return false;

    invalidProfile = p7CompatibilityProfile;
    invalidProfile.backend_capabilities |=
        VK_RENDER_BACKEND_CAP_ENHANCED_GEOMETRY;
    if (!check(vk_enhanced_prepare_present_frame_v1(
                   indexedFrame.data(), kPitch, g_palette.data(),
                   &invalidProfile) == VK_ENHANCED_PRESENTATION_FALLBACK,
               "indexed effect parallelism gate",
               "effect compatibility profile entered the geometry backend"))
        return false;

    const VoodkaEnhancedRendererOptions exactOptions{
        VK_ENHANCED_RENDERER_EXACT, 1, 1, VK_ENHANCED_FILTER_BILINEAR, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!check(vk_enhanced_configure(&exactOptions) != 0,
               "legacy renderer selection", "could not select exact renderer") ||
        !check(vk_enhanced_prepare_present_frame(
                   indexedFrame.data(), kPitch, g_palette.data()) ==
                   VK_ENHANCED_PRESENTATION_UNAVAILABLE,
               "legacy renderer selection", "exact mode entered enhanced output"))
        return false;

    return check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0,
                 "legacy renderer selection", "could not restore indexed output");
}

uint32_t packProjectedUv(uint16_t u, uint16_t v) {
    return static_cast<uint32_t>(u) |
           (static_cast<uint32_t>(v) << 16);
}

bool renderProjectedFixture(uint32_t sceneId, uint32_t materialIndex,
                            const VoodkaRenderMaterial& material,
                            uint32_t attr0, uint32_t attr1,
                            uint8_t expectedIndex, const char* name) {
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               name, "renderer configuration failed"))
        return false;

    Surface surface(5);
    if (!check(vk_enhanced_begin_projected_scene_frame_v1(
                   &surface.frame, surface.worker.get(), sceneId) != 0,
               name, "projected scene frame was rejected"))
        return false;

    VoodkaRenderTriangle triangle{};
    triangle.xy[0] = 40; triangle.xy[1] = 40;
    triangle.xy[2] = 140; triangle.xy[3] = 40;
    triangle.xy[4] = 80; triangle.xy[5] = 120;
    std::fill(std::begin(triangle.attr0), std::end(triangle.attr0), attr0);
    std::fill(std::begin(triangle.attr1), std::end(triangle.attr1), attr1);
    triangle.material_index = materialIndex;
    triangle.flags = 1;
    vk_enhanced_submit_projected_triangle_v1(
        surface.worker.get(), &triangle, &material);
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());

    VoodkaEnhancedDepthStatsV1 depthStats{};
    if (!check(vk_enhanced_get_last_depth_stats_v1(&depthStats) &&
                   depthStats.zbuffer_configured == 1 &&
                   depthStats.status ==
                       VK_ENHANCED_DEPTH_STATUS_CONFIGURED_UNUSED &&
                   depthStats.prepared_depth_test_primitives == 0 &&
                   depthStats.effective_depth_test_primitives == 0,
               name,
               "global depth configuration hid the projected scene's disabled depth policy"))
        return false;

    return check(surface.at(80, 70) == expectedIndex &&
                     surface.at(10, 10) == 5 && surface.guardsIntact(),
                 name,
                 "projected textured coverage, indexed result, or target bounds differ");
}

bool testProjectedSceneAdapters() {
    RendererStatsScope statsScope;
    const auto* p1 = vk_render_get_enhanced_projected_scene_profile_v1(
        VK_RENDER_SCENE_P1);
    const auto* p3 = vk_render_get_enhanced_projected_scene_profile_v1(
        VK_RENDER_SCENE_P3);
    const auto* p4 = vk_render_get_enhanced_projected_scene_profile_v1(
        VK_RENDER_SCENE_P4);
    const auto* p8 = vk_render_get_enhanced_projected_scene_profile_v1(
        VK_RENDER_SCENE_P8);
    if (!check(p1 && p3 && p4 && p8,
               "projected scene profiles", "a 3D scene profile is missing") ||
        !check(!vk_render_get_enhanced_projected_scene_profile_v1(
                   VK_RENDER_SCENE_P2) &&
                   !vk_render_get_enhanced_projected_scene_profile_v1(
                       VK_RENDER_SCENE_P5) &&
                   !vk_render_get_enhanced_projected_scene_profile_v1(
                       VK_RENDER_SCENE_P6) &&
                   !vk_render_get_enhanced_projected_scene_profile_v1(
                       VK_RENDER_SCENE_P7),
               "projected scene profiles",
               "world or indexed-effect scene claimed a projected adapter") ||
        !check(p3->materials[0].uv0_source ==
                   VK_ENHANCED_PROJECTED_UV_ATTR1 &&
                   p3->materials[0].uv1_source ==
                   VK_ENHANCED_PROJECTED_UV_ATTR0 &&
                   p3->materials[0].material_operation ==
                   VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD &&
                   p3->materials[0].filter ==
                   VK_ENHANCED_PROJECTED_FILTER_NEAREST,
               "P3 dual-map profile",
               "P3 map ordering or byte-index arithmetic changed") ||
        !check(p4->material_count == 4 && p8->material_count == 2 &&
                   p1->exact_fallback && p3->exact_fallback &&
                   p4->exact_fallback && p8->exact_fallback,
               "projected scene profiles",
               "material coverage or exact replay callback is incomplete"))
        return false;

    const uint32_t uv = packProjectedUv(32u * 256u, 40u * 256u);
    std::vector<uint8_t> p1Texture(256u * 200u, 31);
    VoodkaRenderMaterial p1Material{};
    p1Material.texture0 = p1Texture.data();
    if (!renderProjectedFixture(VK_RENDER_SCENE_P1, 0, p1Material, uv, 0,
                                31, "P1 projected raster"))
        return false;

    std::vector<uint8_t> p3Map(256u * 152u, 3);
    std::vector<uint8_t> p3LightMap(256u * 200u, 7);
    // The exact face swaps its packed lanes and then addresses row-major as
    // V * 256 + U. Keep this asymmetric sample away from the transposed texel
    // so the fixture catches accidental U/V swapping.
    p3Map[40u * 256u + 32u] = 250;
    p3LightMap[40u * 256u + 32u] = 20;
    VoodkaRenderMaterial p3Material{};
    p3Material.texture0 = p3Map.data();
    p3Material.texture1 = p3LightMap.data();
    if (!renderProjectedFixture(VK_RENDER_SCENE_P3, 0, p3Material, uv, uv,
                                14, "P3 dual-map projected raster"))
        return false;

    std::vector<uint8_t> p4Texture(256u * 172u, 5);
    VoodkaRenderMaterial p4Material{};
    p4Material.texture0 = p4Texture.data();
    p4Material.color_offset = 13;
    if (!renderProjectedFixture(VK_RENDER_SCENE_P4, 0, p4Material, uv, 0,
                                18, "P4 indexed material projected raster"))
        return false;

    std::vector<uint8_t> p8Texture(256u * 172u, 250);
    VoodkaRenderMaterial p8Material{};
    p8Material.texture0 = p8Texture.data();
    p8Material.color_offset = 20;
    if (!renderProjectedFixture(VK_RENDER_SCENE_P8, 0, p8Material, uv, 0,
                                14, "P8 indexed material projected raster"))
        return false;

    const uint32_t sceneIds[] = {
        VK_RENDER_SCENE_P1, VK_RENDER_SCENE_P3,
        VK_RENDER_SCENE_P4, VK_RENDER_SCENE_P8};
    const VoodkaEnhancedProjectedSceneProfileV1* profiles[] = {p1, p3, p4, p8};
    VoodkaRenderTriangle invalidMaterialTriangle{};
    invalidMaterialTriangle.flags = 1;
    VoodkaRenderMaterial invalidMaterial{};
    for (size_t i = 0; i < std::size(sceneIds); ++i) {
        const VoodkaEnhancedRendererOptions config{
            VK_ENHANCED_RENDERER_TILED, 1, 0, VK_ENHANCED_FILTER_NEAREST, 1,
            VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
        if (!check(vk_enhanced_configure(&config) != 0,
                   "projected exact fallback", "renderer configuration failed"))
            return false;
        Surface surface(5);
        if (!check(vk_enhanced_begin_projected_scene_frame_v1(
                       &surface.frame, surface.worker.get(), sceneIds[i]) != 0,
                   "projected exact fallback", "projected frame was rejected"))
            return false;
        invalidMaterialTriangle.material_index = profiles[i]->material_count;
        const int before = g_projectedFallbackCalls[i];
        vk_enhanced_submit_projected_triangle_v1(
            surface.worker.get(), &invalidMaterialTriangle, &invalidMaterial);
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());
        if (!check(g_projectedFallbackCalls[i] == before + 1,
                   "projected exact fallback",
                   "invalid material did not replay through its scene callback"))
            return false;
    }

    // An arithmetic failure during preparation must replay the whole ordered
    // command list before any partially prepared enhanced image is committed.
    const VoodkaEnhancedRendererOptions overflowOptions{
        VK_ENHANCED_RENDERER_TILED, 4, 0, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!check(vk_enhanced_configure(&overflowOptions) != 0,
               "projected numeric fallback", "scale-4 setup failed"))
        return false;
    Surface overflowSurface(5);
    if (!check(vk_enhanced_begin_projected_scene_frame_v1(
                   &overflowSurface.frame, overflowSurface.worker.get(),
                   VK_RENDER_SCENE_P1) != 0,
               "projected numeric fallback", "P1 frame setup failed"))
        return false;
    VoodkaRenderMaterial overflowMaterial{};
    overflowMaterial.texture0 = p1Texture.data();
    VoodkaRenderTriangle validTriangle{};
    validTriangle.xy[0] = 40; validTriangle.xy[1] = 40;
    validTriangle.xy[2] = 140; validTriangle.xy[3] = 40;
    validTriangle.xy[4] = 80; validTriangle.xy[5] = 120;
    validTriangle.material_index = 0;
    validTriangle.flags = 1;
    VoodkaRenderTriangle overflowingTriangle = validTriangle;
    overflowingTriangle.xy[0] = std::numeric_limits<int32_t>::max();
    const int projectedFallbacksBefore = g_projectedFallbackCalls[0];
    g_exactFallbackCalls = 0;
    g_exactFallbackTarget = {
        overflowSurface.pixels, kWidth, kHeight, kPitch};
    vk_enhanced_submit_projected_triangle_v1(
        overflowSurface.worker.get(), &validTriangle, &overflowMaterial);
    vk_enhanced_submit_projected_triangle_v1(
        overflowSurface.worker.get(), &overflowingTriangle, &overflowMaterial);
    vk_enhanced_end_frame(&overflowSurface.frame,
                          overflowSurface.worker.get());
    g_exactFallbackTarget = {};
    VoodkaEnhancedRendererStats overflowStats{};
    const bool overflowStatsRead = vk_enhanced_get_last_stats(&overflowStats) != 0;
    const bool wholeFrameReplayed =
        g_projectedFallbackCalls[0] == projectedFallbacksBefore + 2 &&
        g_exactFallbackCalls == 2 && overflowSurface.at(0, 0) == 11 &&
        overflowSurface.at(1, 0) == 48 && overflowSurface.guardsIntact();
    g_exactFallbackCalls = 0;
    if (!check(overflowStatsRead && overflowStats.fallback == 1 &&
                   wholeFrameReplayed,
               "projected numeric fallback",
               "overflow committed partial enhanced output or skipped exact replay"))
        return false;

    g_exactFallbackCalls = 0;
    std::puts("[enhanced_renderer] P1/P3/P4/P8 projected meshes share tiled rasterization; P3 dual-map sums and scene-specific exact replay passed");
    return true;
}

// END unchanged scene-adapter test bodies
} // namespace

bool runSceneAdapterSelfTests() {
    return testRenderResourceAdapters() &&
           testSceneFrameContract() &&
           testAllScenePresentationAdapter() &&
           testProjectedSceneAdapters();
}

} // namespace voodka::test::enhanced_renderer
