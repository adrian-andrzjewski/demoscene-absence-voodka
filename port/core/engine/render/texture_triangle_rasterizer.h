#pragma once

#include "../render_state.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Synchronously rasterizes one exact indexed triangle into frame->backbuffer.
 * The frame, worker, triangle, material, texture, and backbuffer are borrowed
 * for the duration of the call. Per-draw scan state is held in worker scratch.
 *
 * Triangle coordinates use signed 16-bit screen positions. A valid frame has
 * width and height in [1, 32767], pitch >= width, and
 * (height - 1) * pitch <= INT32_MAX. Invalid frame geometry is ignored without
 * writing to the backbuffer. Texture and backbuffer storage must remain valid
 * and large enough for the submitted triangle and declared frame layout.
 */
void vk_tm_face(VoodkaRenderWorkerContext* worker,
                const VoodkaRenderTriangle* triangle,
                const VoodkaRenderMaterial* material);

#ifdef __cplusplus
}  // extern "C"
#endif
