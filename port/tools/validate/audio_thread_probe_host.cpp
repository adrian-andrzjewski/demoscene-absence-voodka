// Toolset-owned timed harness and report adapter for the production Engine
// WASAPI ring worker. None of these symbols are present in Engine or Demo.

#include "audio_thread_abi.h"
#include "engine_audio_wasapi.h"

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace {

constexpr uint64_t kFnvOffset = 14695981039346656037ull;
constexpr uint64_t kFnvPrime = 1099511628211ull;
constexpr uint32_t kPcmRingCapacity = 65536;

struct ProbeSink {
    EngineAudioWasapiRuntimeState* runtime = nullptr;
    EngineAudioPcmRing* ring = nullptr;
    EngineAudioLiveControl* control = nullptr;
    uint32_t* publishedModPos = nullptr;
    uint32_t* publishedPcmFrame = nullptr;
    uint32_t* snapshotUpdates = nullptr;
    uint32_t* consumedFrames = nullptr;
    uint32_t* underrunEvents = nullptr;
    uint32_t* overrunEvents = nullptr;
    uint32_t* markerOverruns = nullptr;
    uint32_t* eventWakeups = nullptr;
    uint64_t pcmFnv = kFnvOffset;
    uint32_t pauseTransitions = 0;
    uint32_t pausedFrames = 0;
    uint32_t lastControlSequence = 0;
    bool overlapRejected = false;
};

void observePcm(void* raw, const int16_t* pcm, uint32_t deviceFrames,
                uint32_t sourceFrames) {
    auto* sink = static_cast<ProbeSink*>(raw);
    if (!sink) return;
    if (sink->eventWakeups) ++*sink->eventWakeups;
    if (sink->control) {
        MemoryBarrier();
        const uint32_t sequence = sink->control->acknowledgedSequence;
        if (sequence != sink->lastControlSequence) {
            if ((sink->control->requestedState & 2u) == 0)
                sink->pauseTransitions += sequence - sink->lastControlSequence;
            sink->lastControlSequence = sequence;
        }
        if ((sink->control->acknowledgedState & 1u) != 0)
            sink->pausedFrames += deviceFrames;
        if (sink->consumedFrames)
            *sink->consumedFrames = sink->control->workerConsumedFrames;
    }
    if (sourceFrames && pcm) {
        const auto* bytes = reinterpret_cast<const uint8_t*>(pcm);
        const size_t byteCount = static_cast<size_t>(sourceFrames) * 4;
        for (size_t i = 0; i < byteCount; ++i) {
            sink->pcmFnv ^= bytes[i];
            sink->pcmFnv *= kFnvPrime;
        }
    }
    if (sink->runtime) {
        MemoryBarrier();
        if (sink->publishedModPos)
            *sink->publishedModPos = sink->runtime->publishedModPos;
        if (sink->publishedPcmFrame)
            *sink->publishedPcmFrame = sink->runtime->publishedPcmFrame;
        if (sink->snapshotUpdates)
            *sink->snapshotUpdates = sink->runtime->snapshotUpdates;
    }
    if (sink->ring) {
        if (sink->underrunEvents)
            *sink->underrunEvents = sink->ring->underrunEvents;
        if (sink->overrunEvents)
            *sink->overrunEvents = sink->ring->overrunEvents;
        if (sink->markerOverruns)
            *sink->markerOverruns = sink->ring->markerOverruns;
    }
}

bool requestStop(EngineAudioLiveControl* control) {
    if (!control) return false;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(
                            &control->requestedState), 2);
    InterlockedIncrement(reinterpret_cast<volatile LONG*>(
                             &control->requestSequence));
    return true;
}

DWORD WINAPI engineAudioWorkerThreadEntry(void* args) {
    return engine_audio_wasapi_ring_worker(args);
}

uint32_t runEngineWorker(EngineAudioPcmRing* ring,
                         EngineAudioLiveControl* control,
                         uint32_t durationMs,
                         EngineAudioWasapiRuntimeState* runtime,
                         ProbeSink* sink,
                         AudioThreadAsmProbeReport* common,
                         bool verifySingleWorker = false) {
    if (!control || !runtime || !common) return 1;
    *runtime = {};
    runtime->structSize = ENGINE_AUDIO_WASAPI_STATE_SIZE;
    runtime->abiVersion = ENGINE_AUDIO_WASAPI_ABI_VERSION;
    *common = {};
    if (sink) {
        sink->runtime = runtime;
        sink->ring = ring;
        sink->control = control;
        sink->lastControlSequence = control->acknowledgedSequence;
    }

    EngineAudioWasapiWorkerArgs args{};
    args.structSize = ENGINE_AUDIO_WASAPI_ARGS_SIZE;
    args.abiVersion = ENGINE_AUDIO_WASAPI_ABI_VERSION;
    args.ring = ring;
    args.control = control;
    args.runtime = runtime;
    args.observer = sink ? observePcm : nullptr;
    args.observerContext = sink;

    DWORD threadId = 0;
    HANDLE thread = CreateThread(nullptr, 0, engineAudioWorkerThreadEntry,
                                 &args, 0, &threadId);
    if (!thread) return 1;
    common->threadCreated = 1;
    common->threadPriority = SetThreadPriority(
        thread, THREAD_PRIORITY_ABOVE_NORMAL) ? 1u : 0u;
    common->durationMs = durationMs;

    if (verifySingleWorker && sink) {
        for (uint32_t attempt = 0;
             attempt < 5000 && runtime->bufferFrames == 0;
             ++attempt) {
            DWORD threadExit = STILL_ACTIVE;
            if (!GetExitCodeThread(thread, &threadExit) ||
                threadExit != STILL_ACTIVE) break;
            Sleep(1);
        }
        if (runtime->bufferFrames != 0) {
            EngineAudioLiveControl overlapControl{};
            EngineAudioWasapiRuntimeState overlapRuntime{};
            overlapRuntime.structSize = ENGINE_AUDIO_WASAPI_STATE_SIZE;
            overlapRuntime.abiVersion = ENGINE_AUDIO_WASAPI_ABI_VERSION;
            EngineAudioWasapiWorkerArgs overlapArgs{};
            overlapArgs.structSize = ENGINE_AUDIO_WASAPI_ARGS_SIZE;
            overlapArgs.abiVersion = ENGINE_AUDIO_WASAPI_ABI_VERSION;
            overlapArgs.control = &overlapControl;
            overlapArgs.runtime = &overlapRuntime;
            const uint32_t overlapResult =
                engine_audio_wasapi_ring_worker(&overlapArgs);
            sink->overlapRejected =
                overlapResult == ENGINE_AUDIO_WASAPI_BUSY &&
                overlapRuntime.status == ENGINE_AUDIO_WASAPI_BUSY;
        }
    }

    if (durationMs) Sleep(durationMs);
    requestStop(control);
    const DWORD waitResult = WaitForSingleObject(thread, INFINITE);
    common->threadWait = waitResult;
    DWORD threadExit = ENGINE_AUDIO_WASAPI_INVALID_ARGUMENT;
    GetExitCodeThread(thread, &threadExit);
    CloseHandle(thread);

    MemoryBarrier();
    common->workerExit = runtime->status;
    common->bufferSize = runtime->bufferFrames;
    common->frames = runtime->deviceFrames;
    common->eventWakeups = sink ? sink->eventWakeups ? *sink->eventWakeups : 0u
                                : 0u;
    common->firstWait = common->eventWakeups ? WAIT_OBJECT_0 + 1 : 0;
    common->eventCreated = runtime->bufferFrames ? 1u : 0u;
    // The Engine status is intentionally coarse. Do not copy one HRESULT into
    // every legacy stage field; preserve the actual worker error separately.
    common->nativeError = static_cast<uint32_t>(runtime->nativeError);
    if (sink && sink->publishedModPos)
        *sink->publishedModPos = runtime->publishedModPos;
    if (sink && sink->publishedPcmFrame)
        *sink->publishedPcmFrame = runtime->publishedPcmFrame;
    if (sink && sink->snapshotUpdates)
        *sink->snapshotUpdates = runtime->snapshotUpdates;
    if (sink && sink->consumedFrames)
        *sink->consumedFrames = control->workerConsumedFrames;
    if (sink && ring) {
        if (sink->underrunEvents) *sink->underrunEvents = ring->underrunEvents;
        if (sink->overrunEvents) *sink->overrunEvents = ring->overrunEvents;
        if (sink->markerOverruns)
            *sink->markerOverruns = ring->markerOverruns;
    }

    const bool engineSucceeded = runtime->status == ENGINE_AUDIO_WASAPI_OK &&
        threadExit == ENGINE_AUDIO_WASAPI_OK;
    const bool singletonSucceeded = !verifySingleWorker ||
        (sink && sink->overlapRejected);
    return waitResult == WAIT_OBJECT_0 && engineSucceeded &&
        singletonSucceeded ? 0u : 1u;
}

uint32_t nextPowerOfTwo(uint32_t value) {
    if (value <= 1) return 1;
    uint32_t result = 1;
    while (result < value && result <= (std::numeric_limits<uint32_t>::max() >> 1))
        result <<= 1;
    return result >= value ? result : 0;
}

} // namespace

extern "C" uint32_t asm_audio_thread_probe(
    uint32_t durationMs, AudioThreadAsmProbeReport* report) {
    if (!report) return 1;
    EngineAudioLiveControl control{};
    EngineAudioWasapiRuntimeState runtime{};
    uint32_t eventWakeups = 0;
    ProbeSink sink{};
    sink.eventWakeups = &eventWakeups;
    return runEngineWorker(nullptr, &control, durationMs, &runtime, &sink,
                           report, true);
}

extern "C" uint32_t asm_audio_ring_thread_probe(
    const AudioRingThreadArgs* args, AudioRingThreadReport* report) {
    if (!args || !report || !args->ring) return 1;
    EngineAudioLiveControl localControl{};
    EngineAudioLiveControl* control = args->control
        ? args->control : &localControl;
    EngineAudioWasapiRuntimeState runtime{};
    ProbeSink sink{};
    sink.publishedModPos = &report->publishedModPos;
    sink.publishedPcmFrame = &report->publishedPcmFrame;
    sink.snapshotUpdates = &report->snapshotUpdates;
    sink.consumedFrames = &report->consumedFrames;
    sink.underrunEvents = &report->underrunEvents;
    sink.overrunEvents = &report->overrunEvents;
    sink.markerOverruns = &report->markerOverruns;
    uint32_t eventWakeups = 0;
    sink.eventWakeups = &eventWakeups;
    const uint32_t result = runEngineWorker(
        args->ring, control, args->durationMs, &runtime, &sink,
        &report->common);
    report->pcmFnv = sink.pcmFnv;
    report->pauseTransitions = sink.pauseTransitions;
    report->pausedFrames = sink.pausedFrames;
    report->finalPausedState = control->acknowledgedState & 1u;
    return result;
}

extern "C" uint32_t asm_audio_pcm_thread_probe(
    const AudioPcmThreadArgs* args, AudioPcmThreadReport* report) {
    if (!args || !report || !args->pcm || !args->tickStarts ||
        !args->modposByTick || args->pcmFrames == 0 || args->tickCount == 0)
        return 1;

    uint32_t availableFrames = std::min(args->pcmFrames, kPcmRingCapacity);
    uint32_t markerCapacity = nextPowerOfTwo(args->tickCount + 1);
    if (!markerCapacity) return 1;
    std::vector<int16_t> ringPcm(
        static_cast<size_t>(kPcmRingCapacity) * 2);
    std::vector<AudioRingMarker> markers(markerCapacity);
    EngineAudioPcmRing ring{};
    if (asm_audio_ring_init(&ring, ringPcm.data(), kPcmRingCapacity,
                            markers.data(), markerCapacity) != 0 ||
        asm_audio_ring_push(&ring, args->pcm, availableFrames) != availableFrames)
        return 1;

    uint32_t markerCount = 0;
    for (uint32_t tick = 0; tick < args->tickCount; ++tick) {
        const uint32_t frame = args->tickStarts[tick];
        if (frame > availableFrames) break;
        if (!asm_audio_ring_push_marker(&ring, frame, args->modposByTick[tick]))
            return 1;
        ++markerCount;
    }
    if (markerCount == 0) return 1;

    EngineAudioLiveControl control{};
    EngineAudioWasapiRuntimeState runtime{};
    ProbeSink sink{};
    sink.publishedModPos = &report->publishedModPos;
    sink.publishedPcmFrame = &report->publishedPcmFrame;
    sink.snapshotUpdates = &report->snapshotUpdates;
    sink.underrunEvents = &report->underrunEvents;
    uint32_t eventWakeups = 0;
    sink.eventWakeups = &eventWakeups;
    const uint32_t result = runEngineWorker(
        &ring, &control, args->durationMs, &runtime, &sink,
        &report->common);
    report->consumedFrames = control.workerConsumedFrames;
    report->underrunEvents = ring.underrunEvents;
    report->pcmFnv = sink.pcmFnv;
    report->sourceLoops = 0;
    report->publishedTick = 0;
    while (report->publishedTick + 1 < args->tickCount &&
           args->tickStarts[report->publishedTick + 1] <=
               report->publishedPcmFrame)
        ++report->publishedTick;
    return result;
}
