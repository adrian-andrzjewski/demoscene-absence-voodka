#include "water_underwater.h"

#include <algorithm>
#include <cmath>

extern "C" float vk_water_underwater_factor(
    const VoodkaWaterUnderwaterConfigV1* config, float cameraHeight,
    float surfaceHeight, float previousFactor) {
    if (!config || config->version != VK_WATER_UNDERWATER_CONFIG_VERSION_1 ||
        config->struct_size != VK_WATER_UNDERWATER_CONFIG_V1_SIZE ||
        !std::isfinite(cameraHeight) || !std::isfinite(surfaceHeight) ||
        config->hysteresis < 0.0f || config->transition_band <= 0.0f)
        return previousFactor;
    const float delta = cameraHeight - surfaceHeight;
    float target = previousFactor;
    if (delta > config->hysteresis) target = 0.0f;
    if (delta < -config->hysteresis) target = 1.0f;
    return std::clamp(previousFactor + (target - previousFactor) * 0.25f,
                      0.0f, 1.0f);
}
