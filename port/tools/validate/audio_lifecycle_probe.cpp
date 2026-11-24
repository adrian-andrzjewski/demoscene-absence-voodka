// audio_lifecycle_probe.cpp - Demo adapter to the Engine audio runtime ABI.

#include <windows.h>

#include "engine_audio_contract.h"
#include "engine_audio_runtime.h"
#include "engine_audio_wasapi.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" {
uint8_t voodka_embedded_module_decoded[8]{};
uint32_t voodka_embedded_module_size =
    static_cast<uint32_t>(sizeof(voodka_embedded_module_decoded));

uint32_t vk_audio_backend_init(const char*, int32_t);
void vk_audio_backend_shutdown();
int32_t vk_audio_backend_play();
int32_t vk_audio_backend_stop();
}

namespace {
uint32_t g_initCalls = 0;
uint32_t g_shutdownCalls = 0;
uint32_t g_logCalls = 0;
uint32_t g_nextStatus = ENGINE_AUDIO_RUNTIME_OK;
uint32_t g_nextStage = ENGINE_AUDIO_RUNTIME_INIT_STAGE_NONE;
bool g_moduleViewOk = true;
EngineAudioRuntimeInfo g_runtimeInfo{
    ENGINE_AUDIO_RUNTIME_INFO_SIZE,
    ENGINE_AUDIO_RUNTIME_ABI_VERSION,
};
const char* g_lastFormat = nullptr;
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

extern "C" uint32_t engine_audio_runtime_init(
    const EngineAudioModuleView* module, const EngineAudioConfig* config,
    EngineAudioRuntimeInitResult* result) {
    ++g_initCalls;
    g_moduleViewOk = module && config && result &&
        module->struct_size == ENGINE_AUDIO_MODULE_VIEW_SIZE &&
        module->abi_version == ENGINE_AUDIO_ABI_VERSION &&
        module->data == voodka_embedded_module_decoded &&
        module->byte_size == voodka_embedded_module_size &&
        module->flags == 0 &&
        config->struct_size == ENGINE_AUDIO_CONFIG_SIZE &&
        config->abi_version == ENGINE_AUDIO_ABI_VERSION &&
        config->profile_id == ENGINE_AUDIO_PROFILE_FT2_14CH_44100_S16_STEREO &&
        config->reserved == 0 &&
        result->struct_size == ENGINE_AUDIO_RUNTIME_INIT_RESULT_SIZE &&
        result->abi_version == ENGINE_AUDIO_RUNTIME_ABI_VERSION;
    if (!g_moduleViewOk) return ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT;

    result->status = g_nextStatus;
    result->stage = g_nextStage;
    result->detail = 23;
    result->producer_failed = 1;
    result->producer_done = 2;
    result->producer_error = 3;
    result->ring_write_frame = 8192;
    result->ring_read_frame = 17;
    result->provider_status = 4;
    result->provider_error = -5;
    if (g_nextStatus != ENGINE_AUDIO_RUNTIME_OK) return g_nextStatus;

    g_runtimeInfo.flags = ENGINE_AUDIO_RUNTIME_INITIALIZED |
                          ENGINE_AUDIO_RUNTIME_PLAYING;
    g_runtimeInfo.order_count = 7;
    g_runtimeInfo.provider_status = ENGINE_AUDIO_WASAPI_RUNNING;
    g_runtimeInfo.provider_error = 0;
    return ENGINE_AUDIO_RUNTIME_OK;
}

extern "C" uint32_t engine_audio_runtime_shutdown(
    EngineAudioRuntimeInfo* finalInfo) {
    ++g_shutdownCalls;
    if (!finalInfo || finalInfo->struct_size != ENGINE_AUDIO_RUNTIME_INFO_SIZE ||
        finalInfo->abi_version != ENGINE_AUDIO_RUNTIME_ABI_VERSION) {
        return ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT;
    }
    *finalInfo = g_runtimeInfo;
    g_runtimeInfo = EngineAudioRuntimeInfo{
        ENGINE_AUDIO_RUNTIME_INFO_SIZE,
        ENGINE_AUDIO_RUNTIME_ABI_VERSION,
    };
    return ENGINE_AUDIO_RUNTIME_OK;
}

extern "C" uint32_t engine_audio_runtime_play() {
    g_runtimeInfo.flags |= ENGINE_AUDIO_RUNTIME_PLAYING;
    return ENGINE_AUDIO_RUNTIME_OK;
}

extern "C" uint32_t engine_audio_runtime_stop() {
    g_runtimeInfo.flags &= ~ENGINE_AUDIO_RUNTIME_PLAYING;
    return ENGINE_AUDIO_RUNTIME_OK;
}

extern "C" void vk_log_printf(const char* format, ...) {
    ++g_logCalls;
    g_lastFormat = format;
}

static bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "audio lifecycle: %s\n", message);
    return condition;
}

static bool expectFailure(uint32_t status, uint32_t stage,
                          const char* expectedFormat, const char* message) {
    g_nextStatus = status;
    g_nextStage = stage;
    g_lastFormat = nullptr;
    g_logCalls = 0;
    const bool returnedFailure = vk_audio_backend_init("synthetic.mod", 44100) == 0;
    const bool ok = check(returnedFailure &&
                              g_logCalls == (expectedFormat ? 1u : 0u) &&
                              (!expectedFormat ||
                               (g_lastFormat &&
                                std::strcmp(g_lastFormat, expectedFormat) == 0)),
                          message);
    if (!ok) {
        std::fprintf(stderr, "audio lifecycle: stage=%u status=%u format=%s\n",
                     stage, status, g_lastFormat ? g_lastFormat : "(none)");
    }
    return ok;
}

int main() {
    SetEnvironmentVariableA("VOODKA_ASM_AUDIO_FAIL_DEVICE", nullptr);
    bool ok = true;

    g_initCalls = g_shutdownCalls = g_logCalls = 0;
    ok &= check(vk_audio_backend_init(nullptr, 44100) == 0 && g_initCalls == 0,
                "null module path rejection remains in Demo");

    SetEnvironmentVariableA("VOODKA_ASM_AUDIO_FAIL_DEVICE", "1");
    g_logCalls = 0;
    ok &= check(vk_audio_backend_init("ignored.mod", 44100) == 0 &&
                    g_initCalls == 0 && g_logCalls == 1,
                "forced device failure hook runs before Engine initialization");
    SetEnvironmentVariableA("VOODKA_ASM_AUDIO_FAIL_DEVICE", nullptr);

    g_nextStatus = ENGINE_AUDIO_RUNTIME_OK;
    g_nextStage = ENGINE_AUDIO_RUNTIME_INIT_STAGE_NONE;
    ok &= check(vk_audio_backend_init("synthetic.mod", 44100) == 1 &&
                    g_initCalls == 1 && g_moduleViewOk &&
                    g_runtimeInfo.flags == (ENGINE_AUDIO_RUNTIME_INITIALIZED |
                                            ENGINE_AUDIO_RUNTIME_PLAYING) &&
                    g_lastFormat != nullptr,
                "Demo builds the embedded borrowed view and forwards profile");
    ok &= check(vk_audio_backend_init("ignored.mod", 44100) == 1 && g_initCalls == 1,
                "legacy repeated init remains successful without duplicate start");
    ok &= check(vk_audio_backend_stop() == 1 &&
                    !(g_runtimeInfo.flags & ENGINE_AUDIO_RUNTIME_PLAYING),
                "legacy stop forwards to Engine");
    ok &= check(vk_audio_backend_play() == 1 &&
                    (g_runtimeInfo.flags & ENGINE_AUDIO_RUNTIME_PLAYING),
                "legacy play forwards to Engine");

    g_runtimeInfo.device_frames = 44100;
    g_runtimeInfo.underrun_events = 2;
    g_runtimeInfo.snapshot_updates = 99;
    g_logCalls = 0;
    vk_audio_backend_shutdown();
    ok &= check(g_shutdownCalls == 1 && g_runtimeInfo.flags == 0 &&
                    g_logCalls == 1,
                "shutdown forwards the final snapshot before Demo logging");

    ok &= expectFailure(ENGINE_AUDIO_RUNTIME_STORAGE_FAILED,
                  ENGINE_AUDIO_RUNTIME_INIT_STAGE_STORAGE,
                  "[audio-asm] native module/storage preparation failed status=%u\n",
                  "storage failure details are logged by Demo");
    ok &= expectFailure(ENGINE_AUDIO_RUNTIME_RING_FAILED,
                  ENGINE_AUDIO_RUNTIME_INIT_STAGE_RING,
                  "[audio-asm] ring initialization failed\n",
                  "ring failure is logged by Demo");
    ok &= expectFailure(ENGINE_AUDIO_RUNTIME_PRODUCER_START_FAILED,
                  ENGINE_AUDIO_RUNTIME_INIT_STAGE_PRODUCER,
                  "[audio-asm] producer prebuffer failed failed=%ld done=%ld error=%ld write=%u read=%u\n",
                  "producer/prebuffer diagnostics are logged by Demo");
    ok &= expectFailure(ENGINE_AUDIO_RUNTIME_OUTPUT_START_FAILED,
                  ENGINE_AUDIO_RUNTIME_INIT_STAGE_OUTPUT_START,
                  "[audio-asm] worker controller creation failed\n",
                  "worker creation failure is logged by Demo");
    ok &= expectFailure(ENGINE_AUDIO_RUNTIME_OUTPUT_START_FAILED,
                  ENGINE_AUDIO_RUNTIME_INIT_STAGE_OUTPUT_EXIT,
                  "[audio-asm] assembly WASAPI worker exited during startup\n",
                  "early worker exit is logged by Demo");

    return ok ? 0 : 1;
}
