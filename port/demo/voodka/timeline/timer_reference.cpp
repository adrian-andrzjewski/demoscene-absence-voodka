// timer_reference.cpp - reference Demo policy over the shared Engine clock.

#include "platform_abi.h"
#include "timeline_api.h"
#include "engine_timer_win32.h"

#include <windows.h>

namespace vk {

namespace {

bool maybeShutdownAndExit() {
    if (!quitRequested()) return false;
    shutdownAndExit();
    return true;
}

[[noreturn]] void timerServiceFailure(uint32_t status) {
    logPrint("[timer] Engine timer service failed (status=%u)\n", status);
    shutdownAll();
    ExitProcess(1);
}

} // namespace

bool timerInit() {
    return vk_engine_win32_timer_init_v1() ==
           ENGINE_TIMER_STATUS_SUCCESS_V1;
}

uint64_t getQpcUs() {
    uint64_t value = 0;
    const uint32_t status =
        vk_engine_win32_timer_get_qpc_us_v1(&value);
    if (status != ENGINE_TIMER_STATUS_SUCCESS_V1)
        timerServiceFailure(status);
    return value;
}

uint64_t getFrameCounter() {
    uint64_t value = 0;
    const uint32_t status =
        vk_engine_win32_timer_get_frame_counter_v1(&value);
    if (status != ENGINE_TIMER_STATUS_SUCCESS_V1)
        timerServiceFailure(status);
    return value;
}

void waitVbl() {
    updateInput();
    if (maybeShutdownAndExit()) return;

    if (isPaused()) {
        // Freeze the Demo timeline while input remains responsive. Audio and
        // pause response stay in Demo; Engine only resets its pacing phase.
        for (;;) {
            updateInput();
            if (maybeShutdownAndExit()) return;
            if (!isPaused()) break;
            Sleep(5);
        }
        if (maybeShutdownAndExit()) return;
        const uint32_t reset_status =
            vk_engine_win32_timer_reset_phase_v1();
        if (reset_status != ENGINE_TIMER_STATUS_SUCCESS_V1)
            timerServiceFailure(reset_status);
    }

    uint32_t wait_flags = ENGINE_TIMER_WAIT_PACED_V1;
#if defined(VOODKA_REFERENCE_BUILD)
    if (timelineReplayFast())
        wait_flags = ENGINE_TIMER_WAIT_UNPACED_V1;
#endif

    const uint32_t wait_status =
        vk_engine_win32_timer_wait_v1(wait_flags);
    if (wait_status == ENGINE_TIMER_STATUS_CANCELLED_V1) {
        if (!maybeShutdownAndExit()) shutdownAndExit();
        return;
    }
    if (wait_status != ENGINE_TIMER_STATUS_SUCCESS_V1)
        timerServiceFailure(wait_status);

    // Preserve the legacy boundary: Demo progress advances only when Engine
    // confirms a completed frame tick.
    progressUpdate();
}

} // namespace vk
