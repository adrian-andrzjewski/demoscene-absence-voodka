#include "water_field.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>
#include <vector>

struct VoodkaWaterFieldState {
    VoodkaWaterFieldConfigV1 config{};
    uint32_t pitch = 0;
    uint32_t rows = 0;
    std::vector<float> plane0;
    std::vector<float> plane1;
    std::vector<float> velocity;
    uint32_t current = 0;
    uint64_t accumulator = 0;
    uint32_t steps = 0;
};

extern "C" uint32_t vk_water_field_valid(const VoodkaWaterFieldConfigV1* config) {
    if (!config || config->version != VK_WATER_FIELD_CONFIG_VERSION_1 ||
        config->struct_size != VK_WATER_FIELD_CONFIG_V1_SIZE)
        return 0;
    if (config->width == 0 || config->height == 0 || config->halo == 0)
        return 0;
    if (!std::isfinite(config->c2) || config->c2 <= 0.0f || config->c2 > 0.5f)
        return 0;
    if (!std::isfinite(config->damping) || config->damping <= 0.0f ||
        config->damping > 1.0f)
        return 0;
    if (config->max_steps_per_call == 0 ||
        config->max_steps_per_call > VK_WATER_FIELD_MAX_STEPS_PER_CALL)
        return 0;
    return 1;
}

extern "C" VoodkaWaterFieldState* vk_water_field_create(
    const VoodkaWaterFieldConfigV1* config) {
    if (!vk_water_field_valid(config)) return nullptr;
    auto* state = new VoodkaWaterFieldState();
    state->config = *config;
    const uint32_t rawPitch =
        static_cast<uint32_t>(config->width) + 2u * config->halo;
    state->pitch = (rawPitch + 15u) & ~15u;
    state->rows = static_cast<uint32_t>(config->height) + 2u * config->halo;
    const std::size_t count = static_cast<std::size_t>(state->pitch) * state->rows;
    state->plane0.assign(count, 0.0f);
    state->plane1.assign(count, 0.0f);
    state->velocity.assign(count, 0.0f);
    return state;
}

extern "C" void vk_water_field_destroy(VoodkaWaterFieldState* state) {
    delete state;
}

namespace {

void mirrorHalo(const VoodkaWaterFieldConfigV1& config, uint32_t pitch,
                uint32_t rows, std::vector<float>& plane,
                std::vector<float>* velocity) {
    const uint32_t halo = config.halo;
    const uint32_t width = config.width;
    const uint32_t height = config.height;
    for (uint32_t row = 0; row < rows; ++row) {
        const uint32_t sourceRow = std::clamp(row, halo, halo + height - 1);
        const uint32_t rowBase = row * pitch;
        const uint32_t sourceRowBase = sourceRow * pitch;
        for (uint32_t column = 0; column < halo; ++column) {
            const uint32_t left = rowBase + column;
            const uint32_t right = rowBase + halo + width + column;
            plane[left] = plane[sourceRowBase + halo];
            plane[right] = plane[sourceRowBase + halo + width - 1];
            if (velocity) {
                (*velocity)[left] = 0.0f;
                (*velocity)[right] = 0.0f;
            }
        }
    }
    for (uint32_t row = 0; row < halo; ++row) {
        for (uint32_t column = 0; column < pitch; ++column) {
            plane[row * pitch + column] = plane[halo * pitch + column];
            plane[(halo + height + row) * pitch + column] =
                plane[(halo + height - 1) * pitch + column];
            if (velocity) {
                (*velocity)[row * pitch + column] = 0.0f;
                (*velocity)[(halo + height + row) * pitch + column] = 0.0f;
            }
        }
    }
}

void stepFieldRows(VoodkaWaterFieldState& state, uint32_t begin, uint32_t end) {
    const VoodkaWaterFieldConfigV1& config = state.config;
    const uint32_t halo = config.halo;
    const std::vector<float>& source = state.current == 0 ? state.plane0 : state.plane1;
    std::vector<float>& target = state.current == 0 ? state.plane1 : state.plane0;
    for (uint32_t row = begin; row < end; ++row) {
        for (uint32_t column = 0; column < config.width; ++column) {
            const uint32_t index = (row + halo) * state.pitch + column + halo;
            const double north = source[index - state.pitch];
            const double south = source[index + state.pitch];
            const double east = source[index + 1];
            const double west = source[index - 1];
            const double center = source[index];
            const double laplacian = north + south + east + west - 4.0 * center;
            const double velocity = (static_cast<double>(state.velocity[index]) +
                                     static_cast<double>(config.c2) * laplacian) *
                                    config.damping;
            state.velocity[index] = static_cast<float>(velocity);
            target[index] = static_cast<float>(center + velocity);
        }
    }
}

void stepField(VoodkaWaterFieldState& state) {
    stepFieldRows(state, 0, state.config.height);
    const VoodkaWaterFieldConfigV1& config = state.config;
    std::vector<float>& target = state.current == 0 ? state.plane1 : state.plane0;
    mirrorHalo(config, state.pitch, state.rows, target, &state.velocity);
    state.current = state.current == 0 ? 1 : 0;
    ++state.steps;
}

}  // namespace

extern "C" uint32_t vk_water_field_advance(VoodkaWaterFieldState* state,
                                           uint32_t retrace_delta,
                                           uint32_t* steps_out) {
    if (!state) return 0;
    state->accumulator += static_cast<uint64_t>(retrace_delta) *
                          VK_WATER_FIELD_ACCUMULATOR_SCALE;
    uint32_t steps = 0;
    while (state->accumulator >= VK_WATER_FIELD_ACCUMULATOR_SCALE &&
           steps < state->config.max_steps_per_call) {
        stepField(*state);
        state->accumulator -= VK_WATER_FIELD_ACCUMULATOR_SCALE;
        ++steps;
    }
    if (state->accumulator >= VK_WATER_FIELD_ACCUMULATOR_SCALE)
        state->accumulator = VK_WATER_FIELD_ACCUMULATOR_SCALE - 1;
    if (steps_out) *steps_out = steps;
    return 1;
}

extern "C" uint32_t vk_water_field_advance_workers(
    VoodkaWaterFieldState* state, uint32_t retrace_delta,
    uint32_t worker_count, uint32_t* steps_out) {
    if (!state || worker_count == 0 || worker_count > 8u) return 0;
    state->accumulator += static_cast<uint64_t>(retrace_delta) *
                          VK_WATER_FIELD_ACCUMULATOR_SCALE;
    uint32_t steps = 0;
    while (state->accumulator >= VK_WATER_FIELD_ACCUMULATOR_SCALE &&
           steps < state->config.max_steps_per_call) {
        std::vector<std::thread> workers;
        workers.reserve(worker_count);
        for (uint32_t worker = 0; worker < worker_count; ++worker) {
            const uint32_t begin = state->config.height * worker / worker_count;
            const uint32_t end = state->config.height * (worker + 1u) / worker_count;
            if (begin >= end) continue;
            workers.emplace_back([state, begin, end] {
                stepFieldRows(*state, begin, end);
            });
        }
        for (auto& worker : workers) worker.join();
        std::vector<float>& target =
            state->current == 0 ? state->plane1 : state->plane0;
        mirrorHalo(state->config, state->pitch, state->rows, target,
                   &state->velocity);
        state->current = state->current == 0 ? 1 : 0;
        ++state->steps;
        state->accumulator -= VK_WATER_FIELD_ACCUMULATOR_SCALE;
        ++steps;
    }
    if (state->accumulator >= VK_WATER_FIELD_ACCUMULATOR_SCALE)
        state->accumulator = VK_WATER_FIELD_ACCUMULATOR_SCALE - 1;
    if (steps_out) *steps_out = steps;
    return 1;
}

extern "C" void vk_water_field_emit_drop(VoodkaWaterFieldState* state,
                                         uint32_t center_x, uint32_t center_y,
                                         float amplitude, uint32_t radius) {
    if (!state || radius == 0 || !std::isfinite(amplitude)) return;
    const uint32_t halo = state->config.halo;
    const int32_t cx = std::clamp(static_cast<int32_t>(center_x), 0,
                                  static_cast<int32_t>(state->config.width) - 1);
    const int32_t cy = std::clamp(static_cast<int32_t>(center_y), 0,
                                  static_cast<int32_t>(state->config.height) - 1);
    const int32_t r = static_cast<int32_t>(radius);
    std::vector<float>& plane = state->current == 0 ? state->plane0 : state->plane1;
    for (int32_t dy = -r; dy <= r; ++dy) {
        const int32_t y = cy + dy;
        if (y < 0 || y >= static_cast<int32_t>(state->config.height)) continue;
        for (int32_t dx = -r; dx <= r; ++dx) {
            const int32_t x = cx + dx;
            if (x < 0 || x >= static_cast<int32_t>(state->config.width)) continue;
            const double d = static_cast<double>(radius);
            const double weight =
                (-static_cast<double>(dx) / (d * d)) *
                std::exp(-0.5 * (static_cast<double>(dx) * dx +
                                 static_cast<double>(dy) * dy) / (d * d));
            const uint32_t index =
                static_cast<uint32_t>(y + static_cast<int32_t>(halo)) * state->pitch +
                static_cast<uint32_t>(x + static_cast<int32_t>(halo));
            plane[index] += static_cast<float>(static_cast<double>(amplitude) * weight);
        }
    }
    mirrorHalo(state->config, state->pitch, state->rows, plane, nullptr);
}

extern "C" float vk_water_field_sample(const VoodkaWaterFieldState* state,
                                       float x, float y) {
    if (!state) return 0.0f;
    const double maxX = static_cast<double>(state->config.width - 1);
    const double maxY = static_cast<double>(state->config.height - 1);
    const double fx = std::clamp(static_cast<double>(x), 0.0, maxX);
    const double fy = std::clamp(static_cast<double>(y), 0.0, maxY);
    const uint32_t x0 = static_cast<uint32_t>(std::floor(fx));
    const uint32_t y0 = static_cast<uint32_t>(std::floor(fy));
    const uint32_t x1 = std::min(x0 + 1u, static_cast<uint32_t>(state->config.width - 1));
    const uint32_t y1 = std::min(y0 + 1u, static_cast<uint32_t>(state->config.height - 1));
    const double tx = fx - static_cast<double>(x0);
    const double ty = fy - static_cast<double>(y0);
    const std::vector<float>& plane =
        state->current == 0 ? state->plane0 : state->plane1;
    const uint32_t halo = state->config.halo;
    const double top =
        plane[(y0 + halo) * state->pitch + x0 + halo] * (1.0 - tx) +
        plane[(y0 + halo) * state->pitch + x1 + halo] * tx;
    const double bottom =
        plane[(y1 + halo) * state->pitch + x0 + halo] * (1.0 - tx) +
        plane[(y1 + halo) * state->pitch + x1 + halo] * tx;
    return static_cast<float>(top * (1.0 - ty) + bottom * ty);
}

extern "C" const float* vk_water_field_height(const VoodkaWaterFieldState* state) {
    if (!state) return nullptr;
    return state->current == 0 ? state->plane0.data() : state->plane1.data();
}

extern "C" uint32_t vk_water_field_width(const VoodkaWaterFieldState* state) {
    return state ? state->config.width : 0;
}

extern "C" uint32_t vk_water_field_height_cells(const VoodkaWaterFieldState* state) {
    return state ? state->config.height : 0;
}

extern "C" uint32_t vk_water_field_halo(const VoodkaWaterFieldState* state) {
    return state ? state->config.halo : 0;
}

extern "C" uint32_t vk_water_field_row_stride(const VoodkaWaterFieldState* state) {
    return state ? state->pitch : 0;
}

extern "C" uint64_t vk_water_field_memory_bytes(const VoodkaWaterFieldState* state) {
    if (!state) return 0;
    return static_cast<uint64_t>(state->pitch) * state->rows * 3u * sizeof(float);
}

extern "C" uint32_t vk_water_field_steps(const VoodkaWaterFieldState* state) {
    return state ? state->steps : 0;
}

extern "C" uint64_t vk_water_field_hash(const VoodkaWaterFieldState* state) {
    if (!state) return 0;
    const std::vector<float>& plane =
        state->current == 0 ? state->plane0 : state->plane1;
    uint64_t hash = 1469598103934665603ull;
    for (float value : plane) {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof bits);
        hash ^= bits;
        hash *= 1099511628211ull;
    }
    return hash;
}
