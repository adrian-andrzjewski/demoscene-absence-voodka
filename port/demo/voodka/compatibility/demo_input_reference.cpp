// demo_input_reference.cpp - reference adapter for the legacy EOS key map.
#include "engine_input_win32.h"
#include "engine_window.h"
#include "platform_abi.h"

#include <windows.h>
#include <cstring>

namespace vk {

namespace {
constexpr uint32_t kEscapeScanCode = 1;
constexpr uint32_t kEscapePollIntervalMs = 8;
uint8_t g_key_pressed[128] = {};  // EOS Key_Map, owned by Demo.
bool g_escape_queued = false;
EngineWindowHandle g_window = nullptr;
}

bool inputInit(void* window) {
    if (vk_engine_win32_input_start_v1(
            window, VK_ESCAPE, kEscapePollIntervalMs) !=
        ENGINE_INPUT_STATUS_SUCCESS_V1)
        return false;
    g_window = static_cast<EngineWindowHandle>(window);
    return true;
}

bool inputShutdown() {
    if (vk_engine_win32_input_stop_v1() !=
        ENGINE_INPUT_STATUS_SUCCESS_V1)
        return false;
    g_window = nullptr;
    return true;
}

void requestQuit() {
    vk_engine_win32_input_request_cancel_v1();
}

bool quitRequested() {
    return vk_engine_win32_input_cancel_requested_v1() != 0;
}

void keyDown(uint8_t scancode) {
    if (scancode >= 128) return;
    g_key_pressed[scancode] = 1;
    if (scancode == kEscapeScanCode) {
        g_escape_queued = true;
        requestQuit();
    }
}

void keyUp(uint8_t scancode) {
    if (scancode >= 128) return;
    g_key_pressed[scancode] = 0;
}

void keyReset() {
    std::memset(g_key_pressed, 0, sizeof g_key_pressed);
}

uint8_t* rawKeyMap() {
    return g_key_pressed;
}

void clearEscapeQueue() {
    g_escape_queued = false;
}

bool escapeQueued() {
    return g_escape_queued;
}

int isKeyDown(int scancode) {
    if (scancode < 0 || scancode >= 128) return 0;
    return g_key_pressed[scancode] != 0;
}

void updateInput() {
    if (g_window == nullptr) return;
    uint32_t pump_status = ENGINE_WINDOW_PUMP_STATUS_NONE_V1;
    if (!vk_engine_win32_window_dispatch_v1(
            g_window, &pump_status) ||
        (pump_status & ENGINE_WINDOW_PUMP_STATUS_QUIT_V1) != 0) {
        requestQuit();
    }
}

} // namespace vk
