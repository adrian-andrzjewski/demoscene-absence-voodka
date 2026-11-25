// demo_automation_reference.cpp - reference adapter for timed Demo events.
#include "demo_automation.h"
#include "engine_input_win32.h"

#include <windows.h>

extern "C" int32_t demo_automation_start(void* window,
                                         int32_t pause_after_ms,
                                         int32_t close_after_ms) {
    EngineInputAutomationConfigV1 config{};
    config.struct_size = sizeof(config);
    config.pause_virtual_key = VK_SPACE;
    config.pause_scan_code = 0x39;
    config.pause_after_ms = pause_after_ms;
    config.close_after_ms = close_after_ms;
    config.window = window;
    return vk_engine_win32_automation_start_v1(&config) ==
                   ENGINE_INPUT_STATUS_SUCCESS_V1
               ? 1
               : 0;
}

extern "C" uint32_t demo_automation_stop(void) {
    return vk_engine_win32_automation_stop_v1();
}
