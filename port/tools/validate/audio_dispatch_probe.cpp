// audio_dispatch_probe.cpp - differential witness for the NASM audio ABI shim.

#include "platform_abi.h"
#include "demo_product_abi.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
int g_initCalls = 0;
int g_shutdownCalls = 0;
int g_playCalls = 0;
int g_stopCalls = 0;
int g_pumpCalls = 0;
int g_seekRowsCalls = 0;
int g_seekMsCalls = 0;
int g_seekOrderCalls = 0;
int g_selfCheckCalls = 0;
int g_logCalls = 0;
const char* g_lastPath = nullptr;
int g_lastRate = 0;
uint32_t g_lastValue = 0;
int g_lastSigned = 0;
}

extern "C" void vk_log_printf(const char* fmt, ...) {
    ++g_logCalls;
    if (!fmt || std::strcmp(fmt,
            "[audio] libxmp reference path is unavailable in VOODKA.exe\n") != 0) {
        std::fprintf(stderr, "unexpected audio dispatch log format\n");
        std::fflush(stderr);
        std::abort();
    }
}

extern "C" int32_t vk_audio_backend_init(const char* path, int32_t rate) {
    ++g_initCalls;
    g_lastPath = path;
    g_lastRate = rate;
    return 17;
}
extern "C" void vk_audio_backend_shutdown() { ++g_shutdownCalls; }
extern "C" int32_t vk_audio_backend_play() { ++g_playCalls; return 19; }
extern "C" int32_t vk_audio_backend_stop() { ++g_stopCalls; return 23; }
extern "C" uint32_t vk_audio_backend_modpos() { return 0x1234u; }
extern "C" uint32_t vk_audio_backend_mod_length() { return 0x56u; }
extern "C" double vk_audio_backend_elapsed_seconds() { return 12.5; }
extern "C" void vk_audio_backend_pump() { ++g_pumpCalls; }
extern "C" uint32_t vk_audio_backend_seek_rows(uint32_t value) {
    ++g_seekRowsCalls;
    g_lastValue = value;
    return value + 1;
}
extern "C" uint32_t vk_audio_backend_seek_ms(int32_t value) {
    ++g_seekMsCalls;
    g_lastSigned = value;
    return static_cast<uint32_t>(value + 2);
}
extern "C" uint32_t vk_audio_backend_seek_order(int32_t value) {
    ++g_seekOrderCalls;
    g_lastSigned = value;
    return static_cast<uint32_t>(value + 3);
}
extern "C" int32_t vk_audio_backend_self_check(int32_t value) {
    ++g_selfCheckCalls;
    g_lastSigned = value;
    return 29;
}

static bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "audio dispatch: %s\n", message);
    return condition;
}

int main() {
    const char* path = "probe.mod";
    bool ok = true;

    ok &= check(vk_audio_init_impl(path, 44100) == 17, "init result");
    ok &= check(g_initCalls == 1 && g_lastPath == path && g_lastRate == 44100,
                "init forwarding");
    ok &= check(vk_audio_play_impl() == 19 && vk_audio_stop_impl() == 23,
                "play/stop forwarding");
    vk_audio_pump_impl();
    ok &= check(g_pumpCalls == 1, "pump forwarding");
    ok &= check(vk_audio_get_modpos_impl() == 0x1234u &&
                    vk_audio_get_mod_length_impl() == 0x56u,
                "position forwarding");
    ok &= check(vk_audio_elapsed_seconds_impl() == 12.5, "elapsed forwarding");
    ok &= check(vk_audio_seek_rows_impl(0x200) == 0x201 && g_lastValue == 0x200,
                "row seek forwarding");
    ok &= check(vk_audio_seek_ms_impl(500) == 502 && g_lastSigned == 500,
                "millisecond seek forwarding");
    ok &= check(vk_audio_seek_order_impl(7) == 10 && g_lastSigned == 7,
                "order seek forwarding");
    ok &= check(vk_audio_self_check_impl(4) == 29 && g_lastSigned == 4,
                "self-check forwarding");

    vk_audio_set_assembly_mode_impl(0);
    ok &= check(vk_audio_init_impl(path, 22050) == 0, "disabled init result");
    ok &= check(vk_audio_play_impl() == 0 && vk_audio_stop_impl() == 0,
                "disabled play/stop result");
    vk_audio_pump_impl();
    ok &= check(vk_audio_get_modpos_impl() == 0 &&
                    vk_audio_get_mod_length_impl() == 0,
                "disabled scalar result");
    ok &= check(vk_audio_elapsed_seconds_impl() == 0.0,
                "disabled elapsed result");
    ok &= check(vk_audio_seek_rows_impl(1) == 0 &&
                    vk_audio_seek_ms_impl(2) == 0 &&
                    vk_audio_seek_order_impl(3) == 0,
                "disabled seek result");
    ok &= check(vk_audio_self_check_impl(4) == 1, "disabled self-check result");
    ok &= check(g_logCalls == 1 && g_initCalls == 1 && g_pumpCalls == 1,
                "disabled calls do not reach player");

    vk_audio_shutdown_impl();
    ok &= check(g_shutdownCalls == 1, "shutdown always forwards");
    return ok ? 0 : 1;
}
