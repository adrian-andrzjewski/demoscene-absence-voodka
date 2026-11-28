#ifndef VOODKA_WATER_SCENE_SUBMIT_H
#define VOODKA_WATER_SCENE_SUBMIT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_WATER_SCENE_SUBMIT_VERSION_1 = 1,
    VK_WATER_SCENE_SUBMIT_V1_SIZE = 80
};

typedef struct VoodkaWaterSceneSubmitV1 {
    uint16_t version;
    uint16_t struct_size;
    uint16_t scene_id;
    uint16_t domain_kind;
    uint32_t flags;
    uint32_t phase;
    uint64_t worker;
    uint64_t field;
    uint64_t source;
    uint64_t palette;
    uint64_t target;
    uint32_t field_width;
    uint32_t field_height;
    uint32_t field_stride_words;
    uint32_t retrace_delta;
    uint64_t field_float;
} VoodkaWaterSceneSubmitV1;

uint32_t vk_water_submit_scene_v1(const VoodkaWaterSceneSubmitV1* submit);

#ifdef __cplusplus
static_assert(sizeof(VoodkaWaterSceneSubmitV1) ==
                  VK_WATER_SCENE_SUBMIT_V1_SIZE,
              "water scene submit size");
#endif

#ifdef __cplusplus
}
#endif

#endif
