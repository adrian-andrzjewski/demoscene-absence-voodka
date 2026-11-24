#pragma once

#include "audio_service_abi.h"
#include "audio_thread_abi.h"
#include "engine_audio_runtime.h"
#include "engine_audio_wasapi.h"

#include <cstddef>
#include <cstdint>

// Private Toolset view used only to audit the Engine.Platform.Win32 runtime
// storage layout. Production consumers use engine_audio_runtime.h.
struct EngineAudioRuntimeStateView {
    AudioAssemblyStorage storage;              // 0
    AudioAssemblyProducerArgs producerArgs;    // 112
    AudioPcmRing ring;                          // 224
    AudioLiveControl control;                   // 288
    EngineAudioWasapiWorkerArgs workerArgs;     // 328
    EngineAudioWasapiRuntimeState workerState;  // 376
    uint8_t workerReserved[116];                // 412
    void* producerHandle;                       // 528
    void* workerControllerHandle;               // 536
    int32_t producerStop;                       // 544
    int32_t producerFailed;                     // 548
    int32_t workerControllerResult;             // 552
    int32_t producerDone;                       // 556
    int32_t producerError;                      // 560
    int32_t initialized;                        // 564
    int32_t shuttingDown;                       // 568
    int32_t playing;                            // 572
    uint32_t lastControlState;                  // 576
    uint32_t lastControlSequence;               // 580
    uint32_t seekBaseFrame;                     // 584
    uint32_t seekSourceTick;                    // 588
    double seekTimeBase;                        // 592
    uint32_t operationLock;                     // 600
    uint32_t reserved;                          // 604
};

static_assert(offsetof(EngineAudioRuntimeStateView, producerArgs) == 112);
static_assert(offsetof(EngineAudioRuntimeStateView, ring) == 224);
static_assert(offsetof(EngineAudioRuntimeStateView, control) == 288);
static_assert(offsetof(EngineAudioRuntimeStateView, workerState) == 376);
static_assert(offsetof(EngineAudioRuntimeStateView, initialized) == 564);
static_assert(offsetof(EngineAudioRuntimeStateView, playing) == 572);
static_assert(offsetof(EngineAudioRuntimeStateView, seekTimeBase) == 592);
static_assert(offsetof(EngineAudioRuntimeStateView, operationLock) == 600);
static_assert(sizeof(EngineAudioRuntimeStateView) == 608);

extern "C" unsigned char engine_audio_runtime_state[608];
