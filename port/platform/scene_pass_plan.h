#ifndef VOODKA_SCENE_PASS_PLAN_H
#define VOODKA_SCENE_PASS_PLAN_H

#include "../core/engine/render_state.h"

#ifdef __cplusplus
extern "C" {
#endif

// Reference-renderer metadata query. Returned plans and steps have static
// lifetime; the exact-only executable keeps scene scheduling in NASM and does
// not link this optional query service.
const VoodkaRenderPassPlanV1* vk_render_get_scene_pass_plan_v1(
    uint32_t scene_id);

#ifdef __cplusplus
}
#endif

#endif  // VOODKA_SCENE_PASS_PLAN_H
