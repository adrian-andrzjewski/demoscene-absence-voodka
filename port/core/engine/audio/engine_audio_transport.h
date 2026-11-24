#pragma once

#include <cstddef>
#include <cstdint>

// Fixed single-producer/single-consumer PCM transport shared by Engine.Audio
// and the Win32 output provider. Producer and consumer own opposite indices;
// bytes and markers are published before their matching write index.
#pragma pack(push, 1)
struct EngineAudioRingMarker {
    uint32_t frame;
    uint32_t modpos;
};

struct EngineAudioPcmRing {
    int16_t* samples;
    uint32_t capacityFrames;
    uint32_t mask;
    volatile uint32_t readFrame;
    volatile uint32_t writeFrame;
    volatile uint32_t closed;
    volatile uint32_t overrunEvents;
    volatile uint32_t underrunEvents;
    EngineAudioRingMarker* markers;
    uint32_t markerCapacity;
    uint32_t markerMask;
    volatile uint32_t markerRead;
    volatile uint32_t markerWrite;
    volatile uint32_t markerOverruns;
};

struct EngineAudioLiveControl {
    // State is published before sequence; the worker acknowledges only after
    // it observes the command at a render boundary.
    volatile uint32_t requestedState;
    volatile uint32_t requestSequence;
    volatile uint32_t acknowledgedState;
    volatile uint32_t acknowledgedSequence;
    // Seek protocol: producer quiescence, ring flush, commit, then resume.
    volatile uint32_t requestedSeekTick;
    volatile uint32_t seekSequence;
    volatile uint32_t producerSeekAckSequence;
    volatile uint32_t seekCommitSequence;
    volatile uint32_t seekRingBaseFrame;
    // Published by the render worker after each source PCM transfer.
    volatile uint32_t workerConsumedFrames;
};
#pragma pack(pop)

static_assert(sizeof(EngineAudioRingMarker) == 8);
static_assert(offsetof(EngineAudioPcmRing, samples) == 0);
static_assert(offsetof(EngineAudioPcmRing, capacityFrames) == 8);
static_assert(offsetof(EngineAudioPcmRing, readFrame) == 16);
static_assert(offsetof(EngineAudioPcmRing, writeFrame) == 20);
static_assert(offsetof(EngineAudioPcmRing, closed) == 24);
static_assert(offsetof(EngineAudioPcmRing, markers) == 36);
static_assert(offsetof(EngineAudioPcmRing, markerRead) == 52);
static_assert(offsetof(EngineAudioPcmRing, markerWrite) == 56);
static_assert(sizeof(EngineAudioPcmRing) == 64);
static_assert(offsetof(EngineAudioLiveControl, requestSequence) == 4);
static_assert(offsetof(EngineAudioLiveControl, acknowledgedState) == 8);
static_assert(offsetof(EngineAudioLiveControl, acknowledgedSequence) == 12);
static_assert(offsetof(EngineAudioLiveControl, requestedSeekTick) == 16);
static_assert(offsetof(EngineAudioLiveControl, seekSequence) == 20);
static_assert(offsetof(EngineAudioLiveControl, producerSeekAckSequence) == 24);
static_assert(offsetof(EngineAudioLiveControl, seekCommitSequence) == 28);
static_assert(offsetof(EngineAudioLiveControl, seekRingBaseFrame) == 32);
static_assert(offsetof(EngineAudioLiveControl, workerConsumedFrames) == 36);
static_assert(sizeof(EngineAudioLiveControl) == 40);

extern "C" uint32_t asm_audio_ring_init(EngineAudioPcmRing* ring,
                                         int16_t* samples,
                                         uint32_t capacityFrames,
                                         EngineAudioRingMarker* markers,
                                         uint32_t markerCapacity);
extern "C" uint32_t asm_audio_ring_push(EngineAudioPcmRing* ring,
                                         const int16_t* frames,
                                         uint32_t frameCount);
extern "C" uint32_t asm_audio_ring_pop(EngineAudioPcmRing* ring,
                                        int16_t* frames,
                                        uint32_t frameCapacity);
extern "C" uint32_t asm_audio_ring_push_marker(EngineAudioPcmRing* ring,
                                                uint32_t frame,
                                                uint32_t modpos);
extern "C" uint32_t asm_audio_ring_pop_marker(EngineAudioPcmRing* ring,
                                               uint32_t consumedFrame,
                                               EngineAudioRingMarker* marker);
extern "C" void asm_audio_ring_close(EngineAudioPcmRing* ring);
