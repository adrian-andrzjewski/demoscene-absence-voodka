// engine_input_probe.cpp - live Engine input/control and automation witness.
#include "engine_input_win32.h"
#include "engine_window.h"

#include <windows.h>

#include <array>
#include <cstdint>
#include <cstdio>

namespace {

struct EventLog {
    std::array<uint32_t, 8> types{};
    std::array<uint32_t, 8> values{};
    uint32_t count = 0;
    uint32_t pause_transitions = 0;
    uint32_t close_events = 0;
    uint32_t destroyed_events = 0;
};

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "engine input: %s\n", message);
    return condition;
}

void record_window_event(uint32_t type,
                         uint32_t value,
                         uint32_t flags,
                         void* context) {
    auto* log = static_cast<EventLog*>(context);
    if (type == ENGINE_WINDOW_EVENT_KEY_DOWN_V1 ||
        type == ENGINE_WINDOW_EVENT_KEY_UP_V1) {
        if (log->count < log->types.size()) {
            log->types[log->count] = type;
            log->values[log->count] = value;
            ++log->count;
        }
        if (type == ENGINE_WINDOW_EVENT_KEY_DOWN_V1 &&
            (flags & ENGINE_WINDOW_KEY_REPEAT_V1) == 0) {
            uint32_t ignored_count = 0;
            vk_engine_win32_pause_toggle_v1(&ignored_count);
            ++log->pause_transitions;
        }
    } else if (type == ENGINE_WINDOW_EVENT_CLOSE_REQUESTED_V1) {
        ++log->close_events;
        vk_engine_win32_input_request_cancel_v1();
    } else if (type == ENGINE_WINDOW_EVENT_DESTROYED_V1) {
        ++log->destroyed_events;
    }
}

} // namespace

int main() {
    bool ok = true;
    ok &= expect(vk_engine_win32_input_cancel_requested_v1() == 0,
                 "cancel state starts clear");
    ok &= expect(vk_engine_win32_pause_state_v1() == 0,
                 "pause state starts clear");

    ok &= expect(vk_engine_win32_input_start_v1(nullptr, 0x100, 8) ==
                     ENGINE_INPUT_STATUS_INVALID_ARGUMENT_V1,
                 "reject an out-of-range virtual key");
    ok &= expect(vk_engine_win32_input_start_v1(nullptr, 0xfe, 0) ==
                     ENGINE_INPUT_STATUS_INVALID_ARGUMENT_V1,
                 "reject a zero poll interval");
    ok &= expect(vk_engine_win32_input_start_v1(nullptr, 0xfe, 10) ==
                     ENGINE_INPUT_STATUS_SUCCESS_V1,
                 "start the Escape polling worker");
    ok &= expect(vk_engine_win32_input_start_v1(nullptr, 0xfe, 10) ==
                     ENGINE_INPUT_STATUS_SUCCESS_V1,
                 "repeat start with identical policy is idempotent");
    ok &= expect(vk_engine_win32_input_start_v1(nullptr, 0xfd, 10) ==
                     ENGINE_INPUT_STATUS_BUSY_V1,
                 "reject conflicting active input policy");

    vk_engine_win32_input_request_cancel_v1();
    ok &= expect(vk_engine_win32_input_cancel_requested_v1() == 1,
                 "request and query cancellation");
    uint32_t transition_count = 0;
    ok &= expect(vk_engine_win32_pause_toggle_v1(&transition_count) == 1 &&
                     transition_count == 1,
                 "atomically enter paused state");
    ok &= expect(vk_engine_win32_pause_toggle_v1(&transition_count) == 0 &&
                     transition_count == 2,
                 "atomically resume with a monotonic transition count");
    ok &= expect(vk_engine_win32_input_stop_v1() ==
                     ENGINE_INPUT_STATUS_SUCCESS_V1,
                 "stop and join input worker");
    ok &= expect(vk_engine_win32_input_stop_v1() ==
                     ENGINE_INPUT_STATUS_SUCCESS_V1,
                 "input stop is idempotent");

    EventLog log{};
    EngineWindowCreateInfoV1 window_info{};
    window_info.struct_size = sizeof(window_info);
    window_info.layout = ENGINE_WINDOW_LAYOUT_CENTERED_WORK_AREA_V1;
    window_info.instance = GetModuleHandleW(nullptr);
    window_info.title = L"Engine input automation probe";
    window_info.client_width = 64;
    window_info.client_height = 64;
    window_info.window_style = WS_OVERLAPPEDWINDOW;
    window_info.flags = ENGINE_WINDOW_CREATE_POST_QUIT_ON_DESTROY_V1;
    window_info.event_callback = record_window_event;
    window_info.event_context = &log;
    EngineWindowHandle window = nullptr;
    uint32_t create_error = ENGINE_WINDOW_CREATE_ERROR_NONE_V1;
    ok &= expect(vk_engine_win32_window_create_v1(
                     &window_info, &window, nullptr, &create_error) != 0,
                 "create a hidden window for message injection");

    if (!window) return 1;

    EngineInputAutomationConfigV1 automation{};
    automation.struct_size = sizeof(automation);
    automation.pause_virtual_key = VK_SPACE;
    automation.pause_scan_code = 0x39;
    automation.pause_after_ms = 10;
    automation.close_after_ms = 1150;
    automation.window = window;
    ok &= expect(vk_engine_win32_automation_start_v1(&automation) ==
                     ENGINE_INPUT_STATUS_SUCCESS_V1,
                 "start timed pause/close worker");
    ok &= expect(vk_engine_win32_automation_start_v1(&automation) ==
                     ENGINE_INPUT_STATUS_SUCCESS_V1,
                 "repeat automation start with identical policy");

    EngineInputAutomationConfigV1 conflicting = automation;
    conflicting.close_after_ms += 1;
    ok &= expect(vk_engine_win32_automation_start_v1(&conflicting) ==
                     ENGINE_INPUT_STATUS_BUSY_V1,
                 "reject conflicting active automation policy");

    const ULONGLONG deadline = GetTickCount64() + 3500;
    bool quit_seen = false;
    while (GetTickCount64() < deadline && !quit_seen) {
        uint32_t pump_status = ENGINE_WINDOW_PUMP_STATUS_NONE_V1;
        ok &= expect(vk_engine_win32_window_dispatch_v1(window, &pump_status) != 0,
                     "dispatch injected window events");
        quit_seen = (pump_status & ENGINE_WINDOW_PUMP_STATUS_QUIT_V1) != 0;
        if (!quit_seen) Sleep(1);
    }

    ok &= expect(quit_seen, "timed close reaches the normal WM_QUIT path");
    ok &= expect(log.count == 4, "pause and resume each post one key pair");
    const uint32_t expected_types[] = {
        ENGINE_WINDOW_EVENT_KEY_DOWN_V1,
        ENGINE_WINDOW_EVENT_KEY_UP_V1,
        ENGINE_WINDOW_EVENT_KEY_DOWN_V1,
        ENGINE_WINDOW_EVENT_KEY_UP_V1,
    };
    for (uint32_t i = 0; i < 4 && i < log.count; ++i) {
        ok &= expect(log.types[i] == expected_types[i],
                     "key event order matches pause/resume injection");
        ok &= expect(log.values[i] == 0x39,
                     "injected key preserves the DOS Space scan code");
    }
    ok &= expect(log.pause_transitions == 2 &&
                     vk_engine_win32_pause_state_v1() == 0,
                 "Demo responses return Engine state to resumed");
    ok &= expect(log.close_events == 1 && log.destroyed_events == 1,
                 "close and destroy are delivered once");
    ok &= expect(vk_engine_win32_input_cancel_requested_v1() == 1,
                 "window close requests Engine cancellation");

    ok &= expect(vk_engine_win32_automation_stop_v1() ==
                     ENGINE_INPUT_STATUS_SUCCESS_V1,
                 "join and release automation worker");
    ok &= expect(vk_engine_win32_automation_stop_v1() ==
                     ENGINE_INPUT_STATUS_SUCCESS_V1,
                 "automation stop is idempotent");
    ok &= expect(vk_engine_win32_window_destroy_v1(window) != 0,
                 "window destruction is idempotent after WM_CLOSE");
    return ok ? 0 : 1;
}
