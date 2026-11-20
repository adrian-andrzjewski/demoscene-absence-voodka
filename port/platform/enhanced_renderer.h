#ifndef VOODKA_ENHANCED_RENDERER_H
#define VOODKA_ENHANCED_RENDERER_H

#include <stdint.h>

#include "../core/engine/render_state.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_ENHANCED_RENDERER_EXACT = 0,
    VK_ENHANCED_RENDERER_TILED = 1,
    VK_ENHANCED_FILTER_NEAREST = 0,
    VK_ENHANCED_FILTER_BILINEAR = 1,
    VK_ENHANCED_MAX_SCALE = 4,
    VK_ENHANCED_MAX_WORKERS = 8,
    VK_RENDER_FLAG_ENHANCED_ACTIVE = 0x80000000u,
};

typedef struct VoodkaEnhancedRendererOptions {
    uint32_t renderer;
    uint32_t scale;
    uint32_t zbuffer;
    uint32_t filter;
    uint32_t workers; /* 0 = automatic, 1 = serial */
} VoodkaEnhancedRendererOptions;

typedef struct VoodkaEnhancedVertexInput {
    int32_t camera_x;
    int32_t camera_y;
    int32_t camera_z;
    uint32_t uv_8_8; /* low/high words are unsigned 8.8 U/V */
} VoodkaEnhancedVertexInput;

typedef struct VoodkaEnhancedTriangleInput {
    VoodkaEnhancedVertexInput vertex[3];
} VoodkaEnhancedTriangleInput;

/* Optional diagnostics for one completed enhanced frame. Counters stay off
 * unless explicitly enabled so normal rendering has no per-pixel accounting. */
typedef struct VoodkaEnhancedRendererStats {
    uint64_t frame_id;
    uint64_t worker_count;
    uint64_t primitive_count;
    uint64_t tile_count;
    uint64_t covered_samples;
    uint64_t shaded_samples;
    uint64_t nearest_samples;
    uint64_t bilinear_samples;
    uint64_t indexed_texel_reads;
    uint64_t fallback;
} VoodkaEnhancedRendererStats;

int vk_enhanced_configure(const VoodkaEnhancedRendererOptions* options);
void vk_enhanced_set_stats_enabled(int enabled);
uint32_t vk_enhanced_get_last_stats(VoodkaEnhancedRendererStats* stats);
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
uint32_t vk_enhanced_active_workers(void);
#endif
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
void vk_enhanced_test_fail_next_worker_start(void);
uint32_t vk_enhanced_test_active_tasks(void);
#endif
int vk_enhanced_begin_frame(VoodkaRenderFrameContext* frame,
                            VoodkaRenderWorkerContext* worker);
void vk_enhanced_submit_triangle(VoodkaRenderWorkerContext* worker,
                                 const VoodkaRenderTriangle* exact_triangle,
                                 const VoodkaRenderMaterial* material,
                                 const VoodkaEnhancedTriangleInput* input);
void vk_enhanced_submit_point(VoodkaRenderWorkerContext* worker,
                              const int32_t camera_xyz[3],
                              const int32_t screen_xy[2], uint32_t color);
void vk_enhanced_end_frame(VoodkaRenderFrameContext* frame,
                           VoodkaRenderWorkerContext* worker);

#ifdef __cplusplus
}

static_assert(sizeof(VoodkaEnhancedRendererOptions) == 20);
static_assert(sizeof(VoodkaEnhancedVertexInput) == 16);
static_assert(sizeof(VoodkaEnhancedTriangleInput) == 48);
static_assert(sizeof(VoodkaEnhancedRendererStats) == 80);
#endif

#endif
