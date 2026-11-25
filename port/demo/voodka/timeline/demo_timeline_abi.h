// demo_timeline_abi.h - exact-product ABI owned by Demo.Timeline.
#ifndef VOODKA_DEMO_TIMELINE_ABI_H
#define VOODKA_DEMO_TIMELINE_ABI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void vk_progress_init(void* hwnd);
void vk_progress_update(void);

// Demo-owned wrappers preserve scene/audio/pause policy around Engine's
// monotonic clock and frame-pacing service.
uint32_t vk_timer_init(void);
uint64_t vk_timer_get_qpc_us(void);
uint64_t vk_timer_get_frame_counter(void);
void vk_timer_wait_vbl(void);

void vk_timeline_init(const char* path);
void vk_timeline_frame(uint64_t frame,
                       uint64_t qpc_us,
                       uint32_t modpos);
void vk_timeline_close(void);

#ifdef __cplusplus
}
#endif

#endif // VOODKA_DEMO_TIMELINE_ABI_H
