#include "water_tiers.h"

extern "C" uint32_t vk_water_tier_policy(uint32_t tier,
                                         VoodkaWaterTierPolicyV1* policy) {
    if (!policy) return 0;
    VoodkaWaterTierPolicyV1 result{};
    switch (tier) {
        case VK_WATER_TIER_CORE:
            result.extra_memory_budget = VK_WATER_TIER_BUDGET_CORE;
            result.max_fft_resolution = 0;
            break;
        case VK_WATER_TIER_HIGH:
            result.extra_memory_budget = VK_WATER_TIER_BUDGET_HIGH;
            result.max_fft_resolution = 0;
            break;
        case VK_WATER_TIER_ULTRA:
            result.extra_memory_budget = VK_WATER_TIER_BUDGET_ULTRA;
            result.max_fft_resolution = 64;
            break;
        default:
            return 0;
    }
    result.tier = static_cast<uint16_t>(tier);
    result.reflection_default = 0;
    result.caustics_default = 0;
    result.fft_default = 0;
    *policy = result;
    return 1;
}
