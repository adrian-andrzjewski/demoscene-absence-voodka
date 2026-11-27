#include "water_lod.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

struct VoodkaWaterLodState {
    VoodkaWaterLodConfigV1 config{};
    std::vector<uint8_t> baseDepth;
    std::vector<uint8_t> fineDepth;
    uint32_t leaves = 0;
    uint32_t skirts = 0;
    uint32_t maxDepth = 0;
    uint64_t hash = 0;
};

namespace {

uint32_t cellHash(uint32_t x, uint32_t y, uint32_t depth) {
    uint32_t value = x * 73856093u ^ y * 19349663u ^ depth * 83492791u;
    value ^= value >> 16;
    value *= 2246822519u;
    return value;
}

void buildFineDepth(VoodkaWaterLodState& state) {
    const uint32_t ratio = state.config.field_width / VK_WATER_LOD_BASE_CELLS;
    state.fineDepth.assign(state.config.field_width * state.config.field_height, 0);
    for (uint32_t y = 0; y < state.config.field_height; ++y) {
        for (uint32_t x = 0; x < state.config.field_width; ++x) {
            state.fineDepth[y * state.config.field_width + x] =
                state.baseDepth[(y / ratio) * VK_WATER_LOD_BASE_CELLS +
                                (x / ratio)];
        }
    }
}

uint32_t refineForBalance(VoodkaWaterLodState& state) {
    const uint32_t width = state.config.field_width;
    const uint32_t height = state.config.field_height;
    uint32_t changes = 0;
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const uint32_t index = y * width + x;
            const uint32_t depth = state.fineDepth[index];
            const uint32_t right = state.fineDepth[y * width + std::min(x + 1u, width - 1u)];
            const uint32_t below = state.fineDepth[std::min(y + 1u, height - 1u) * width + x];
            const uint32_t largest = std::max(right, below);
            if (largest <= depth + 1u) continue;
            const uint32_t ratio = width / VK_WATER_LOD_BASE_CELLS;
            const uint32_t baseIndex = (y / ratio) * VK_WATER_LOD_BASE_CELLS + (x / ratio);
            if (state.baseDepth[baseIndex] < state.config.max_depth) {
                ++state.baseDepth[baseIndex];
                ++changes;
            }
        }
    }
    if (changes) buildFineDepth(state);
    return changes;
}

void finalize(VoodkaWaterLodState& state, uint32_t workerCount) {
    buildFineDepth(state);
    state.leaves = 0;
    state.skirts = 0;
    state.maxDepth = 0;
    const uint32_t width = state.config.field_width;
    const uint32_t height = state.config.field_height;
    uint64_t hash = 1469598103934665603ull;
    const uint32_t workers = std::max(1u, workerCount);
    for (uint32_t bucket = 0; bucket < workers; ++bucket) {
        for (uint32_t index = bucket; index < state.baseDepth.size();
             index += workers) {
            const uint32_t depth = state.baseDepth[index];
            state.leaves += 1u << (2u * depth);
            state.maxDepth = std::max(state.maxDepth, depth);
        }
    }
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const uint32_t depth = state.fineDepth[y * width + x];
            if (x + 1u < width &&
                state.fineDepth[y * width + x + 1u] < depth)
                state.skirts += 2u;
            if (y + 1u < height &&
                state.fineDepth[(y + 1u) * width + x] < depth)
                state.skirts += 2u;
            hash ^= (static_cast<uint64_t>(x) << 32) | y;
            hash *= 1099511628211ull;
            hash ^= depth;
            hash *= 1099511628211ull;
        }
    }
    for (uint8_t depth : state.baseDepth) {
        hash ^= depth;
        hash *= 1099511628211ull;
    }
    state.hash = hash;
}

uint32_t triangleCount(const VoodkaWaterLodState& state) {
    return state.leaves * 2u + state.skirts;
}

}  // namespace

extern "C" VoodkaWaterLodState* vk_water_lod_build(
    const VoodkaWaterLodConfigV1* config, const float* heights,
    uint32_t workerCount) {
    if (!config || !heights ||
        config->version != VK_WATER_LOD_CONFIG_VERSION_1 ||
        config->struct_size != VK_WATER_LOD_CONFIG_V1_SIZE ||
        config->field_width == 0 || config->field_height == 0 ||
        config->field_width % VK_WATER_LOD_BASE_CELLS != 0 ||
        config->max_depth > VK_WATER_LOD_MAX_DEPTH)
        return nullptr;
    auto* state = new VoodkaWaterLodState();
    state->config = *config;
    const uint32_t total = VK_WATER_LOD_BASE_CELLS * VK_WATER_LOD_BASE_CELLS;
    state->baseDepth.assign(total, 0);
    float threshold = config->error_threshold;
    for (uint32_t attempt = 0; attempt < 8u; ++attempt) {
        std::fill(state->baseDepth.begin(), state->baseDepth.end(), 0);
        const uint32_t workers = std::max(1u, workerCount);
        for (uint32_t bucket = 0; bucket < workers; ++bucket) {
            for (uint32_t index = bucket; index < total; index += workers) {
                const uint32_t bx = index % VK_WATER_LOD_BASE_CELLS;
                const uint32_t by = index / VK_WATER_LOD_BASE_CELLS;
                uint32_t chosen = 0;
                for (uint32_t depth = 1; depth <= config->max_depth; ++depth) {
                    const uint32_t step =
                        VK_WATER_LOD_BASE_CELLS >> depth;
                    const uint32_t x0 = bx * (VK_WATER_LOD_BASE_CELLS >> config->max_depth);
                    const uint32_t y0 = by * (VK_WATER_LOD_BASE_CELLS >> config->max_depth);
                    const uint32_t centerX = x0 + step;
                    const uint32_t centerY = y0 + step;
                    const auto sample = [&](int32_t sx, int32_t sy) {
                        const uint32_t cx = static_cast<uint32_t>(
                            std::clamp<int32_t>(sx, 0,
                                                static_cast<int32_t>(config->field_width) - 1));
                        const uint32_t cy = static_cast<uint32_t>(
                            std::clamp<int32_t>(sy, 0,
                                                static_cast<int32_t>(config->field_height) - 1));
                        return heights[cy * config->field_width + cx];
                    };
                    const int32_t ix = static_cast<int32_t>(centerX);
                    const int32_t iy = static_cast<int32_t>(centerY);
                    const float center = sample(ix, iy);
                    const float north = sample(ix, iy - static_cast<int32_t>(step));
                    const float south = sample(ix, iy + static_cast<int32_t>(step));
                    const float west = sample(ix - static_cast<int32_t>(step), iy);
                    const float east = sample(ix + static_cast<int32_t>(step), iy);
                    const float curvature = std::max(
                        {std::fabs(north - center), std::fabs(south - center),
                         std::fabs(west - center), std::fabs(east - center)});
                    const float error = curvature / static_cast<float>(1u << depth);
                    const uint32_t tie = cellHash(bx, by, depth) & 7u;
                    if (error > threshold || (error > threshold * 0.8f && tie == 0))
                        chosen = depth;
                    else
                        break;
                }
                state->baseDepth[index] = static_cast<uint8_t>(chosen);
            }
        }
        buildFineDepth(*state);
        uint32_t balancePasses = 0;
        while (refineForBalance(*state) != 0 && balancePasses < 8u)
            ++balancePasses;
        finalize(*state, workerCount);
        if (triangleCount(*state) <= config->max_triangles) break;
        threshold *= 1.5f;
    }
    if (triangleCount(*state) > config->max_triangles) {
        std::fill(state->baseDepth.begin(), state->baseDepth.end(), 0);
        finalize(*state, workerCount);
    }
    return state;
}

extern "C" void vk_water_lod_destroy(VoodkaWaterLodState* state) {
    delete state;
}

extern "C" uint32_t vk_water_lod_triangle_count(const VoodkaWaterLodState* state) {
    return state ? triangleCount(*state) : 0;
}

extern "C" uint32_t vk_water_lod_skirt_count(const VoodkaWaterLodState* state) {
    return state ? state->skirts : 0;
}

extern "C" uint32_t vk_water_lod_max_depth(const VoodkaWaterLodState* state) {
    return state ? state->maxDepth : 0;
}

extern "C" uint32_t vk_water_lod_depth_at(const VoodkaWaterLodState* state,
                                          uint32_t fine_x, uint32_t fine_y) {
    if (!state || fine_x >= state->config.field_width ||
        fine_y >= state->config.field_height)
        return 0;
    return state->fineDepth[fine_y * state->config.field_width + fine_x];
}

extern "C" uint64_t vk_water_lod_hash(const VoodkaWaterLodState* state) {
    return state ? state->hash : 0;
}
