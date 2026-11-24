#pragma once

#include "engine_audio_contract.h"

#include <stddef.h>
#include <stdint.h>

#define ENGINE_AUDIO_RUNTIME_ABI_VERSION 1u
#define ENGINE_AUDIO_RUNTIME_INFO_SIZE 56u
#define ENGINE_AUDIO_SEEK_RESULT_SIZE 20u

enum EngineAudioRuntimeStatus {
    ENGINE_AUDIO_RUNTIME_OK = 0u,
    ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT = 1u,
    ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED = 2u,
    ENGINE_AUDIO_RUNTIME_STORAGE_FAILED = 3u,
    ENGINE_AUDIO_RUNTIME_RING_FAILED = 4u,
    ENGINE_AUDIO_RUNTIME_PRODUCER_START_FAILED = 5u,
    ENGINE_AUDIO_RUNTIME_OUTPUT_START_FAILED = 6u,
    ENGINE_AUDIO_RUNTIME_CONTROL_FAILED = 7u,
    ENGINE_AUDIO_RUNTIME_SEEK_FAILED = 8u,
    ENGINE_AUDIO_RUNTIME_SEEK_COMMITTED_PAUSED = 9u
};

enum EngineAudioRuntimeFlags {
    ENGINE_AUDIO_RUNTIME_INITIALIZED = 1u << 0,
    ENGINE_AUDIO_RUNTIME_PLAYING = 1u << 1,
    ENGINE_AUDIO_RUNTIME_PAUSED = 1u << 2,
    ENGINE_AUDIO_RUNTIME_SHUTTING_DOWN = 1u << 3
};

enum EngineAudioSeekTransactionStatus {
    ENGINE_AUDIO_SEEK_NOT_COMMITTED = 0u,
    ENGINE_AUDIO_SEEK_COMMITTED_RUNNING = 1u,
    ENGINE_AUDIO_SEEK_COMMITTED_PAUSED = 2u
};

#pragma pack(push, 1)
typedef struct EngineAudioRuntimeInfo {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t flags;
    uint32_t order_count;
    uint32_t modpos;
    uint32_t provider_status;
    int32_t provider_error;
    uint32_t reserved;
    double elapsed_seconds;
    uint32_t device_frames;
    uint32_t underrun_events;
    uint32_t marker_read;
    uint32_t marker_write;
} EngineAudioRuntimeInfo;

// A transaction can commit successfully and then fail to receive the final
// resume acknowledgement. Keep that state separate from the reached ModPos;
// zero is a valid ModPos when status says the transaction committed.
typedef struct EngineAudioSeekResult {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t status;
    uint32_t transaction_status;
    uint32_t reached_modpos;
} EngineAudioSeekResult;
#pragma pack(pop)

#ifdef __cplusplus
static_assert(sizeof(EngineAudioRuntimeInfo) == ENGINE_AUDIO_RUNTIME_INFO_SIZE);
static_assert(offsetof(EngineAudioRuntimeInfo, flags) == 8);
static_assert(offsetof(EngineAudioRuntimeInfo, provider_status) == 20);
static_assert(offsetof(EngineAudioRuntimeInfo, provider_error) == 24);
static_assert(offsetof(EngineAudioRuntimeInfo, elapsed_seconds) == 32);
static_assert(offsetof(EngineAudioRuntimeInfo, device_frames) == 40);
static_assert(offsetof(EngineAudioRuntimeInfo, marker_write) == 52);
static_assert(sizeof(EngineAudioSeekResult) == ENGINE_AUDIO_SEEK_RESULT_SIZE);
static_assert(offsetof(EngineAudioSeekResult, status) == 8);
static_assert(offsetof(EngineAudioSeekResult, transaction_status) == 12);
static_assert(offsetof(EngineAudioSeekResult, reached_modpos) == 16);
extern "C" {
#endif

// The module bytes are borrowed and must outlive the initialized runtime.
// out_detail is optional; on STORAGE_FAILED it receives EngineAudioStatus, on
// OUTPUT_START_FAILED it receives the output provider's status, and on other
// failures it receives a provider-specific startup detail where available.
uint32_t engine_audio_runtime_init(const EngineAudioModuleView* module,
                                   const EngineAudioConfig* config,
                                   uint32_t* out_detail);
uint32_t engine_audio_runtime_shutdown(void);
uint32_t engine_audio_runtime_play(void);
uint32_t engine_audio_runtime_stop(void);
uint32_t engine_audio_runtime_set_paused(uint32_t paused);
uint32_t engine_audio_runtime_query(EngineAudioRuntimeInfo* info);
uint32_t engine_audio_runtime_seek_rows(uint32_t requested_modpos,
                                        EngineAudioSeekResult* result);
uint32_t engine_audio_runtime_seek_ms(int32_t milliseconds,
                                      EngineAudioSeekResult* result);
uint32_t engine_audio_runtime_seek_order(int32_t order,
                                         EngineAudioSeekResult* result);

#ifdef __cplusplus
} // extern "C"
#endif
