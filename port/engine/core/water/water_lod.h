#ifndef VOODKA_WATER_LOD_H
#define VOODKA_WATER_LOD_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_LOD_CONFIG_VERSION_1 = 1,
    VK_WATER_LOD_CONFIG_V1_SIZE = 24,
    VK_WATER_LOD_BASE_CELLS = 16,
    VK_WATER_LOD_MAX_DEPTH = 3
};

typedef struct VoodkaWaterLodConfigV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t max_depth;
    uint16_t reserved0;
    uint32_t field_width;
    uint32_t field_height;
    uint32_t max_triangles;
    float error_threshold;
} VoodkaWaterLodConfigV1;

typedef struct VoodkaWaterLodState VoodkaWaterLodState;

VoodkaWaterLodState* vk_water_lod_build(const VoodkaWaterLodConfigV1* config,
                                        const float* heights,
                                        uint32_t worker_count);
void vk_water_lod_destroy(VoodkaWaterLodState* state);
uint32_t vk_water_lod_triangle_count(const VoodkaWaterLodState* state);
uint32_t vk_water_lod_skirt_count(const VoodkaWaterLodState* state);
uint32_t vk_water_lod_max_depth(const VoodkaWaterLodState* state);
uint32_t vk_water_lod_depth_at(const VoodkaWaterLodState* state,
                               uint32_t fine_x, uint32_t fine_y);
uint64_t vk_water_lod_hash(const VoodkaWaterLodState* state);

#if defined(__cplusplus)
static_assert(sizeof(VoodkaWaterLodConfigV1) == VK_WATER_LOD_CONFIG_V1_SIZE,
              "water LOD config size");
#endif

#ifdef __cplusplus
}
#endif

#endif
