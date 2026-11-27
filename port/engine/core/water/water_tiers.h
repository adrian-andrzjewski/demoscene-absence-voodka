#ifndef VOODKA_WATER_TIERS_H
#define VOODKA_WATER_TIERS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_TIER_CORE = 1,
    VK_WATER_TIER_HIGH = 2,
    VK_WATER_TIER_ULTRA = 3,
    VK_WATER_TIER_BUDGET_CORE = 4096,
    VK_WATER_TIER_BUDGET_HIGH = 16384,
    VK_WATER_TIER_BUDGET_ULTRA = 49152
};

typedef struct VoodkaWaterTierPolicyV1 {
    uint16_t tier;
    uint16_t reflection_default;
    uint16_t caustics_default;
    uint16_t fft_default;
    uint32_t extra_memory_budget;
    uint32_t max_fft_resolution;
} VoodkaWaterTierPolicyV1;

uint32_t vk_water_tier_policy(uint32_t tier, VoodkaWaterTierPolicyV1* policy);

#ifdef __cplusplus
static_assert(sizeof(VoodkaWaterTierPolicyV1) == 16, "water tier policy size");
#endif

#ifdef __cplusplus
}
#endif

#endif
