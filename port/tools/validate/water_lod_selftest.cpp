#include "water_lod.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.lod: %s\n", message);
    return condition;
}

VoodkaWaterLodConfigV1 makeConfig(uint32_t cap) {
    VoodkaWaterLodConfigV1 config{};
    config.version = VK_WATER_LOD_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_LOD_CONFIG_V1_SIZE;
    config.max_depth = VK_WATER_LOD_MAX_DEPTH;
    config.field_width = 128;
    config.field_height = 128;
    config.max_triangles = cap;
    config.error_threshold = 0.01f;
    return config;
}

std::vector<float> makeHeights() {
    std::vector<float> heights(128u * 128u);
    for (uint32_t y = 0; y < 128; ++y) {
        for (uint32_t x = 0; x < 128; ++x) {
            const double fx = static_cast<double>(x);
            const double fy = static_cast<double>(y);
            double value = std::sin(fx * 0.06) + std::cos(fy * 0.05);
            if (x > 64 && x < 96 && y > 64 && y < 96)
                value += 3.0 * std::sin(fx * 0.9) * std::cos(fy * 0.8);
            heights[y * 128u + x] = static_cast<float>(value);
        }
    }
    return heights;
}

}  // namespace

int main() {
    const auto heights = makeHeights();
    VoodkaWaterLodState* baseline = nullptr;
    for (uint32_t workers : {1u, 2u, 4u, 8u}) {
        VoodkaWaterLodState* state =
            vk_water_lod_build(&makeConfig(12000), heights.data(), workers);
        if (!expect(state != nullptr, "LOD build failed")) return 1;
        if (!expect(vk_water_lod_triangle_count(state) <= 12000,
                    "triangle cap exceeded"))
            return 1;
        if (!expect(vk_water_lod_max_depth(state) > 0,
                    "refinement did not occur"))
            return 1;
        if (!expect(vk_water_lod_skirt_count(state) > 0,
                    "no skirts generated"))
            return 1;
        for (uint32_t y = 0; y < 128; ++y) {
            for (uint32_t x = 0; x < 128; ++x) {
                const uint32_t depth = vk_water_lod_depth_at(state, x, y);
                if (x + 1u < 128 &&
                    !expect(std::abs(static_cast<int32_t>(depth) -
                                     static_cast<int32_t>(vk_water_lod_depth_at(
                                         state, x + 1u, y))) <= 1,
                            "2:1 balance violated on x edge"))
                    return 1;
                if (y + 1u < 128 &&
                    !expect(std::abs(static_cast<int32_t>(depth) -
                                     static_cast<int32_t>(vk_water_lod_depth_at(
                                         state, x, y + 1u))) <= 1,
                            "2:1 balance violated on y edge"))
                    return 1;
            }
        }
        if (!baseline) {
            baseline = state;
            continue;
        }
        if (!expect(vk_water_lod_hash(state) == vk_water_lod_hash(baseline) &&
                        vk_water_lod_triangle_count(state) ==
                            vk_water_lod_triangle_count(baseline),
                    "LOD hash depends on worker count"))
            return 1;
        vk_water_lod_destroy(state);
    }
    VoodkaWaterLodState* repeat =
        vk_water_lod_build(&makeConfig(12000), heights.data(), 4);
    if (!expect(repeat && vk_water_lod_hash(repeat) == vk_water_lod_hash(baseline),
                "LOD build is not deterministic"))
        return 1;
    VoodkaWaterLodState* capped =
        vk_water_lod_build(&makeConfig(512), heights.data(), 1);
    if (!expect(capped && vk_water_lod_triangle_count(capped) <= 512,
                "small cap was not enforced"))
        return 1;
    std::printf("water.lod: worker-stable hash %016llx, %u triangles, %u skirts, "
                "balanced edges, caps enforced\n",
                static_cast<unsigned long long>(vk_water_lod_hash(baseline)),
                vk_water_lod_triangle_count(baseline),
                vk_water_lod_skirt_count(baseline));
    vk_water_lod_destroy(repeat);
    vk_water_lod_destroy(capped);
    vk_water_lod_destroy(baseline);
    return 0;
}
