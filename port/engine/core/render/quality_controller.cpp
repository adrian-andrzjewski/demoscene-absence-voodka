#include "quality_controller.h"

#include <algorithm>
#include <limits>

namespace voodka::engine::render::quality_controller {
namespace {

constexpr uint32_t kWindowPercentile = 95;
constexpr uint32_t kMaximumOverBudgetThresholdPpm = 4000000;

constexpr std::array<uint32_t, 5> kActionOrder{
    kActionHardShadows,
    kActionReducedGtao,
    kActionForwardPlus,
    kActionLowerLightingRate,
    kActionLowerRasterScale,
};

uint64_t scaledThreshold(uint64_t targetNs, uint32_t ratioPpm) noexcept {
    const uint64_t quotient =
        targetNs / kRatioScalePartsPerMillion;
    const uint64_t remainder =
        targetNs % kRatioScalePartsPerMillion;
    return quotient * ratioPpm +
           remainder * ratioPpm / kRatioScalePartsPerMillion;
}

uint64_t incrementSaturated(uint64_t value) noexcept {
    return value == std::numeric_limits<uint64_t>::max()
        ? value : value + 1u;
}

} // namespace

bool validateSettings(const Settings& settings) noexcept {
    return settings.target_frame_time_ns != 0 &&
           settings.window_frames > 0 &&
           settings.window_frames <= kMaximumWindowFrames &&
           settings.overload_windows_to_degrade > 0 &&
           settings.recovery_windows_to_restore > 0 &&
           settings.over_budget_threshold_ppm >=
               kRatioScalePartsPerMillion &&
           settings.over_budget_threshold_ppm <=
               kMaximumOverBudgetThresholdPpm &&
           settings.recovery_threshold_ppm > 0 &&
           settings.recovery_threshold_ppm <
               kRatioScalePartsPerMillion &&
           settings.recovery_threshold_ppm <
               settings.over_budget_threshold_ppm &&
           settings.target_frame_time_ns <=
               std::numeric_limits<uint64_t>::max() /
                   settings.over_budget_threshold_ppm &&
           (settings.enabled_actions & ~kSupportedActions) == 0;
}

uint32_t actionCount(uint32_t enabledActions) noexcept {
    if ((enabledActions & ~kSupportedActions) != 0) return 0;
    uint32_t count = 0;
    for (const uint32_t action : kActionOrder)
        if ((enabledActions & action) != 0) ++count;
    return count;
}

uint32_t actionsForLevel(uint32_t enabledActions, uint32_t level) noexcept {
    if ((enabledActions & ~kSupportedActions) != 0) return 0;
    uint32_t selected = 0;
    for (const uint32_t action : kActionOrder) {
        if ((enabledActions & action) == 0) continue;
        if (level == 0) break;
        selected |= action;
        --level;
    }
    return selected;
}

bool Controller::configure(const Settings& settings) noexcept {
    if (!validateSettings(settings)) return false;
    if (configured_ && settings_.target_frame_time_ns ==
                           settings.target_frame_time_ns &&
        settings_.window_frames == settings.window_frames &&
        settings_.overload_windows_to_degrade ==
            settings.overload_windows_to_degrade &&
        settings_.recovery_windows_to_restore ==
            settings.recovery_windows_to_restore &&
        settings_.over_budget_threshold_ppm ==
            settings.over_budget_threshold_ppm &&
        settings_.recovery_threshold_ppm ==
            settings.recovery_threshold_ppm &&
        settings_.enabled_actions == settings.enabled_actions)
        return true;
    settings_ = settings;
    configured_ = true;
    reset();
    configured_ = true;
    stats_.quality_level_count = actionCount(settings_.enabled_actions);
    return true;
}

void Controller::reset() noexcept {
    frameTimes_.fill(0);
    overloadWindowCount_ = 0;
    recoveryWindowCount_ = 0;
    stats_ = {};
    stats_.quality_level_count = configured_
        ? actionCount(settings_.enabled_actions) : 0;
    stats_.active_actions = 0;
}

bool Controller::observe(uint64_t frameTimeNs) noexcept {
    if (!configured_ || frameTimeNs == 0) return false;
    stats_.observed_frame_time_ns = frameTimeNs;
    const uint32_t index = stats_.frames_in_window;
    if (index >= settings_.window_frames) {
        reset();
        stats_.observed_frame_time_ns = frameTimeNs;
    }
    frameTimes_[stats_.frames_in_window++] = frameTimeNs;
    if (stats_.frames_in_window < settings_.window_frames) return false;
    completeWindow();
    return stats_.last_transition != TransitionReason::None;
}

void Controller::completeWindow() noexcept {
    std::array<uint64_t, kMaximumWindowFrames> ordered{};
    std::copy_n(frameTimes_.begin(), settings_.window_frames, ordered.begin());
    std::sort(ordered.begin(), ordered.begin() + settings_.window_frames);
    const uint32_t percentileRank =
        (settings_.window_frames * kWindowPercentile + 99u) / 100u;
    stats_.window_p95_ns = ordered[percentileRank - 1u];
    stats_.frames_in_window = 0;
    stats_.last_transition = TransitionReason::None;

    const uint64_t overloadThreshold = scaledThreshold(
        settings_.target_frame_time_ns,
        settings_.over_budget_threshold_ppm);
    const uint64_t recoveryThreshold = scaledThreshold(
        settings_.target_frame_time_ns,
        settings_.recovery_threshold_ppm);

    if (stats_.window_p95_ns > overloadThreshold) {
        if (overloadWindowCount_ <
            settings_.overload_windows_to_degrade)
            ++overloadWindowCount_;
        recoveryWindowCount_ = 0;
        stats_.overload_windows = overloadWindowCount_;
        stats_.recovery_windows = 0;
        if (overloadWindowCount_ >=
                settings_.overload_windows_to_degrade &&
            stats_.quality_level < stats_.quality_level_count) {
            ++stats_.quality_level;
            stats_.active_actions = actionsForLevel(
                settings_.enabled_actions, stats_.quality_level);
            stats_.transition_count =
                incrementSaturated(stats_.transition_count);
            stats_.last_transition = TransitionReason::OverBudget;
            overloadWindowCount_ = 0;
            stats_.overload_windows = 0;
        }
        return;
    }

    if (stats_.window_p95_ns <= recoveryThreshold) {
        if (recoveryWindowCount_ <
            settings_.recovery_windows_to_restore)
            ++recoveryWindowCount_;
        overloadWindowCount_ = 0;
        stats_.recovery_windows = recoveryWindowCount_;
        stats_.overload_windows = 0;
        if (recoveryWindowCount_ >=
                settings_.recovery_windows_to_restore &&
            stats_.quality_level > 0) {
            --stats_.quality_level;
            stats_.active_actions = actionsForLevel(
                settings_.enabled_actions, stats_.quality_level);
            stats_.transition_count =
                incrementSaturated(stats_.transition_count);
            stats_.last_transition = TransitionReason::Recovery;
            recoveryWindowCount_ = 0;
            stats_.recovery_windows = 0;
        }
        return;
    }

    overloadWindowCount_ = 0;
    recoveryWindowCount_ = 0;
    stats_.overload_windows = 0;
    stats_.recovery_windows = 0;
}

MemoryResult selectMemoryCandidate(
    const MemoryCandidate* candidates, size_t candidateCount,
    uint64_t mandatoryBytes, uint64_t budgetBytes,
    MemorySelection& output) noexcept {
    output = {};
    if (!candidates || candidateCount == 0 ||
        candidateCount > kMaximumMemoryCandidates)
        return MemoryResult::InvalidCandidates;

    uint64_t previousBytes = std::numeric_limits<uint64_t>::max();
    uint32_t previousActions = 0;
    for (size_t index = 0; index < candidateCount; ++index) {
        const MemoryCandidate& candidate = candidates[index];
        if (candidate.reserved != 0 ||
            (candidate.action_mask & ~kMemorySupportedActions) != 0 ||
            candidate.total_bytes > previousBytes ||
            (candidate.action_mask & previousActions) != previousActions ||
            candidate.total_bytes < mandatoryBytes)
            return MemoryResult::InvalidCandidates;
        previousBytes = candidate.total_bytes;
        previousActions = candidate.action_mask;
    }
    output.mandatory_bytes = mandatoryBytes;
    if (mandatoryBytes > budgetBytes)
        return MemoryResult::MandatoryExceedsBudget;
    for (size_t index = 0; index < candidateCount; ++index) {
        if (candidates[index].total_bytes <= budgetBytes) {
            output.required_bytes = candidates[index].total_bytes;
            output.action_mask = candidates[index].action_mask;
            output.candidate_index = static_cast<uint32_t>(index);
            return MemoryResult::Selected;
        }
    }
    return MemoryResult::OptionalStorageExceedsBudget;
}

} // namespace voodka::engine::render::quality_controller
