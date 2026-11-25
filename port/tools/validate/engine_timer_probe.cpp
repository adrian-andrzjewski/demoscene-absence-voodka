// engine_timer_probe.cpp - validate the reusable Engine Win32 clock contract.

#include <cstdint>
#include <cstdio>

#include "engine_timer_win32.h"

namespace {
bool g_cancelRequested = false;

bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "Engine timer: %s\n", message);
    return condition;
}
} // namespace

extern "C" uint32_t vk_engine_win32_input_cancel_requested_v1() {
    return g_cancelRequested ? 1u : 0u;
}

int main() {
    bool ok = true;
    uint64_t qpc = UINT64_MAX;
    uint64_t frames = UINT64_MAX;
    ok &= check(vk_engine_win32_timer_get_qpc_us_v1(nullptr) ==
                    ENGINE_TIMER_STATUS_INVALID_ARGUMENT_V1,
                "null QPC output is rejected");
    ok &= check(vk_engine_win32_timer_get_qpc_us_v1(&qpc) ==
                    ENGINE_TIMER_STATUS_NOT_INITIALIZED_V1 && qpc == UINT64_MAX,
                "QPC query reports an uninitialized provider without writing output");
    ok &= check(vk_engine_win32_timer_get_frame_counter_v1(&frames) ==
                    ENGINE_TIMER_STATUS_NOT_INITIALIZED_V1 && frames == UINT64_MAX,
                "frame query reports an uninitialized provider without writing output");
    ok &= check(vk_engine_win32_timer_wait_v1(ENGINE_TIMER_WAIT_UNPACED_V1) ==
                    ENGINE_TIMER_STATUS_NOT_INITIALIZED_V1 &&
                    vk_engine_win32_timer_reset_phase_v1() ==
                        ENGINE_TIMER_STATUS_NOT_INITIALIZED_V1,
                "wait and phase reset reject use before initialization");

    ok &= check(vk_engine_win32_timer_init_v1() ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1,
                "QPC epoch and 70 Hz clock initialize");
    ok &= check(vk_engine_win32_timer_get_qpc_us_v1(&qpc) ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1,
                "QPC query succeeds after initialization");
    const uint64_t initialQpc = qpc;
    ok &= check(vk_engine_win32_timer_wait_v1(ENGINE_TIMER_WAIT_PACED_V1) ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1,
                "paced wait completes");
    ok &= check(vk_engine_win32_timer_get_frame_counter_v1(&frames) ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1 && frames == 1,
                "successful paced wait advances the absolute counter once");

    ok &= check(vk_engine_win32_timer_reset_phase_v1() ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1,
                "phase reset succeeds");
    ok &= check(vk_engine_win32_timer_get_frame_counter_v1(&frames) ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1 && frames == 1,
                "phase reset preserves the absolute frame count");
    ok &= check(vk_engine_win32_timer_wait_v1(ENGINE_TIMER_WAIT_UNPACED_V1) ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1,
                "unpaced advancement completes without a sleep request");
    ok &= check(vk_engine_win32_timer_get_frame_counter_v1(&frames) ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1 && frames == 2,
                "unpaced advancement increments the same absolute counter");

    ok &= check(vk_engine_win32_timer_wait_v1(2) ==
                    ENGINE_TIMER_STATUS_INVALID_ARGUMENT_V1,
                "unknown wait flags are rejected");
    ok &= check(vk_engine_win32_timer_get_frame_counter_v1(&frames) ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1 && frames == 2,
                "invalid wait flags do not advance the counter");

    g_cancelRequested = true;
    ok &= check(vk_engine_win32_timer_wait_v1(ENGINE_TIMER_WAIT_UNPACED_V1) ==
                    ENGINE_TIMER_STATUS_CANCELLED_V1,
                "Engine input cancellation is returned as status");
    ok &= check(vk_engine_win32_timer_get_frame_counter_v1(&frames) ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1 && frames == 2,
                "cancelled wait does not advance the counter");
    g_cancelRequested = false;
    ok &= check(vk_engine_win32_timer_wait_v1(ENGINE_TIMER_WAIT_UNPACED_V1) ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1 &&
                    vk_engine_win32_timer_get_frame_counter_v1(&frames) ==
                        ENGINE_TIMER_STATUS_SUCCESS_V1 && frames == 3,
                "timer remains usable after cancellation clears");
    ok &= check(vk_engine_win32_timer_get_qpc_us_v1(&qpc) ==
                    ENGINE_TIMER_STATUS_SUCCESS_V1 && qpc >= initialQpc,
                "QPC time remains monotonic across phase reset and waits");

    return ok ? 0 : 1;
}
