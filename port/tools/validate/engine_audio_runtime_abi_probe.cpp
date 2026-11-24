#include "engine_audio_runtime.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

extern "C" const uint32_t engine_audio_runtime_abi_layout[];

int main() {
    constexpr std::array<uint32_t, 28> expected = {
        ENGINE_AUDIO_RUNTIME_ABI_VERSION,
        ENGINE_AUDIO_RUNTIME_INFO_SIZE,
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInfo, flags)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInfo, provider_status)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInfo, provider_error)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInfo, snapshot_updates)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInfo, elapsed_seconds)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInfo, device_frames)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInfo, marker_write)),
        ENGINE_AUDIO_RUNTIME_INIT_RESULT_SIZE,
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInitResult, status)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInitResult, stage)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInitResult, detail)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInitResult, producer_failed)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInitResult, producer_done)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInitResult, producer_error)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInitResult, ring_write_frame)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInitResult, ring_read_frame)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInitResult, provider_status)),
        static_cast<uint32_t>(offsetof(EngineAudioRuntimeInitResult, provider_error)),
        ENGINE_AUDIO_SEEK_RESULT_SIZE,
        static_cast<uint32_t>(offsetof(EngineAudioSeekResult, status)),
        static_cast<uint32_t>(offsetof(EngineAudioSeekResult, transaction_status)),
        static_cast<uint32_t>(offsetof(EngineAudioSeekResult, reached_modpos)),
        ENGINE_AUDIO_RUNTIME_SEEK_COMMITTED_PAUSED,
        ENGINE_AUDIO_SEEK_COMMITTED_PAUSED,
        ENGINE_AUDIO_RUNTIME_BUSY,
        ENGINE_AUDIO_RUNTIME_INIT_STAGE_OUTPUT_EXIT,
    };

    for (size_t i = 0; i < expected.size(); ++i) {
        if (engine_audio_runtime_abi_layout[i] != expected[i]) {
            std::fprintf(stderr,
                         "Engine.Audio runtime ABI mismatch at field %zu: "
                         "C=%u NASM=%u\n",
                         i, expected[i], engine_audio_runtime_abi_layout[i]);
            return 1;
        }
    }
    return 0;
}
