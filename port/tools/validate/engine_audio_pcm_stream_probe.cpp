#include "engine_audio_pcm_stream.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

#include <windows.h>

namespace {

uint32_t fillSilence(void*, int16_t* samples, uint32_t frames) {
    if (!samples) return ENGINE_AUDIO_PCM_FILL_FAILED;
    std::memset(samples, 0,
                static_cast<size_t>(frames) * 2 * sizeof(int16_t));
    return ENGINE_AUDIO_PCM_FILL_OK;
}

bool check(bool condition, const char* message) {
    if (condition) return true;
    std::fprintf(stderr, "engine_audio_pcm_stream_probe: %s\n", message);
    return false;
}

uint32_t createStatus(EngineAudioPcmStreamConfigV1 config,
                     EngineAudioPcmFillCallbackV1 callback,
                     EngineAudioPcmStream** stream) {
    return engine_audio_pcm_stream_create(&config, callback, nullptr, stream);
}

int runLiveStream() {
    EngineAudioPcmStreamConfigV1 config{
        ENGINE_AUDIO_PCM_STREAM_CONFIG_SIZE,
        ENGINE_AUDIO_PCM_STREAM_ABI_VERSION,
        44100,
        2,
        60};
    EngineAudioPcmStream* stream = nullptr;
    uint32_t status = createStatus(config, fillSilence, &stream);
    if (status != ENGINE_AUDIO_PCM_STREAM_OK || !stream) {
        std::fprintf(stderr,
                     "engine_audio_pcm_stream_probe: live create failed status=%lu\n",
                     static_cast<unsigned long>(status));
        return 1;
    }

    status = engine_audio_pcm_stream_start(stream);
    if (status != ENGINE_AUDIO_PCM_STREAM_OK) {
        EngineAudioPcmStreamInfoV1 failedInfo{};
        failedInfo.struct_size = ENGINE_AUDIO_PCM_STREAM_INFO_SIZE;
        failedInfo.abi_version = ENGINE_AUDIO_PCM_STREAM_ABI_VERSION;
        engine_audio_pcm_stream_get_info(stream, &failedInfo);
        std::fprintf(stderr,
                     "engine_audio_pcm_stream_probe: live start failed status=%lu hr=%08lx state=%lu\n",
                     static_cast<unsigned long>(status),
                     static_cast<unsigned long>(
                         static_cast<uint32_t>(failedInfo.native_error)),
                     static_cast<unsigned long>(failedInfo.state));
        engine_audio_pcm_stream_destroy(stream);
        return 1;
    }

    Sleep(350);
    EngineAudioPcmStreamInfoV1 runningInfo{};
    runningInfo.struct_size = ENGINE_AUDIO_PCM_STREAM_INFO_SIZE;
    runningInfo.abi_version = ENGINE_AUDIO_PCM_STREAM_ABI_VERSION;
    const bool readRunningInfo =
        engine_audio_pcm_stream_get_info(stream, &runningInfo) ==
        ENGINE_AUDIO_PCM_STREAM_OK;
    engine_audio_pcm_stream_stop(stream);

    EngineAudioPcmStreamInfoV1 stoppedInfo{};
    stoppedInfo.struct_size = ENGINE_AUDIO_PCM_STREAM_INFO_SIZE;
    stoppedInfo.abi_version = ENGINE_AUDIO_PCM_STREAM_ABI_VERSION;
    const bool readStoppedInfo =
        engine_audio_pcm_stream_get_info(stream, &stoppedInfo) ==
        ENGINE_AUDIO_PCM_STREAM_OK;
    engine_audio_pcm_stream_destroy(stream);

    const bool ok = readRunningInfo && readStoppedInfo &&
                    runningInfo.state == ENGINE_AUDIO_PCM_STREAM_RUNNING &&
                    runningInfo.device_frames > 0 &&
                    runningInfo.callback_failures == 0 &&
                    runningInfo.render_failures == 0 &&
                    (runningInfo.output_format ==
                         ENGINE_AUDIO_PCM_STREAM_FORMAT_S16 ||
                     runningInfo.output_format ==
                         ENGINE_AUDIO_PCM_STREAM_FORMAT_F32) &&
                    stoppedInfo.state == ENGINE_AUDIO_PCM_STREAM_STOPPED;
    if (!ok) {
        std::fprintf(stderr,
                     "engine_audio_pcm_stream_probe: live stream validation failed state=%lu stop=%lu frames=%lu callback_failures=%lu render_failures=%lu\n",
                     static_cast<unsigned long>(runningInfo.state),
                     static_cast<unsigned long>(stoppedInfo.state),
                     static_cast<unsigned long>(runningInfo.device_frames),
                     static_cast<unsigned long>(runningInfo.callback_failures),
                     static_cast<unsigned long>(runningInfo.render_failures));
        return 1;
    }

    std::printf("engine_audio_pcm_stream_probe: PASS live WASAPI format=%s "
                "rate=%lu channels=%lu frames=%lu\n",
                runningInfo.output_format == ENGINE_AUDIO_PCM_STREAM_FORMAT_F32
                    ? "F32"
                    : "S16",
                static_cast<unsigned long>(runningInfo.sample_rate),
                static_cast<unsigned long>(runningInfo.channel_count),
                static_cast<unsigned long>(runningInfo.device_frames));
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--live") == 0)
        return runLiveStream();
    if (argc != 1) {
        std::fprintf(stderr,
                     "usage: engine_audio_pcm_stream_probe [--live]\n");
        return 2;
    }

    EngineAudioPcmStreamConfigV1 config{
        ENGINE_AUDIO_PCM_STREAM_CONFIG_SIZE,
        ENGINE_AUDIO_PCM_STREAM_ABI_VERSION,
        44100,
        2,
        60};
    EngineAudioPcmStream* stream = nullptr;
    bool ok = check(createStatus(config, fillSilence, &stream) ==
                        ENGINE_AUDIO_PCM_STREAM_OK && stream,
                    "valid configuration was rejected");

    EngineAudioPcmStreamInfoV1 info{};
    info.struct_size = ENGINE_AUDIO_PCM_STREAM_INFO_SIZE;
    info.abi_version = ENGINE_AUDIO_PCM_STREAM_ABI_VERSION;
    ok &= check(engine_audio_pcm_stream_get_info(stream, &info) ==
                    ENGINE_AUDIO_PCM_STREAM_OK &&
                    info.state == ENGINE_AUDIO_PCM_STREAM_CREATED &&
                    info.sample_rate == 44100 && info.channel_count == 2 &&
                    info.output_format == ENGINE_AUDIO_PCM_STREAM_FORMAT_NONE,
                "created stream info did not match the versioned contract");

    EngineAudioPcmStreamInfoV1 invalidInfo{};
    invalidInfo.struct_size = ENGINE_AUDIO_PCM_STREAM_INFO_SIZE - 4;
    invalidInfo.abi_version = ENGINE_AUDIO_PCM_STREAM_ABI_VERSION;
    ok &= check(engine_audio_pcm_stream_get_info(stream, &invalidInfo) ==
                    ENGINE_AUDIO_PCM_STREAM_INVALID_ARGUMENT,
                "incorrect info size was accepted");

    engine_audio_pcm_stream_stop(stream);
    engine_audio_pcm_stream_destroy(stream);

    stream = reinterpret_cast<EngineAudioPcmStream*>(uintptr_t{1});
    config.abi_version++;
    ok &= check(createStatus(config, fillSilence, &stream) ==
                    ENGINE_AUDIO_PCM_STREAM_INVALID_ARGUMENT && !stream,
                "unsupported config ABI was accepted or output was not cleared");

    config.abi_version = ENGINE_AUDIO_PCM_STREAM_ABI_VERSION;
    config.channel_count = 1;
    ok &= check(createStatus(config, fillSilence, &stream) ==
                    ENGINE_AUDIO_PCM_STREAM_INVALID_ARGUMENT && !stream,
                "non-stereo configuration was accepted");

    config.channel_count = 2;
    config.buffer_duration_ms = 9;
    ok &= check(createStatus(config, fillSilence, &stream) ==
                    ENGINE_AUDIO_PCM_STREAM_INVALID_ARGUMENT && !stream,
                "buffer duration below the supported range was accepted");

    config.buffer_duration_ms = 501;
    ok &= check(createStatus(config, fillSilence, &stream) ==
                    ENGINE_AUDIO_PCM_STREAM_INVALID_ARGUMENT && !stream,
                "buffer duration above the supported range was accepted");

    config.buffer_duration_ms = 60;
    ok &= check(createStatus(config, nullptr, &stream) ==
                    ENGINE_AUDIO_PCM_STREAM_INVALID_ARGUMENT && !stream,
                "null PCM fill callback was accepted");

    if (!ok) return 1;
    std::puts("engine_audio_pcm_stream_probe: PASS config=44100Hz/stereo/S16, ABI=1");
    return 0;
}
