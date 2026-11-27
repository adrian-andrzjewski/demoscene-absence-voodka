#include "water_field.h"

#include <cstdint>
#include <cstdio>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.determinism: %s\n", message);
    return condition;
}

VoodkaWaterFieldConfigV1 makeConfig() {
    VoodkaWaterFieldConfigV1 config{};
    config.version = VK_WATER_FIELD_CONFIG_VERSION_1;
    config.struct_size = VK_WATER_FIELD_CONFIG_V1_SIZE;
    config.width = 64;
    config.height = 64;
    config.halo = 2;
    config.c2 = 0.25f;
    config.damping = 0.999f;
    config.max_steps_per_call = 8;
    return config;
}

uint64_t run(uint32_t workers, uint32_t* stepsOut) {
    VoodkaWaterFieldState* field = vk_water_field_create(&makeConfig());
    for (uint32_t frame = 0; frame < 50; ++frame) {
        vk_water_field_emit_drop(field, 8 + frame % 48, 8 + frame % 53,
                                 0.5f, 2);
        vk_water_field_advance_workers(field, frame % 3 == 0 ? 2u : 1u,
                                       workers, stepsOut);
    }
    const uint64_t hash = vk_water_field_hash(field);
    vk_water_field_destroy(field);
    return hash;
}

}  // namespace

int main() {
    VoodkaWaterFieldState* field = vk_water_field_create(&makeConfig());
    if (!expect(vk_water_field_advance_workers(field, 1, 0, nullptr) == 0 &&
                    vk_water_field_advance_workers(field, 1, 9, nullptr) == 0,
                "invalid worker count accepted"))
        return 1;
    vk_water_field_destroy(field);

    uint32_t baselineSteps = 0;
    const uint64_t baseline = run(1, &baselineSteps);
    const uint32_t workerCounts[] = {2u, 4u, 8u};
    for (uint32_t workers : workerCounts) {
        uint32_t steps = 0;
        const uint64_t hash = run(workers, &steps);
        if (!expect(hash == baseline && steps == baselineSteps,
                    "worker count changed the field result"))
            return 1;
        std::printf("water.determinism: workers=%u hash=%016llx steps=%u\n",
                    workers, static_cast<unsigned long long>(hash), steps);
    }
    return 0;
}
