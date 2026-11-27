#include "water_tiers.h"

#include <cstdint>
#include <cstdio>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.tiers: %s\n", message);
    return condition;
}

}  // namespace

int main() {
    VoodkaWaterTierPolicyV1 core{};
    if (!expect(vk_water_tier_policy(VK_WATER_TIER_CORE, &core) == 1 &&
                    core.reflection_default == 0 &&
                    core.caustics_default == 0 && core.fft_default == 0 &&
                    core.extra_memory_budget == VK_WATER_TIER_BUDGET_CORE &&
                    core.max_fft_resolution == 0,
                "core tier defaults changed"))
        return 1;
    VoodkaWaterTierPolicyV1 ultra{};
    if (!expect(vk_water_tier_policy(VK_WATER_TIER_ULTRA, &ultra) == 1 &&
                    ultra.reflection_default == 0 &&
                    ultra.caustics_default == 0 && ultra.fft_default == 0 &&
                    ultra.extra_memory_budget == VK_WATER_TIER_BUDGET_ULTRA &&
                    ultra.max_fft_resolution == 64,
                "ultra tier defaults changed"))
        return 1;
    if (!expect(vk_water_tier_policy(99, &ultra) == 0,
                "unknown tier accepted"))
        return 1;
    std::printf("water.tiers: core/high/ultra budgets=%u/%u/%u optional "
                "tiers off by default; ultra FFT cap=64\n",
                VK_WATER_TIER_BUDGET_CORE, VK_WATER_TIER_BUDGET_HIGH,
                VK_WATER_TIER_BUDGET_ULTRA);
    return 0;
}
