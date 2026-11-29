#include "enhanced_scene_frame_contract.h"

#include "render_resource_adapter.h"

#include <cstdint>

namespace voodka::enhanced::scene_frame {

void build(ContractStorage& contract,
           const VoodkaRenderFrameContext& frameContext,
           uint32_t sceneId, uint32_t modPos, uint32_t retraceDelta,
           const uint64_t* textureBases, uint32_t textureCount,
           const VoodkaVrWorldProfileV1& worldProfile,
           uint64_t targetAddress, uint64_t targetBytes, uint64_t frameId,
           const uint8_t* paletteRgb6, size_t paletteByteLength,
           uint64_t paletteEpoch, uint32_t outputMode) {
    contract = {};

    contract.target.struct_size = sizeof(contract.target);
    contract.target.version = VK_RENDER_TARGET_VIEW_VERSION_1;
    contract.target.pixels = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(targetAddress));
    contract.target.byte_length = targetBytes;
    contract.target.width = frameContext.width;
    contract.target.height = frameContext.height;
    contract.target.row_stride_bytes = frameContext.pitch;
    contract.target.format = VK_RENDER_PIXEL_FORMAT_INDEX8;
    contract.target.flags = VK_RENDER_TARGET_FLAG_WRITABLE;

    contract.palette.struct_size = sizeof(contract.palette);
    contract.palette.version = VK_RENDER_PALETTE_VIEW_VERSION_1;
    contract.palette.entries = paletteRgb6;
    contract.palette.byte_length = paletteByteLength;
    contract.palette.content_identity = paletteEpoch;
    contract.palette.entry_count = 256;
    contract.palette.format = VK_RENDER_PALETTE_FORMAT_DAC_RGB6;

    contract.profile.struct_size = sizeof(contract.profile);
    contract.profile.version = VK_RENDER_SCENE_PROFILE_VERSION_1;
    contract.profile.scene_id = sceneId;
    contract.profile.profile_id = 1;
    contract.profile.backend_capabilities =
        VK_RENDER_BACKEND_CAP_EXACT |
        VK_RENDER_BACKEND_CAP_ENHANCED_GEOMETRY;
    contract.profile.output_capabilities =
        VK_RENDER_OUTPUT_CAP_INDEXED |
        VK_RENDER_OUTPUT_CAP_ORDERED_DITHER |
        VK_RENDER_OUTPUT_CAP_RGBA8_SRGB;
    contract.profile.sort_depth_shift = worldProfile.sort_depth_shift;
    contract.profile.sort_direction = worldProfile.sort_direction;
    contract.profile.clip_right = VK_RENDER_WIDTH;
    contract.profile.clip_bottom = VK_RENDER_HEIGHT;

    for (uint32_t i = 0; i < textureCount; ++i) {
        const uint8_t* pixels = reinterpret_cast<const uint8_t*>(
            static_cast<uintptr_t>(textureBases[i]));
        VoodkaRenderTextureViewV1& texture = contract.textures[i];
        bool resourceViewReady = false;
        if (pixels) {
            resourceViewReady = voodka::render::makeLegacyIndexedTextureViewV1(
                pixels, 256u * 256u, 256u, 256u, 256u, 0, paletteEpoch,
                &texture);
        } else {
            texture.struct_size = sizeof(texture);
            texture.version = VK_RENDER_TEXTURE_VIEW_VERSION_1;
            texture.format = VK_RENDER_PIXEL_FORMAT_INDEX8;
            texture.flags = VK_RENDER_VIEW_FLAG_PALETTE_DEPENDENT;
            texture.palette_epoch = paletteEpoch;
        }

        VoodkaRenderMaterialViewV1& material = contract.materials[i];
        material.struct_size = sizeof(material);
        material.version = VK_RENDER_MATERIAL_VIEW_VERSION_1;
        material.texture0 = &texture;
        material.palette = &contract.palette;
        material.shading_operation = VK_RENDER_MATERIAL_OP_SCENE_LEGACY;
        material.sampler_filter = VK_RENDER_SAMPLER_FILTER_INHERIT;
        material.wrap_u = VK_RENDER_WRAP_REPEAT;
        material.wrap_v = VK_RENDER_WRAP_REPEAT;
        const bool textureViewReady = resourceViewReady &&
            voodka::render::toEnhancedTextureViewV1(
                &texture, &contract.enhancedTextures[i]);
        const bool samplerReady = voodka::render::toEnhancedSamplerStateV1(
            material.sampler_filter, material.wrap_u, material.wrap_v,
            &contract.enhancedSamplers[i]);
        if (textureViewReady && samplerReady)
            contract.enhancedTextureMask |= 1u << i;
    }

    contract.frame.struct_size = sizeof(contract.frame);
    contract.frame.version = VK_RENDER_FRAME_DESC_VERSION_1;
    contract.frame.frame_id = frameId;
    contract.frame.palette_epoch = paletteEpoch;
    contract.frame.mod_pos = modPos;
    contract.frame.retrace_delta = retraceDelta;
    contract.frame.logical_width = VK_RENDER_WIDTH;
    contract.frame.logical_height = VK_RENDER_HEIGHT;
    contract.frame.logical_pitch_bytes = VK_RENDER_PITCH;
    contract.frame.backend = VK_RENDER_BACKEND_ENHANCED_GEOMETRY;
    contract.frame.output_mode = outputMode == VK_ENHANCED_OUTPUT_INDEXED
        ? VK_RENDER_OUTPUT_INDEXED
        : outputMode == VK_ENHANCED_OUTPUT_ORDERED_DITHER
            ? VK_RENDER_OUTPUT_ORDERED_DITHER
            : VK_RENDER_OUTPUT_RGBA8_SRGB;
    contract.frame.target = &contract.target;
    contract.frame.palette = &contract.palette;
    contract.frame.profile = &contract.profile;
    contract.frame.materials = contract.materials.data();
    contract.frame.material_count = textureCount;
}

} // namespace voodka::enhanced::scene_frame
