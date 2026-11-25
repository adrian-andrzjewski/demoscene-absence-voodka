// engine_input_win32.cpp - shared Win32 input workers and application state.
#include "engine_input_win32.h"

#include <windows.h>

namespace {

constexpr DWORD kMaximumPollIntervalMs = 1000;
constexpr DWORD kAutomationPollIntervalMs = 5;
struct InputWorker {
    HANDLE stop_event;
    HANDLE thread;
    HWND window;
    uint32_t cancel_virtual_key;
    DWORD poll_interval_ms;
};

struct AutomationWorker {
    HANDLE stop_event;
    HANDLE thread;
    HWND window;
    uint32_t pause_virtual_key;
    uint32_t pause_scan_code;
    int32_t pause_after_ms;
    int32_t close_after_ms;
};

InputWorker g_input_worker = {};
AutomationWorker g_automation_worker = {};
volatile LONG g_cancel_requested = 0;
alignas(8) volatile LONG64 g_pause_snapshot = 0;

bool input_worker_matches(HWND window,
                          uint32_t cancel_virtual_key,
                          DWORD poll_interval_ms) {
    return g_input_worker.thread != nullptr &&
           g_input_worker.window == window &&
           g_input_worker.cancel_virtual_key == cancel_virtual_key &&
           g_input_worker.poll_interval_ms == poll_interval_ms;
}

DWORD WINAPI input_worker_main(void*) {
    bool was_down = false;
    for (;;) {
        if (WaitForSingleObject(g_input_worker.stop_event,
                                g_input_worker.poll_interval_ms) == WAIT_OBJECT_0)
            break;

        const bool is_down =
            (GetAsyncKeyState(static_cast<int>(g_input_worker.cancel_virtual_key)) &
             0x8000) != 0;
        if (is_down && !was_down) {
            InterlockedExchange(&g_cancel_requested, 1);
            if (g_input_worker.window != nullptr) {
                PostMessageW(g_input_worker.window, WM_CLOSE, 0, 0);
            }
        }
        was_down = is_down;
    }
    return 0;
}

bool automation_worker_matches(const EngineInputAutomationConfigV1& config) {
    return g_automation_worker.thread != nullptr &&
           g_automation_worker.window == static_cast<HWND>(config.window) &&
           g_automation_worker.pause_virtual_key == config.pause_virtual_key &&
           g_automation_worker.pause_scan_code == config.pause_scan_code &&
           g_automation_worker.pause_after_ms == config.pause_after_ms &&
           g_automation_worker.close_after_ms == config.close_after_ms;
}

void post_pause_transition(bool key_up) {
    const uint32_t scan = g_automation_worker.pause_scan_code & 0xffu;
    const LPARAM key_data = static_cast<LPARAM>(
        (scan << 16) | (key_up ? 0xc0000000u : 0u));
    PostMessageW(g_automation_worker.window,
                 key_up ? WM_KEYUP : WM_KEYDOWN,
                 static_cast<WPARAM>(g_automation_worker.pause_virtual_key),
                 key_data);
}

void post_pause_pair() {
    post_pause_transition(false);
    post_pause_transition(true);
}

DWORD WINAPI automation_worker_main(void*) {
    const ULONGLONG started = GetTickCount64();
    bool pause_sent = false;
    bool resume_sent = false;

    for (;;) {
        if (WaitForSingleObject(g_automation_worker.stop_event,
                                kAutomationPollIntervalMs) == WAIT_OBJECT_0)
            break;

        const ULONGLONG elapsed = GetTickCount64() - started;
        if (!pause_sent && g_automation_worker.pause_after_ms >= 0 &&
            elapsed >= static_cast<ULONGLONG>(
                           g_automation_worker.pause_after_ms)) {
            post_pause_pair();
            pause_sent = true;
        }

        if (pause_sent && !resume_sent &&
            elapsed >= static_cast<ULONGLONG>(
                           g_automation_worker.pause_after_ms) + 1000u) {
            post_pause_pair();
            resume_sent = true;
        }

        if (g_automation_worker.close_after_ms >= 0 &&
            elapsed >= static_cast<ULONGLONG>(
                           g_automation_worker.close_after_ms)) {
            PostMessageW(g_automation_worker.window, WM_CLOSE, 0, 0);
            break;
        }
    }
    return 0;
}

uint32_t stop_worker(HANDLE* stop_event, HANDLE* thread) {
    if (*thread != nullptr) {
        if (*stop_event == nullptr)
            return ENGINE_INPUT_STATUS_WAIT_FAILURE_V1;
        if (!SetEvent(*stop_event))
            return ENGINE_INPUT_STATUS_EVENT_FAILURE_V1;
        if (WaitForSingleObject(*thread, INFINITE) != WAIT_OBJECT_0)
            return ENGINE_INPUT_STATUS_WAIT_FAILURE_V1;
        if (!CloseHandle(*thread))
            return ENGINE_INPUT_STATUS_WAIT_FAILURE_V1;
        *thread = nullptr;
    }
    if (*stop_event != nullptr) {
        if (!CloseHandle(*stop_event))
            return ENGINE_INPUT_STATUS_EVENT_FAILURE_V1;
        *stop_event = nullptr;
    }
    return ENGINE_INPUT_STATUS_SUCCESS_V1;
}

} // namespace

extern "C" uint32_t vk_engine_win32_input_start_v1(
    void* window,
    uint32_t cancel_virtual_key,
    uint32_t poll_interval_ms) {
    if (cancel_virtual_key > 0xffu || poll_interval_ms == 0 ||
        poll_interval_ms > kMaximumPollIntervalMs)
        return ENGINE_INPUT_STATUS_INVALID_ARGUMENT_V1;

    const HWND hwnd = static_cast<HWND>(window);
    if (g_input_worker.thread != nullptr) {
        return input_worker_matches(hwnd, cancel_virtual_key, poll_interval_ms)
                   ? ENGINE_INPUT_STATUS_SUCCESS_V1
                   : ENGINE_INPUT_STATUS_BUSY_V1;
    }
    if (g_input_worker.stop_event != nullptr)
        return ENGINE_INPUT_STATUS_BUSY_V1;

    InterlockedExchange(&g_cancel_requested, 0);
    InterlockedExchange64(&g_pause_snapshot, 0);
    g_input_worker.window = hwnd;
    g_input_worker.cancel_virtual_key = cancel_virtual_key;
    g_input_worker.poll_interval_ms = poll_interval_ms;
    g_input_worker.stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (g_input_worker.stop_event == nullptr) {
        g_input_worker = {};
        return ENGINE_INPUT_STATUS_EVENT_FAILURE_V1;
    }

    g_input_worker.thread = CreateThread(nullptr, 0, input_worker_main,
                                         nullptr, 0, nullptr);
    if (g_input_worker.thread == nullptr) {
        if (!CloseHandle(g_input_worker.stop_event))
            return ENGINE_INPUT_STATUS_EVENT_FAILURE_V1;
        g_input_worker = {};
        return ENGINE_INPUT_STATUS_THREAD_FAILURE_V1;
    }
    return ENGINE_INPUT_STATUS_SUCCESS_V1;
}

extern "C" uint32_t vk_engine_win32_input_stop_v1(void) {
    const uint32_t status = stop_worker(&g_input_worker.stop_event,
                                        &g_input_worker.thread);
    if (status == ENGINE_INPUT_STATUS_SUCCESS_V1)
        g_input_worker = {};
    return status;
}

extern "C" void vk_engine_win32_input_request_cancel_v1(void) {
    InterlockedExchange(&g_cancel_requested, 1);
}

extern "C" uint32_t vk_engine_win32_input_cancel_requested_v1(void) {
    return InterlockedCompareExchange(&g_cancel_requested, 0, 0) != 0 ? 1u : 0u;
}

extern "C" uint32_t vk_engine_win32_pause_state_v1(void) {
    const LONG64 snapshot = InterlockedCompareExchange64(&g_pause_snapshot, 0, 0);
    return static_cast<uint32_t>(snapshot) & 1u;
}

extern "C" uint32_t vk_engine_win32_pause_toggle_v1(
    uint32_t* out_transition_count) {
    LONG64 observed = InterlockedCompareExchange64(&g_pause_snapshot, 0, 0);
    for (;;) {
        const uint32_t old_state = static_cast<uint32_t>(observed) & 1u;
        const uint32_t old_count = static_cast<uint32_t>(
            static_cast<uint64_t>(observed) >> 32);
        const uint32_t new_state = old_state ^ 1u;
        const uint32_t new_count = old_count + 1u;
        const LONG64 desired = static_cast<LONG64>(
            (static_cast<uint64_t>(new_count) << 32) | new_state);
        const LONG64 previous = InterlockedCompareExchange64(
            &g_pause_snapshot, desired, observed);
        if (previous == observed) {
            if (out_transition_count != nullptr)
                *out_transition_count = new_count;
            return new_state;
        }
        observed = previous;
    }
}

extern "C" uint32_t vk_engine_win32_automation_start_v1(
    const EngineInputAutomationConfigV1* config) {
    if (config == nullptr ||
        config->struct_size != sizeof(EngineInputAutomationConfigV1) ||
        config->pause_virtual_key > 0xffu || config->pause_scan_code > 0xffu ||
        config->pause_after_ms < -1 || config->close_after_ms < -1 ||
        config->reserved != 0)
        return ENGINE_INPUT_STATUS_INVALID_ARGUMENT_V1;

    if (config->pause_after_ms < 0 && config->close_after_ms < 0)
        return ENGINE_INPUT_STATUS_SUCCESS_V1;
    if (config->window == nullptr)
        return ENGINE_INPUT_STATUS_INVALID_ARGUMENT_V1;
    if (g_automation_worker.thread != nullptr) {
        return automation_worker_matches(*config)
                   ? ENGINE_INPUT_STATUS_SUCCESS_V1
                   : ENGINE_INPUT_STATUS_BUSY_V1;
    }
    if (g_automation_worker.stop_event != nullptr)
        return ENGINE_INPUT_STATUS_BUSY_V1;

    g_automation_worker.window = static_cast<HWND>(config->window);
    g_automation_worker.pause_virtual_key = config->pause_virtual_key;
    g_automation_worker.pause_scan_code = config->pause_scan_code;
    g_automation_worker.pause_after_ms = config->pause_after_ms;
    g_automation_worker.close_after_ms = config->close_after_ms;
    g_automation_worker.stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (g_automation_worker.stop_event == nullptr) {
        g_automation_worker = {};
        return ENGINE_INPUT_STATUS_EVENT_FAILURE_V1;
    }

    g_automation_worker.thread = CreateThread(nullptr, 0,
                                              automation_worker_main, nullptr,
                                              0, nullptr);
    if (g_automation_worker.thread == nullptr) {
        if (!CloseHandle(g_automation_worker.stop_event))
            return ENGINE_INPUT_STATUS_EVENT_FAILURE_V1;
        g_automation_worker = {};
        return ENGINE_INPUT_STATUS_THREAD_FAILURE_V1;
    }
    return ENGINE_INPUT_STATUS_SUCCESS_V1;
}

extern "C" uint32_t vk_engine_win32_automation_stop_v1(void) {
    const uint32_t status = stop_worker(&g_automation_worker.stop_event,
                                        &g_automation_worker.thread);
    if (status == ENGINE_INPUT_STATUS_SUCCESS_V1)
        g_automation_worker = {};
    return status;
}
