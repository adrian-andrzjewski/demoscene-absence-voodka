// engine_timer_win32.h - reusable Win32 QPC and frame-pacing contract.
#ifndef VOODKA_ENGINE_TIMER_WIN32_H
#define VOODKA_ENGINE_TIMER_WIN32_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum EngineTimerStatusV1 {
    ENGINE_TIMER_STATUS_SUCCESS_V1 = 0,
    ENGINE_TIMER_STATUS_INVALID_ARGUMENT_V1 = 1,
    ENGINE_TIMER_STATUS_NOT_INITIALIZED_V1 = 2,
    ENGINE_TIMER_STATUS_PLATFORM_FAILURE_V1 = 3,
    ENGINE_TIMER_STATUS_CANCELLED_V1 = 4,
};

enum EngineTimerWaitFlagsV1 {
    ENGINE_TIMER_WAIT_UNPACED_V1 = 0,
    ENGINE_TIMER_WAIT_PACED_V1 = 1,
};

// One process timer is initialized by each product root. Only the root's
// frame thread may initialize, wait, or reset the pacing phase. Read queries
// are safe from other threads after initialization. The Engine timer depends
// only on Win32 QPC/Sleep and Engine's cancellation state.
uint32_t vk_engine_win32_timer_init_v1(void);
uint32_t vk_engine_win32_timer_get_qpc_us_v1(uint64_t* out_qpc_us);
uint32_t vk_engine_win32_timer_get_frame_counter_v1(uint64_t* out_frames);
uint32_t vk_engine_win32_timer_reset_phase_v1(void);
uint32_t vk_engine_win32_timer_wait_v1(uint32_t flags);

#ifdef __cplusplus
}
#endif

#endif // VOODKA_ENGINE_TIMER_WIN32_H
