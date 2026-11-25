// engine_input_win32.h - process input state and Win32 worker services.
#ifndef VOODKA_ENGINE_INPUT_WIN32_H
#define VOODKA_ENGINE_INPUT_WIN32_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EngineInputAutomationConfigV1 {
    uint32_t struct_size;
    uint32_t pause_virtual_key;
    uint32_t pause_scan_code;
    int32_t pause_after_ms;
    int32_t close_after_ms;
    uint32_t reserved;
    void* window;
} EngineInputAutomationConfigV1;

enum EngineInputStatusV1 {
    ENGINE_INPUT_STATUS_SUCCESS_V1 = 0,
    ENGINE_INPUT_STATUS_INVALID_ARGUMENT_V1 = 1,
    ENGINE_INPUT_STATUS_BUSY_V1 = 2,
    ENGINE_INPUT_STATUS_EVENT_FAILURE_V1 = 3,
    ENGINE_INPUT_STATUS_THREAD_FAILURE_V1 = 4,
    ENGINE_INPUT_STATUS_WAIT_FAILURE_V1 = 5,
};

// There is one input/control state per demo process. Start/stop and automation
// lifecycle calls are serialized by the product root. State queries and
// transitions are safe from the main, input, and audio worker threads.
// Escape polling runs on Engine's worker so a long Demo loading phase remains
// cancellable. A null window permits headless/self-test callers to poll Escape.
uint32_t vk_engine_win32_input_start_v1(void* window,
                                        uint32_t cancel_virtual_key,
                                        uint32_t poll_interval_ms);
uint32_t vk_engine_win32_input_stop_v1(void);
void vk_engine_win32_input_request_cancel_v1(void);
uint32_t vk_engine_win32_input_cancel_requested_v1(void);

// Pause state and transition numbering are Engine-owned so timer and audio
// workers observe one atomic state. Demo owns the decision to toggle and any
// logging/audio side effects associated with the transition.
uint32_t vk_engine_win32_pause_state_v1(void);
uint32_t vk_engine_win32_pause_toggle_v1(uint32_t* out_transition_count);

// Optional timed Win32 event injection used by the existing --auto-pause-ms /
// --auto-close-ms runtime gates. Thresholds and key identity come from Demo;
// Engine owns the worker, stop event, waits, and message posting. A delay of -1
// disables that action. Start with both actions disabled is a successful no-op.
uint32_t vk_engine_win32_automation_start_v1(
    const EngineInputAutomationConfigV1* config);
uint32_t vk_engine_win32_automation_stop_v1(void);

#ifdef __cplusplus
}

static_assert(sizeof(EngineInputAutomationConfigV1) == 32,
              "EngineInputAutomationConfigV1 ABI size changed");
static_assert(offsetof(EngineInputAutomationConfigV1, pause_after_ms) == 12,
              "EngineInputAutomationConfigV1 pause offset changed");
static_assert(offsetof(EngineInputAutomationConfigV1, close_after_ms) == 16,
              "EngineInputAutomationConfigV1 close offset changed");
static_assert(offsetof(EngineInputAutomationConfigV1, window) == 24,
              "EngineInputAutomationConfigV1 window offset changed");
#endif

#endif // VOODKA_ENGINE_INPUT_WIN32_H
