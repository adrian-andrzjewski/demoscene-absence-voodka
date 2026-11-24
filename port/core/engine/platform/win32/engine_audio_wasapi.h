#pragma once

#include "engine_audio_transport.h"

#include <cstddef>
#include <cstdint>

#define ENGINE_AUDIO_WASAPI_ABI_VERSION 1u
#define ENGINE_AUDIO_WASAPI_ARGS_SIZE 48u
#define ENGINE_AUDIO_WASAPI_STATE_SIZE 36u

enum EngineAudioWasapiStatus {
    ENGINE_AUDIO_WASAPI_OK = 0u,
    ENGINE_AUDIO_WASAPI_INVALID_ARGUMENT = 1u,
    ENGINE_AUDIO_WASAPI_COM_INIT_FAILED = 2u,
    ENGINE_AUDIO_WASAPI_ENDPOINT_FAILED = 3u,
    ENGINE_AUDIO_WASAPI_FORMAT_UNSUPPORTED = 4u,
    ENGINE_AUDIO_WASAPI_CLIENT_FAILED = 5u,
    ENGINE_AUDIO_WASAPI_RENDER_FAILED = 6u,
    ENGINE_AUDIO_WASAPI_WAIT_FAILED = 7u,
    ENGINE_AUDIO_WASAPI_BUSY = 8u,
    ENGINE_AUDIO_WASAPI_RUNNING = 9u
};

// Valid only for the duration of one GetBuffer/ReleaseBuffer pair. Observers
// run on the real-time render thread and must return promptly, avoid blocking,
// and never retain the borrowed PCM pointer. The production Demo passes null.
typedef void (*EngineAudioWasapiPcmObserver)(
    void* context, const int16_t* pcm, uint32_t deviceFrames,
    uint32_t sourceFrames);

// The assembly provider uses one process-wide WASAPI/COM state block, matching
// the demo's single active soundtrack. A second concurrent worker is rejected
// with ENGINE_AUDIO_WASAPI_BUSY; sequential reuse is supported.

#pragma pack(push, 1)
struct EngineAudioWasapiWorkerArgs {
    uint32_t structSize;
    uint32_t abiVersion;
    EngineAudioPcmRing* ring;              // null means explicit silence
    EngineAudioLiveControl* control;
    struct EngineAudioWasapiRuntimeState* runtime;
    EngineAudioWasapiPcmObserver observer; // optional, Toolset-only in use
    void* observerContext;
};

struct EngineAudioWasapiRuntimeState {
    uint32_t structSize;
    uint32_t abiVersion;
    volatile uint32_t status;
    volatile int32_t nativeError;
    uint32_t bufferFrames;
    volatile uint32_t deviceFrames;
    volatile uint32_t publishedModPos;
    volatile uint32_t publishedPcmFrame;
    volatile uint32_t snapshotUpdates;
};
#pragma pack(pop)

static_assert(sizeof(EngineAudioWasapiWorkerArgs) ==
              ENGINE_AUDIO_WASAPI_ARGS_SIZE);
static_assert(offsetof(EngineAudioWasapiWorkerArgs, ring) == 8);
static_assert(offsetof(EngineAudioWasapiWorkerArgs, control) == 16);
static_assert(offsetof(EngineAudioWasapiWorkerArgs, runtime) == 24);
static_assert(offsetof(EngineAudioWasapiWorkerArgs, observer) == 32);
static_assert(offsetof(EngineAudioWasapiWorkerArgs, observerContext) == 40);
static_assert(sizeof(EngineAudioWasapiRuntimeState) ==
              ENGINE_AUDIO_WASAPI_STATE_SIZE);
static_assert(offsetof(EngineAudioWasapiRuntimeState, status) == 8);
static_assert(offsetof(EngineAudioWasapiRuntimeState, bufferFrames) == 16);
static_assert(offsetof(EngineAudioWasapiRuntimeState, deviceFrames) == 20);
static_assert(offsetof(EngineAudioWasapiRuntimeState, publishedModPos) == 24);
static_assert(offsetof(EngineAudioWasapiRuntimeState, publishedPcmFrame) == 28);
static_assert(offsetof(EngineAudioWasapiRuntimeState, snapshotUpdates) == 32);

extern "C" uint32_t __stdcall engine_audio_wasapi_ring_worker(void* args);
