// engine_window_probe.cpp - Engine Win32 window lifecycle integration witness.

#include "engine_window.h"

#include <windows.h>

namespace {

struct EventLog {
    uint32_t count;
    uint32_t types[8];
    uint32_t values[8];
    uint32_t flags[8];
};

void record_event(uint32_t type, uint32_t value, uint32_t flags,
                  void* context) {
    EventLog* log = static_cast<EventLog*>(context);
    if (!log || log->count >= 8) return;
    const uint32_t index = log->count++;
    log->types[index] = type;
    log->values[index] = value;
    log->flags[index] = flags;
}

bool expect(bool condition, const char* message) {
    if (!condition) OutputDebugStringA(message);
    return condition;
}

} // namespace

int main() {
    EngineWindowCreateInfoV1 invalid{};
    invalid.struct_size = sizeof(invalid);
    invalid.layout = ENGINE_WINDOW_LAYOUT_CENTERED_WORK_AREA_V1;
    invalid.instance = GetModuleHandleW(nullptr);
    invalid.title = L"invalid dimensions";
    invalid.client_width = 0;
    invalid.client_height = 200;
    EngineWindowHandle rejected = reinterpret_cast<void*>(1);
    uint32_t error = ENGINE_WINDOW_CREATE_ERROR_NONE_V1;
    if (!expect(!vk_engine_win32_window_create_v1(
                    &invalid, &rejected, nullptr, &error) &&
                    rejected == nullptr &&
                    error == ENGINE_WINDOW_CREATE_ERROR_INVALID_ARGUMENT_V1,
                "EngineWindowCreate must reject invalid dimensions\n")) return 1;

    EventLog log{};
    EngineWindowCreateInfoV1 config{};
    config.struct_size = sizeof(config);
    config.layout = ENGINE_WINDOW_LAYOUT_CENTERED_WORK_AREA_V1;
    config.instance = GetModuleHandleW(nullptr);
    config.title = L"Engine window service probe";
    config.client_width = 320;
    config.client_height = 200;
    config.class_style = 0;
    config.window_style = WS_OVERLAPPEDWINDOW;
    config.extended_style = 0;
    config.flags = ENGINE_WINDOW_CREATE_POST_QUIT_ON_DESTROY_V1;
    config.event_callback = record_event;
    config.event_context = &log;

    EngineWindowHandle window = nullptr;
    EngineWindowGeometryV1 geometry{};
    error = ENGINE_WINDOW_CREATE_ERROR_NONE_V1;
    if (!expect(vk_engine_win32_window_create_v1(
                    &config, &window, &geometry, &error) &&
                    window != nullptr &&
                    error == ENGINE_WINDOW_CREATE_ERROR_NONE_V1 &&
                    geometry.width > 0 && geometry.height > 0,
                "EngineWindowCreate must return a live hidden window\n")) return 2;

    HWND nativeWindow = static_cast<HWND>(window);
    const LPARAM keyDown = static_cast<LPARAM>(
        (0x39u << 16) | 0x40000000u | 0x01000000u);
    const LPARAM keyUp = static_cast<LPARAM>((0x39u << 16) | 0x01000000u);
    if (!expect(PostMessageW(nativeWindow, WM_KEYDOWN, VK_SPACE, keyDown) != FALSE &&
                    PostMessageW(nativeWindow, WM_KEYUP, VK_SPACE, keyUp) != FALSE &&
                    PostMessageW(nativeWindow, WM_CLOSE, 0, 0) != FALSE,
                "Win32 test events must queue successfully\n")) return 3;

    uint32_t pumpStatus = ENGINE_WINDOW_PUMP_STATUS_NONE_V1;
    if (!expect(vk_engine_win32_window_dispatch_v1(window, &pumpStatus) &&
                    pumpStatus == ENGINE_WINDOW_PUMP_STATUS_QUIT_V1,
                "Engine message dispatch must report WM_QUIT\n")) return 4;

    if (!expect(log.count == 4 &&
                    log.types[0] == ENGINE_WINDOW_EVENT_KEY_DOWN_V1 &&
                    log.values[0] == 0x39u &&
                    log.flags[0] == (ENGINE_WINDOW_KEY_REPEAT_V1 |
                                     ENGINE_WINDOW_KEY_EXTENDED_V1) &&
                    log.types[1] == ENGINE_WINDOW_EVENT_KEY_UP_V1 &&
                    log.values[1] == 0x39u &&
                    log.flags[1] == ENGINE_WINDOW_KEY_EXTENDED_V1 &&
                    log.types[2] == ENGINE_WINDOW_EVENT_CLOSE_REQUESTED_V1 &&
                    log.types[3] == ENGINE_WINDOW_EVENT_DESTROYED_V1,
                "Engine must preserve key and close event order and metadata\n")) return 5;

    if (!expect(vk_engine_win32_window_destroy_v1(window) &&
                    vk_engine_win32_window_destroy_v1(window) &&
                    vk_engine_win32_window_destroy_v1(nullptr),
                "Engine window destruction must be idempotent\n")) return 6;
    return 0;
}
