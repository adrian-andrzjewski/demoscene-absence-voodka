#include "quality_controller.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>

namespace {

using namespace voodka::engine::render::quality_controller;

constexpr uint32_t kTrialCount = 9;
constexpr uint64_t kPolicyFramesPerTrial = 500'000;
constexpr uint64_t kMemoryDecisionsPerTrial = 1'000'000;

struct TrialResult {
    uint64_t elapsedNanoseconds = 0;
    uint64_t checksum = 0;
};

uint64_t percentile(std::array<uint64_t, kTrialCount> values,
                    uint32_t percentileValue) {
    std::sort(values.begin(), values.end());
    const size_t index = (values.size() - 1u) * percentileValue / 100u;
    return values[index];
}

TrialResult runPolicyTrial(uint32_t trial) {
    Settings settings{};
    settings.target_frame_time_ns = 16'666'667;
    settings.window_frames = 16;
    settings.overload_windows_to_degrade = 2;
    settings.recovery_windows_to_restore = 3;
    settings.over_budget_threshold_ppm = 1'080'000;
    settings.recovery_threshold_ppm = 820'000;
    settings.enabled_actions = kSupportedActions;

    Controller controller;
    if (!controller.configure(settings)) return {};

    uint64_t checksum = 0;
    const auto start = std::chrono::steady_clock::now();
    for (uint64_t frame = 0; frame < kPolicyFramesPerTrial; ++frame) {
        const uint32_t phase = static_cast<uint32_t>((frame + trial) & 63u);
        const uint64_t frameTimeNs = phase < 20u
            ? 18'500'000u
            : phase < 40u ? 15'000'000u : 12'500'000u;
        controller.observe(frameTimeNs);
        const Stats& stats = controller.stats();
        checksum = checksum * 33u + stats.quality_level;
        checksum ^= stats.window_p95_ns + stats.transition_count;
    }
    const auto end = std::chrono::steady_clock::now();
    return {
        static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                end - start).count()),
        checksum ^ controller.stats().transition_count,
    };
}

TrialResult runMemoryTrial() {
    constexpr std::array<MemoryCandidate, 4> candidates{{
        {8u * 1024u * 1024u, 0, 0},
        {6u * 1024u * 1024u, kMemoryDisableTemporalHistory, 0},
        {4u * 1024u * 1024u,
         kMemoryDisableTemporalHistory | kMemoryDisableGtao, 0},
        {2u * 1024u * 1024u,
         kMemoryDisableTemporalHistory | kMemoryDisableGtao |
             kMemoryForwardPlus,
         0},
    }};
    constexpr uint64_t kMandatoryBytes = 2u * 1024u * 1024u;
    constexpr uint64_t kBudgetBytes = 5u * 1024u * 1024u;

    uint64_t checksum = 0;
    MemorySelection selection{};
    const auto start = std::chrono::steady_clock::now();
    for (uint64_t iteration = 0;
         iteration < kMemoryDecisionsPerTrial; ++iteration) {
        const uint64_t varyingBudget = kBudgetBytes +
            ((iteration & 1u) ? 0u : 512u * 1024u);
        const MemoryResult result = selectMemoryCandidate(
            candidates.data(), candidates.size(), kMandatoryBytes,
            varyingBudget, selection);
        if (result != MemoryResult::Selected) return {};
        checksum += selection.required_bytes + selection.action_mask +
                    selection.candidate_index;
    }
    const auto end = std::chrono::steady_clock::now();
    return {
        static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                end - start).count()),
        checksum,
    };
}

void printResult(const char* label,
                 const std::array<TrialResult, kTrialCount>& trials,
                 uint64_t operationsPerTrial) {
    std::array<uint64_t, kTrialCount> perOperation{};
    uint64_t checksum = 0;
    for (size_t trial = 0; trial < trials.size(); ++trial) {
        perOperation[trial] = trials[trial].elapsedNanoseconds /
                              operationsPerTrial;
        checksum ^= trials[trial].checksum + trial;
    }
    std::printf(
        "[quality_controller_bench] %s trials=%u operations/trial=%llu "
        "ns/op p50=%llu p95=%llu max=%llu checksum=%llu\n",
        label, kTrialCount,
        static_cast<unsigned long long>(operationsPerTrial),
        static_cast<unsigned long long>(percentile(perOperation, 50)),
        static_cast<unsigned long long>(percentile(perOperation, 95)),
        static_cast<unsigned long long>(
            *std::max_element(perOperation.begin(), perOperation.end())),
        static_cast<unsigned long long>(checksum));
}

} // namespace

int main() {
    std::array<TrialResult, kTrialCount> policyTrials{};
    std::array<TrialResult, kTrialCount> memoryTrials{};
    for (uint32_t trial = 0; trial < kTrialCount; ++trial) {
        policyTrials[trial] = runPolicyTrial(trial);
        memoryTrials[trial] = runMemoryTrial();
        if (policyTrials[trial].elapsedNanoseconds == 0 ||
            memoryTrials[trial].elapsedNanoseconds == 0)
            return 1;
    }
    printResult("window_observe", policyTrials, kPolicyFramesPerTrial);
    printResult("memory_candidate", memoryTrials,
                kMemoryDecisionsPerTrial);
    return 0;
}
