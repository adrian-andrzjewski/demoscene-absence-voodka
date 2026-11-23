// timer.cpp - high-resolution timing + VGA-retrace emulation.
//
// The original demo paces every effect on the VGA retrace tick (~70 Hz on a
// 320x200x256 mode 13h). We emulate that tick on QPC time: waitVbl() blocks
// until the next 70 Hz boundary and advances the absolute counter returned
// separately by getFrameCounter(). Nothing depends on monitor refresh, so
// scene pacing is deterministic and independent of display refresh rate.

#include "platform_abi.h"
#include "timeline_api.h"
#include <windows.h>

namespace vk {

namespace {
// Window-close (WM_QUIT) turns the per-frame waitVbl tick into a full
// teardown + process exit. waitVbl's body would otherwise return control to
// the assembly demo loop, which never checks a quit flag on its own.
void maybeShutdownAndExit() {
    if (quitRequested())
        shutdownAndExit();   // does not return
}
}

namespace {
constexpr double kHertz = 70.0;                 // nominal VGA retrace rate
double        g_nominalPeriodUs = 1e6 / kHertz; // recomputed after calibration
int64_t       g_qpcFreq = 0;
int64_t       g_startCount = 0;
uint64_t      g_frameCounter = 0;
int64_t       g_nextTickCount = 0;
}

void timerInit() {
    QueryPerformanceFrequency((LARGE_INTEGER*)&g_qpcFreq);
    QueryPerformanceCounter((LARGE_INTEGER*)&g_startCount);
    // Calibrate to the actual QPC frequency precisely:
    g_nominalPeriodUs = 1e6 / kHertz;
    // start with next tick = now
    QueryPerformanceCounter((LARGE_INTEGER*)&g_nextTickCount);
}

static inline int64_t qpcNow() {
    int64_t c;
    QueryPerformanceCounter((LARGE_INTEGER*)&c);
    return c;
}

static inline int64_t usToCount(double us) {
    return (int64_t)(us * (double)g_qpcFreq / 1e6);
}

uint64_t getQpcUs() {
    return (uint64_t)((double)(qpcNow() - g_startCount) * 1e6 / (double)g_qpcFreq);
}

uint64_t getFrameCounter() { return g_frameCounter; }

void waitVbl() {
    // ---- pause handling (Space) -------------------------------------------
    // Pump input every frame (in case presentFrame isn't reached this frame) so
    // the Space key-down in WndProc can toggle pause. If paused, park the demo
    // thread here until Space resumes. g_frameCounter is NOT advanced while
    // parked, so all ramki/ModPos-driven animation, effects and transitions
    // freeze and resume at the exact same values -> audio/visual sync is kept.
    updateInput();
    maybeShutdownAndExit();
    if (isPaused()) {
        // Parked while paused: keep pumping so a window-close (Space-paused)
        // is still seen. Break out so the exit path below can run.
        for (;;) {
            updateInput();
            if (quitRequested()) break;
            if (!isPaused()) break;
            Sleep(5);
        }
        maybeShutdownAndExit();
        // resumed: reset the pacing phase so the next frame waits a full tick
        QueryPerformanceCounter((LARGE_INTEGER*)&g_nextTickCount);
    }

    // The disable-latency + Sleep(0) spin target is ~70 Hz.
    int64_t period = usToCount(g_nominalPeriodUs);
#if defined(VOODKA_REFERENCE_BUILD)
    if (!timelineReplayFast()) {
#else
    {
#endif
        for (;;) {
            maybeShutdownAndExit();
            int64_t now = qpcNow();
            int64_t delta = g_nextTickCount + period - now;
            if (delta <= 0) break;
            if (delta > usToCount(1200.0)) {
                // more than ~1.2ms to wait: let the OS sleep
                DWORD ms = (DWORD)(delta * 1000.0 / g_qpcFreq);
                if (ms > 1) Sleep(ms - 1);
            } else {
                // busy-wait for the remainder for precision
                while (qpcNow() < g_nextTickCount + period)
                    maybeShutdownAndExit();
                break;
            }
        }
    }
    g_nextTickCount += period;
    g_frameCounter++;
    // keep the run-progress title/log in step with the rendered frame
    progressUpdate();
}

}  // namespace vk
