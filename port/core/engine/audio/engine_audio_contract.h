#pragma once

#include <stddef.h>
#include <stdint.h>

#define ENGINE_AUDIO_ABI_VERSION 1u
#define ENGINE_AUDIO_MODULE_MAX_BYTES 524288u
#define ENGINE_AUDIO_MODULE_VIEW_SIZE 24u
#define ENGINE_AUDIO_CONFIG_SIZE 16u
#define ENGINE_AUDIO_MODULE_INFO_SIZE 24u

enum EngineAudioProfile {
    // Fixed tracker/output contract used by the checked-in soundtrack:
    // classic 14-channel FastTracker MOD, 44.1 kHz, stereo signed 16-bit PCM.
    ENGINE_AUDIO_PROFILE_FT2_14CH_44100_S16_STEREO = 1u
};

enum EngineAudioStatus {
    ENGINE_AUDIO_STATUS_OK = 0u,
    ENGINE_AUDIO_STATUS_INVALID_ARGUMENT = 1u,
    ENGINE_AUDIO_STATUS_INVALID_VIEW = 2u,
    ENGINE_AUDIO_STATUS_UNSUPPORTED_CONFIG = 3u,
    ENGINE_AUDIO_STATUS_UNSUPPORTED_PROFILE = 4u,
    ENGINE_AUDIO_STATUS_MODULE_TOO_LARGE = 5u,
    ENGINE_AUDIO_STATUS_INVALID_MODULE = 6u
};

typedef struct EngineAudioModuleView {
    uint32_t struct_size;
    uint32_t abi_version;
    const uint8_t* data;
    uint32_t byte_size;
    uint32_t flags;
} EngineAudioModuleView;

typedef struct EngineAudioConfig {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t profile_id;
    uint32_t reserved;
} EngineAudioConfig;

// Small runtime descriptor. Detailed parser inventories and effect histograms
// stay in Toolset-only validation headers.
typedef struct EngineAudioModuleInfo {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t module_bytes;
    uint32_t rows_per_loop;
    uint32_t order_count;
    uint32_t channel_count;
} EngineAudioModuleInfo;

#ifdef __cplusplus
static_assert(sizeof(EngineAudioModuleView) == 24);
static_assert(offsetof(EngineAudioModuleView, data) == 8);
static_assert(offsetof(EngineAudioModuleView, byte_size) == 16);
static_assert(sizeof(EngineAudioConfig) == 16);
static_assert(offsetof(EngineAudioConfig, profile_id) == 8);
static_assert(sizeof(EngineAudioModuleInfo) == ENGINE_AUDIO_MODULE_INFO_SIZE);
static_assert(offsetof(EngineAudioModuleInfo, rows_per_loop) == 12);
static_assert(offsetof(EngineAudioModuleInfo, channel_count) == 20);

extern "C" {
#endif

// Inspects a borrowed immutable module view under the selected supported
// profile. The caller retains the bytes until audio shutdown. Returns one of
// EngineAudioStatus; on failure a non-null info record is cleared. The function
// does not allocate or retain the caller's pointer.
uint32_t engine_audio_module_validate(const EngineAudioModuleView* module,
                                      const EngineAudioConfig* config,
                                      EngineAudioModuleInfo* info);

#ifdef __cplusplus
} // extern "C"
#endif
