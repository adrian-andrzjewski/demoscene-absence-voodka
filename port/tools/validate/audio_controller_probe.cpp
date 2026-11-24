// audio_controller_probe.cpp - Demo compatibility query/pump/self-check ABI.

#include "engine_audio_runtime.h"
#include "engine_audio_wasapi.h"

#include <cstdarg>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {
bool g_paused = false;
uint64_t g_qpcUs = 0;
uint32_t g_inputUpdates = 0;
uint32_t g_logCalls = 0;
uint32_t g_shutdownCalls = 0;
uint32_t g_setPausedCalls = 0;
uint32_t g_lastPaused = 0;
EngineAudioRuntimeInfo g_runtimeInfo{
    ENGINE_AUDIO_RUNTIME_INFO_SIZE,
    ENGINE_AUDIO_RUNTIME_ABI_VERSION,
};
}

extern "C" uint32_t engine_audio_runtime_query(EngineAudioRuntimeInfo* info) {
    if (!info || info->struct_size != ENGINE_AUDIO_RUNTIME_INFO_SIZE ||
        info->abi_version != ENGINE_AUDIO_RUNTIME_ABI_VERSION) {
        return ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT;
    }
    *info = g_runtimeInfo;
    return (g_runtimeInfo.flags & ENGINE_AUDIO_RUNTIME_INITIALIZED)
        ? ENGINE_AUDIO_RUNTIME_OK
        : ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED;
}

extern "C" uint32_t engine_audio_runtime_set_paused(uint32_t paused) {
    if (paused > 1) return ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT;
    ++g_setPausedCalls;
    g_lastPaused = paused;
    if (paused) g_runtimeInfo.flags |= ENGINE_AUDIO_RUNTIME_PAUSED;
    else g_runtimeInfo.flags &= ~ENGINE_AUDIO_RUNTIME_PAUSED;
    return ENGINE_AUDIO_RUNTIME_OK;
}

extern "C" int32_t vk_audio_is_paused() {
    return g_paused ? 1 : 0;
}

extern "C" uint64_t vk_timer_get_qpc_us() {
    g_qpcUs += 600000;
    return g_qpcUs;
}

extern "C" void vk_platform_update_input() {
    ++g_inputUpdates;
}

extern "C" int32_t vk_platform_quit_requested() {
    return 0;
}

extern "C" void vk_app_shutdown_and_exit() {
    ++g_shutdownCalls;
}

extern "C" void vk_log_printf(const char*, ...) {
    ++g_logCalls;
}

extern "C" uint32_t vk_audio_backend_modpos();
extern "C" uint32_t vk_audio_backend_mod_length();
extern "C" double vk_audio_backend_elapsed_seconds();
extern "C" void vk_audio_backend_pump();
extern "C" int32_t vk_audio_backend_self_check(int32_t seconds);

static bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "audio controller: %s\n", message);
    return condition;
}

int main() {
    bool ok = true;
    ok &= check(vk_audio_backend_modpos() == 0 &&
                    vk_audio_backend_mod_length() == 0 &&
                    vk_audio_backend_elapsed_seconds() == 0.0,
                "uninitialized compatibility queries default to zero");

    g_runtimeInfo.flags = ENGINE_AUDIO_RUNTIME_INITIALIZED |
                          ENGINE_AUDIO_RUNTIME_PLAYING;
    g_runtimeInfo.order_count = 42;
    g_runtimeInfo.modpos = 0x1234;
    g_runtimeInfo.elapsed_seconds = 1.6;
    g_runtimeInfo.provider_status = ENGINE_AUDIO_WASAPI_RUNNING;
    ok &= check(vk_audio_backend_modpos() == 0x1234 &&
                    vk_audio_backend_mod_length() == 42,
                "initialized query values come through Engine snapshot");
    ok &= check(std::fabs(vk_audio_backend_elapsed_seconds() - 1.6) < 1e-12,
                "elapsed-time compatibility query");

    g_paused = false;
    vk_audio_backend_pump();
    ok &= check(g_setPausedCalls == 1 && g_lastPaused == 0,
                "running app publishes resume request through Engine API");

    g_paused = true;
    vk_audio_backend_pump();
    ok &= check(g_setPausedCalls == 2 && g_lastPaused == 1,
                "app pause policy remains in Demo adapter");

    g_runtimeInfo.flags &= ~ENGINE_AUDIO_RUNTIME_PLAYING;
    g_paused = false;
    vk_audio_backend_pump();
    ok &= check(g_setPausedCalls == 3 && g_lastPaused == 1,
                "stopped playback keeps the transport paused");

    g_runtimeInfo.flags |= ENGINE_AUDIO_RUNTIME_PLAYING;
    g_runtimeInfo.provider_status = ENGINE_AUDIO_WASAPI_OK;
    g_runtimeInfo.underrun_events = 0;
    g_qpcUs = 0;
    g_inputUpdates = 0;
    g_logCalls = 0;
    g_shutdownCalls = 0;
    ok &= check(vk_audio_backend_self_check(1) == 0 && g_inputUpdates != 0 &&
                    g_logCalls == 1 && g_shutdownCalls == 0,
                "self-check app pump and transport report");

    g_qpcUs = 0;
    g_logCalls = 0;
    g_runtimeInfo.underrun_events = 1;
    ok &= check(vk_audio_backend_self_check(1) == 1 && g_logCalls == 1,
                "self-check reports underrun failure");

    return ok ? 0 : 1;
}
