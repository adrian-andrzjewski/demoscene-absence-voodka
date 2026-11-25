// demo_pause_reference.cpp - reference pause diagnostics and audio handoff.
#include "engine_input_win32.h"
#include "platform_abi.h"

namespace vk {

bool isPaused() {
    return vk_engine_win32_pause_state_v1() != 0;
}

void pauseToggle() {
    uint32_t transition_count = 0;
    const bool paused = vk_engine_win32_pause_toggle_v1(&transition_count) != 0;
    if (paused) {
        logPrint("[pause] PAUSED  ModPos=0x%x elapsed=%.2fs toggle=%ld\n",
                 getModPos(), audioElapsedSec(), transition_count);
    } else {
        logPrint("[pause] RESUMED ModPos=0x%x elapsed=%.2fs toggle=%ld\n",
                 getModPos(), audioElapsedSec(), transition_count);
    }
    audioPump();
}

} // namespace vk
