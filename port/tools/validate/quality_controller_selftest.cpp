#include "quality_controller.h"

#include <cstdint>
#include <iostream>

namespace {

using namespace voodka::engine::render::quality_controller;

bool check(bool condition, const char* message) {
    if (condition) return true;
    std::cerr << "[quality_controller] FAIL: " << message << '\n';
    return false;
}

bool observeWindow(Controller& controller, uint64_t frameTimeNs,
                   uint32_t frameCount, bool expectedTransition) {
    bool transitioned = false;
    for (uint32_t frame = 0; frame < frameCount; ++frame)
        transitioned = controller.observe(frameTimeNs) || transitioned;
    return transitioned == expectedTransition;
}

bool testValidationAndWindowHysteresis() {
    Settings settings{};
    settings.target_frame_time_ns = 1000;
    settings.window_frames = 4;
    settings.overload_windows_to_degrade = 2;
    settings.recovery_windows_to_restore = 3;
    settings.over_budget_threshold_ppm = 1050000;
    settings.recovery_threshold_ppm = 800000;
    settings.enabled_actions = kSupportedActions;

    bool ok = true;
    ok &= check(validateSettings(settings), "accept a valid adaptive policy");
    Settings invalid = settings;
    invalid.window_frames = kMaximumWindowFrames + 1u;
    ok &= check(!validateSettings(invalid), "bound the measurement window");
    invalid = settings;
    invalid.recovery_threshold_ppm =
        invalid.over_budget_threshold_ppm;
    ok &= check(!validateSettings(invalid), "require a hysteresis gap");
    invalid = settings;
    invalid.enabled_actions = 1u << 31;
    ok &= check(!validateSettings(invalid), "reject unknown action bits");
    invalid = settings;
    invalid.target_frame_time_ns = UINT64_MAX;
    ok &= check(!validateSettings(invalid), "reject threshold overflow");
    ok &= check(actionCount(kSupportedActions) == 5,
                "count configured quality actions");
    ok &= check(actionsForLevel(kSupportedActions, 1) ==
                    kActionHardShadows &&
                    actionsForLevel(kSupportedActions, 3) ==
                        (kActionHardShadows | kActionReducedGtao |
                         kActionForwardPlus) &&
                    actionsForLevel(kSupportedActions, 4) ==
                        (kActionHardShadows | kActionReducedGtao |
                         kActionForwardPlus | kActionLowerLightingRate) &&
                    actionsForLevel(kSupportedActions, 5) ==
                        kSupportedActions,
                "apply the documented action order");

    Controller controller;
    ok &= check(controller.configure(settings), "configure controller");
    ok &= check(observeWindow(controller, 1100, 4, false),
                "first overloaded window does not change quality");
    ok &= check(controller.stats().overload_windows == 1 &&
                    controller.qualityLevel() == 0,
                "overload requires configured consecutive windows");
    ok &= check(observeWindow(controller, 1100, 3, false),
                "partial second window does not change quality");
    ok &= check(controller.qualityLevel() == 0,
                "no transition before the window closes");
    ok &= check(controller.observe(1100),
                "one tier transition occurs at the window boundary");
    ok &= check(controller.qualityLevel() == 1 &&
                    controller.activeActions() == kActionHardShadows &&
                    controller.stats().last_transition ==
                        TransitionReason::OverBudget &&
                    controller.stats().window_p95_ns == 1100,
                "overload applies the first quality step using p95");

    ok &= check(observeWindow(controller, 1100, 16, true) &&
                    controller.qualityLevel() == 3 &&
                    controller.activeActions() ==
                        (kActionHardShadows | kActionReducedGtao |
                         kActionForwardPlus),
                "each overload window advances by one bounded step");
    ok &= check(observeWindow(controller, 900, 4, false) &&
                    controller.qualityLevel() == 3 &&
                    controller.stats().recovery_windows == 0,
                "hysteresis dead band prevents quality chatter");
    ok &= check(observeWindow(controller, 700, 4, false) &&
                    controller.qualityLevel() == 3 &&
                    controller.stats().recovery_windows == 1,
                "one recovery window is insufficient");
    ok &= check(observeWindow(controller, 700, 8, true) &&
                    controller.qualityLevel() == 2 &&
                    controller.stats().last_transition ==
                        TransitionReason::Recovery,
                "recovery cadence is slower than overload response");
    ok &= check(observeWindow(controller, 700, 24, true) &&
                    controller.qualityLevel() == 0 &&
                    controller.activeActions() == 0,
                "recovery returns to the high tier one step at a time");

    ok &= check(observeWindow(controller, 1100, 8, true),
                "controller can degrade again after recovery");
    const uint32_t preservedLevel = controller.qualityLevel();
    ok &= check(controller.configure(settings) &&
                    controller.qualityLevel() == preservedLevel,
                "idempotent configuration preserves the current tier");
    controller.reset();
    ok &= check(controller.qualityLevel() == 0 &&
                    controller.activeActions() == 0 &&
                    controller.stats().transition_count == 0,
                "explicit reset restores a reproducible high tier");

    Settings noActions = settings;
    noActions.enabled_actions = 0;
    ok &= check(controller.configure(noActions) &&
                    observeWindow(controller, 5000, 8, false) &&
                    controller.qualityLevel() == 0 &&
                    controller.stats().quality_level_count == 0,
                "time monitoring can run without changing feature quality");
    return ok;
}

bool testMemoryFallbackSelection() {
    constexpr MemoryCandidate candidates[] = {
        {1000, 0, 0},
        {850, kMemoryDisableTemporalHistory, 0},
        {700, kMemoryDisableTemporalHistory | kMemoryDisableGtao, 0},
        {600, kMemoryDisableTemporalHistory | kMemoryDisableGtao |
                  kMemoryForwardPlus, 0},
    };
    MemorySelection selection{};
    bool ok = true;
    ok &= check(selectMemoryCandidate(candidates, 4, 500, 720, selection) ==
                    MemoryResult::Selected &&
                    selection.candidate_index == 2 &&
                    selection.required_bytes == 700 &&
                    selection.action_mask ==
                        (kMemoryDisableTemporalHistory | kMemoryDisableGtao) &&
                    selection.mandatory_bytes == 500,
                "select the highest-quality candidate within memory budget");

    constexpr MemoryCandidate mandatoryLarge[] = {
        {1000, 0, 0},
        {850, kMemoryDisableTemporalHistory, 0},
        {700, kMemoryDisableTemporalHistory | kMemoryDisableGtao, 0},
        {650, kMemoryDisableTemporalHistory | kMemoryDisableGtao |
                  kMemoryForwardPlus, 0},
    };
    ok &= check(selectMemoryCandidate(mandatoryLarge, 4, 650, 600,
                                      selection) ==
                    MemoryResult::MandatoryExceedsBudget &&
                    selection.mandatory_bytes == 650,
                "report mandatory geometry/caster storage that cannot fit");
    ok &= check(selectMemoryCandidate(candidates, 4, 500, 550, selection) ==
                    MemoryResult::OptionalStorageExceedsBudget,
                "fail explicitly if optional storage still exceeds budget");

    MemoryCandidate increasing[] = {
        {600, 0, 0}, {700, kMemoryDisableGtao, 0}};
    ok &= check(selectMemoryCandidate(increasing, 2, 500, 800, selection) ==
                    MemoryResult::InvalidCandidates,
                "reject a non-monotonic memory ladder");
    MemoryCandidate nonCumulative[] = {
        {800, kMemoryDisableTemporalHistory, 0},
        {600, kMemoryDisableGtao, 0}};
    ok &= check(selectMemoryCandidate(nonCumulative, 2, 500, 800,
                                      selection) ==
                    MemoryResult::InvalidCandidates,
                "require later fallback actions to preserve prior actions");
    MemoryCandidate badAction[] = {{500, 1u << 31, 0}};
    ok &= check(selectMemoryCandidate(badAction, 1, 400, 600, selection) ==
                    MemoryResult::InvalidCandidates,
                "reject unknown memory fallback actions");
    ok &= check(selectMemoryCandidate(candidates,
                                      kMaximumMemoryCandidates + 1u,
                                      500, 1000, selection) ==
                    MemoryResult::InvalidCandidates,
                "bound the candidate plan size");
    return ok;
}

} // namespace

int main() {
    const bool ok = testValidationAndWindowHysteresis() &&
                    testMemoryFallbackSelection();
    if (!ok) return 1;
    std::cout << "[quality_controller] deterministic p95 windows, overload and "
                 "recovery hysteresis, action ordering, and mandatory-memory "
                 "fallback checks passed\n";
    return 0;
}
