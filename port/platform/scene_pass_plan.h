#ifndef VOODKA_SCENE_PASS_PLAN_H
#define VOODKA_SCENE_PASS_PLAN_H

#include "../demo/voodka/render/demo_render_contract.h"
#include "../demo/voodka/render/demo_scene_ids.h"

#ifdef __cplusplus
extern "C" {
#endif

// Reference-renderer metadata query. Returned plans and steps have static
// lifetime; the exact-only executable keeps scene scheduling in NASM and does
// not link this optional query service.
const VoodkaRenderPassPlanV1* vk_render_get_scene_pass_plan_v1(
    uint32_t scene_id);

// Read-only effective depth/coverage contract for one immutable plan step.
// Returns null for an invalid scene, phase/ordinal, or unclassified pass.
const VoodkaRenderPassDepthPolicyV1*
vk_render_get_scene_pass_depth_policy_v1(uint32_t scene_id, uint32_t phase,
                                         uint32_t ordinal);

#ifdef __cplusplus
}
#endif

#endif  // VOODKA_SCENE_PASS_PLAN_H
