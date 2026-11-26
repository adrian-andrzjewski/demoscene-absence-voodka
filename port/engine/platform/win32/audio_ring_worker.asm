; Engine.Platform.Win32 event-driven WASAPI consumer for Engine.Audio's SPSC
; PCM/timeline ring. This is the production worker entry, not a probe runner.

BITS 64
DEFAULT REL

%include "win64_abi.inc"
%include "engine_audio_wasapi_abi.inc"

%define LOCAL_PADDING                      0x40
%define LOCAL_BUFFER_FLAGS                 0x44
%define LOCAL_BYTES                        0x88

extern CoInitializeEx
extern CoUninitialize
extern CoCreateInstance
extern CoTaskMemFree
extern vk_engine_win32_audio_endpoint_id_v1
extern CreateEventW
extern SetEvent
extern WaitForMultipleObjects
extern CloseHandle
extern SetThreadPriority
extern GetCurrentThread
extern asm_audio_ring_pop
extern asm_audio_ring_pop_marker

global engine_audio_wasapi_ring_worker

section .bss
align 8
thread_enumerator:       resq 1
thread_device:           resq 1
thread_client:           resq 1
thread_render:           resq 1
thread_stop_event:       resq 1
thread_audio_event:      resq 1
thread_closest_format:   resq 1
thread_buffer_data:      resq 1
thread_wait_handles:     resq 2
thread_started:          resd 1
thread_com_initialized:  resd 1
thread_ring_ptr:         resq 1
thread_control_ptr:      resq 1
thread_runtime_ptr:      resq 1
thread_observer:         resq 1
thread_observer_context: resq 1
thread_control_state:    resd 1
thread_control_sequence: resd 1
thread_ring_consumed:    resd 1
thread_ring_marker:      resq 1
thread_ring_chunk_paused:resd 1
thread_active:            resd 1

section .data
align 4

; CLSID_MMDeviceEnumerator = BCDE0395-E52F-467C-8E3D-C4579291692E.
thread_clsid_mmdevice:   db 0x95,0x03,0xDE,0xBC, 0x2F,0xE5, 0x7C,0x46
                         db 0x8E,0x3D,0xC4,0x57,0x92,0x91,0x69,0x2E

; IID_IMMDeviceEnumerator = A95664D2-9614-4F35-A746-DE8DB63617E6.
thread_iid_mmdevice_enum: db 0xD2,0x64,0x56,0xA9, 0x14,0x96, 0x35,0x4F
                          db 0xA7,0x46,0xDE,0x8D,0xB6,0x36,0x17,0xE6

; IID_IAudioClient = 1CB9AD4C-DBFA-4C32-B178-C2F568A703B2.
thread_iid_audio_client: db 0x4C,0xAD,0xB9,0x1C, 0xFA,0xDB, 0x32,0x4C
                         db 0xB1,0x78,0xC2,0xF5,0x68,0xA7,0x03,0xB2

; IID_IAudioRenderClient = F294ACFC-3146-4483-A7BF-ADDCA7C260E2.
thread_iid_render_client: db 0xFC,0xAC,0x94,0xF2, 0x46,0x31, 0x83,0x44
                          db 0xA7,0xBF,0xAD,0xDC,0xA7,0xC2,0x60,0xE2

align 4
thread_pcm_format:
        dw 1                    ; WAVE_FORMAT_PCM
        dw 2                    ; stereo
        dd 44100
        dd 176400
        dw 4
        dw 16
        dw 0

section .text

; Observe and acknowledge one controller command at a render boundary. A stop
; request signals the Engine-owned stop event, so teardown never races a
; callback or needs a timed polling loop.
audio_thread_control_update:
        mov     rax, [rel thread_control_ptr]
        test    rax, rax
        jz      .control_done
        mov     edx, dword [rax + CONTROL_REQUEST_SEQUENCE]
        cmp     edx, dword [rel thread_control_sequence]
        je      .control_done
        mfence
        mov     ecx, dword [rax + CONTROL_REQUESTED_STATE]
        mov     r8d, ecx
        and     ecx, 1
        mov     dword [rel thread_control_state], ecx
        mov     dword [rax + CONTROL_ACK_STATE], ecx
        mfence
        mov     dword [rax + CONTROL_ACK_SEQUENCE], edx
        mov     dword [rel thread_control_sequence], edx
        test    r8d, 2
        jz      .control_done
        mov     rcx, [rel thread_stop_event]
        test    rcx, rcx
        jz      .control_done
        call    SetEvent
.control_done:
        ret

; DWORD WINAPI engine_audio_wasapi_ring_worker(EngineAudioWasapiWorkerArgs*).
; One thread owns its COM apartment, WASAPI interfaces, callback events, and
; teardown. Runtime state is operational only; validation reports live in
; Toolset and the optional PCM observer is null in production.
engine_audio_wasapi_ring_worker:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, LOCAL_BYTES

        mov     r15, rcx
        mov     r13d, ENGINE_AUDIO_WASAPI_INVALID_ARGUMENT
        test    r15, r15
        jz      .worker_return_early
        cmp     dword [r15], ENGINE_AUDIO_WASAPI_ARGS_SIZE
        jne     .worker_return_early
        cmp     dword [r15 + ENGINE_AUDIO_WASAPI_ARGS_ABI_VERSION], ENGINE_AUDIO_WASAPI_ABI_VERSION
        jne     .worker_return_early

        mov     r12, [r15 + ENGINE_AUDIO_WASAPI_ARGS_RUNTIME]
        test    r12, r12
        jz      .worker_return_early
        cmp     dword [r12], ENGINE_AUDIO_WASAPI_STATE_SIZE
        jne     .worker_return_early
        cmp     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_ABI_VERSION], ENGINE_AUDIO_WASAPI_ABI_VERSION
        jne     .worker_return_early

        cmp     qword [r15 + ENGINE_AUDIO_WASAPI_ARGS_CONTROL], 0
        je      .worker_invalid_context

        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_STATUS], ENGINE_AUDIO_WASAPI_RUNNING
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR], 0
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_BUFFER_FRAMES], 0
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_DEVICE_FRAMES], 0
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_MODPOS], 0
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_PCM_FRAME], 0
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_SNAPSHOTS], 0

        xor     eax, eax
        mov     edx, 1
        lock cmpxchg dword [rel thread_active], edx
        jnz     .worker_busy

        mov     rax, [r15 + ENGINE_AUDIO_WASAPI_ARGS_RING]
        mov     [rel thread_ring_ptr], rax
        mov     rax, [r15 + ENGINE_AUDIO_WASAPI_ARGS_CONTROL]
        mov     [rel thread_control_ptr], rax
        mov     [rel thread_runtime_ptr], r12
        mov     rax, [r15 + ENGINE_AUDIO_WASAPI_ARGS_OBSERVER]
        mov     [rel thread_observer], rax
        mov     rax, [r15 + ENGINE_AUDIO_WASAPI_ARGS_OBSERVER_CTX]
        mov     [rel thread_observer_context], rax

        mov     dword [rel thread_started], 0
        mov     dword [rel thread_com_initialized], 0
        mov     dword [rel thread_control_state], 0
        mov     dword [rel thread_control_sequence], 0
        mov     dword [rel thread_ring_consumed], 0
        mov     qword [rel thread_ring_marker], 0
        mov     dword [rel thread_ring_chunk_paused], 0
        mov     qword [rel thread_enumerator], 0
        mov     qword [rel thread_device], 0
        mov     qword [rel thread_client], 0
        mov     qword [rel thread_render], 0
        mov     qword [rel thread_stop_event], 0
        mov     qword [rel thread_audio_event], 0
        mov     qword [rel thread_closest_format], 0
        mov     qword [rel thread_buffer_data], 0

        ; This production worker is its own Win32 thread. Retain the original
        ; above-normal priority for event-driven audio service.
        call    GetCurrentThread
        mov     rcx, rax
        mov     edx, THREAD_PRIORITY_ABOVE_NORMAL
        call    SetThreadPriority

        ; Every COM call belongs to this worker's own MTA apartment.
        xor     ecx, ecx
        xor     edx, edx
        call    CoInitializeEx
        test    eax, eax
        js      .worker_com_init_failed
        mov     dword [rel thread_com_initialized], 1

        ; Enumerate and activate the configured endpoint. A stale endpoint
        ; falls back to the current Windows default before audio startup fails.
        lea     rcx, [rel thread_clsid_mmdevice]
        xor     edx, edx
        mov     r8d, CLSCTX_ALL
        lea     r9, [rel thread_iid_mmdevice_enum]
        lea     rax, [rel thread_enumerator]
        mov     [rsp + 0x20], rax
        call    CoCreateInstance
        test    eax, eax
        js      .worker_endpoint_failed

        call    vk_engine_win32_audio_endpoint_id_v1
        test    rax, rax
        jz      .worker_default_endpoint
        mov     rcx, [rel thread_enumerator]
        mov     rdx, rax                    ; configured endpoint ID
        lea     r8, [rel thread_device]
        mov     rax, [rcx]
        call    qword [rax + IMM_ENUM_GET_DEVICE * 8]
        test    eax, eax
        jns     .worker_endpoint_ready
        mov     qword [rel thread_device], 0
.worker_default_endpoint:
        mov     rcx, [rel thread_enumerator]
        xor     edx, edx                    ; eRender
        xor     r8d, r8d                    ; eConsole
        lea     r9, [rel thread_device]
        mov     rax, [rcx]
        call    qword [rax + IMM_ENUM_GET_DEFAULT_ENDPOINT * 8]
        test    eax, eax
        js      .worker_endpoint_failed
.worker_endpoint_ready:

        mov     rcx, [rel thread_device]
        lea     rdx, [rel thread_iid_audio_client]
        mov     r8d, CLSCTX_ALL
        xor     r9d, r9d
        lea     rax, [rel thread_client]
        mov     [rsp + 0x20], rax
        mov     rax, [rcx]
        call    qword [rax + IMM_DEVICE_ACTIVATE * 8]
        test    eax, eax
        js      .worker_endpoint_failed

        ; Keep the exact 44.1 kHz stereo signed-16 output contract.
        mov     qword [rel thread_closest_format], 0
        mov     rcx, [rel thread_client]
        xor     edx, edx
        lea     r8, [rel thread_pcm_format]
        lea     r9, [rel thread_closest_format]
        mov     rax, [rcx]
        call    qword [rax + IAudioClient_IS_FORMAT_SUPPORTED * 8]
        mov     ebx, eax
        mov     rcx, [rel thread_closest_format]
        test    rcx, rcx
        jz      .worker_format_done
        call    CoTaskMemFree
.worker_format_done:
        test    ebx, ebx                    ; exact S_OK only
        jnz     .worker_format_failed

        mov     rcx, [rel thread_client]
        xor     edx, edx
        mov     r8d, AUDCLNT_STREAMFLAGS_EVENTCALLBACK
        mov     r9d, WASAPI_BUFFER_100NS
        mov     qword [rsp + 0x20], 0
        lea     rax, [rel thread_pcm_format]
        mov     [rsp + 0x28], rax
        mov     qword [rsp + 0x30], 0
        mov     rax, [rcx]
        call    qword [rax + IAudioClient_INITIALIZE * 8]
        test    eax, eax
        js      .worker_client_failed

        mov     rcx, [rel thread_client]
        lea     rdx, [r12 + ENGINE_AUDIO_WASAPI_STATE_BUFFER_FRAMES]
        mov     rax, [rcx]
        call    qword [rax + IAudioClient_GET_BUFFER_SIZE * 8]
        test    eax, eax
        js      .worker_client_failed

        mov     rcx, [rel thread_client]
        lea     rdx, [rel thread_iid_render_client]
        lea     r8, [rel thread_render]
        mov     rax, [rcx]
        call    qword [rax + IAudioClient_GET_SERVICE * 8]
        test    eax, eax
        js      .worker_client_failed

        ; The worker owns the callback and stop events for its full lifetime.
        xor     ecx, ecx
        mov     edx, 1                      ; manual-reset stop event
        xor     r8d, r8d
        xor     r9d, r9d
        call    CreateEventW
        mov     [rel thread_stop_event], rax
        test    rax, rax
        jz      .worker_client_failed
        mov     [rel thread_wait_handles], rax

        xor     ecx, ecx
        xor     edx, edx                    ; auto-reset audio event
        xor     r8d, r8d
        xor     r9d, r9d
        call    CreateEventW
        mov     [rel thread_audio_event], rax
        test    rax, rax
        jz      .worker_client_failed
        mov     [rel thread_wait_handles + 8], rax

        mov     rcx, [rel thread_client]
        mov     rdx, [rel thread_audio_event]
        mov     rax, [rcx]
        call    qword [rax + IAudioClient_SET_EVENT_HANDLE * 8]
        test    eax, eax
        js      .worker_client_failed

        mov     rcx, [rel thread_client]
        mov     rax, [rcx]
        call    qword [rax + IAudioClient_START * 8]
        test    eax, eax
        js      .worker_client_failed
        mov     dword [rel thread_started], 1

.worker_wait:
        mov     ecx, 2
        lea     rdx, [rel thread_wait_handles]
        xor     r8d, r8d                    ; wait-any
        mov     r9d, THREAD_WAIT_TIMEOUT_MS
        call    WaitForMultipleObjects
        cmp     eax, WAIT_OBJECT_0           ; stop request
        je      .worker_success
        cmp     eax, WAIT_OBJECT_0 + 1       ; audio callback
        je      .audio_wakeup
        cmp     eax, WAIT_TIMEOUT
        je      .worker_wait
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR], eax
        mov     r13d, ENGINE_AUDIO_WASAPI_WAIT_FAILED
        jmp     .worker_cleanup

.audio_wakeup:
        ; GetCurrentPadding reports how much of the endpoint is occupied.
        mov     rcx, [rel thread_client]
        lea     rdx, [rsp + LOCAL_PADDING]
        mov     rax, [rcx]
        call    qword [rax + IAudioClient_GET_CURRENT_PADDING * 8]
        test    eax, eax
        js      .worker_render_failed

        mov     eax, dword [r12 + ENGINE_AUDIO_WASAPI_STATE_BUFFER_FRAMES]
        sub     eax, dword [rsp + LOCAL_PADDING]
        jbe     .worker_wait
        cmp     eax, THREAD_MAX_FRAMES
        jbe     .chunk_selected
        mov     eax, THREAD_MAX_FRAMES
.chunk_selected:
        mov     r14d, eax
        xor     ebx, ebx                    ; copied source frames
        mov     dword [rel thread_ring_chunk_paused], 0
        call    audio_thread_control_update
        cmp     dword [rel thread_control_state], 0
        je      .get_render_buffer
        mov     dword [rel thread_ring_chunk_paused], 1

.get_render_buffer:
        mov     rcx, [rel thread_render]
        mov     edx, r14d
        lea     r8, [rel thread_buffer_data]
        mov     rax, [rcx]
        call    qword [rax + IAudioRenderClient_GET_BUFFER * 8]
        test    eax, eax
        js      .worker_render_failed

        cmp     dword [rel thread_ring_chunk_paused], 0
        jne     .release_silence
        mov     rcx, [rel thread_ring_ptr]
        test    rcx, rcx
        jz      .release_silence             ; explicit silence source

        ; The ring consumer owns the WASAPI destination until ReleaseBuffer.
        ; A short pop is zero-padded and reported by the ring's underrun count.
        mov     rdx, [rel thread_buffer_data]
        mov     r8d, r14d
        call    asm_audio_ring_pop
        mov     ebx, eax

        mov     rdi, [rel thread_buffer_data]
        mov     eax, ebx
        lea     rdi, [rdi + rax * 4]
        mov     ecx, r14d
        sub     ecx, ebx
        jz      .ring_frames_ready
        xor     eax, eax
        cld
        rep stosd
.ring_frames_ready:
        add     dword [rel thread_ring_consumed], ebx
        mov     rax, [rel thread_control_ptr]
        mov     edx, dword [rel thread_ring_consumed]
        mov     dword [rax + CONTROL_WORKER_CONSUMED], edx

        ; Publish marker state only after the corresponding PCM has entered
        ; the endpoint buffer. Markers remain ordered by absolute source frame.
.ring_marker_loop:
        mov     rcx, [rel thread_ring_ptr]
        mov     edx, dword [rel thread_ring_consumed]
        lea     r8, [rel thread_ring_marker]
        call    asm_audio_ring_pop_marker
        test    eax, eax
        jz      .ring_markers_done
        mov     rax, [rel thread_ring_marker]
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_PCM_FRAME], eax
        shr     rax, 32
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_MODPOS], eax
        inc     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_SNAPSHOTS]
        jmp     .ring_marker_loop
.ring_markers_done:
        mov     dword [rsp + LOCAL_BUFFER_FLAGS], 0
        test    ebx, ebx
        jnz     .observe_buffer
        mov     dword [rsp + LOCAL_BUFFER_FLAGS], AUDCLNT_BUFFERFLAGS_SILENT
        jmp     .observe_buffer

.release_silence:
        xor     ebx, ebx
        mov     dword [rsp + LOCAL_BUFFER_FLAGS], AUDCLNT_BUFFERFLAGS_SILENT

.observe_buffer:
        ; Optional Toolset observer hashes/records the actual PCM prefix while
        ; the WASAPI buffer is borrowed. Production passes a null callback.
        mov     rax, [rel thread_observer]
        test    rax, rax
        jz      .release_buffer
        mov     rcx, [rel thread_observer_context]
        mov     rdx, [rel thread_buffer_data]
        mov     r8d, r14d
        mov     r9d, ebx
        call    rax

.release_buffer:
        mov     rcx, [rel thread_render]
        mov     edx, r14d
        mov     r8d, dword [rsp + LOCAL_BUFFER_FLAGS]
        mov     rax, [rcx]
        call    qword [rax + IAudioRenderClient_RELEASE_BUFFER * 8]
        test    eax, eax
        js      .worker_render_failed
        add     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_DEVICE_FRAMES], r14d
        jmp     .worker_wait

.worker_success:
        xor     r13d, r13d
        jmp     .worker_cleanup

.worker_com_init_failed:
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR], eax
        mov     r13d, ENGINE_AUDIO_WASAPI_COM_INIT_FAILED
        jmp     .worker_cleanup
.worker_endpoint_failed:
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR], eax
        mov     r13d, ENGINE_AUDIO_WASAPI_ENDPOINT_FAILED
        jmp     .worker_cleanup
.worker_format_failed:
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR], ebx
        mov     r13d, ENGINE_AUDIO_WASAPI_FORMAT_UNSUPPORTED
        jmp     .worker_cleanup
.worker_client_failed:
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR], eax
        mov     r13d, ENGINE_AUDIO_WASAPI_CLIENT_FAILED
        jmp     .worker_cleanup
.worker_render_failed:
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR], eax
        mov     r13d, ENGINE_AUDIO_WASAPI_RENDER_FAILED

.worker_cleanup:
        cmp     dword [rel thread_started], 0
        je      .worker_no_stop
        mov     rcx, [rel thread_client]
        test    rcx, rcx
        jz      .worker_no_stop
        mov     rax, [rcx]
        call    qword [rax + IAudioClient_STOP * 8]
        test    eax, eax
        jns     .worker_stop_ok
        test    r13d, r13d
        jnz     .worker_stop_ok
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR], eax
        mov     r13d, ENGINE_AUDIO_WASAPI_CLIENT_FAILED
.worker_stop_ok:
        mov     rcx, [rel thread_client]
        mov     rax, [rcx]
        call    qword [rax + IAudioClient_RESET * 8]
        test    eax, eax
        jns     .worker_no_stop
        test    r13d, r13d
        jnz     .worker_no_stop
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR], eax
        mov     r13d, ENGINE_AUDIO_WASAPI_CLIENT_FAILED
.worker_no_stop:
        mov     rcx, [rel thread_render]
        test    rcx, rcx
        jz      .worker_no_render
        mov     rax, [rcx]
        call    qword [rax + IUNKNOWN_RELEASE * 8]
.worker_no_render:
        mov     rcx, [rel thread_client]
        test    rcx, rcx
        jz      .worker_no_client
        mov     rax, [rcx]
        call    qword [rax + IUNKNOWN_RELEASE * 8]
.worker_no_client:
        mov     rcx, [rel thread_device]
        test    rcx, rcx
        jz      .worker_no_device
        mov     rax, [rcx]
        call    qword [rax + IUNKNOWN_RELEASE * 8]
.worker_no_device:
        mov     rcx, [rel thread_enumerator]
        test    rcx, rcx
        jz      .worker_no_enum
        mov     rax, [rcx]
        call    qword [rax + IUNKNOWN_RELEASE * 8]
.worker_no_enum:
        mov     rcx, [rel thread_audio_event]
        test    rcx, rcx
        jz      .worker_no_audio_event
        call    CloseHandle
.worker_no_audio_event:
        mov     rcx, [rel thread_stop_event]
        test    rcx, rcx
        jz      .worker_no_stop_event
        call    CloseHandle
.worker_no_stop_event:
        cmp     dword [rel thread_com_initialized], 0
        je      .worker_no_com
        call    CoUninitialize
.worker_no_com:
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_STATUS], r13d
        mov     qword [rel thread_enumerator], 0
        mov     qword [rel thread_device], 0
        mov     qword [rel thread_client], 0
        mov     qword [rel thread_render], 0
        mov     qword [rel thread_stop_event], 0
        mov     qword [rel thread_audio_event], 0
        mov     qword [rel thread_closest_format], 0
        mov     qword [rel thread_buffer_data], 0
        mov     qword [rel thread_ring_ptr], 0
        mov     qword [rel thread_control_ptr], 0
        mov     qword [rel thread_runtime_ptr], 0
        mov     qword [rel thread_observer], 0
        mov     qword [rel thread_observer_context], 0
        mov     dword [rel thread_started], 0
        mov     dword [rel thread_com_initialized], 0
        mov     dword [rel thread_control_state], 0
        mov     dword [rel thread_control_sequence], 0
        mov     dword [rel thread_ring_consumed], 0
        mov     qword [rel thread_ring_marker], 0
        mov     dword [rel thread_ring_chunk_paused], 0
        mfence
        mov     dword [rel thread_active], 0
        mov     eax, r13d
        jmp     .worker_return

.worker_invalid_context:
        mov     r13d, ENGINE_AUDIO_WASAPI_INVALID_ARGUMENT
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_STATUS], r13d
        mov     eax, r13d
        jmp     .worker_return

.worker_busy:
        mov     r13d, ENGINE_AUDIO_WASAPI_BUSY
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_STATUS], r13d
        mov     dword [r12 + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR], 0
        mov     eax, r13d
        jmp     .worker_return

.worker_return_early:
        mov     eax, r13d
.worker_return:
        add     rsp, LOCAL_BYTES
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
