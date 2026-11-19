#ifndef VOODKA_RENDER_STATE_H
#define VOODKA_RENDER_STATE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VK_RENDER_WIDTH = 320,
    VK_RENDER_HEIGHT = 200,
    VK_RENDER_PITCH = 320,
    VK_RENDER_WORKER_SCRATCH_BYTES = 131072,
    VK_RENDER_SCRATCH_SORT_ADDRS = 16384,
    VK_RENDER_SCRATCH_SORT_BUCKETS = 16512,
    VK_RENDER_SCRATCH_SORT_BUCKET_BYTES = 4800,
};

typedef struct VoodkaRenderMaterial {
    const uint8_t* texture0;
    const uint8_t* texture1;
    const uint8_t* lookup;
    uint32_t kind;
    uint32_t flags;
    uint32_t shade_offset;
    uint32_t color_offset;
    uint32_t reserved;
} VoodkaRenderMaterial;

typedef struct VoodkaRenderEffect {
    uint32_t kind;
    uint32_t flags;
    const uint8_t* resource0;
    const uint8_t* resource1;
    const uint8_t* resource2;
    const uint8_t* resource3;
    int32_t param[12];
} VoodkaRenderEffect;

typedef struct VoodkaRenderTriangle {
    int32_t xy[6];
    uint32_t attr0[3];
    uint32_t attr1[3];
    uint32_t material_index;
    uint32_t raster_kind;
    uint32_t draw_sequence;
    uint32_t flags;
} VoodkaRenderTriangle;

typedef struct VoodkaRenderFrameContext {
    uint64_t arena_base;
    uint64_t backbuffer;
    uint64_t framebuffer;
    uint64_t palette;
    uint64_t materials;
    uint64_t effects;
    uint32_t material_count;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    int32_t camera_position[3];
    uint32_t flags;
    int32_t camera_matrix[16];
    uint64_t trace_buffer;
    uint32_t trace_capacity;
    uint32_t reserved;
    uint64_t current_target;
} VoodkaRenderFrameContext;

typedef struct VoodkaRenderWorkerContext {
    VoodkaRenderFrameContext* frame;
    uint32_t worker_index;
    uint32_t scratch_bytes;
    uint8_t reserved[48];
    uint8_t scratch[VK_RENDER_WORKER_SCRATCH_BYTES];
} VoodkaRenderWorkerContext;

#ifdef __cplusplus
}

static_assert(sizeof(VoodkaRenderMaterial) == 48);
static_assert(offsetof(VoodkaRenderMaterial, texture0) == 0);
static_assert(offsetof(VoodkaRenderMaterial, texture1) == 8);
static_assert(offsetof(VoodkaRenderMaterial, lookup) == 16);
static_assert(offsetof(VoodkaRenderMaterial, kind) == 24);
static_assert(offsetof(VoodkaRenderMaterial, color_offset) == 36);

static_assert(sizeof(VoodkaRenderEffect) == 88);
static_assert(offsetof(VoodkaRenderEffect, resource0) == 8);
static_assert(offsetof(VoodkaRenderEffect, param) == 40);

static_assert(sizeof(VoodkaRenderTriangle) == 64);
static_assert(offsetof(VoodkaRenderTriangle, attr0) == 24);
static_assert(offsetof(VoodkaRenderTriangle, attr1) == 36);
static_assert(offsetof(VoodkaRenderTriangle, material_index) == 48);
static_assert(offsetof(VoodkaRenderTriangle, flags) == 60);

static_assert(sizeof(VoodkaRenderFrameContext) == 168);
static_assert(offsetof(VoodkaRenderFrameContext, backbuffer) == 8);
static_assert(offsetof(VoodkaRenderFrameContext, materials) == 32);
static_assert(offsetof(VoodkaRenderFrameContext, camera_position) == 64);
static_assert(offsetof(VoodkaRenderFrameContext, camera_matrix) == 80);
static_assert(offsetof(VoodkaRenderFrameContext, trace_buffer) == 144);
static_assert(offsetof(VoodkaRenderFrameContext, current_target) == 160);

static_assert(offsetof(VoodkaRenderWorkerContext, frame) == 0);
static_assert(offsetof(VoodkaRenderWorkerContext, worker_index) == 8);
static_assert(offsetof(VoodkaRenderWorkerContext, scratch_bytes) == 12);
static_assert(offsetof(VoodkaRenderWorkerContext, scratch) == 64);
static_assert(sizeof(VoodkaRenderWorkerContext) == 131136);
#endif

#endif
