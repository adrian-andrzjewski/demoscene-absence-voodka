#pragma once

#include "engine_math.h"

// Renderer-facing aliases retained for C++ probes and callers. Demo camera
// and scene compatibility state live in demo/voodka/scenes/shared_vr.
#define VK_CPU_RENDERER_AUTO VK_ENGINE_CPU_REQUEST_AUTO
#define VK_CPU_RENDERER_SCALAR VK_ENGINE_CPU_REQUEST_SCALAR
#define VK_CPU_RENDERER_AVX2 VK_ENGINE_CPU_REQUEST_AVX2
#define VK_CPU_RENDERER_OK VK_ENGINE_CPU_STATUS_OK
#define VK_CPU_RENDERER_INVALID_REQUEST VK_ENGINE_CPU_STATUS_INVALID_REQUEST
#define VK_CPU_RENDERER_UNAVAILABLE VK_ENGINE_CPU_STATUS_UNAVAILABLE

#ifdef __cplusplus
extern "C" {
#endif

#ifdef __cplusplus
}  // extern "C"
#endif
