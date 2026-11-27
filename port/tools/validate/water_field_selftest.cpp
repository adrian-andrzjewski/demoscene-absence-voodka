#include "water_field.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.field_step: %s\n", message);
    return condition;
}

VoodkaWaterFieldConfigV1 makeConfig(uint16_t width, uint16_t height) {
    VoodkaWaterFieldConfigV1 config{};
    config.version = VK_WATER_FIELD_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_FIELD_CONFIG_V1_SIZE;
    config.width = width;
    config.height = height;
    config.halo = 2;
    config.c2 = 0.25f;
    config.damping = 1.0f;
    config.max_steps_per_call = 8;
    return config;
}

bool testConfigValidation() {
    const VoodkaWaterFieldConfigV1 valid = makeConfig(32, 32);
    if (!expect(vk_water_field_valid(&valid) == 1, "valid config rejected"))
        return false;
    VoodkaWaterFieldConfigV1 invalid = valid;
    invalid.c2 = 0.5001f;
    if (!expect(vk_water_field_valid(&invalid) == 0, "unstable C2 accepted"))
        return false;
    invalid = valid;
    invalid.damping = 0.0f;
    if (!expect(vk_water_field_valid(&invalid) == 0, "zero damping accepted"))
        return false;
    invalid = valid;
    invalid.halo = 0;
    if (!expect(vk_water_field_valid(&invalid) == 0, "missing halo accepted"))
        return false;
    invalid = valid;
    invalid.max_steps_per_call = 9;
    if (!expect(vk_water_field_valid(&invalid) == 0, "excessive step cap accepted"))
        return false;
    if (!expect(vk_water_field_create(&invalid) == nullptr,
                "invalid config created a field"))
        return false;
    return true;
}

double kernelWeight(int32_t dx, int32_t dy, uint32_t radius) {
    const double d = static_cast<double>(radius);
    return (-static_cast<double>(dx) / (d * d)) *
           std::exp(-0.5 * (static_cast<double>(dx) * dx +
                            static_cast<double>(dy) * dy) / (d * d));
}

bool testAnalyticImpulse() {
    const VoodkaWaterFieldConfigV1 config = makeConfig(32, 32);
    VoodkaWaterFieldState* state = vk_water_field_create(&config);
    if (!expect(state != nullptr, "impulse field creation failed")) return false;
    vk_water_field_emit_drop(state, 16, 16, 1.0f, 2);
    const float* height = vk_water_field_height(state);
    const uint32_t pitch = vk_water_field_width(state) + 2 * vk_water_field_halo(state);
    double sum = 0.0;
    for (uint32_t y = 0; y < 32; ++y) {
        for (uint32_t x = 0; x < 32; ++x) {
            double expected = 0.0;
            for (int32_t dy = -2; dy <= 2; ++dy) {
                for (int32_t dx = -2; dx <= 2; ++dx) {
                    if (static_cast<int32_t>(y) == 16 + dy &&
                        static_cast<int32_t>(x) == 16 + dx)
                        expected += kernelWeight(dx, dy, 2);
                }
            }
            const float actual = height[(y + 2) * pitch + x + 2];
            if (!expect(std::fabs(actual - static_cast<float>(expected)) < 2e-6f,
                        "impulse differs from the analytic kernel"))
                return false;
            sum += expected;
        }
    }
    if (!expect(std::fabs(sum) < 1e-9, "impulse kernel has nonzero volume"))
        return false;
    vk_water_field_destroy(state);
    return true;
}

bool testStability() {
    VoodkaWaterFieldConfigV1 config = makeConfig(64, 64);
    config.damping = 0.9995f;
    VoodkaWaterFieldState* state = vk_water_field_create(&config);
    if (!expect(state != nullptr, "stability field creation failed")) return false;
    const uint32_t deltas[4] = {1, 2, 0, 1};
    for (uint32_t frame = 0; frame < 10000; ++frame) {
        if (frame % 23u == 0u) {
            const uint32_t x = 8u + (frame * 7u) % 48u;
            const uint32_t y = 8u + (frame * 11u) % 48u;
            vk_water_field_emit_drop(state, x, y, 0.5f, 2);
        }
        uint32_t steps = 0;
        if (!expect(vk_water_field_advance(state, deltas[frame % 4u], &steps) == 1,
                    "advance rejected a valid delta"))
            return false;
        const float* height = vk_water_field_height(state);
        const uint32_t pitch = 68;
        for (uint32_t i = 0; i < pitch * 68u; ++i) {
            if (!expect(std::isfinite(height[i]), "non-finite height")) return false;
            if (!expect(std::fabs(height[i]) < 100.0f, "height bound exceeded"))
                return false;
        }
    }
    if (!expect(vk_water_field_steps(state) > 9000u, "fixed steps did not accumulate"))
        return false;
    vk_water_field_destroy(state);
    return true;
}

uint64_t runFixedSteps(uint32_t delta, uint32_t repeats) {
    const VoodkaWaterFieldConfigV1 config = makeConfig(32, 32);
    VoodkaWaterFieldState* state = vk_water_field_create(&config);
    vk_water_field_emit_drop(state, 16, 16, 0.75f, 2);
    for (uint32_t i = 0; i < repeats; ++i) vk_water_field_advance(state, delta, nullptr);
    const uint64_t hash = vk_water_field_hash(state);
    const uint32_t steps = vk_water_field_steps(state);
    vk_water_field_destroy(state);
    return hash ^ (static_cast<uint64_t>(steps) << 32);
}

bool testFixedStep() {
    const uint64_t tenSingles = runFixedSteps(1, 10);
    const uint64_t fiveDoubles = runFixedSteps(2, 5);
    if (!expect(tenSingles == fiveDoubles,
                "fixed-step accumulator depends on call granularity"))
        return false;
    const VoodkaWaterFieldConfigV1 config = makeConfig(32, 32);
    VoodkaWaterFieldState* state = vk_water_field_create(&config);
    uint32_t steps = 1;
    vk_water_field_advance(state, 0, &steps);
    if (!expect(steps == 0 && vk_water_field_steps(state) == 0,
                "zero retrace delta produced a step"))
        return false;
    vk_water_field_destroy(state);
    return true;
}

bool testHalo() {
    const VoodkaWaterFieldConfigV1 config = makeConfig(16, 16);
    VoodkaWaterFieldState* state = vk_water_field_create(&config);
    vk_water_field_emit_drop(state, 0, 0, 1.0f, 2);
    if (!expect(std::fabs(vk_water_field_sample(state, -5.0f, -5.0f) -
                          vk_water_field_sample(state, 0.0f, 0.0f)) < 1e-6f,
                "edge sampling does not clamp"))
        return false;
    vk_water_field_destroy(state);
    return true;
}

}  // namespace

int main() {
    if (!testConfigValidation()) return 1;
    if (!testAnalyticImpulse()) return 1;
    if (!testStability()) return 1;
    if (!testFixedStep()) return 1;
    if (!testHalo()) return 1;
    std::printf("water.field_step: config bounds, analytic impulse, 10000-step "
                "stability, fixed-step granularity, and halo clamp passed\n");
    return 0;
}
