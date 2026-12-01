#include "enhanced_contract_validation.h"

#include "render_resource_adapter.h"

#include <algorithm>
#include <cmath>

namespace voodka {
namespace enhanced {
namespace contract {

bool hasValidImageStorage(const uint8_t* pixels, uint64_t byteLength,
                          uint32_t width, uint32_t height,
                          uint32_t rowStride, uint32_t format) {
    uint32_t renderFormat = 0;
    if (format == VK_ENHANCED_TEXEL_INDEX8)
        renderFormat = VK_RENDER_PIXEL_FORMAT_INDEX8;
    else if (format == VK_ENHANCED_TEXEL_RGB8)
        renderFormat = VK_RENDER_PIXEL_FORMAT_RGB8;
    return voodka::render::hasValidPixelStorageV1(
        pixels, byteLength, width, height, rowStride, renderFormat);
}

bool isValidTextureViewV1(const VoodkaEnhancedTextureViewV1& view) {
    if (view.struct_size < sizeof(VoodkaEnhancedTextureViewV1) ||
        view.version != VK_ENHANCED_TEXTURE_VIEW_VERSION_1 ||
        view.format != VK_ENHANCED_TEXEL_INDEX8 || view.reserved != 0 ||
        (view.transform_flags & ~VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET) != 0 ||
        (!(view.transform_flags & VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET) &&
         view.index_offset != 0) ||
        !hasValidImageStorage(view.pixels, view.byte_length, view.width,
                              view.height, view.row_stride, view.format))
        return false;
    if (view.mip_level_count > VK_ENHANCED_MAX_MIP_LEVELS ||
        ((view.mip_level_count == 0) != (view.mip_levels == nullptr)))
        return false;

    uint32_t expectedWidth = view.width;
    uint32_t expectedHeight = view.height;
    for (uint32_t i = 0; i < view.mip_level_count; ++i) {
        expectedWidth = std::max(1u, expectedWidth / 2);
        expectedHeight = std::max(1u, expectedHeight / 2);
        const VoodkaEnhancedMipLevelV1& level = view.mip_levels[i];
        if (level.width != expectedWidth || level.height != expectedHeight ||
            !hasValidImageStorage(level.pixels, level.byte_length,
                                  level.width, level.height,
                                  level.row_stride, level.format))
            return false;
    }
    return true;
}

bool isValidSamplerStateV1(const VoodkaEnhancedSamplerStateV1& sampler) {
    return sampler.struct_size >= sizeof(VoodkaEnhancedSamplerStateV1) &&
           sampler.version == VK_ENHANCED_SAMPLER_STATE_VERSION_1 &&
           sampler.filter <= VK_ENHANCED_SAMPLER_FILTER_EWA &&
           sampler.wrap_u <= VK_ENHANCED_WRAP_CLAMP &&
           sampler.wrap_v <= VK_ENHANCED_WRAP_CLAMP;
}

bool isValidSamplerStateV2(const VoodkaEnhancedSamplerStateV2& sampler) {
    return sampler.struct_size >= sizeof(VoodkaEnhancedSamplerStateV2) &&
           sampler.version == VK_ENHANCED_SAMPLER_STATE_VERSION_2 &&
           sampler.filter <= VK_ENHANCED_SAMPLER_FILTER_EWA &&
           sampler.wrap_u <= VK_ENHANCED_WRAP_CLAMP &&
           sampler.wrap_v <= VK_ENHANCED_WRAP_CLAMP &&
           sampler.material_hint <= VK_ENHANCED_MATERIAL_HINT_LOOKUP_LIGHTMAP;
}

bool isValidFrameQualityV1(const VoodkaEnhancedFrameQualityV1& quality) {
    return quality.struct_size >= sizeof(VoodkaEnhancedFrameQualityV1) &&
           quality.version == VK_ENHANCED_FRAME_QUALITY_VERSION_1;
}

VoodkaEnhancedSamplerStateV1 defaultSamplerState() {
    return {sizeof(VoodkaEnhancedSamplerStateV1),
            VK_ENHANCED_SAMPLER_STATE_VERSION_1,
            VK_ENHANCED_SAMPLER_FILTER_INHERIT,
            VK_ENHANCED_WRAP_REPEAT,
            VK_ENHANCED_WRAP_REPEAT};
}

bool isValidProjectedSceneProfileV1(
    const VoodkaEnhancedProjectedSceneProfileV1* profile,
    uint32_t sceneId) {
    if (!profile ||
        profile->struct_size < sizeof(VoodkaEnhancedProjectedSceneProfileV1) ||
        profile->version != VK_ENHANCED_PROJECTED_SCENE_PROFILE_VERSION_1 ||
        profile->scene_id != sceneId || profile->material_count == 0 ||
        profile->material_count > VK_ENHANCED_PROJECTED_MATERIAL_CAPACITY ||
        profile->flags != 0 || profile->reserved != 0 ||
        !profile->materials || !profile->exact_fallback)
        return false;

    for (uint32_t i = 0; i < profile->material_count; ++i) {
        const VoodkaEnhancedProjectedMaterialProfileV1& material =
            profile->materials[i];
        if (material.struct_size <
                sizeof(VoodkaEnhancedProjectedMaterialProfileV1) ||
            material.version !=
                VK_ENHANCED_PROJECTED_MATERIAL_PROFILE_VERSION_1 ||
            material.texture0_width == 0 || material.texture0_height == 0 ||
            material.texture0_row_stride < material.texture0_width ||
            material.uv0_source >
                VK_ENHANCED_PROJECTED_UV_ATTR1_TRANSPOSED ||
            material.uv1_source >
                VK_ENHANCED_PROJECTED_UV_ATTR1_TRANSPOSED ||
            material.material_operation >
                VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD ||
            material.filter > VK_ENHANCED_PROJECTED_FILTER_BILINEAR ||
            material.wrap_u > VK_ENHANCED_WRAP_CLAMP ||
            material.wrap_v > VK_ENHANCED_WRAP_CLAMP ||
            material.reserved[0] != 0 || material.reserved[1] != 0)
            return false;
        const bool hasSecondary = material.material_operation ==
            VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD;
        if (hasSecondary) {
            if (material.texture1_width == 0 ||
                material.texture1_height == 0 ||
                material.texture1_row_stride < material.texture1_width ||
                material.filter != VK_ENHANCED_PROJECTED_FILTER_NEAREST)
                return false;
        } else if (material.texture1_width != 0 ||
                   material.texture1_height != 0 ||
                   material.texture1_row_stride != 0) {
            return false;
        }
    }
    return true;
}

bool isValidCameraProjectionV1(
    const VoodkaEnhancedCameraProjectionV1* profile) {
    return profile &&
        profile->struct_size == sizeof(VoodkaEnhancedCameraProjectionV1) &&
        profile->version == VK_ENHANCED_CAMERA_PROJECTION_VERSION_1 &&
        (profile->scene_id == VK_RENDER_SCENE_P1 ||
         profile->scene_id == VK_RENDER_SCENE_P3 ||
         profile->scene_id == VK_RENDER_SCENE_P4 ||
         profile->scene_id == VK_RENDER_SCENE_P8) &&
        profile->flags == 0 &&
        std::isfinite(profile->focal_x) && profile->focal_x != 0.0 &&
        std::isfinite(profile->focal_y) && profile->focal_y != 0.0 &&
        std::isfinite(profile->center_x) &&
        profile->center_x >= 0.0 && profile->center_x <= VK_RENDER_WIDTH &&
        std::isfinite(profile->center_y) &&
        profile->center_y >= 0.0 && profile->center_y <= VK_RENDER_HEIGHT &&
        std::isfinite(profile->camera_depth_scale) &&
        profile->camera_depth_scale != 0.0 &&
        std::isfinite(profile->camera_depth_offset) &&
        std::isfinite(profile->near_depth) && profile->near_depth > 0.0 &&
        std::isfinite(profile->far_depth) &&
        profile->far_depth > profile->near_depth;
}

}  // namespace contract
}  // namespace enhanced
}  // namespace voodka
