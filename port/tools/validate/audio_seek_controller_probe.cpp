// audio_seek_controller_probe.cpp - Demo legacy scalar seek adapter witness.

#include "engine_audio_runtime.h"

#include <cstdint>
#include <cstdio>

extern "C" uint32_t vk_audio_backend_seek_rows(uint32_t modpos);
extern "C" uint32_t vk_audio_backend_seek_ms(int32_t milliseconds);
extern "C" uint32_t vk_audio_backend_seek_order(int32_t order);

namespace {
uint32_t g_status = ENGINE_AUDIO_RUNTIME_OK;
uint32_t g_transactionStatus = ENGINE_AUDIO_SEEK_COMMITTED_RUNNING;
uint32_t g_reachedModPos = 0x234;
uint32_t g_calls = 0;
uint32_t g_lastRequest = 0;
}

static uint32_t complete(EngineAudioSeekResult* result, uint32_t request) {
    ++g_calls;
    g_lastRequest = request;
    if (!result || result->struct_size != ENGINE_AUDIO_SEEK_RESULT_SIZE ||
        result->abi_version != ENGINE_AUDIO_RUNTIME_ABI_VERSION) {
        return ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT;
    }
    result->status = g_status;
    result->transaction_status = g_transactionStatus;
    result->reached_modpos = g_reachedModPos;
    return g_status;
}

extern "C" uint32_t engine_audio_runtime_seek_rows(
    uint32_t modpos, EngineAudioSeekResult* result) {
    return complete(result, modpos);
}

extern "C" uint32_t engine_audio_runtime_seek_ms(
    int32_t milliseconds, EngineAudioSeekResult* result) {
    return complete(result, static_cast<uint32_t>(milliseconds));
}

extern "C" uint32_t engine_audio_runtime_seek_order(
    int32_t order, EngineAudioSeekResult* result) {
    return complete(result, static_cast<uint32_t>(order));
}

static bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "audio seek adapter: %s\n", message);
    return condition;
}

int main() {
    bool ok = true;
    g_calls = 0;
    g_status = ENGINE_AUDIO_RUNTIME_OK;
    g_transactionStatus = ENGINE_AUDIO_SEEK_COMMITTED_RUNNING;
    g_reachedModPos = 0;
    ok &= check(vk_audio_backend_seek_rows(0) == 0 && g_calls == 1 &&
                    g_lastRequest == 0,
                "valid successful seek to ModPos zero is forwarded");

    g_reachedModPos = 0x234;
    ok &= check(vk_audio_backend_seek_rows(0x200) == 0x234 &&
                    g_lastRequest == 0x200,
                "legacy scalar adapter returns Engine reached ModPos");
    ok &= check(vk_audio_backend_seek_ms(500) == 0x234 &&
                    g_lastRequest == 500,
                "millisecond seek forwards its signed input");
    ok &= check(vk_audio_backend_seek_order(7) == 0x234 &&
                    g_lastRequest == 7,
                "order seek forwards its signed input");

    g_status = ENGINE_AUDIO_RUNTIME_SEEK_COMMITTED_PAUSED;
    g_transactionStatus = ENGINE_AUDIO_SEEK_COMMITTED_PAUSED;
    ok &= check(vk_audio_backend_seek_rows(0x500) == 0,
                "legacy scalar ABI maps committed-paused to zero");
    g_status = ENGINE_AUDIO_RUNTIME_SEEK_FAILED;
    g_transactionStatus = ENGINE_AUDIO_SEEK_NOT_COMMITTED;
    ok &= check(vk_audio_backend_seek_rows(0x900) == 0,
                "legacy scalar ABI maps transaction failure to zero");
    g_status = ENGINE_AUDIO_RUNTIME_BUSY;
    ok &= check(vk_audio_backend_seek_rows(0x901) == 0,
                "legacy scalar ABI maps Engine BUSY to zero");

    return ok ? 0 : 1;
}
