#include "water_caustics.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

struct VoodkaWaterCausticsState {
    VoodkaWaterCausticsConfigV1 config{};
    std::vector<float> field;
    uint32_t lastUpdate = 0xffffffffu;
};

extern "C" uint32_t vk_water_caustics_valid(
    const VoodkaWaterCausticsConfigV1* config) {
    if (!config || config->version != VK_WATER_CAUSTICS_CONFIG_VERSION_1 ||
        config->struct_size != VK_WATER_CAUSTICS_CONFIG_V1_SIZE)
        return 0;
    if (config->field_width == 0 || config->field_height == 0 ||
        config->update_period == 0 || !std::isfinite(config->gain) ||
        config->gain < 0.0f || config->gain > 1.0f)
        return 0;
    return 1;
}

extern "C" VoodkaWaterCausticsState* vk_water_caustics_create(
    const VoodkaWaterCausticsConfigV1* config) {
    if (!vk_water_caustics_valid(config)) return nullptr;
    auto* state = new VoodkaWaterCausticsState();
    state->config = *config;
    state->field.assign(VK_WATER_CAUSTICS_ENTRIES, 1.0f);
    return state;
}

extern "C" void vk_water_caustics_destroy(VoodkaWaterCausticsState* state) {
    delete state;
}

extern "C" uint32_t vk_water_caustics_update(VoodkaWaterCausticsState* state,
                                             const float* heights,
                                             uint32_t tick) {
    if (!state || !heights) return 0;
    if (state->lastUpdate != 0xffffffffu &&
        tick - state->lastUpdate < state->config.update_period)
        return 1;
    state->lastUpdate = tick;
    const uint32_t width = state->config.field_width;
    const uint32_t height = state->config.field_height;
    for (uint32_t y = 0; y < VK_WATER_CAUSTICS_HEIGHT; ++y) {
        const uint32_t fy = std::min(
            static_cast<uint32_t>(static_cast<std::uint64_t>(y) * height /
                                  VK_WATER_CAUSTICS_HEIGHT),
            height - 1u);
        for (uint32_t x = 0; x < VK_WATER_CAUSTICS_WIDTH; ++x) {
            const uint32_t fx = std::min(
                static_cast<uint32_t>(static_cast<std::uint64_t>(x) * width /
                                      VK_WATER_CAUSTICS_WIDTH),
                width - 1u);
            const std::size_t center =
                static_cast<std::size_t>(fy) * width + fx;
            const float north =
                heights[(std::max(fy, 1u) - 1u) * width + fx];
            const float south =
                heights[(std::min(fy + 1u, height - 1u)) * width + fx];
            const float west =
                heights[fy * width + (std::max(fx, 1u) - 1u)];
            const float east =
                heights[fy * width + std::min(fx + 1u, width - 1u)];
            const double laplacian = static_cast<double>(north + south + west +
                                                         east) -
                                     4.0 * heights[center];
            const double focus = std::clamp(
                1.0 + state->config.gain * laplacian * 0.05, 0.0, 2.0);
            const std::size_t index =
                static_cast<std::size_t>(y) * VK_WATER_CAUSTICS_WIDTH + x;
            state->field[index] = static_cast<float>(
                state->field[index] * 0.8 + focus * 0.2);
        }
    }
    return 1;
}

extern "C" float vk_water_caustics_sample(
    const VoodkaWaterCausticsState* state, double u, double v) {
    if (!state) return 1.0f;
    const double x = std::clamp(u, 0.0,
                                static_cast<double>(VK_WATER_CAUSTICS_WIDTH - 1u));
    const double y = std::clamp(v, 0.0,
                                static_cast<double>(VK_WATER_CAUSTICS_HEIGHT - 1u));
    const uint32_t x0 = static_cast<uint32_t>(std::floor(x));
    const uint32_t y0 = static_cast<uint32_t>(std::floor(y));
    const uint32_t x1 = std::min(x0 + 1u, VK_WATER_CAUSTICS_WIDTH - 1u);
    const uint32_t y1 = std::min(y0 + 1u, VK_WATER_CAUSTICS_HEIGHT - 1u);
    const double tx = x - x0;
    const double ty = y - y0;
    const float top =
        state->field[y0 * VK_WATER_CAUSTICS_WIDTH + x0] *
            static_cast<float>(1.0 - tx) +
        state->field[y0 * VK_WATER_CAUSTICS_WIDTH + x1] * static_cast<float>(tx);
    const float bottom =
        state->field[y1 * VK_WATER_CAUSTICS_WIDTH + x0] *
            static_cast<float>(1.0 - tx) +
        state->field[y1 * VK_WATER_CAUSTICS_WIDTH + x1] * static_cast<float>(tx);
    return top * static_cast<float>(1.0 - ty) + bottom * static_cast<float>(ty);
}

extern "C" uint64_t vk_water_caustics_hash(
    const VoodkaWaterCausticsState* state) {
    if (!state) return 0;
    uint64_t hash = 1469598103934665603ull;
    for (float value : state->field) {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof bits);
        hash ^= bits;
        hash *= 1099511628211ull;
    }
    return hash;
}
