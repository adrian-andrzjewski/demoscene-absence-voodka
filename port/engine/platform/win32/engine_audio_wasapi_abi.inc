; Engine.Platform.Win32 WASAPI worker argument and runtime layouts.
%define ENGINE_AUDIO_WASAPI_ARGS_SIZE          48
%define ENGINE_AUDIO_WASAPI_ARGS_ABI_VERSION    4
%define ENGINE_AUDIO_WASAPI_ARGS_RING           8
%define ENGINE_AUDIO_WASAPI_ARGS_CONTROL       16
%define ENGINE_AUDIO_WASAPI_ARGS_RUNTIME       24
%define ENGINE_AUDIO_WASAPI_ARGS_OBSERVER      32
%define ENGINE_AUDIO_WASAPI_ARGS_OBSERVER_CTX  40

%define ENGINE_AUDIO_WASAPI_STATE_SIZE          36
%define ENGINE_AUDIO_WASAPI_STATE_ABI_VERSION    4
%define ENGINE_AUDIO_WASAPI_STATE_STATUS         8
%define ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR  12
%define ENGINE_AUDIO_WASAPI_STATE_BUFFER_FRAMES 16
%define ENGINE_AUDIO_WASAPI_STATE_DEVICE_FRAMES 20
%define ENGINE_AUDIO_WASAPI_STATE_MODPOS        24
%define ENGINE_AUDIO_WASAPI_STATE_PCM_FRAME     28
%define ENGINE_AUDIO_WASAPI_STATE_SNAPSHOTS     32

%define ENGINE_AUDIO_WASAPI_ABI_VERSION          1
%define ENGINE_AUDIO_WASAPI_OK                   0
%define ENGINE_AUDIO_WASAPI_INVALID_ARGUMENT     1
%define ENGINE_AUDIO_WASAPI_COM_INIT_FAILED      2
%define ENGINE_AUDIO_WASAPI_ENDPOINT_FAILED      3
%define ENGINE_AUDIO_WASAPI_FORMAT_UNSUPPORTED   4
%define ENGINE_AUDIO_WASAPI_CLIENT_FAILED        5
%define ENGINE_AUDIO_WASAPI_RENDER_FAILED        6
%define ENGINE_AUDIO_WASAPI_WAIT_FAILED          7
%define ENGINE_AUDIO_WASAPI_BUSY                 8
%define ENGINE_AUDIO_WASAPI_RUNNING              9

; Current 44.1 kHz stereo signed-16 WASAPI vtable slots.
%define CLSCTX_ALL                         0x17
%define COINIT_MULTITHREADED               0x0
%define ERENDER                            0
%define ECONSOLE                           0
%define AUDCLNT_STREAMFLAGS_EVENTCALLBACK  0x40000
%define AUDCLNT_BUFFERFLAGS_SILENT         0x2
%define WASAPI_BUFFER_100NS                600000
%define THREAD_WAIT_TIMEOUT_MS             1000
%define THREAD_MAX_FRAMES                  4096
%define WAIT_OBJECT_0                      0
%define WAIT_TIMEOUT                       0x102
%define THREAD_PRIORITY_ABOVE_NORMAL       1

%define IMM_ENUM_GET_DEFAULT_ENDPOINT      4
%define IMM_ENUM_GET_DEVICE               5
%define IMM_DEVICE_ACTIVATE               3
%define IAudioClient_INITIALIZE            3
%define IAudioClient_GET_BUFFER_SIZE       4
%define IAudioClient_GET_CURRENT_PADDING   6
%define IAudioClient_IS_FORMAT_SUPPORTED  7
%define IAudioClient_START                10
%define IAudioClient_STOP                 11
%define IAudioClient_RESET                12
%define IAudioClient_SET_EVENT_HANDLE     13
%define IAudioClient_GET_SERVICE          14
%define IAudioRenderClient_GET_BUFFER      3
%define IAudioRenderClient_RELEASE_BUFFER  4
%define IUNKNOWN_RELEASE                  2

%include "engine_audio_transport_abi.inc"
