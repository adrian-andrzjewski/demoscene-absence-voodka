// Scene-owned projected mesh material contracts. Geometry is already
// transformed and culled by each source scene; these immutable profiles only
// describe texture layout, UV lanes, palette operations, and exact replay.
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
    // P1 submits integer screen pixels and unsigned 8.8 UVs from attr0 after
    // its own transform, visibility, and ordering. Both windings are accepted
    // and canonicalized by enhanced setup; clipping is viewport-bounds only,
    // depth is disabled, and repeat wrapping preserves the mapper's address
    // contract. Tile command order is the painter-order tie rule.
    materialProfile(256, 200, 0, 0,
                    VK_ENHANCED_PROJECTED_UV_ATTR0,
                    VK_ENHANCED_PROJECTED_UV_ATTR0,
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEXED,
                    VK_ENHANCED_PROJECTED_FILTER_INHERIT),
};

const MaterialProfile kP3Materials[] = {
    // P3's exact face samples attr1 from texture0 (map) and attr0 from
    // texture1 (lgmap), adding their raw palette indices modulo 256.
    // P3 also owns camera transform, visibility, and stable painter order
    // before submitting integer screen pixels. There is no camera-space clip
    // stage on this adapter; setup bounds coverage to the viewport. It accepts
    // either winding, disables depth, repeats both maps, and uses nearest
    // sampling because filtering either lane changes byte-index addition.
    materialProfile(256, 152, 256, 200,
                    VK_ENHANCED_PROJECTED_UV_ATTR1,
                    VK_ENHANCED_PROJECTED_UV_ATTR0,
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD,
                    VK_ENHANCED_PROJECTED_FILTER_NEAREST),
};

const MaterialProfile kP4Materials[] = {
    // P4 supplies already projected integer screen pixels and attr0's
    // unsigned 8.8 UVs after scene-owned transform, visibility, and depth sort.
    // The enhanced adapter canonicalizes either winding, clips to viewport
    // bounds, preserves painter order with depth disabled, repeats, and adds
    // the face palette offset through the material contract.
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
    // P8 has the same projected-coordinate and painter-order contract as P4;
    // its two source textures retain their distinct dimensions and each face
    // selects the palette offset. Winding is canonicalized, depth is disabled,
    // UVs repeat, and viewport clipping occurs during triangle setup.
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
