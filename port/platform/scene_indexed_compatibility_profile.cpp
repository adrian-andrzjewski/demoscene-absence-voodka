// Immutable compatibility metadata for scenes that finish their exact
// rendering into the legacy indexed framebuffer. These profiles identify the
// source-owned effect families at the output boundary; they do not schedule
// effects or create geometry commands.
#include "../demo/voodka/render/demo_render_contract.h"
#include "../demo/voodka/render/demo_scene_ids.h"

namespace {

constexpr uint32_t kCompatibilityBackends =
    VK_RENDER_BACKEND_CAP_EXACT |
    VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION;
constexpr uint32_t kCompatibilityOutputs =
    VK_RENDER_OUTPUT_CAP_INDEXED | VK_RENDER_OUTPUT_CAP_RGBA8_SRGB;

constexpr VoodkaRenderIndexedCompatibilityProfileV1 kProfiles[] = {
    {VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE,
     VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1,
     VK_RENDER_SCENE_P1,
     kCompatibilityBackends,
     kCompatibilityOutputs,
     VK_RENDER_PIXEL_FORMAT_INDEX8,
     VK_RENDER_PALETTE_FORMAT_DAC_RGB6,
     VK_RENDER_INDEXED_EFFECT_MASK_FADE |
         VK_RENDER_INDEXED_EFFECT_LOGO_OVERLAY |
         VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
     0},
    {VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE,
     VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1,
     VK_RENDER_SCENE_P3,
     kCompatibilityBackends,
     kCompatibilityOutputs,
     VK_RENDER_PIXEL_FORMAT_INDEX8,
     VK_RENDER_PALETTE_FORMAT_DAC_RGB6,
     VK_RENDER_INDEXED_EFFECT_TUNNEL_LOOKUP |
         VK_RENDER_INDEXED_EFFECT_CUSTOM_DUAL_TEXTURE_RASTER |
         VK_RENDER_INDEXED_EFFECT_SUN_SPRITE |
         VK_RENDER_INDEXED_EFFECT_SCREEN_ROLL |
         VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
     0},
    {VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE,
     VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1,
     VK_RENDER_SCENE_P6,
     // P6 is a direct indexed bump-map kernel: geometry, winding, UVs, depth,
     // and texture wrapping do not enter this adapter contract.
     kCompatibilityBackends,
     kCompatibilityOutputs,
     VK_RENDER_PIXEL_FORMAT_INDEX8,
     VK_RENDER_PALETTE_FORMAT_DAC_RGB6,
     VK_RENDER_INDEXED_EFFECT_BUMP_MAP |
         VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
     0},
    {VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE,
     VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1,
     VK_RENDER_SCENE_P7,
     // P7 is an ordered indexed phase mixer and water simulation. It has no
     // triangle coordinates or interpolation policy; source-owned page and
     // palette ordering remain outside geometry processing.
     kCompatibilityBackends,
     kCompatibilityOutputs,
     VK_RENDER_PIXEL_FORMAT_INDEX8,
     VK_RENDER_PALETTE_FORMAT_DAC_RGB6,
     VK_RENDER_INDEXED_EFFECT_PHASE_IMAGE_MIX |
         VK_RENDER_INDEXED_EFFECT_WATER_SIMULATION |
         VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
     0},
};

}  // namespace

extern "C" const VoodkaRenderIndexedCompatibilityProfileV1*
vk_render_get_indexed_compatibility_profile_v1(uint32_t scene_id) {
    switch (scene_id) {
        case VK_RENDER_SCENE_P1:
            return &kProfiles[0];
        case VK_RENDER_SCENE_P3:
            return &kProfiles[1];
        case VK_RENDER_SCENE_P6:
            return &kProfiles[2];
        case VK_RENDER_SCENE_P7:
            return &kProfiles[3];
        default:
            return nullptr;
    }
}
