#ifndef VOODKA_ENGINE_RENDER_QUALITY_CONTROLLER_H
#define VOODKA_ENGINE_RENDER_QUALITY_CONTROLLER_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace voodka::engine::render::quality_controller {

constexpr uint32_t kMaximumWindowFrames = 128;
constexpr uint32_t kRatioScalePartsPerMillion = 1000000;
constexpr uint32_t kActionHardShadows = 1u << 0;
constexpr uint32_t kActionReducedGtao = 1u << 1;
constexpr uint32_t kActionForwardPlus = 1u << 2;
constexpr uint32_t kActionLowerRasterScale = 1u << 3;
constexpr uint32_t kActionLowerLightingRate = 1u << 4;
constexpr uint32_t kSupportedActions = kActionHardShadows |
    kActionReducedGtao | kActionForwardPlus | kActionLowerLightingRate |
    kActionLowerRasterScale;

constexpr uint32_t kMemoryDisableTemporalHistory = 1u << 0;
constexpr uint32_t kMemoryDisableGtao = 1u << 1;
constexpr uint32_t kMemoryForwardPlus = 1u << 2;
constexpr uint32_t kMemoryDisableAa = 1u << 3;
constexpr uint32_t kMemoryLowerRasterScale = 1u << 4;
constexpr uint32_t kMemoryDisableLightingRate = 1u << 5;
constexpr uint32_t kMemorySupportedActions =
    kMemoryDisableTemporalHistory | kMemoryDisableGtao |
    kMemoryForwardPlus | kMemoryDisableAa | kMemoryLowerRasterScale |
    kMemoryDisableLightingRate;
constexpr size_t kMaximumMemoryCandidates = 6;

enum class TransitionReason : uint32_t {
    None = 0,
    OverBudget = 1,
    Recovery = 2,
};

enum class MemoryResult : uint32_t {
    Selected = 0,
    InvalidCandidates = 1,
    MandatoryExceedsBudget = 2,
    OptionalStorageExceedsBudget = 3,
};

struct Settings {
    uint64_t target_frame_time_ns = 0;
    uint32_t window_frames = 0;
    uint32_t overload_windows_to_degrade = 0;
    uint32_t recovery_windows_to_restore = 0;
    uint32_t over_budget_threshold_ppm = 0;
    uint32_t recovery_threshold_ppm = 0;
    uint32_t enabled_actions = 0;
};

struct Stats {
    uint64_t observed_frame_time_ns = 0;
    uint64_t window_p95_ns = 0;
    uint64_t transition_count = 0;
    uint32_t frames_in_window = 0;
    uint32_t overload_windows = 0;
    uint32_t recovery_windows = 0;
    uint32_t quality_level = 0;
    uint32_t quality_level_count = 0;
    uint32_t active_actions = 0;
    TransitionReason last_transition = TransitionReason::None;
    uint32_t reserved = 0;
};

struct MemoryCandidate {
    uint64_t total_bytes = 0;
    uint32_t action_mask = 0;
    uint32_t reserved = 0;
};

struct MemorySelection {
    uint64_t required_bytes = 0;
    uint64_t mandatory_bytes = 0;
    uint32_t action_mask = 0;
    uint32_t candidate_index = 0;
};

bool validateSettings(const Settings& settings) noexcept;
uint32_t actionCount(uint32_t enabledActions) noexcept;
uint32_t actionsForLevel(uint32_t enabledActions, uint32_t level) noexcept;

class Controller {
public:
    bool configure(const Settings& settings) noexcept;
    void reset() noexcept;
    bool observe(uint64_t frameTimeNs) noexcept;

    bool configured() const noexcept { return configured_; }
    uint32_t qualityLevel() const noexcept { return stats_.quality_level; }
    uint32_t activeActions() const noexcept { return stats_.active_actions; }
    const Stats& stats() const noexcept { return stats_; }
    const Settings& settings() const noexcept { return settings_; }

private:
    void completeWindow() noexcept;

    Settings settings_{};
    Stats stats_{};
    std::array<uint64_t, kMaximumWindowFrames> frameTimes_{};
    uint32_t overloadWindowCount_ = 0;
    uint32_t recoveryWindowCount_ = 0;
    bool configured_ = false;
};

MemoryResult selectMemoryCandidate(
    const MemoryCandidate* candidates, size_t candidateCount,
    uint64_t mandatoryBytes, uint64_t budgetBytes,
    MemorySelection& output) noexcept;

} // namespace voodka::engine::render::quality_controller

#endif
