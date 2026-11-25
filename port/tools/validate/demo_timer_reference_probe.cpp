// demo_timer_reference_probe.cpp - reference Demo timing policy witness.

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <windows.h>

#include "engine_timer_win32.h"
#include "platform_abi.h"
#include "timeline_api.h"

namespace vk {

namespace {
bool g_paused = false;
bool g_quit = false;
bool g_fastReplay = false;
bool g_engineCancel = false;
uint32_t g_inputUpdates = 0;
uint32_t g_progressUpdates = 0;
uint32_t g_shutdownAndExitCalls = 0;
uint32_t g_shutdownAllCalls = 0;
}

bool quitRequested() { return g_quit; }
void shutdownAndExit() {
    ++g_shutdownAndExitCalls;
    g_quit = true;
}
void shutdownAll() { ++g_shutdownAllCalls; }
void updateInput() {
    ++g_inputUpdates;
    if (g_paused && g_inputUpdates >= 3) g_paused = false;
}
bool isPaused() { return g_paused; }
void progressUpdate() { ++g_progressUpdates; }
void logPrint(const char*, ...) {}
bool timelineReplayFast() { return g_fastReplay; }

} // namespace vk

namespace {

bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "Reference Demo timer: %s\n", message);
    return condition;
}

uint64_t threadCpuUs() {
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user))
        return UINT64_MAX;
    const uint64_t kernelTicks =
        (static_cast<uint64_t>(kernel.dwHighDateTime) << 32) |
        kernel.dwLowDateTime;
    const uint64_t userTicks =
        (static_cast<uint64_t>(user.dwHighDateTime) << 32) |
        user.dwLowDateTime;
    return (kernelTicks + userTicks) / 10;
}

} // namespace

extern "C" uint32_t vk_engine_win32_input_cancel_requested_v1() {
    return vk::g_engineCancel ? 1u : 0u;
}

int main() {
    bool ok = true;
    ok &= check(vk::timerInit(), "shared Engine clock initializes");

    const uint64_t pacedStart = vk::getQpcUs();
    vk::waitVbl();
    const uint64_t pacedEnd = vk::getQpcUs();
    ok &= check(vk::getFrameCounter() == 1 && vk::g_progressUpdates == 1 &&
                    pacedEnd >= pacedStart && pacedEnd - pacedStart >= 10000,
                "normal reference playback waits for one paced Engine tick");

    vk::g_fastReplay = true;
    const uint64_t fastStartCpu = threadCpuUs();
    const uint64_t fastStartFrame = vk::getFrameCounter();
    const uint32_t fastStartProgress = vk::g_progressUpdates;
    for (int i = 0; i < 8; ++i) vk::waitVbl();
    const uint64_t fastEndCpu = threadCpuUs();
    ok &= check(vk::getFrameCounter() == fastStartFrame + 8 &&
                    vk::g_progressUpdates == fastStartProgress + 8,
                "fast replay advances Engine frames and Demo progress together");
    ok &= check(fastStartCpu != UINT64_MAX && fastEndCpu >= fastStartCpu &&
                    fastEndCpu - fastStartCpu < 5000,
                "fast replay does not spend a frame period in a paced wait");

    vk::g_fastReplay = false;
    vk::g_paused = true;
    vk::g_inputUpdates = 0;
    const uint64_t pauseStart = vk::getQpcUs();
    const uint64_t pauseFrame = vk::getFrameCounter();
    const uint32_t pauseProgress = vk::g_progressUpdates;
    vk::waitVbl();
    const uint64_t pauseEnd = vk::getQpcUs();
    ok &= check(!vk::g_paused && vk::g_inputUpdates >= 3 &&
                    vk::getFrameCounter() == pauseFrame + 1 &&
                    vk::g_progressUpdates == pauseProgress + 1 &&
                    pauseEnd >= pauseStart && pauseEnd - pauseStart >= 12000,
                "pause pumps input, resets phase, then advances one paced frame");

    vk::g_engineCancel = true;
    const uint64_t cancelFrame = vk::getFrameCounter();
    const uint32_t cancelProgress = vk::g_progressUpdates;
    vk::waitVbl();
    ok &= check(vk::getFrameCounter() == cancelFrame &&
                    vk::g_progressUpdates == cancelProgress &&
                    vk::g_shutdownAndExitCalls == 1,
                "Engine cancellation leaves timing state unchanged and Demo shuts down");

    return ok ? 0 : 1;
}
