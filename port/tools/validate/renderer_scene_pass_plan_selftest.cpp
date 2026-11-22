// Verify immutable scene pass metadata and its published ordering invariants.
#include "scene_pass_plan.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {

int fail(const char* message, uint32_t scene = 0) {
    std::fprintf(stderr, "renderer_contract.pass_plan: %s (scene=%u)\n",
                 message, scene);
    return 1;
}

uint32_t findStep(const VoodkaRenderPassPlanV1& plan, uint32_t phase,
                  uint32_t kind, uint32_t operation) {
    for (uint32_t i = 0; i < plan.step_count; ++i) {
        const VoodkaRenderPassStepV1& step = plan.steps[i];
        if (step.phase == phase && step.kind == kind &&
            step.operation == operation)
            return i;
    }
    return plan.step_count;
}

uint32_t findStepAfter(const VoodkaRenderPassPlanV1& plan, uint32_t after,
                       uint32_t phase, uint32_t kind, uint32_t operation) {
    for (uint32_t i = after + 1; i < plan.step_count; ++i) {
        const VoodkaRenderPassStepV1& step = plan.steps[i];
        if (step.phase == phase && step.kind == kind &&
            step.operation == operation)
            return i;
    }
    return plan.step_count;
}

bool hasOperationKind(const VoodkaRenderPassPlanV1& plan, uint32_t kind,
                      uint32_t operation) {
    return findStep(plan, VK_RENDER_PASS_PHASE_SETUP, kind, operation) !=
               plan.step_count ||
           findStep(plan, VK_RENDER_PASS_PHASE_INTRO, kind, operation) !=
               plan.step_count ||
           findStep(plan, VK_RENDER_PASS_PHASE_FRAME, kind, operation) !=
               plan.step_count ||
           findStep(plan, VK_RENDER_PASS_PHASE_TRANSITION, kind, operation) !=
               plan.step_count ||
           findStep(plan, VK_RENDER_PASS_PHASE_SECONDARY, kind, operation) !=
               plan.step_count ||
           findStep(plan, VK_RENDER_PASS_PHASE_OUTRO, kind, operation) !=
               plan.step_count;
}

bool follows(const VoodkaRenderPassPlanV1& plan, uint32_t phase,
             const uint32_t* kinds, const uint32_t* operations,
             size_t count) {
    uint32_t previous = 0;
    for (size_t i = 0; i < count; ++i) {
        const uint32_t current = findStep(plan, phase, kinds[i], operations[i]);
        if (current == plan.step_count || (i != 0 && current <= previous))
            return false;
        previous = current;
    }
    return true;
}

#define EXPECT_ORDER(plan_, phase_, ...)                                       \
    do {                                                                       \
        const uint32_t expected[][2] = {__VA_ARGS__};                          \
        uint32_t kinds[sizeof(expected) / sizeof(expected[0])];                \
        uint32_t operations[sizeof(expected) / sizeof(expected[0])];           \
        for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {   \
            kinds[i] = expected[i][0];                                         \
            operations[i] = expected[i][1];                                    \
        }                                                                      \
        if (!follows((plan_), (phase_), kinds, operations,                     \
                     sizeof(expected) / sizeof(expected[0])))                 \
            return fail("scene pass order differs", (plan_).scene_id);        \
    } while (false)

}  // namespace

int main() {
    uint32_t disabledPassCount = 0;
    for (uint32_t scene = VK_RENDER_SCENE_P1; scene <= VK_RENDER_SCENE_P8;
         ++scene) {
        const VoodkaRenderPassPlanV1* plan =
            vk_render_get_scene_pass_plan_v1(scene);
        if (!plan || plan->struct_size != VK_RENDER_PASS_PLAN_V1_SIZE ||
            plan->version != VK_RENDER_PASS_PLAN_VERSION_1 ||
            plan->scene_id != scene || !plan->steps || plan->step_count == 0 ||
            plan->step_count > 32)
            return fail("missing or malformed scene plan", scene);

        uint32_t previousPhase = plan->steps[0].phase;
        uint32_t expectedOrdinal = 0;
        uint32_t setupCount = 0;
        bool hasPresent = false;
        for (uint32_t i = 0; i < plan->step_count; ++i) {
            const VoodkaRenderPassStepV1& step = plan->steps[i];
            if (step.struct_size != VK_RENDER_PASS_STEP_V1_SIZE ||
                step.version != VK_RENDER_PASS_STEP_VERSION_1 ||
                step.phase > VK_RENDER_PASS_PHASE_OUTRO || step.flags != 0 ||
                step.kind < VK_RENDER_PASS_KIND_SCENE_SETUP ||
                step.kind > VK_RENDER_PASS_KIND_PRESENT ||
                step.operation < VK_RENDER_PASS_OP_SCENE_SETUP ||
                step.operation > VK_RENDER_PASS_OP_PAGE_ADVANCE ||
                step.cadence > VK_RENDER_PASS_CADENCE_CONDITIONAL)
                return fail("invalid step metadata or phase order", scene);

            if (step.phase != previousPhase) {
                previousPhase = step.phase;
                expectedOrdinal = 0;
            }
            if (step.ordinal != expectedOrdinal++)
                return fail("step ordinals are not contiguous", scene);
            if (step.kind == VK_RENDER_PASS_KIND_SCENE_SETUP) {
                ++setupCount;
                if (step.operation != VK_RENDER_PASS_OP_SCENE_SETUP ||
                    step.phase != VK_RENDER_PASS_PHASE_SETUP ||
                    step.cadence != VK_RENDER_PASS_CADENCE_ONCE)
                    return fail("scene setup step contract differs", scene);
            }
            if (step.kind == VK_RENDER_PASS_KIND_WAIT_RETRACE &&
                step.operation != VK_RENDER_PASS_OP_WAIT_RETRACE)
                return fail("retrace step operation differs", scene);
            if (step.kind == VK_RENDER_PASS_KIND_PRESENT) {
                hasPresent = true;
                if (step.operation != VK_RENDER_PASS_OP_FRAME_PRESENT)
                    return fail("present step operation differs", scene);
            }
            if (step.kind == VK_RENDER_PASS_KIND_PALETTE_COMMIT &&
                (step.operation < VK_RENDER_PASS_OP_PALETTE_LOAD ||
                 step.operation > VK_RENDER_PASS_OP_PALETTE_RESTORE))
                return fail("palette step operation differs", scene);

            const VoodkaRenderPassDepthPolicyV1* policy =
                vk_render_get_scene_pass_depth_policy_v1(
                    scene, step.phase, step.ordinal);
            if (!policy ||
                policy->struct_size != VK_RENDER_PASS_DEPTH_POLICY_V1_SIZE ||
                policy->version != VK_RENDER_PASS_DEPTH_POLICY_VERSION_1 ||
                policy->content_class < VK_RENDER_PASS_CONTENT_OPAQUE ||
                policy->content_class > VK_RENDER_PASS_CONTENT_CONTROL ||
                policy->target > VK_RENDER_PASS_TARGET_PRESENTATION ||
                policy->coverage > VK_RENDER_PASS_COVERAGE_SOURCE_DEFINED ||
                policy->exact_ordering > VK_RENDER_PASS_ORDER_PRESENTATION ||
                policy->enhanced_ordering > VK_RENDER_PASS_ORDER_PRESENTATION ||
                policy->exact_depth_test > 1 || policy->exact_depth_write > 1 ||
                policy->enhanced_depth_test > 1 ||
                policy->enhanced_depth_write > 1 ||
                (policy->flags & ~VK_RENDER_PASS_DEPTH_POLICY_FLAG_NOT_ENABLED))
                return fail("missing or malformed visibility policy", scene);
            if ((policy->exact_depth_write && !policy->exact_depth_test) ||
                (policy->enhanced_depth_write && !policy->enhanced_depth_test))
                return fail("depth writes require depth testing", scene);

            if (policy->content_class == VK_RENDER_PASS_CONTENT_OPAQUE) {
                if (policy->coverage != VK_RENDER_PASS_COVERAGE_FULL ||
                    policy->exact_depth_test || policy->exact_depth_write)
                    return fail("opaque pass contract differs", scene);
                if (policy->target == VK_RENDER_PASS_TARGET_MAIN_COLOR) {
                    if (policy->enhanced_depth_test != 1 ||
                        policy->enhanced_depth_write != 1 ||
                        policy->exact_ordering !=
                            VK_RENDER_PASS_ORDER_LEGACY_PAINTER ||
                        policy->enhanced_ordering !=
                            VK_RENDER_PASS_ORDER_PER_PIXEL_NEAREST)
                        return fail("main opaque visibility contract differs",
                                    scene);
                } else if (policy->target ==
                           VK_RENDER_PASS_TARGET_AUXILIARY_COLOR) {
                    if (policy->enhanced_depth_test ||
                        policy->enhanced_depth_write ||
                        policy->exact_ordering !=
                            VK_RENDER_PASS_ORDER_LEGACY_PAINTER ||
                        policy->enhanced_ordering !=
                            VK_RENDER_PASS_ORDER_LEGACY_PAINTER)
                        return fail("auxiliary opaque policy differs", scene);
                } else {
                    return fail("opaque pass has invalid color target", scene);
                }
            } else if (policy->content_class ==
                       VK_RENDER_PASS_CONTENT_CUTOUT) {
                if (policy->coverage !=
                        VK_RENDER_PASS_COVERAGE_ZERO_INDEX_KEY ||
                    policy->exact_depth_test || policy->exact_depth_write ||
                    policy->enhanced_depth_test || policy->enhanced_depth_write)
                    return fail("cutout pass must bypass scene depth", scene);
            } else if (policy->content_class ==
                       VK_RENDER_PASS_CONTENT_OVERLAY) {
                if (policy->exact_depth_test || policy->exact_depth_write ||
                    policy->enhanced_depth_test || policy->enhanced_depth_write)
                    return fail("overlay pass must bypass scene depth", scene);
                if (step.operation == VK_RENDER_PASS_OP_WATER_DRAW &&
                    policy->target !=
                        (scene == VK_RENDER_SCENE_P5
                             ? VK_RENDER_PASS_TARGET_AUXILIARY_COLOR
                             : VK_RENDER_PASS_TARGET_MAIN_COLOR))
                    return fail("water draw target differs", scene);
            } else if (policy->content_class ==
                       VK_RENDER_PASS_CONTENT_CONTROL) {
                if (policy->exact_depth_test || policy->exact_depth_write ||
                    policy->enhanced_depth_test || policy->enhanced_depth_write)
                    return fail("control pass cannot access scene depth", scene);
            } else {
                return fail("no active blended scene pass is supported", scene);
            }
            if (policy->flags & VK_RENDER_PASS_DEPTH_POLICY_FLAG_NOT_ENABLED) {
                ++disabledPassCount;
                if (scene != VK_RENDER_SCENE_P2 ||
                    step.kind != VK_RENDER_PASS_KIND_EFFECT ||
                    step.operation != VK_RENDER_PASS_OP_SPRITE_DRAW)
                    return fail("unexpected disabled pass declaration", scene);
            }
        }
        if (setupCount != 1 || !hasPresent)
            return fail("plan lacks its unique setup or presentation", scene);
    }

    if (disabledPassCount != 1 ||
        vk_render_get_scene_pass_plan_v1(0) != nullptr ||
        vk_render_get_scene_pass_plan_v1(VK_RENDER_SCENE_P8 + 1) != nullptr)
        return fail("out-of-range scene ID returned a plan");
    if (vk_render_get_scene_pass_depth_policy_v1(
            VK_RENDER_SCENE_P1, VK_RENDER_PASS_PHASE_SETUP, 1) != nullptr ||
        vk_render_get_scene_pass_depth_policy_v1(
            VK_RENDER_SCENE_P1, VK_RENDER_PASS_PHASE_SETUP, 0) == nullptr ||
        vk_render_get_scene_pass_depth_policy_v1(
            VK_RENDER_SCENE_P8 + 1, VK_RENDER_PASS_PHASE_FRAME, 0) != nullptr)
        return fail("invalid pass policy queries must return null");

    const VoodkaRenderPassPlanV1& p1 =
        *vk_render_get_scene_pass_plan_v1(VK_RENDER_SCENE_P1);
    EXPECT_ORDER(p1, VK_RENDER_PASS_PHASE_FRAME,
                 {VK_RENDER_PASS_KIND_WAIT_RETRACE,
                  VK_RENDER_PASS_OP_WAIT_RETRACE},
                 {VK_RENDER_PASS_KIND_PRESENT,
                  VK_RENDER_PASS_OP_FRAME_PRESENT},
                 {VK_RENDER_PASS_KIND_GEOMETRY,
                  VK_RENDER_PASS_OP_OBJECT_DRAW},
                 {VK_RENDER_PASS_KIND_PALETTE_COMMIT,
                  VK_RENDER_PASS_OP_PALETTE_FADE});

    const VoodkaRenderPassPlanV1& p2 =
        *vk_render_get_scene_pass_plan_v1(VK_RENDER_SCENE_P2);
    EXPECT_ORDER(p2, VK_RENDER_PASS_PHASE_FRAME,
                 {VK_RENDER_PASS_KIND_GEOMETRY,
                  VK_RENDER_PASS_OP_WORLD_DRAW},
                 {VK_RENDER_PASS_KIND_EFFECT, VK_RENDER_PASS_OP_SUN_DRAW},
                 {VK_RENDER_PASS_KIND_WAIT_RETRACE,
                  VK_RENDER_PASS_OP_WAIT_RETRACE},
                 {VK_RENDER_PASS_KIND_PRESENT,
                  VK_RENDER_PASS_OP_FRAME_PRESENT},
                 {VK_RENDER_PASS_KIND_PALETTE_COMMIT,
                  VK_RENDER_PASS_OP_PALETTE_RESTORE});
    if (findStep(p2, VK_RENDER_PASS_PHASE_OUTRO, VK_RENDER_PASS_KIND_EFFECT,
                 VK_RENDER_PASS_OP_WATER_DRAW) == p2.step_count ||
        hasOperationKind(p2, VK_RENDER_PASS_KIND_GEOMETRY,
                         VK_RENDER_PASS_OP_WATER_DRAW))
        return fail("P2 screen-water pass entered world geometry", p2.scene_id);

    const VoodkaRenderPassPlanV1& p3 =
        *vk_render_get_scene_pass_plan_v1(VK_RENDER_SCENE_P3);
    EXPECT_ORDER(p3, VK_RENDER_PASS_PHASE_FRAME,
                 {VK_RENDER_PASS_KIND_PRESENT,
                  VK_RENDER_PASS_OP_FRAME_PRESENT},
                 {VK_RENDER_PASS_KIND_GEOMETRY,
                  VK_RENDER_PASS_OP_OBJECT_DRAW},
                 {VK_RENDER_PASS_KIND_EFFECT,
                  VK_RENDER_PASS_OP_SCREEN_ROLL});

    const VoodkaRenderPassPlanV1& p5 =
        *vk_render_get_scene_pass_plan_v1(VK_RENDER_SCENE_P5);
    EXPECT_ORDER(p5, VK_RENDER_PASS_PHASE_FRAME,
                 {VK_RENDER_PASS_KIND_GEOMETRY,
                  VK_RENDER_PASS_OP_OBJECT_DRAW},
                 {VK_RENDER_PASS_KIND_EFFECT,
                  VK_RENDER_PASS_OP_MIRROR_BAKE},
                 {VK_RENDER_PASS_KIND_GEOMETRY,
                  VK_RENDER_PASS_OP_WORLD_DRAW},
                 {VK_RENDER_PASS_KIND_EFFECT,
                  VK_RENDER_PASS_OP_WATER_DRAW},
                 {VK_RENDER_PASS_KIND_EFFECT,
                  VK_RENDER_PASS_OP_RIPPLE_UPDATE},
                 {VK_RENDER_PASS_KIND_WAIT_RETRACE,
                  VK_RENDER_PASS_OP_WAIT_RETRACE},
                 {VK_RENDER_PASS_KIND_EFFECT, VK_RENDER_PASS_OP_SUN_DRAW},
                 {VK_RENDER_PASS_KIND_PRESENT,
                  VK_RENDER_PASS_OP_FRAME_PRESENT});
    if (findStep(p5, VK_RENDER_PASS_PHASE_FRAME, VK_RENDER_PASS_KIND_EFFECT,
                 VK_RENDER_PASS_OP_MIRROR_BAKE) == p5.step_count ||
        findStep(p5, VK_RENDER_PASS_PHASE_FRAME, VK_RENDER_PASS_KIND_EFFECT,
                 VK_RENDER_PASS_OP_WATER_DRAW) == p5.step_count ||
        findStep(p5, VK_RENDER_PASS_PHASE_FRAME, VK_RENDER_PASS_KIND_EFFECT,
                 VK_RENDER_PASS_OP_RIPPLE_UPDATE) == p5.step_count ||
        hasOperationKind(p5, VK_RENDER_PASS_KIND_GEOMETRY,
                         VK_RENDER_PASS_OP_MIRROR_BAKE) ||
        hasOperationKind(p5, VK_RENDER_PASS_KIND_GEOMETRY,
                         VK_RENDER_PASS_OP_WATER_DRAW) ||
        hasOperationKind(p5, VK_RENDER_PASS_KIND_GEOMETRY,
                         VK_RENDER_PASS_OP_RIPPLE_UPDATE))
        return fail("P5 mirror/ripple passes entered world geometry",
                    p5.scene_id);

    const VoodkaRenderPassPlanV1& p7 =
        *vk_render_get_scene_pass_plan_v1(VK_RENDER_SCENE_P7);
    EXPECT_ORDER(p7, VK_RENDER_PASS_PHASE_FRAME,
                 {VK_RENDER_PASS_KIND_EFFECT,
                  VK_RENDER_PASS_OP_WATER_DRAW},
                 {VK_RENDER_PASS_KIND_EFFECT,
                  VK_RENDER_PASS_OP_RIPPLE_UPDATE},
                 {VK_RENDER_PASS_KIND_STATE_UPDATE,
                  VK_RENDER_PASS_OP_PAGE_ADVANCE},
                 {VK_RENDER_PASS_KIND_WAIT_RETRACE,
                  VK_RENDER_PASS_OP_WAIT_RETRACE},
                 {VK_RENDER_PASS_KIND_PRESENT,
                  VK_RENDER_PASS_OP_FRAME_PRESENT});
    const uint32_t p7FramePresent = findStep(
        p7, VK_RENDER_PASS_PHASE_FRAME, VK_RENDER_PASS_KIND_PRESENT,
        VK_RENDER_PASS_OP_FRAME_PRESENT);
    const uint32_t p7NextPhaseMix = findStepAfter(
        p7, p7FramePresent, VK_RENDER_PASS_PHASE_TRANSITION,
        VK_RENDER_PASS_KIND_EFFECT, VK_RENDER_PASS_OP_PHASE_MIX);
    const uint32_t p7NextPaletteLoad = findStepAfter(
        p7, p7NextPhaseMix, VK_RENDER_PASS_PHASE_TRANSITION,
        VK_RENDER_PASS_KIND_PALETTE_COMMIT, VK_RENDER_PASS_OP_PALETTE_LOAD);
    const uint32_t p7NextFlash = findStepAfter(
        p7, p7NextPaletteLoad, VK_RENDER_PASS_PHASE_TRANSITION,
        VK_RENDER_PASS_KIND_PALETTE_COMMIT, VK_RENDER_PASS_OP_PALETTE_FLASH);
    if (p7FramePresent == p7.step_count ||
        p7NextPhaseMix == p7.step_count ||
        p7NextPaletteLoad == p7.step_count ||
        p7NextFlash == p7.step_count)
        return fail("repeated P7 phase boundary order differs", p7.scene_id);

    std::puts("renderer_contract.pass_plan: eight immutable plans, per-pass visibility policies, P5 auxiliary depth isolation, and source-order invariants passed");
    return 0;
}

#undef EXPECT_ORDER
