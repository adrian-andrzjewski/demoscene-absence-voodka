// engine_audio_runtime_probe.cpp - Engine runtime orchestration contract.

#include <windows.h>

#include "audio_controller_abi.h"
#include "audio_ring_abi.h"
#include "audio_service_abi.h"
#include "audio_seek_abi.h"
#include "audio_workers_abi.h"
#include "engine_audio_runtime.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {
std::array<uint8_t, 8> g_moduleBytes{};
uint32_t g_tickStarts[] = {0, 44100, 88200, 132300, 176400};
uint32_t g_modpos[] = {0, 0, 0x200, 0x500, 0x900};
uint32_t g_tickTimes[] = {0, 10, 10, 20, 30};
AudioTickState g_states[5]{};
int16_t g_ringSamples[16384 * 2]{};
AudioRingMarker g_ringMarkers[16384]{};
AudioTickState g_producerStates[5]{};
int16_t g_producerPcm[16]{};
AudioMixerHistory g_history{};
uint32_t g_storageStatus = ENGINE_AUDIO_STATUS_OK;
uint32_t g_storageCalls = 0;
bool g_invalidRingView = false;
uint32_t g_ringInitStatus = 0;
uint32_t g_ringInitCalls = 0;
uint32_t g_ringCloseCalls = 0;
uint32_t g_startStatus = 0;
uint32_t g_startCalls = 0;
uint32_t g_stopCalls = 0;
uint32_t g_issueStatus = 1;
uint32_t g_issueCalls = 0;
uint32_t g_transactionStatus = ENGINE_AUDIO_SEEK_COMMITTED_RUNNING;
uint32_t g_transactionCalls = 0;
uint32_t g_lastTargetTick = UINT32_MAX;
bool g_workerArgsOk = true;
bool g_stopArgsOk = true;
}

extern "C" uint32_t engine_audio_storage_prepare(
    const EngineAudioModuleView* module, const EngineAudioConfig* config,
    AudioAssemblyStorage* storage) {
    ++g_storageCalls;
    if (!module || !config || !storage ||
        module->struct_size != ENGINE_AUDIO_MODULE_VIEW_SIZE ||
        module->abi_version != ENGINE_AUDIO_ABI_VERSION ||
        module->data != g_moduleBytes.data() ||
        config->profile_id != ENGINE_AUDIO_PROFILE_FT2_14CH_44100_S16_STEREO) {
        return ENGINE_AUDIO_STATUS_INVALID_ARGUMENT;
    }
    *storage = {};
    if (g_storageStatus != ENGINE_AUDIO_STATUS_OK) return g_storageStatus;
    storage->module = module->data;
    storage->moduleSize = module->byte_size;
    storage->stateFrames = 5;
    storage->totalFrames = 220500;
    storage->maxTickFrames = 44100;
    storage->orderCount = 4;
    storage->rowsPerLoop = 64;
    storage->scratchFrames = 8;
    storage->tickStarts = g_tickStarts;
    storage->modposByTick = g_modpos;
    storage->tickTimesMs = g_tickTimes;
    storage->states = g_states;
    storage->ringSamples = g_invalidRingView ? nullptr : g_ringSamples;
    storage->ringMarkers = g_ringMarkers;
    storage->producerStates = g_producerStates;
    storage->producerPcm = g_producerPcm;
    storage->producerHistory = &g_history;
    return ENGINE_AUDIO_STATUS_OK;
}

extern "C" uint32_t asm_audio_ring_init(
    AudioPcmRing* ring, int16_t* samples, uint32_t capacity,
    AudioRingMarker* markers, uint32_t markerCapacity) {
    ++g_ringInitCalls;
    if (g_ringInitStatus != 0) return g_ringInitStatus;
    if (!ring || !samples || !markers || capacity != 16384 ||
        markerCapacity != 16384) return 1;
    *ring = {};
    ring->samples = samples;
    ring->capacityFrames = capacity;
    ring->mask = capacity - 1;
    ring->markers = markers;
    ring->markerCapacity = markerCapacity;
    ring->markerMask = markerCapacity - 1;
    return 0;
}

extern "C" void asm_audio_ring_close(AudioPcmRing* ring) {
    ++g_ringCloseCalls;
    if (ring) {
        ring->closed = 1;
        ring->samples = nullptr;
        ring->markers = nullptr;
    }
}

extern "C" uint32_t engine_audio_start_workers(
    const AudioWorkerLifecycleArgs* args) {
    ++g_startCalls;
    auto* runtime = reinterpret_cast<EngineAudioRuntimeStateView*>(
        engine_audio_runtime_state);
    g_workerArgsOk = args &&
        args->producerHandle == &runtime->producerHandle &&
        args->producerEntry != 0 && args->producerArgs == &runtime->producerArgs &&
        args->ring == &runtime->ring &&
        args->producerFailed == reinterpret_cast<volatile uint32_t*>(
            &runtime->producerFailed) &&
        args->workerHandle == &runtime->workerControllerHandle &&
        args->workerEntry != 0 && args->workerArgs == &runtime->workerArgs &&
        args->control == &runtime->control &&
        args->producerStop == reinterpret_cast<volatile uint32_t*>(
            &runtime->producerStop) &&
        runtime->workerArgs.structSize == ENGINE_AUDIO_WASAPI_ARGS_SIZE &&
        runtime->workerArgs.abiVersion == ENGINE_AUDIO_WASAPI_ABI_VERSION &&
        runtime->workerArgs.ring == &runtime->ring &&
        runtime->workerArgs.control == &runtime->control &&
        runtime->workerArgs.runtime == &runtime->workerState &&
        runtime->workerArgs.observer == nullptr;
    runtime->workerState.status = ENGINE_AUDIO_WASAPI_RUNNING;
    runtime->workerState.nativeError = 0;
    runtime->workerState.bufferFrames = 8192;
    runtime->workerState.deviceFrames = 9000;
    runtime->workerState.publishedModPos = 0x123;
    runtime->workerState.publishedPcmFrame = 44100;
    runtime->workerState.snapshotUpdates = 55;
    runtime->ring.writeFrame = g_startStatus == 1 ? 17 : 8192;
    runtime->ring.readFrame = 0;
    runtime->producerFailed = g_startStatus == 1 ? 1 : 0;
    runtime->producerDone = g_startStatus == 1 ? 1 : 0;
    runtime->producerError = g_startStatus == 1 ? 3 : 0;
    runtime->workerControllerResult = static_cast<int32_t>(g_startStatus);
    if (g_startStatus != 0) runtime->producerHandle = reinterpret_cast<void*>(0x1111);
    if (g_startStatus == 3) runtime->workerControllerHandle = reinterpret_cast<void*>(0x2222);
    if (g_startStatus == 0) {
        runtime->producerHandle = reinterpret_cast<void*>(0x1111);
        runtime->workerControllerHandle = reinterpret_cast<void*>(0x2222);
    }
    return g_workerArgsOk ? g_startStatus : 99;
}

extern "C" uint32_t engine_audio_stop_workers(
    const AudioWorkerLifecycleArgs* args) {
    ++g_stopCalls;
    auto* runtime = reinterpret_cast<EngineAudioRuntimeStateView*>(
        engine_audio_runtime_state);
    g_stopArgsOk = args &&
        args->producerHandle == &runtime->producerHandle &&
        args->producerEntry == 0 && args->producerArgs == nullptr &&
        args->ring == nullptr &&
        args->workerHandle == &runtime->workerControllerHandle &&
        args->workerEntry == 0 && args->workerArgs == nullptr &&
        args->control == &runtime->control &&
        args->producerStop == reinterpret_cast<volatile uint32_t*>(
            &runtime->producerStop);
    if (args && args->producerHandle) *args->producerHandle = nullptr;
    if (args && args->workerHandle) *args->workerHandle = nullptr;
    return g_stopArgsOk ? 1u : 0u;
}

extern "C" uint32_t __stdcall engine_audio_producer_thread(void*) {
    return 0;
}

extern "C" uint32_t __stdcall engine_audio_wasapi_ring_worker(void*) {
    return 0;
}

extern "C" uint32_t engine_audio_issue_state(
    AudioLiveControl* control, uint32_t state, uint32_t* lastState,
    uint32_t* lastSequence, uint32_t* sequenceOut) {
    ++g_issueCalls;
    if (!control || !lastState || !lastSequence || !g_issueStatus) return 0;
    control->requestedState = state;
    ++control->requestSequence;
    control->acknowledgedState = state;
    control->acknowledgedSequence = control->requestSequence;
    *lastState = state;
    *lastSequence = control->requestSequence;
    if (sequenceOut) *sequenceOut = control->requestSequence;
    return 1;
}

extern "C" uint32_t engine_audio_seek_transaction(
    const AudioSeekTransactionArgs* args) {
    ++g_transactionCalls;
    auto* runtime = reinterpret_cast<EngineAudioRuntimeStateView*>(
        engine_audio_runtime_state);
    if (!args || args->control != &runtime->control ||
        args->ring != &runtime->ring ||
        args->producerFailed != reinterpret_cast<volatile uint32_t*>(
            &runtime->producerFailed) ||
        args->lastState != &runtime->lastControlState ||
        args->lastSequence != &runtime->lastControlSequence) {
        return 0;
    }
    g_lastTargetTick = args->targetTick;
    if (args->baseConsumedOut) *args->baseConsumedOut = 1234;
    if (args->seekSequenceOut) *args->seekSequenceOut = 9;
    return g_transactionStatus;
}

static bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "Engine audio runtime: %s\n", message);
    return condition;
}

static EngineAudioRuntimeInitResult initResult() {
    EngineAudioRuntimeInitResult result{};
    result.struct_size = ENGINE_AUDIO_RUNTIME_INIT_RESULT_SIZE;
    result.abi_version = ENGINE_AUDIO_RUNTIME_ABI_VERSION;
    return result;
}

static EngineAudioRuntimeInfo runtimeInfo() {
    EngineAudioRuntimeInfo info{};
    info.struct_size = ENGINE_AUDIO_RUNTIME_INFO_SIZE;
    info.abi_version = ENGINE_AUDIO_RUNTIME_ABI_VERSION;
    return info;
}

static EngineAudioSeekResult seekResult() {
    EngineAudioSeekResult result{};
    result.struct_size = ENGINE_AUDIO_SEEK_RESULT_SIZE;
    result.abi_version = ENGINE_AUDIO_RUNTIME_ABI_VERSION;
    return result;
}

int main() {
    bool ok = true;
    auto* runtime = reinterpret_cast<EngineAudioRuntimeStateView*>(
        engine_audio_runtime_state);
    *runtime = {};

    const EngineAudioConfig config{
        ENGINE_AUDIO_CONFIG_SIZE,
        ENGINE_AUDIO_ABI_VERSION,
        ENGINE_AUDIO_PROFILE_FT2_14CH_44100_S16_STEREO,
        0,
    };
    const EngineAudioModuleView module{
        ENGINE_AUDIO_MODULE_VIEW_SIZE,
        ENGINE_AUDIO_ABI_VERSION,
        g_moduleBytes.data(),
        static_cast<uint32_t>(g_moduleBytes.size()),
        0,
    };

    auto info = runtimeInfo();
    ok &= check(engine_audio_runtime_query(&info) ==
                    ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED &&
                    info.flags == 0 &&
                    info.struct_size == ENGINE_AUDIO_RUNTIME_INFO_SIZE,
                "uninitialized query returns a zero snapshot with ABI header");

    auto result = initResult();
    ok &= check(engine_audio_runtime_init(nullptr, &config, &result) ==
                    ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT &&
                    result.stage == ENGINE_AUDIO_RUNTIME_INIT_STAGE_ARGUMENT &&
                    g_storageCalls == 0,
                "invalid init arguments fail before storage acquisition");

    EngineAudioRuntimeInitResult invalidResult{};
    invalidResult.struct_size = 0;
    invalidResult.abi_version = ENGINE_AUDIO_RUNTIME_ABI_VERSION;
    ok &= check(engine_audio_runtime_init(&module, &config, &invalidResult) ==
                    ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT && g_storageCalls == 0,
                "invalid result ABI is rejected before initialization");

    g_storageStatus = ENGINE_AUDIO_STATUS_INVALID_MODULE;
    result = initResult();
    const uint32_t stopsBeforeStorageFailure = g_stopCalls;
    ok &= check(engine_audio_runtime_init(&module, &config, &result) ==
                    ENGINE_AUDIO_RUNTIME_STORAGE_FAILED &&
                    result.stage == ENGINE_AUDIO_RUNTIME_INIT_STAGE_STORAGE &&
                    result.detail == ENGINE_AUDIO_STATUS_INVALID_MODULE &&
                    g_stopCalls == stopsBeforeStorageFailure + 1 &&
                    runtime->operationLock == 0 && runtime->initialized == 0,
                "storage failure reports status and completes rollback");

    g_storageStatus = ENGINE_AUDIO_STATUS_OK;
    g_invalidRingView = true;
    result = initResult();
    ok &= check(engine_audio_runtime_init(&module, &config, &result) ==
                    ENGINE_AUDIO_RUNTIME_RING_FAILED &&
                    result.stage == ENGINE_AUDIO_RUNTIME_INIT_STAGE_RING &&
                    g_ringInitCalls != 0 && runtime->operationLock == 0,
                "ring failure reports stage and releases lifecycle lock");
    g_invalidRingView = false;

    const struct {
        uint32_t startStatus;
        uint32_t resultStatus;
        uint32_t stage;
    } workerFailures[] = {
        {1, ENGINE_AUDIO_RUNTIME_PRODUCER_START_FAILED,
         ENGINE_AUDIO_RUNTIME_INIT_STAGE_PRODUCER},
        {2, ENGINE_AUDIO_RUNTIME_OUTPUT_START_FAILED,
         ENGINE_AUDIO_RUNTIME_INIT_STAGE_OUTPUT_START},
        {3, ENGINE_AUDIO_RUNTIME_OUTPUT_START_FAILED,
         ENGINE_AUDIO_RUNTIME_INIT_STAGE_OUTPUT_EXIT},
    };
    for (const auto& failure : workerFailures) {
        g_startStatus = failure.startStatus;
        result = initResult();
        const uint32_t stopsBefore = g_stopCalls;
        ok &= check(engine_audio_runtime_init(&module, &config, &result) ==
                        failure.resultStatus && result.stage == failure.stage &&
                        runtime->operationLock == 0 && runtime->initialized == 0 &&
                        g_stopCalls == stopsBefore + 1 && g_stopArgsOk,
                    "worker startup failure is diagnosed and fully rolled back");
        if (failure.startStatus == 1) {
            ok &= check(result.producer_failed == 1 && result.producer_error == 3 &&
                            result.ring_write_frame == 17,
                        "producer failure details survive rollback");
        }
    }

    g_startStatus = 0;
    g_workerArgsOk = true;
    g_stopArgsOk = true;
    result = initResult();
    ok &= check(engine_audio_runtime_init(&module, &config, &result) ==
                    ENGINE_AUDIO_RUNTIME_OK && result.status == ENGINE_AUDIO_RUNTIME_OK &&
                    runtime->initialized == 1 && runtime->playing == 1 &&
                    runtime->operationLock == 0 && g_workerArgsOk,
                "successful init starts the engine-owned runtime");

    auto busyResult = initResult();
    const uint32_t storageBeforeBusy = g_storageCalls;
    ok &= check(engine_audio_runtime_init(&module, &config, &busyResult) ==
                    ENGINE_AUDIO_RUNTIME_BUSY &&
                    busyResult.stage == ENGINE_AUDIO_RUNTIME_INIT_STAGE_BUSY &&
                    g_storageCalls == storageBeforeBusy && runtime->initialized == 1,
                "second active initialization returns BUSY without disturbing owner");

    info = runtimeInfo();
    ok &= check(engine_audio_runtime_query(&info) == ENGINE_AUDIO_RUNTIME_OK &&
                    info.flags == (ENGINE_AUDIO_RUNTIME_INITIALIZED |
                                   ENGINE_AUDIO_RUNTIME_PLAYING) &&
                    info.order_count == 4 && info.modpos == 0x123 &&
                    info.provider_status == ENGINE_AUDIO_WASAPI_RUNNING &&
                    info.snapshot_updates == 55 && info.device_frames == 9000 &&
                    std::fabs(info.elapsed_seconds - 1.0) < 1e-12,
                "query publishes versioned transport and provider snapshot");

    runtime->operationLock = 1;
    info = runtimeInfo();
    ok &= check(engine_audio_runtime_query(&info) == ENGINE_AUDIO_RUNTIME_BUSY,
                "query returns BUSY during a serialized control operation");
    runtime->operationLock = 0;

    ok &= check(engine_audio_runtime_set_paused(2) ==
                    ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT &&
                    engine_audio_runtime_set_paused(1) == ENGINE_AUDIO_RUNTIME_OK &&
                    runtime->lastControlState == 1 && runtime->lastControlSequence == 1 &&
                    engine_audio_runtime_set_paused(1) == ENGINE_AUDIO_RUNTIME_OK &&
                    g_issueCalls == 1 && engine_audio_runtime_set_paused(0) ==
                        ENGINE_AUDIO_RUNTIME_OK && runtime->lastControlState == 0 &&
                    runtime->lastControlSequence == 2,
                "pause/resume validates input and suppresses duplicate state writes");
    info = runtimeInfo();
    ok &= check(engine_audio_runtime_query(&info) == ENGINE_AUDIO_RUNTIME_OK &&
                    (info.flags & ENGINE_AUDIO_RUNTIME_PAUSED) == 0,
                "query reports the acknowledged running state");
    ok &= check(engine_audio_runtime_stop() == ENGINE_AUDIO_RUNTIME_OK &&
                    engine_audio_runtime_play() == ENGINE_AUDIO_RUNTIME_OK &&
                    runtime->playing == 1,
                "play and stop mutate only Engine runtime policy state");

    auto seek = seekResult();
    g_transactionCalls = 0;
    g_transactionStatus = ENGINE_AUDIO_SEEK_COMMITTED_RUNNING;
    ok &= check(engine_audio_runtime_seek_rows(0, &seek) == ENGINE_AUDIO_RUNTIME_OK &&
                    seek.status == ENGINE_AUDIO_RUNTIME_OK &&
                    seek.transaction_status == ENGINE_AUDIO_SEEK_COMMITTED_RUNNING &&
                    seek.reached_modpos == 0 && runtime->seekSourceTick == 0 &&
                    g_lastTargetTick == 0,
                "successful seek preserves valid zero ModPos and chooses first duplicate");

    seek = seekResult();
    ok &= check(engine_audio_runtime_seek_rows(UINT32_MAX, &seek) ==
                    ENGINE_AUDIO_RUNTIME_OK && seek.reached_modpos == 0x900 &&
                    runtime->seekSourceTick == 4,
                "out-of-range ModPos clamps to last valid tick");
    seek = seekResult();
    ok &= check(engine_audio_runtime_seek_ms(5000, &seek) ==
                    ENGINE_AUDIO_RUNTIME_OK && seek.reached_modpos == 0x900 &&
                    runtime->seekSourceTick == 4,
                "out-of-range milliseconds clamp to last valid tick");

    seek = seekResult();
    ok &= check(engine_audio_runtime_seek_order(2, &seek) ==
                    ENGINE_AUDIO_RUNTIME_OK && seek.reached_modpos == 0x200 &&
                    g_lastTargetTick == 2,
                "order seek resolves the first tick at or after its order start");

    const uint32_t transactionsBeforeInvalid = g_transactionCalls;
    seek = seekResult();
    ok &= check(engine_audio_runtime_seek_ms(-1, &seek) ==
                    ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT &&
                    engine_audio_runtime_seek_order(-1, &seek) ==
                        ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT &&
                    engine_audio_runtime_seek_order(4, &seek) ==
                        ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT &&
                    g_transactionCalls == transactionsBeforeInvalid,
                "negative and invalid order seeks do not mutate transport");

    seek = seekResult();
    g_transactionStatus = ENGINE_AUDIO_SEEK_COMMITTED_PAUSED;
    ok &= check(engine_audio_runtime_seek_rows(0, &seek) ==
                    ENGINE_AUDIO_RUNTIME_SEEK_COMMITTED_PAUSED &&
                    seek.status == ENGINE_AUDIO_RUNTIME_SEEK_COMMITTED_PAUSED &&
                    seek.transaction_status == ENGINE_AUDIO_SEEK_COMMITTED_PAUSED &&
                    seek.reached_modpos == 0,
                "committed paused seek distinguishes a successful zero ModPos");

    const uint32_t savedSeekBase = runtime->seekBaseFrame;
    const uint32_t savedSeekSource = runtime->seekSourceTick;
    const double savedSeekTime = runtime->seekTimeBase;
    seek = seekResult();
    g_transactionStatus = ENGINE_AUDIO_SEEK_NOT_COMMITTED;
    ok &= check(engine_audio_runtime_seek_rows(0x500, &seek) ==
                    ENGINE_AUDIO_RUNTIME_SEEK_FAILED &&
                    seek.transaction_status == ENGINE_AUDIO_SEEK_NOT_COMMITTED &&
                    runtime->seekBaseFrame == savedSeekBase &&
                    runtime->seekSourceTick == savedSeekSource &&
                    runtime->seekTimeBase == savedSeekTime,
                "failed seek preserves committed timeline metadata");

    auto finalInfo = runtimeInfo();
    const uint32_t stopsBeforeShutdown = g_stopCalls;
    ok &= check(engine_audio_runtime_shutdown(&finalInfo) ==
                    ENGINE_AUDIO_RUNTIME_OK &&
                    (finalInfo.flags & (ENGINE_AUDIO_RUNTIME_INITIALIZED |
                                        ENGINE_AUDIO_RUNTIME_SHUTTING_DOWN)) ==
                        (ENGINE_AUDIO_RUNTIME_INITIALIZED |
                         ENGINE_AUDIO_RUNTIME_SHUTTING_DOWN) &&
                    finalInfo.device_frames == 9000 &&
                    runtime->initialized == 0 && runtime->operationLock == 0 &&
                    g_stopCalls == stopsBeforeShutdown + 1,
                "shutdown returns a final snapshot after joining before clear");
    auto emptyFinal = runtimeInfo();
    ok &= check(engine_audio_runtime_shutdown(&emptyFinal) ==
                    ENGINE_AUDIO_RUNTIME_OK && emptyFinal.flags == 0 &&
                    g_stopCalls == stopsBeforeShutdown + 1,
                "shutdown is idempotent after runtime storage is cleared");

    return ok ? 0 : 1;
}
