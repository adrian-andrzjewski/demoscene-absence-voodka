// demo_timing_adapter_probe.cpp - exact Demo policy over the Engine timer.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <windows.h>

#include "demo_product_abi.h"
#include "demo_timeline_abi.h"
#include "engine_timer_win32.h"

namespace {

bool g_paused = false;
bool g_quit = false;
bool g_engineCancel = false;
uint32_t g_inputUpdates = 0;
uint32_t g_progressUpdates = 0;
uint32_t g_perfInitCalls = 0;
uint32_t g_perfBeginCalls = 0;
uint32_t g_perfEndCalls = 0;
uint32_t g_perfCloseCalls = 0;
uint32_t g_shutdownCalls = 0;
char g_hookOrder[64]{};
size_t g_hookOrderLength = 0;

void recordHook(char value) {
    if (g_hookOrderLength + 1 >= sizeof(g_hookOrder)) return;
    g_hookOrder[g_hookOrderLength++] = value;
    g_hookOrder[g_hookOrderLength] = '\0';
}

bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "Demo timing adapter: %s\n", message);
    return condition;
}

uint64_t fileTimeTicks(const FILETIME& time) {
    return (static_cast<uint64_t>(time.dwHighDateTime) << 32) |
           static_cast<uint64_t>(time.dwLowDateTime);
}

} // namespace

extern "C" uint32_t vk_engine_win32_input_cancel_requested_v1() {
    return g_engineCancel ? 1u : 0u;
}

extern "C" void vk_perf_init() { ++g_perfInitCalls; }
extern "C" void vk_perf_stamp_begin(uint32_t slot) {
    if (slot == 2) {
        ++g_perfBeginCalls;
        recordHook('b');
    }
}
extern "C" void vk_perf_stamp_end(uint32_t slot, uint32_t stage) {
    if (slot == 2 && stage == 2) {
        ++g_perfEndCalls;
        recordHook('e');
    }
}
extern "C" void vk_perf_frame_close() {
    ++g_perfCloseCalls;
    recordHook('c');
}
extern "C" void vk_progress_update() {
    ++g_progressUpdates;
    recordHook('p');
}
extern "C" void vk_platform_update_input() {
    ++g_inputUpdates;
    if (g_paused && g_inputUpdates >= 3) g_paused = false;
}
extern "C" int32_t vk_audio_is_paused() { return g_paused ? 1 : 0; }
extern "C" int32_t vk_platform_quit_requested() { return g_quit ? 1 : 0; }
extern "C" void vk_app_shutdown_and_exit() {
    ++g_shutdownCalls;
    g_quit = true;
}
extern "C" void vk_app_shutdown_all() { ++g_shutdownCalls; }
extern "C" void vk_log_printf(const char*, ...) {}

int main() {
    bool ok = true;
    ok &= check(vk_timer_init() == 0, "Engine timer initialization succeeds");
    ok &= check(g_perfInitCalls == 1,
                "Demo profiling starts after Engine clock initialization");

    const uint64_t before = vk_timer_get_qpc_us();
    FILETIME cpuCreateBefore{}, cpuExitBefore{}, cpuKernelBefore{}, cpuUserBefore{};
    const bool cpuBeforeOk = GetThreadTimes(
        GetCurrentThread(), &cpuCreateBefore, &cpuExitBefore,
        &cpuKernelBefore, &cpuUserBefore) != FALSE;
    vk_timer_wait_vbl();
    const uint64_t firstFrame = vk_timer_get_frame_counter();
    vk_timer_wait_vbl();
    const uint64_t after = vk_timer_get_qpc_us();
    const uint64_t secondFrame = vk_timer_get_frame_counter();
    FILETIME cpuCreateAfter{}, cpuExitAfter{}, cpuKernelAfter{}, cpuUserAfter{};
    const bool cpuAfterOk = GetThreadTimes(
        GetCurrentThread(), &cpuCreateAfter, &cpuExitAfter,
        &cpuKernelAfter, &cpuUserAfter) != FALSE;
    const uint64_t cpuBefore = fileTimeTicks(cpuKernelBefore) +
                               fileTimeTicks(cpuUserBefore);
    const uint64_t cpuAfter = fileTimeTicks(cpuKernelAfter) +
                              fileTimeTicks(cpuUserAfter);
    const uint64_t cpuElapsedUs = cpuAfter >= cpuBefore
                                      ? (cpuAfter - cpuBefore) / 10
                                      : UINT64_MAX;
    ok &= check(before < after && after - before >= 20000 &&
                    firstFrame == 1 && secondFrame == 2,
                "QPC and absolute frame count advance at paced 70 Hz ticks");
    ok &= check(cpuBeforeOk && cpuAfterOk && cpuElapsedUs < 18000,
                "paced waits sleep instead of spinning for full intervals");
    ok &= check(g_progressUpdates == 2 && g_inputUpdates >= 2 &&
                    g_perfBeginCalls == 2 && g_perfEndCalls == 2 &&
                    g_perfCloseCalls == 2 &&
                    std::strcmp(g_hookOrder, "becpbecp") == 0,
                "Demo input, profiling, frame-close, and progress order is preserved");

    g_paused = true;
    g_inputUpdates = 0;
    const uint64_t pauseStartUs = vk_timer_get_qpc_us();
    const uint64_t pausedFrame = vk_timer_get_frame_counter();
    vk_timer_wait_vbl();
    const uint64_t pauseEndUs = vk_timer_get_qpc_us();
    ok &= check(vk_timer_get_frame_counter() == pausedFrame + 1 &&
                    g_inputUpdates >= 3 && !g_paused &&
                    pauseEndUs - pauseStartUs >= 12000,
                "pause parks input and resets the Engine phase without losing ticks");
    ok &= check(g_progressUpdates == 3 && g_perfCloseCalls == 3,
                "progress and frame diagnostics advance once after resume");

    g_engineCancel = true;
    const uint64_t cancelFrame = vk_timer_get_frame_counter();
    const uint32_t progressBeforeCancel = g_progressUpdates;
    vk_timer_wait_vbl();
    ok &= check(vk_timer_get_frame_counter() == cancelFrame &&
                    g_progressUpdates == progressBeforeCancel &&
                    g_shutdownCalls == 1,
                "Engine cancellation leaves the frame unchanged and Demo owns shutdown");

    return ok ? 0 : 1;
}
