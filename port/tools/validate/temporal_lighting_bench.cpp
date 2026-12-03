#include "temporal_lighting.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace temporal = voodka::engine::render::temporal_lighting;
using Clock = std::chrono::steady_clock;
constexpr uint32_t kTrialCount = 15;
constexpr uint32_t kWidth = 320;
constexpr uint32_t kHeight = 200;

struct Timing {
    double p50Ms = 0.0;
    double maxMs = 0.0;
};

template <typename Function>
bool measure(Function&& function, Timing& timing, double& checksum) {
    std::array<double, kTrialCount> elapsed{};
    checksum = 0.0;
    for (uint32_t trial = 0; trial < kTrialCount; ++trial) {
        double trialChecksum = 0.0;
        const auto start = Clock::now();
        if (!function(trialChecksum)) return false;
        const auto stop = Clock::now();
        elapsed[trial] =
            std::chrono::duration<double, std::milli>(stop - start).count();
        checksum += trialChecksum;
    }
    std::sort(elapsed.begin(), elapsed.end());
    timing.p50Ms = elapsed[kTrialCount / 2u];
    timing.maxMs = elapsed.back();
    return std::isfinite(checksum);
}

int main() {
    const size_t count = static_cast<size_t>(kWidth) * kHeight;
    const temporal::FrameKey key{kWidth, kHeight, 7, 11, 13, 17, 19, 23};
    const temporal::Settings settings{};
    temporal::HistoryMetadata metadata{key, 1, {}};
    std::vector<temporal::CurrentPixel> current(count);
    std::vector<temporal::HistoryPixel> previous(count);
    std::vector<temporal::ResolvedPixel> resolved(count);
    std::vector<temporal::HistoryPixel> next(count);

    uint32_t random = 0x9e3779b9u;
    for (size_t index = 0; index < count; ++index) {
        random = random * 1664525u + 1013904223u;
        const float value = static_cast<float>(random >> 8u) /
                            static_cast<float>(0x00ffffffu);
        temporal::CurrentPixel& sample = current[index];
        sample.radiance_linear_rgb[0] = value * 4.0f;
        sample.radiance_linear_rgb[1] = value * 2.0f;
        sample.radiance_linear_rgb[2] = value;
        sample.shadow_visibility = 0.25f + value * 0.75f;
        sample.view_depth_m = 1.0f + static_cast<float>(index % 127u) * 0.25f;
        sample.normal_world[2] = 1.0f;
        sample.instance_id = 1u + index / 256u;
        sample.primitive_id = 1u + index / 4u;
        sample.geometry_revision = 5;
        sample.valid = 1;

        temporal::HistoryPixel& old = previous[index];
        old.radiance_linear_rgb[0] = sample.radiance_linear_rgb[0] * 0.95f;
        old.radiance_linear_rgb[1] = sample.radiance_linear_rgb[1] * 0.95f;
        old.radiance_linear_rgb[2] = sample.radiance_linear_rgb[2] * 0.95f;
        old.shadow_visibility = sample.shadow_visibility * 0.95f;
        old.view_depth_m = sample.view_depth_m;
        old.normal_world[2] = 1.0f;
        old.instance_id = sample.instance_id;
        old.primitive_id = sample.primitive_id;
        old.geometry_revision = sample.geometry_revision;
        old.age = 4;
        old.valid = 1;
    }

    temporal::FrameContext reusableContext{};
    if (!temporal::prepareFrame(previous.data(), previous.size(), &metadata,
                                key, settings, reusableContext)) {
        std::fputs("temporal shadow-reuse context setup failed\n", stderr);
        return 1;
    }
    Timing reusableTiming{};
    double reusableChecksum = 0.0;
    if (!measure([&](double& trialChecksum) {
            trialChecksum = 0.0;
            uint64_t reused = 0;
            for (size_t index = 0; index < count; ++index) {
                const temporal::HistoryPixel* history = nullptr;
                if (!temporal::findReusableHistory(
                        reusableContext, current[index],
                        static_cast<uint32_t>(index % kWidth),
                        static_cast<uint32_t>(index / kWidth), history) ||
                    !history)
                    return false;
                ++reused;
                trialChecksum += history->shadow_visibility;
            }
            return reused == count;
        }, reusableTiming, reusableChecksum)) {
        std::fputs("temporal shadow-reuse benchmark failed\n", stderr);
        return 1;
    }

    Timing warmTiming{};
    double warmChecksum = 0.0;
    if (!measure([&](double& trialChecksum) {
            temporal::Stats stats{};
            if (temporal::processRange(
                    current.data(), count, previous.data(), count, &metadata,
                    key, settings, 0, count, resolved.data(), count,
                    next.data(), count, stats) != temporal::Result::Success)
                return false;
            trialChecksum = 0.0;
            for (size_t index = 0; index < count; index += 127u)
                trialChecksum += resolved[index].radiance_linear_rgb[0] +
                                 resolved[index].shadow_visibility;
            return stats.reused == count;
        }, warmTiming, warmChecksum)) {
        std::fputs("temporal lighting benchmark failed\n", stderr);
        return 1;
    }

    Timing resetTiming{};
    double resetChecksum = 0.0;
    temporal::HistoryMetadata invalidMetadata{};
    if (!measure([&](double& trialChecksum) {
            temporal::Stats stats{};
            if (temporal::processRange(
                    current.data(), count, previous.data(), count,
                    &invalidMetadata, key, settings, 0, count,
                    resolved.data(), count, next.data(), count, stats) !=
                temporal::Result::Success)
                return false;
            trialChecksum = 0.0;
            for (size_t index = 0; index < count; index += 127u)
                trialChecksum += resolved[index].radiance_linear_rgb[0] +
                                 resolved[index].shadow_visibility;
            return stats.reused == 0;
        }, resetTiming, resetChecksum)) {
        std::fputs("temporal reset benchmark failed\n", stderr);
        return 1;
    }

    size_t historyBytes = 0;
    size_t fullHdBytes = 0;
    size_t fourKBytes = 0;
    if (!temporal::requiredHistoryBytes(kWidth, kHeight, historyBytes) ||
        !temporal::requiredHistoryBytes(1920, 1080, fullHdBytes) ||
        !temporal::requiredHistoryBytes(3840, 2160, fourKBytes))
        return 1;
    const uint64_t totalCurrentSamples =
        static_cast<uint64_t>(count) * kTrialCount;
    std::printf(
        "temporal_lighting_%ux%u samples=%llu p50/max=%.3f/%.3f ms "
        "ns_per_sample=%.1f history_bytes=%zu checksum=%.6f\n",
        kWidth, kHeight,
        static_cast<unsigned long long>(totalCurrentSamples),
        warmTiming.p50Ms, warmTiming.maxMs,
        warmTiming.p50Ms * 1.0e6 / count, historyBytes, warmChecksum);
    std::printf(
        "temporal_history_reset_%ux%u p50/max=%.3f/%.3f ms "
        "ns_per_sample=%.1f checksum=%.6f\n",
        kWidth, kHeight, resetTiming.p50Ms, resetTiming.maxMs,
        resetTiming.p50Ms * 1.0e6 / count, resetChecksum);
    std::printf(
        "temporal_shadow_history_lookup_%ux%u p50/max=%.3f/%.3f ms "
        "ns_per_sample=%.1f reused=%zu checksum=%.6f\n",
        kWidth, kHeight, reusableTiming.p50Ms, reusableTiming.maxMs,
        reusableTiming.p50Ms * 1.0e6 / count, count, reusableChecksum);
    std::printf("history_bytes_1920x1080=%zu history_bytes_3840x2160=%zu\n",
                fullHdBytes, fourKBytes);
    return 0;
}
