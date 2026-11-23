// demo_timeline_abi.h - exact-product ABI owned by Demo.Timeline.
#ifndef VOODKA_DEMO_TIMELINE_ABI_H
#define VOODKA_DEMO_TIMELINE_ABI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void vk_progress_init(void* hwnd);
void vk_progress_update(void);

void vk_timeline_init(const char* path);
void vk_timeline_frame(uint64_t frame,
                       uint64_t qpc_us,
                       uint32_t modpos);
void vk_timeline_close(void);

#ifdef __cplusplus
}
#endif

#endif // VOODKA_DEMO_TIMELINE_ABI_H
