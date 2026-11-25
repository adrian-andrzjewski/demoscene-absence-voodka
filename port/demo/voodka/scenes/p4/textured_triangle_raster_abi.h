// textured_triangle_raster_abi.h - exact-compatible P4 triangle record.
#ifndef DEMO_P4_RASTER_ABI_H
#define DEMO_P4_RASTER_ABI_H

#include <stddef.h>
#include <stdint.h>

#if defined(__cplusplus)
#define DEMO_P4_RASTER_ABI_ASSERT(condition, message) static_assert(condition, message)
#else
#define DEMO_P4_RASTER_ABI_ASSERT(condition, message) _Static_assert(condition, message)
#endif

// The exact NASM rasterizer and reference C++ oracle synchronously borrow the
// texture and screen pointers while consuming this fixed-layout triangle.
typedef struct DemoP4RasterTriangleArgsV1 {
    int32_t xy[6];
    uint32_t uv[3];
    const uint8_t* texture;
    uint8_t* screen;
    uint32_t color;
} DemoP4RasterTriangleArgsV1;

DEMO_P4_RASTER_ABI_ASSERT(offsetof(DemoP4RasterTriangleArgsV1, xy) == 0,
                          "DemoP4RasterTriangleArgsV1.xy offset");
DEMO_P4_RASTER_ABI_ASSERT(offsetof(DemoP4RasterTriangleArgsV1, uv) == 24,
                          "DemoP4RasterTriangleArgsV1.uv offset");
DEMO_P4_RASTER_ABI_ASSERT(offsetof(DemoP4RasterTriangleArgsV1, texture) == 40,
                          "DemoP4RasterTriangleArgsV1.texture offset");
DEMO_P4_RASTER_ABI_ASSERT(offsetof(DemoP4RasterTriangleArgsV1, screen) == 48,
                          "DemoP4RasterTriangleArgsV1.screen offset");
DEMO_P4_RASTER_ABI_ASSERT(offsetof(DemoP4RasterTriangleArgsV1, color) == 56,
                          "DemoP4RasterTriangleArgsV1.color offset");
DEMO_P4_RASTER_ABI_ASSERT(sizeof(DemoP4RasterTriangleArgsV1) == 64,
                          "DemoP4RasterTriangleArgsV1 size");

#if defined(__cplusplus)
extern "C" {
#endif

void vk_processorek_nevosolek_draw_triangle(
    const DemoP4RasterTriangleArgsV1* args);
void vk_processorek_nevosolek_draw_triangle_asm(
    const DemoP4RasterTriangleArgsV1* args);

#if defined(__cplusplus)
} // extern "C"
#endif

#undef DEMO_P4_RASTER_ABI_ASSERT

#endif // DEMO_P4_RASTER_ABI_H
