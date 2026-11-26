#include "engine_audio_pcm_stream.h"
#include "engine_platform_settings_win32.h"

#include <windows.h>
#include <audioclient.h>
#include <combaseapi.h>
#include <mmdeviceapi.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

struct EngineAudioPcmStream {
    EngineAudioPcmStreamConfigV1 config{};
    EngineAudioPcmFillCallbackV1 fill_callback = nullptr;
    void* callback_context = nullptr;
    HANDLE startup_event = nullptr;
    HANDLE stop_event = nullptr;
    HANDLE thread = nullptr;
    std::atomic<uint32_t> state{ENGINE_AUDIO_PCM_STREAM_CREATED};
    std::atomic<int32_t> native_error{0};
    std::atomic<uint32_t> output_format{ENGINE_AUDIO_PCM_STREAM_FORMAT_NONE};
    std::atomic<uint32_t> buffer_frames{0};
    std::atomic<uint32_t> device_frames{0};
    std::atomic<uint32_t> underruns{0};
    std::atomic<uint32_t> callback_failures{0};
    std::atomic<uint32_t> render_failures{0};
};

namespace {

constexpr DWORD kStartupTimeoutMs = 15000;

template <typename T>
void releaseCom(T*& value) {
    if (value) {
        value->Release();
        value = nullptr;
    }
}

void setStartupResult(EngineAudioPcmStream* stream, uint32_t state,
                      int32_t nativeError) {
    stream->native_error.store(nativeError, std::memory_order_relaxed);
    stream->state.store(state, std::memory_order_release);
    if (stream->startup_event) SetEvent(stream->startup_event);
}

void closeThreadHandles(EngineAudioPcmStream* stream) {
    if (stream->thread) {
        CloseHandle(stream->thread);
        stream->thread = nullptr;
    }
    if (stream->startup_event) {
        CloseHandle(stream->startup_event);
        stream->startup_event = nullptr;
    }
    if (stream->stop_event) {
        CloseHandle(stream->stop_event);
        stream->stop_event = nullptr;
    }
}

WAVEFORMATEX makeFormat(WORD formatTag, uint32_t sampleRate, WORD bitsPerSample,
                        uint32_t channels) {
    WAVEFORMATEX format{};
    format.wFormatTag = formatTag;
    format.nChannels = static_cast<WORD>(channels);
    format.nSamplesPerSec = sampleRate;
    format.wBitsPerSample = bitsPerSample;
    format.nBlockAlign = static_cast<WORD>(channels * bitsPerSample / 8);
    format.nAvgBytesPerSec = sampleRate * format.nBlockAlign;
    return format;
}

bool writeFrames(EngineAudioPcmStream* stream,
                 IAudioRenderClient* renderClient,
                 std::vector<int16_t>& scratch,
                 uint32_t frames,
                 uint32_t outputFormat) {
    BYTE* deviceBuffer = nullptr;
    HRESULT hr = renderClient->GetBuffer(frames, &deviceBuffer);
    if (FAILED(hr)) {
        stream->render_failures.fetch_add(1, std::memory_order_relaxed);
        stream->native_error.store(static_cast<int32_t>(hr),
                                   std::memory_order_relaxed);
        return false;
    }

    const size_t sampleCount = static_cast<size_t>(frames) *
                               stream->config.channel_count;
    uint32_t fillStatus = ENGINE_AUDIO_PCM_FILL_FAILED;
    try {
        fillStatus = stream->fill_callback(
            stream->callback_context, scratch.data(), frames);
    } catch (...) {
        fillStatus = ENGINE_AUDIO_PCM_FILL_FAILED;
    }

    if (fillStatus != ENGINE_AUDIO_PCM_FILL_OK) {
        std::memset(scratch.data(), 0, sampleCount * sizeof(int16_t));
        stream->callback_failures.fetch_add(1, std::memory_order_relaxed);
    }

    if (outputFormat == ENGINE_AUDIO_PCM_STREAM_FORMAT_S16) {
        std::memcpy(deviceBuffer, scratch.data(), sampleCount * sizeof(int16_t));
    } else {
        float* floatBuffer = reinterpret_cast<float*>(deviceBuffer);
        for (size_t i = 0; i < sampleCount; ++i) {
            floatBuffer[i] = static_cast<float>(scratch[i]) *
                             (1.0f / 32768.0f);
        }
    }

    hr = renderClient->ReleaseBuffer(frames, 0);
    if (FAILED(hr)) {
        stream->render_failures.fetch_add(1, std::memory_order_relaxed);
        stream->native_error.store(static_cast<int32_t>(hr),
                                   std::memory_order_relaxed);
        return false;
    }
    stream->device_frames.fetch_add(frames, std::memory_order_relaxed);
    return true;
}

DWORD WINAPI streamThreadMain(void* parameter) {
    auto* stream = static_cast<EngineAudioPcmStream*>(parameter);
    bool comInitialized = false;
    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* audioClient = nullptr;
    IAudioRenderClient* renderClient = nullptr;
    HANDLE renderEvent = nullptr;
    std::vector<int16_t> scratch;
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr)) {
        setStartupResult(stream, ENGINE_AUDIO_PCM_STREAM_UNAVAILABLE,
                         static_cast<int32_t>(hr));
        return 1;
    }
    comInitialized = true;

    static const CLSID kDeviceEnumeratorClass =
        {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
    static const IID kDeviceEnumeratorInterface =
        {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
    static const IID kAudioClientInterface =
        {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
    static const IID kAudioRenderClientInterface =
        {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};

    hr = CoCreateInstance(kDeviceEnumeratorClass, nullptr, CLSCTX_ALL,
                          kDeviceEnumeratorInterface,
                          reinterpret_cast<void**>(&enumerator));
    if (SUCCEEDED(hr)) {
        const wchar_t* endpoint_id =
            vk_engine_win32_audio_endpoint_id_v1();
        if (endpoint_id) hr = enumerator->GetDevice(endpoint_id, &device);
        if (!endpoint_id || FAILED(hr)) {
            if (device) {
                device->Release();
                device = nullptr;
            }
            hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
        }
    }
    if (SUCCEEDED(hr))
        hr = device->Activate(kAudioClientInterface, CLSCTX_ALL, nullptr,
                              reinterpret_cast<void**>(&audioClient));

    uint32_t outputFormat = ENGINE_AUDIO_PCM_STREAM_FORMAT_NONE;
    WAVEFORMATEX formatS16 = makeFormat(WAVE_FORMAT_PCM,
                                        stream->config.sample_rate, 16,
                                        stream->config.channel_count);
    WAVEFORMATEX formatF32 = makeFormat(WAVE_FORMAT_IEEE_FLOAT,
                                        stream->config.sample_rate, 32,
                                        stream->config.channel_count);
    const WAVEFORMATEX* selectedFormat = nullptr;
    WAVEFORMATEX* closestFormat = nullptr;
    if (SUCCEEDED(hr)) {
        hr = audioClient->IsFormatSupported(AUDCLNT_SHAREMODE_SHARED,
                                            &formatS16, &closestFormat);
        if (closestFormat) {
            CoTaskMemFree(closestFormat);
            closestFormat = nullptr;
        }
        if (hr == S_OK) {
            selectedFormat = &formatS16;
            outputFormat = ENGINE_AUDIO_PCM_STREAM_FORMAT_S16;
        } else {
            hr = audioClient->IsFormatSupported(AUDCLNT_SHAREMODE_SHARED,
                                                &formatF32, &closestFormat);
            if (closestFormat) {
                CoTaskMemFree(closestFormat);
                closestFormat = nullptr;
            }
            if (hr == S_OK) {
                selectedFormat = &formatF32;
                outputFormat = ENGINE_AUDIO_PCM_STREAM_FORMAT_F32;
            } else if (SUCCEEDED(hr)) {
                hr = AUDCLNT_E_UNSUPPORTED_FORMAT;
            }
        }
    }

    const REFERENCE_TIME bufferDuration =
        static_cast<REFERENCE_TIME>(stream->config.buffer_duration_ms) * 10000;
    if (SUCCEEDED(hr) && selectedFormat) {
        hr = audioClient->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                     AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
                                     bufferDuration, 0, selectedFormat, nullptr);
    }
    UINT32 bufferFrames = 0;
    if (SUCCEEDED(hr)) hr = audioClient->GetBufferSize(&bufferFrames);
    if (SUCCEEDED(hr)) {
        try {
            scratch.resize(static_cast<size_t>(bufferFrames) *
                           stream->config.channel_count);
        } catch (...) {
            hr = E_OUTOFMEMORY;
        }
    }
    if (SUCCEEDED(hr)) {
        renderEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!renderEvent) hr = HRESULT_FROM_WIN32(GetLastError());
    }
    if (SUCCEEDED(hr)) hr = audioClient->SetEventHandle(renderEvent);
    if (SUCCEEDED(hr))
        hr = audioClient->GetService(kAudioRenderClientInterface,
                                     reinterpret_cast<void**>(&renderClient));
    if (SUCCEEDED(hr)) hr = audioClient->Start();

    if (FAILED(hr)) {
        setStartupResult(stream, ENGINE_AUDIO_PCM_STREAM_UNAVAILABLE,
                         static_cast<int32_t>(hr));
        releaseCom(renderClient);
        releaseCom(audioClient);
        releaseCom(device);
        releaseCom(enumerator);
        if (renderEvent) CloseHandle(renderEvent);
        if (comInitialized) CoUninitialize();
        return 1;
    }

    stream->output_format.store(outputFormat, std::memory_order_relaxed);
    stream->buffer_frames.store(bufferFrames, std::memory_order_relaxed);
    stream->native_error.store(0, std::memory_order_relaxed);
    stream->state.store(ENGINE_AUDIO_PCM_STREAM_RUNNING,
                        std::memory_order_release);
    SetEvent(stream->startup_event);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

    UINT32 padding = 0;
    hr = audioClient->GetCurrentPadding(&padding);
    if (FAILED(hr)) {
        stream->render_failures.fetch_add(1, std::memory_order_relaxed);
        stream->native_error.store(static_cast<int32_t>(hr),
                                   std::memory_order_relaxed);
        stream->state.store(ENGINE_AUDIO_PCM_STREAM_FAILED,
                            std::memory_order_release);
    } else {
        const UINT32 initialFrames = padding < bufferFrames
                                         ? bufferFrames - padding
                                         : 0;
        if (initialFrames && !writeFrames(stream, renderClient, scratch,
                                          initialFrames, outputFormat)) {
            stream->state.store(ENGINE_AUDIO_PCM_STREAM_FAILED,
                                std::memory_order_release);
        }
    }

    HANDLE waitHandles[2] = {stream->stop_event, renderEvent};
    while (stream->state.load(std::memory_order_acquire) ==
           ENGINE_AUDIO_PCM_STREAM_RUNNING) {
        const DWORD waitResult = WaitForMultipleObjects(
            2, waitHandles, FALSE, INFINITE);
        if (waitResult == WAIT_OBJECT_0) break;
        if (waitResult != WAIT_OBJECT_0 + 1) {
            stream->render_failures.fetch_add(1, std::memory_order_relaxed);
            stream->native_error.store(
                static_cast<int32_t>(HRESULT_FROM_WIN32(GetLastError())),
                std::memory_order_relaxed);
            stream->state.store(ENGINE_AUDIO_PCM_STREAM_FAILED,
                                std::memory_order_release);
            break;
        }

        hr = audioClient->GetCurrentPadding(&padding);
        if (FAILED(hr)) {
            stream->render_failures.fetch_add(1, std::memory_order_relaxed);
            stream->native_error.store(static_cast<int32_t>(hr),
                                       std::memory_order_relaxed);
            stream->state.store(ENGINE_AUDIO_PCM_STREAM_FAILED,
                                std::memory_order_release);
            break;
        }
        if (padding > bufferFrames) padding = bufferFrames;
        const UINT32 availableFrames = bufferFrames - padding;
        if (!availableFrames) {
            stream->underruns.fetch_add(1, std::memory_order_relaxed);
            continue;
        }
        const UINT32 chunkFrames = bufferFrames > 1 ? bufferFrames / 2 : 1;
        const UINT32 frames = availableFrames < chunkFrames
                                  ? availableFrames
                                  : chunkFrames;
        if (!writeFrames(stream, renderClient, scratch, frames,
                         outputFormat)) {
            stream->state.store(ENGINE_AUDIO_PCM_STREAM_FAILED,
                                std::memory_order_release);
            break;
        }
    }

    audioClient->Stop();
    if (stream->state.load(std::memory_order_acquire) ==
        ENGINE_AUDIO_PCM_STREAM_RUNNING) {
        stream->state.store(ENGINE_AUDIO_PCM_STREAM_STOPPED,
                            std::memory_order_release);
    }
    releaseCom(renderClient);
    releaseCom(audioClient);
    releaseCom(device);
    releaseCom(enumerator);
    if (renderEvent) CloseHandle(renderEvent);
    if (comInitialized) CoUninitialize();
    return stream->state.load(std::memory_order_acquire) ==
                   ENGINE_AUDIO_PCM_STREAM_FAILED
               ? 1
               : 0;
}

void fillInfo(const EngineAudioPcmStream* stream,
              EngineAudioPcmStreamInfoV1* info) {
    info->struct_size = sizeof(*info);
    info->abi_version = ENGINE_AUDIO_PCM_STREAM_ABI_VERSION;
    info->state = stream->state.load(std::memory_order_acquire);
    info->native_error = stream->native_error.load(std::memory_order_relaxed);
    info->sample_rate = stream->config.sample_rate;
    info->channel_count = stream->config.channel_count;
    info->output_format = stream->output_format.load(std::memory_order_relaxed);
    info->buffer_frames = stream->buffer_frames.load(std::memory_order_relaxed);
    info->device_frames = stream->device_frames.load(std::memory_order_relaxed);
    info->underruns = stream->underruns.load(std::memory_order_relaxed);
    info->callback_failures =
        stream->callback_failures.load(std::memory_order_relaxed);
    info->render_failures =
        stream->render_failures.load(std::memory_order_relaxed);
}

}  // namespace

extern "C" uint32_t engine_audio_pcm_stream_create(
    const EngineAudioPcmStreamConfigV1* config,
    EngineAudioPcmFillCallbackV1 fillCallback,
    void* callbackContext,
    EngineAudioPcmStream** streamOut) {
    if (!streamOut) return ENGINE_AUDIO_PCM_STREAM_INVALID_ARGUMENT;
    *streamOut = nullptr;
    if (!config || !fillCallback ||
        config->struct_size != ENGINE_AUDIO_PCM_STREAM_CONFIG_SIZE ||
        config->abi_version != ENGINE_AUDIO_PCM_STREAM_ABI_VERSION ||
        config->sample_rate < 8000 || config->sample_rate > 192000 ||
        config->channel_count != 2 ||
        config->buffer_duration_ms < 10 ||
        config->buffer_duration_ms > 500) {
        return ENGINE_AUDIO_PCM_STREAM_INVALID_ARGUMENT;
    }

    auto* stream = new (std::nothrow) EngineAudioPcmStream;
    if (!stream) return ENGINE_AUDIO_PCM_STREAM_OUT_OF_MEMORY;
    stream->config = *config;
    stream->fill_callback = fillCallback;
    stream->callback_context = callbackContext;
    *streamOut = stream;
    return ENGINE_AUDIO_PCM_STREAM_OK;
}

extern "C" uint32_t engine_audio_pcm_stream_start(
    EngineAudioPcmStream* stream) {
    if (!stream) return ENGINE_AUDIO_PCM_STREAM_INVALID_ARGUMENT;
    if (stream->thread ||
        stream->state.load(std::memory_order_acquire) ==
            ENGINE_AUDIO_PCM_STREAM_RUNNING ||
        stream->state.load(std::memory_order_acquire) ==
            ENGINE_AUDIO_PCM_STREAM_STARTING) {
        return ENGINE_AUDIO_PCM_STREAM_BUSY;
    }

    stream->startup_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    stream->stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!stream->startup_event || !stream->stop_event) {
        const DWORD error = GetLastError();
        closeThreadHandles(stream);
        stream->native_error.store(static_cast<int32_t>(
                                       HRESULT_FROM_WIN32(error)),
                                   std::memory_order_relaxed);
        stream->state.store(ENGINE_AUDIO_PCM_STREAM_FAILED,
                            std::memory_order_release);
        return ENGINE_AUDIO_PCM_STREAM_PLATFORM_ERROR;
    }

    stream->native_error.store(0, std::memory_order_relaxed);
    stream->state.store(ENGINE_AUDIO_PCM_STREAM_STARTING,
                        std::memory_order_release);
    stream->thread = CreateThread(nullptr, 0, streamThreadMain, stream, 0,
                                  nullptr);
    if (!stream->thread) {
        const DWORD error = GetLastError();
        closeThreadHandles(stream);
        stream->native_error.store(static_cast<int32_t>(
                                       HRESULT_FROM_WIN32(error)),
                                   std::memory_order_relaxed);
        stream->state.store(ENGINE_AUDIO_PCM_STREAM_FAILED,
                            std::memory_order_release);
        return ENGINE_AUDIO_PCM_STREAM_PLATFORM_ERROR;
    }

    const DWORD waitResult = WaitForSingleObject(stream->startup_event,
                                                  kStartupTimeoutMs);
    if (waitResult != WAIT_OBJECT_0) {
        const DWORD error = waitResult == WAIT_TIMEOUT
                                ? ERROR_TIMEOUT
                                : GetLastError();
        SetEvent(stream->stop_event);
        WaitForSingleObject(stream->thread, INFINITE);
        closeThreadHandles(stream);
        stream->native_error.store(static_cast<int32_t>(
                                       HRESULT_FROM_WIN32(error)),
                                   std::memory_order_relaxed);
        stream->state.store(ENGINE_AUDIO_PCM_STREAM_FAILED,
                            std::memory_order_release);
        return waitResult == WAIT_TIMEOUT ? ENGINE_AUDIO_PCM_STREAM_TIMEOUT
                                          : ENGINE_AUDIO_PCM_STREAM_PLATFORM_ERROR;
    }

    const uint32_t state = stream->state.load(std::memory_order_acquire);
    if (state == ENGINE_AUDIO_PCM_STREAM_RUNNING)
        return ENGINE_AUDIO_PCM_STREAM_OK;

    WaitForSingleObject(stream->thread, INFINITE);
    closeThreadHandles(stream);
    return state == ENGINE_AUDIO_PCM_STREAM_UNAVAILABLE
               ? ENGINE_AUDIO_PCM_STREAM_DEVICE_UNAVAILABLE
               : ENGINE_AUDIO_PCM_STREAM_PLATFORM_ERROR;
}

extern "C" uint32_t engine_audio_pcm_stream_get_info(
    const EngineAudioPcmStream* stream,
    EngineAudioPcmStreamInfoV1* infoOut) {
    if (!stream || !infoOut ||
        infoOut->struct_size != ENGINE_AUDIO_PCM_STREAM_INFO_SIZE ||
        infoOut->abi_version != ENGINE_AUDIO_PCM_STREAM_ABI_VERSION) {
        return ENGINE_AUDIO_PCM_STREAM_INVALID_ARGUMENT;
    }
    fillInfo(stream, infoOut);
    return ENGINE_AUDIO_PCM_STREAM_OK;
}

extern "C" void engine_audio_pcm_stream_stop(EngineAudioPcmStream* stream) {
    if (!stream) return;
    if (stream->thread) {
        if (stream->stop_event) SetEvent(stream->stop_event);
        WaitForSingleObject(stream->thread, INFINITE);
        closeThreadHandles(stream);
    } else if (stream->state.load(std::memory_order_acquire) !=
               ENGINE_AUDIO_PCM_STREAM_CREATED) {
        stream->state.store(ENGINE_AUDIO_PCM_STREAM_STOPPED,
                            std::memory_order_release);
    }
}

extern "C" void engine_audio_pcm_stream_destroy(EngineAudioPcmStream* stream) {
    if (!stream) return;
    engine_audio_pcm_stream_stop(stream);
    delete stream;
}
