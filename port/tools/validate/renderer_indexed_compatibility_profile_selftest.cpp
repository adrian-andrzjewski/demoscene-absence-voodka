// Verify that scene-owned indexed effects have a bounded output profile and
// remain associated with the scene pass contracts that describe their order.
#include "scene_pass_plan.h"
#include "../../demo/voodka/render/demo_render_contract.h"

#include <cstdint>
#include <cstdio>

namespace {

struct ExpectedProfile {
    uint32_t sceneId;
    uint32_t effectMask;
    uint32_t operations[5];
    uint32_t operationCount;
};

int fail(const char* reason, uint32_t sceneId = 0) {
    std::fprintf(stderr,
                 "renderer_contract.compatibility_profile: %s (scene=%u)\n",
                 reason, sceneId);
    return 1;
}

bool passPlanContains(uint32_t sceneId, uint32_t operation) {
    const VoodkaRenderPassPlanV1* plan =
        vk_render_get_scene_pass_plan_v1(sceneId);
    if (!plan || plan->struct_size != VK_RENDER_PASS_PLAN_V1_SIZE ||
        plan->version != VK_RENDER_PASS_PLAN_VERSION_1 ||
        plan->scene_id != sceneId || !plan->steps)
        return false;
    for (uint32_t i = 0; i < plan->step_count; ++i) {
        if (plan->steps[i].operation == operation) return true;
    }
    return false;
}

bool validProfile(const VoodkaRenderIndexedCompatibilityProfileV1& profile,
                  const ExpectedProfile& expected) {
    return profile.struct_size ==
               VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE &&
           profile.version ==
               VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1 &&
           profile.scene_id == expected.sceneId &&
           profile.backend_capabilities ==
               (VK_RENDER_BACKEND_CAP_EXACT |
                VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION) &&
           profile.output_capabilities ==
               (VK_RENDER_OUTPUT_CAP_INDEXED |
                VK_RENDER_OUTPUT_CAP_RGBA8_SRGB) &&
           profile.target_format == VK_RENDER_PIXEL_FORMAT_INDEX8 &&
           profile.palette_format == VK_RENDER_PALETTE_FORMAT_DAC_RGB6 &&
           profile.indexed_effect_mask == expected.effectMask &&
           profile.indexed_effect_mask != 0 &&
           (profile.indexed_effect_mask &
            ~VK_RENDER_INDEXED_EFFECT_KNOWN_MASK) == 0 &&
           profile.reserved == 0;
}

}  // namespace

int main() {
    constexpr ExpectedProfile expected[] = {
        {VK_RENDER_SCENE_P1,
         VK_RENDER_INDEXED_EFFECT_MASK_FADE |
             VK_RENDER_INDEXED_EFFECT_LOGO_OVERLAY |
             VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
         {VK_RENDER_PASS_OP_OBJECT_DRAW, VK_RENDER_PASS_OP_LOGO_DRAW,
          VK_RENDER_PASS_OP_INDEXED_DRAW, VK_RENDER_PASS_OP_PALETTE_FADE, 0},
         4},
        {VK_RENDER_SCENE_P3,
         VK_RENDER_INDEXED_EFFECT_TUNNEL_LOOKUP |
             VK_RENDER_INDEXED_EFFECT_CUSTOM_DUAL_TEXTURE_RASTER |
             VK_RENDER_INDEXED_EFFECT_SUN_SPRITE |
             VK_RENDER_INDEXED_EFFECT_SCREEN_ROLL |
             VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
         {VK_RENDER_PASS_OP_TUNNEL_DRAW, VK_RENDER_PASS_OP_SUN_DRAW,
          VK_RENDER_PASS_OP_SCREEN_ROLL, VK_RENDER_PASS_OP_OBJECT_DRAW,
          VK_RENDER_PASS_OP_PALETTE_FLASH},
         5},
        {VK_RENDER_SCENE_P6,
         VK_RENDER_INDEXED_EFFECT_BUMP_MAP |
             VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
         {VK_RENDER_PASS_OP_BUMP_DRAW, VK_RENDER_PASS_OP_PALETTE_FADE, 0, 0, 0},
         2},
        {VK_RENDER_SCENE_P7,
         VK_RENDER_INDEXED_EFFECT_PHASE_IMAGE_MIX |
             VK_RENDER_INDEXED_EFFECT_WATER_SIMULATION |
             VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
         {VK_RENDER_PASS_OP_PHASE_MIX, VK_RENDER_PASS_OP_WATER_DRAW,
          VK_RENDER_PASS_OP_RIPPLE_UPDATE, VK_RENDER_PASS_OP_PALETTE_LOAD,
          VK_RENDER_PASS_OP_PALETTE_FLASH},
         5},
    };

    for (const ExpectedProfile& item : expected) {
        const VoodkaRenderIndexedCompatibilityProfileV1* profile =
            vk_render_get_indexed_compatibility_profile_v1(item.sceneId);
        if (!profile || !validProfile(*profile, item))
            return fail("profile fields or effect classification differ",
                        item.sceneId);
        for (uint32_t i = 0; i < item.operationCount; ++i) {
            if (!passPlanContains(item.sceneId, item.operations[i]))
                return fail("profile effects lack a matching ordered pass",
                            item.sceneId);
        }
        if (vk_render_get_indexed_compatibility_profile_v1(item.sceneId) !=
            profile)
            return fail("profile pointer is not process-stable", item.sceneId);
    }

    for (uint32_t sceneId = VK_RENDER_SCENE_P1;
         sceneId <= VK_RENDER_SCENE_P8; ++sceneId) {
        bool shouldHaveProfile = false;
        for (const ExpectedProfile& item : expected)
            shouldHaveProfile |= item.sceneId == sceneId;
        if ((vk_render_get_indexed_compatibility_profile_v1(sceneId) !=
             nullptr) != shouldHaveProfile)
            return fail("profile availability differs from scene capability",
                        sceneId);
    }
    if (vk_render_get_indexed_compatibility_profile_v1(0) != nullptr ||
        vk_render_get_indexed_compatibility_profile_v1(
            VK_RENDER_SCENE_P8 + 1) != nullptr)
        return fail("out-of-range scene ID returned a profile");

    std::puts("renderer_contract.compatibility_profile: P1/P3/P6/P7 indexed effects and ordered pass linkage passed");
    return 0;
}
