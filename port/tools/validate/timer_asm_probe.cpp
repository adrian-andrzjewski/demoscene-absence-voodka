// timer_asm_probe.cpp - timing/pause ABI witness for the production timer.

#include <cstdint>
#include <cstdio>
#include <windows.h>
#include "voodka_abi.h"
#include "demo_timeline_abi.h"

namespace vk {

namespace {
bool g_paused = false;
bool g_quit = false;
uint32_t g_inputUpdates = 0;
uint32_t g_progressUpdates = 0;
}

} // namespace vk

extern "C" void vk_progress_update() {
    ++vk::g_progressUpdates;
}

extern "C" void vk_platform_update_input() {
    ++vk::g_inputUpdates;
    if (vk::g_paused && vk::g_inputUpdates >= 3) vk::g_paused = false;
}
extern "C" int32_t vk_audio_is_paused() {
    return vk::g_paused ? 1 : 0;
}
extern "C" int32_t vk_platform_quit_requested() {
    return vk::g_quit ? 1 : 0;
}
extern "C" void vk_app_shutdown_and_exit() {
    vk::g_quit = true;
}

static bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "timer asm: %s\n", message);
    return condition;
}

static uint64_t fileTimeTicks(const FILETIME& time) {
    return (static_cast<uint64_t>(time.dwHighDateTime) << 32) |
           static_cast<uint64_t>(time.dwLowDateTime);
}

int main() {
    bool ok = true;
    vk_timer_init();
    const uint64_t before = vk_timer_get_qpc_us();
    FILETIME cpuCreateBefore{}, cpuExitBefore{}, cpuKernelBefore{}, cpuUserBefore{};
    const bool cpuBeforeOk = GetThreadTimes(GetCurrentThread(), &cpuCreateBefore,
                                            &cpuExitBefore, &cpuKernelBefore,
                                            &cpuUserBefore) != FALSE;
    vk_timer_wait_vbl();
    const uint64_t firstFrame = vk_timer_get_frame_counter();
    vk_timer_wait_vbl();
    // The elapsed assertion below covers both 70 Hz boundaries.
    const uint64_t after = vk_timer_get_qpc_us();
    const uint64_t secondFrame = vk_timer_get_frame_counter();
    FILETIME cpuCreateAfter{}, cpuExitAfter{}, cpuKernelAfter{}, cpuUserAfter{};
    const bool cpuAfterOk = GetThreadTimes(GetCurrentThread(), &cpuCreateAfter,
                                           &cpuExitAfter, &cpuKernelAfter,
                                           &cpuUserAfter) != FALSE;
    const uint64_t cpuBefore = fileTimeTicks(cpuKernelBefore) +
                               fileTimeTicks(cpuUserBefore);
    const uint64_t cpuAfter = fileTimeTicks(cpuKernelAfter) +
                              fileTimeTicks(cpuUserAfter);
    const uint64_t cpuElapsedUs = cpuAfter >= cpuBefore
                                      ? (cpuAfter - cpuBefore) / 10
                                      : UINT64_MAX;
    if (!(before < after && after - before >= 20000)) {
        LARGE_INTEGER frequency{};
        LARGE_INTEGER counter{};
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&counter);
        std::fprintf(stderr,
                     "timer asm: before=%llu after=%llu host_qpc=%lld frequency=%lld\n",
                     static_cast<unsigned long long>(before),
                     static_cast<unsigned long long>(after),
                     static_cast<long long>(counter.QuadPart),
                     static_cast<long long>(frequency.QuadPart));
    }
    ok &= check(before < after && after - before >= 20000 &&
                    firstFrame == 1 && secondFrame == 2,
                "QPC advances across two 70 Hz frame boundaries");
    ok &= check(cpuBeforeOk && cpuAfterOk && cpuElapsedUs < 18000,
                "retrace pacing sleeps instead of busy-waiting for full intervals");
    ok &= check(vk::g_progressUpdates == 2 && vk::g_inputUpdates >= 2,
                "per-frame input and progress hooks");

    vk::g_paused = true;
    vk::g_inputUpdates = 0;
    const uint64_t pausedStart = vk_timer_get_frame_counter();
    vk_timer_wait_vbl();
    ok &= check(vk_timer_get_frame_counter() == pausedStart + 1 &&
                    vk::g_inputUpdates >= 3,
                "pause parking and resume boundary");

    return ok ? 0 : 1;
}
