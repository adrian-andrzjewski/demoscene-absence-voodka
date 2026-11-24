#pragma once

#include "engine_math.h"

// Renderer-facing aliases retained for the C++ probes and callers. Scene
// ownership for the visibility implementation moves in E05c; this header
// intentionally contains no Demo camera or backend globals.
#define VK_CPU_RENDERER_AUTO VK_ENGINE_CPU_REQUEST_AUTO
#define VK_CPU_RENDERER_SCALAR VK_ENGINE_CPU_REQUEST_SCALAR
#define VK_CPU_RENDERER_AVX2 VK_ENGINE_CPU_REQUEST_AVX2
#define VK_CPU_RENDERER_OK VK_ENGINE_CPU_STATUS_OK
#define VK_CPU_RENDERER_INVALID_REQUEST VK_ENGINE_CPU_STATUS_INVALID_REQUEST
#define VK_CPU_RENDERER_UNAVAILABLE VK_ENGINE_CPU_STATUS_UNAVAILABLE

#ifdef __cplusplus
extern "C" {
#endif

void vk_calc_visibility(const int32_t* world_xyz, int32_t count,
                        int32_t* depth_out, uint8_t* visible_out);
void vk_calc_visibility_scalar(const int32_t* world_xyz, int32_t count,
                               int32_t* depth_out, uint8_t* visible_out);
void vk_calc_visibility_avx2(const int32_t* world_xyz, int32_t count,
                             int32_t* depth_out, uint8_t* visible_out);

#ifdef __cplusplus
}  // extern "C"
#endif
