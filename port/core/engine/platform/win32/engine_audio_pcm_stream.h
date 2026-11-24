#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ENGINE_AUDIO_PCM_STREAM_ABI_VERSION 1u
#define ENGINE_AUDIO_PCM_STREAM_CONFIG_SIZE 20u
#define ENGINE_AUDIO_PCM_STREAM_INFO_SIZE 48u

enum EngineAudioPcmStreamStatus {
    ENGINE_AUDIO_PCM_STREAM_OK = 0u,
    ENGINE_AUDIO_PCM_STREAM_INVALID_ARGUMENT = 1u,
    ENGINE_AUDIO_PCM_STREAM_OUT_OF_MEMORY = 2u,
    ENGINE_AUDIO_PCM_STREAM_BUSY = 3u,
    ENGINE_AUDIO_PCM_STREAM_DEVICE_UNAVAILABLE = 4u,
    ENGINE_AUDIO_PCM_STREAM_PLATFORM_ERROR = 5u,
    ENGINE_AUDIO_PCM_STREAM_TIMEOUT = 6u
};

enum EngineAudioPcmStreamState {
    ENGINE_AUDIO_PCM_STREAM_CREATED = 0u,
    ENGINE_AUDIO_PCM_STREAM_STARTING = 1u,
    ENGINE_AUDIO_PCM_STREAM_RUNNING = 2u,
    ENGINE_AUDIO_PCM_STREAM_STOPPED = 3u,
    ENGINE_AUDIO_PCM_STREAM_UNAVAILABLE = 4u,
    ENGINE_AUDIO_PCM_STREAM_FAILED = 5u
};

enum EngineAudioPcmStreamFormat {
    ENGINE_AUDIO_PCM_STREAM_FORMAT_NONE = 0u,
    ENGINE_AUDIO_PCM_STREAM_FORMAT_S16 = 1u,
    ENGINE_AUDIO_PCM_STREAM_FORMAT_F32 = 2u
};

enum EngineAudioPcmFillStatus {
    ENGINE_AUDIO_PCM_FILL_OK = 0u,
    ENGINE_AUDIO_PCM_FILL_FAILED = 1u
};

// Fills frame_count interleaved signed-16 PCM frames at the configured sample
// rate and channel count. The output pointer is borrowed for the call and must
// not be retained. The callback runs on Engine's WASAPI render thread; it must
// return promptly, avoid UI waits/unbounded locks, and avoid per-callback
// allocation.
typedef uint32_t (*EngineAudioPcmFillCallbackV1)(
    void* context, int16_t* interleaved_pcm, uint32_t frame_count);

typedef struct EngineAudioPcmStreamConfigV1 {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t sample_rate;
    uint32_t channel_count;
    uint32_t buffer_duration_ms;
} EngineAudioPcmStreamConfigV1;

typedef struct EngineAudioPcmStreamInfoV1 {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t state;
    int32_t native_error;
    uint32_t sample_rate;
    uint32_t channel_count;
    uint32_t output_format;
    uint32_t buffer_frames;
    uint32_t device_frames;
    uint32_t underruns;
    uint32_t callback_failures;
    uint32_t render_failures;
} EngineAudioPcmStreamInfoV1;

typedef struct EngineAudioPcmStream EngineAudioPcmStream;

// A stream has one lifecycle owner. Calls to create/start/stop/destroy for the
// same handle must be serialized. get_info may run concurrently with the
// render worker and lifecycle owner, but must not overlap destroy. The caller
// owns callback_context until stop/destroy has returned.
uint32_t engine_audio_pcm_stream_create(
    const EngineAudioPcmStreamConfigV1* config,
    EngineAudioPcmFillCallbackV1 fill_callback,
    void* callback_context,
    EngineAudioPcmStream** stream_out);
uint32_t engine_audio_pcm_stream_start(EngineAudioPcmStream* stream);
uint32_t engine_audio_pcm_stream_get_info(
    const EngineAudioPcmStream* stream,
    EngineAudioPcmStreamInfoV1* info_out);
void engine_audio_pcm_stream_stop(EngineAudioPcmStream* stream);
void engine_audio_pcm_stream_destroy(EngineAudioPcmStream* stream);

#ifdef __cplusplus
}
#define ENGINE_AUDIO_PCM_STATIC_ASSERT(condition, message) static_assert(condition, message)
#else
#define ENGINE_AUDIO_PCM_STATIC_ASSERT(condition, message) _Static_assert(condition, message)
#endif

ENGINE_AUDIO_PCM_STATIC_ASSERT(
    sizeof(EngineAudioPcmStreamConfigV1) ==
        ENGINE_AUDIO_PCM_STREAM_CONFIG_SIZE,
    "Engine PCM stream config ABI size changed");
ENGINE_AUDIO_PCM_STATIC_ASSERT(
    sizeof(EngineAudioPcmStreamInfoV1) == ENGINE_AUDIO_PCM_STREAM_INFO_SIZE,
    "Engine PCM stream info ABI size changed");
ENGINE_AUDIO_PCM_STATIC_ASSERT(
    offsetof(EngineAudioPcmStreamInfoV1, native_error) == 12,
    "Engine PCM stream native_error offset changed");
ENGINE_AUDIO_PCM_STATIC_ASSERT(
    offsetof(EngineAudioPcmStreamInfoV1, output_format) == 24,
    "Engine PCM stream output_format offset changed");
ENGINE_AUDIO_PCM_STATIC_ASSERT(
    offsetof(EngineAudioPcmStreamInfoV1, callback_failures) == 40,
    "Engine PCM stream callback_failures offset changed");
ENGINE_AUDIO_PCM_STATIC_ASSERT(
    offsetof(EngineAudioPcmStreamInfoV1, render_failures) == 44,
    "Engine PCM stream render_failures offset changed");

#undef ENGINE_AUDIO_PCM_STATIC_ASSERT
