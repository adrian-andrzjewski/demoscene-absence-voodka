#ifndef VOODKA_WATER_FIELD_H
#define VOODKA_WATER_FIELD_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_FIELD_CONFIG_VERSION_1 = 1,
    VK_WATER_FIELD_CONFIG_V1_SIZE = 28,
    VK_WATER_FIELD_ACCUMULATOR_SCALE = 16,
    VK_WATER_FIELD_MAX_STEPS_PER_CALL = 8
};

typedef struct VoodkaWaterFieldConfigV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t width;
    uint16_t height;
    uint16_t halo;
    uint16_t reserved0;
    float c2;
    float damping;
    uint32_t max_steps_per_call;
    uint32_t reserved1;
} VoodkaWaterFieldConfigV1;

typedef struct VoodkaWaterFieldState VoodkaWaterFieldState;

VoodkaWaterFieldState* vk_water_field_create(const VoodkaWaterFieldConfigV1* config);
void vk_water_field_destroy(VoodkaWaterFieldState* state);
uint32_t vk_water_field_valid(const VoodkaWaterFieldConfigV1* config);
uint32_t vk_water_field_advance(VoodkaWaterFieldState* state,
                                uint32_t retrace_delta,
                                uint32_t* steps_out);
uint32_t vk_water_field_advance_workers(VoodkaWaterFieldState* state,
                                        uint32_t retrace_delta,
                                        uint32_t worker_count,
                                        uint32_t* steps_out);
void vk_water_field_emit_drop(VoodkaWaterFieldState* state,
                              uint32_t center_x, uint32_t center_y,
                              float amplitude, uint32_t radius);
float vk_water_field_sample(const VoodkaWaterFieldState* state,
                            float x, float y);
const float* vk_water_field_height(const VoodkaWaterFieldState* state);
uint32_t vk_water_field_width(const VoodkaWaterFieldState* state);
uint32_t vk_water_field_height_cells(const VoodkaWaterFieldState* state);
uint32_t vk_water_field_halo(const VoodkaWaterFieldState* state);
uint32_t vk_water_field_row_stride(const VoodkaWaterFieldState* state);
uint64_t vk_water_field_memory_bytes(const VoodkaWaterFieldState* state);
uint32_t vk_water_field_steps(const VoodkaWaterFieldState* state);
uint64_t vk_water_field_hash(const VoodkaWaterFieldState* state);

#if defined(__cplusplus)
static_assert(sizeof(VoodkaWaterFieldConfigV1) == VK_WATER_FIELD_CONFIG_V1_SIZE,
              "water field config size");
#endif

#ifdef __cplusplus
}
#endif

#endif
