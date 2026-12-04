// Scene-owned mesh material and exact-replay contracts. The integer projected
// adapter retains legacy painter behavior, while camera-space submissions use
// the frame's depth adapter and shared positive-view-depth clip/project path.
// These immutable profiles describe texture layout, UV lanes, palette
// operations, and the exact scene replay callback.
#include "enhanced_renderer.h"

extern "C" {
void vk_p1_draw_triangle(VoodkaRenderWorkerContext*,
                         const VoodkaRenderTriangle*,
                         const VoodkaRenderMaterial*);
void vk_p3_draw_triangle(VoodkaRenderWorkerContext*,
                         const VoodkaRenderTriangle*,
                         const VoodkaRenderMaterial*);
void vk_p4_draw_triangle(VoodkaRenderWorkerContext*,
                         const VoodkaRenderTriangle*,
                         const VoodkaRenderMaterial*);
void vk_p8_draw_triangle(VoodkaRenderWorkerContext*,
                         const VoodkaRenderTriangle*,
                         const VoodkaRenderMaterial*);
}

namespace {

using MaterialProfile = VoodkaEnhancedProjectedMaterialProfileV1;
using SceneProfile = VoodkaEnhancedProjectedSceneProfileV1;

constexpr MaterialProfile materialProfile(
    uint32_t texture0Width, uint32_t texture0Height,
    uint32_t texture1Width, uint32_t texture1Height,
    uint32_t uv0Source, uint32_t uv1Source, uint32_t operation,
    uint32_t filter) {
    return {
        sizeof(MaterialProfile),
        VK_ENHANCED_PROJECTED_MATERIAL_PROFILE_VERSION_1,
        texture0Width, texture0Height, texture0Width,
        texture1Width, texture1Height, texture1Width,
        uv0Source, uv1Source, operation, filter,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT, {0, 0},
    };
}

const MaterialProfile kP1Materials[] = {
    // P1's integer projected adapter submits screen pixels and unsigned 8.8
    // UVs from attr0 after its legacy transform, visibility, and ordering.
    // That adapter stays viewport-clipped and painter-ordered. The camera
    // adapter uses the shared six-plane clipper and per-pixel depth path.
    // Repeat wrapping and nearest sampling preserve the mapper's indexed
    // texel-selection contract. Same-input P1 comparisons also show lower
    // legacy-frame RGB error than inherited bilinear filtering.
    materialProfile(256, 200, 0, 0,
                    VK_ENHANCED_PROJECTED_UV_ATTR0,
                    VK_ENHANCED_PROJECTED_UV_ATTR0,
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEXED,
                    VK_ENHANCED_PROJECTED_FILTER_NEAREST),
};

const MaterialProfile kP3Materials[] = {
    // P3's exact face samples attr1 from texture0 (map) and attr0 from
    // texture1 (lgmap). The exact rasterizer swaps each packed 8.8 U/V word
    // before forming the row-major address V * 256 + U, so the enhanced
    // sampler consumes the submitted U/V lanes without transposing them. The
    // byte indices are added modulo 256 before palette lookup.
    // P3's integer projected adapter retains its scene-owned transform,
    // visibility, and stable painter order; it has no camera-space clipping or
    // depth. Its camera adapter uses the shared depth path. Both maps repeat
    // and use nearest sampling because filtering either lane changes indexed
    // byte addition.
    materialProfile(256, 152, 256, 200,
                    VK_ENHANCED_PROJECTED_UV_ATTR1,
                    VK_ENHANCED_PROJECTED_UV_ATTR0,
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD,
                    VK_ENHANCED_PROJECTED_FILTER_NEAREST),
};

const MaterialProfile kP4Materials[] = {
    // P4's integer projected adapter preserves scene-owned transform,
    // visibility, and depth sort, then clips only to viewport bounds. Its
    // camera adapter uses shared view depth and six-plane clipping. Both
    // preserve repeat wrapping and the face palette offset.
    materialProfile(256, 172, 0, 0, 0, 0,
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEX_OFFSET,
                    VK_ENHANCED_PROJECTED_FILTER_INHERIT),
    materialProfile(256, 200, 0, 0, 0, 0,
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEX_OFFSET,
                    VK_ENHANCED_PROJECTED_FILTER_INHERIT),
    materialProfile(256, 200, 0, 0, 0, 0,
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEX_OFFSET,
                    VK_ENHANCED_PROJECTED_FILTER_INHERIT),
    materialProfile(256, 200, 0, 0, 0, 0,
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEX_OFFSET,
                    VK_ENHANCED_PROJECTED_FILTER_INHERIT),
};

const MaterialProfile kP8Materials[] = {
    // P8's integer projected adapter preserves scene order and viewport-only
    // clipping; its camera adapter uses shared view depth and six-plane
    // clipping. The two source textures retain distinct dimensions and each
    // face selects the palette offset. UVs repeat.
    materialProfile(256, 172, 0, 0, 0, 0,
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEX_OFFSET,
                    VK_ENHANCED_PROJECTED_FILTER_INHERIT),
    materialProfile(256, 200, 0, 0, 0, 0,
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEX_OFFSET,
                    VK_ENHANCED_PROJECTED_FILTER_INHERIT),
};

const SceneProfile kP1Profile{
    sizeof(SceneProfile), VK_ENHANCED_PROJECTED_SCENE_PROFILE_VERSION_1,
    VK_RENDER_SCENE_P1, 1, 0, 0, kP1Materials, vk_p1_draw_triangle};
const SceneProfile kP3Profile{
    sizeof(SceneProfile), VK_ENHANCED_PROJECTED_SCENE_PROFILE_VERSION_1,
    VK_RENDER_SCENE_P3, 1, 0, 0, kP3Materials, vk_p3_draw_triangle};
const SceneProfile kP4Profile{
    sizeof(SceneProfile), VK_ENHANCED_PROJECTED_SCENE_PROFILE_VERSION_1,
    VK_RENDER_SCENE_P4, 4, 0, 0, kP4Materials, vk_p4_draw_triangle};
const SceneProfile kP8Profile{
    sizeof(SceneProfile), VK_ENHANCED_PROJECTED_SCENE_PROFILE_VERSION_1,
    VK_RENDER_SCENE_P8, 2, 0, 0, kP8Materials, vk_p8_draw_triangle};

}  // namespace

extern "C" const VoodkaEnhancedProjectedSceneProfileV1*
vk_render_get_enhanced_projected_scene_profile_v1(uint32_t scene_id) {
    switch (scene_id) {
        case VK_RENDER_SCENE_P1: return &kP1Profile;
        case VK_RENDER_SCENE_P3: return &kP3Profile;
        case VK_RENDER_SCENE_P4: return &kP4Profile;
        case VK_RENDER_SCENE_P8: return &kP8Profile;
        default: return nullptr;
    }
}
