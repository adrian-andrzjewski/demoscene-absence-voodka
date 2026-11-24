; Engine-owned versioned transport snapshot/query for the Win32 audio runtime.

BITS 64
DEFAULT REL

%include "engine_audio_runtime_abi.inc"
%include "engine_audio_runtime_state_abi.inc"
%include "engine_audio_service_abi.inc"
%include "engine_audio_transport_abi.inc"
%include "engine_audio_wasapi_abi.inc"

extern engine_audio_runtime_state

global engine_audio_runtime_query
global engine_audio_runtime_capture_info

section .rdata align=8
audio_runtime_sample_rate:
        dq 44100.0

section .text

; Internal, caller-held snapshot of state and transport counters. The caller
; serializes lifecycle mutation and calls this only while worker-owned storage
; remains alive (shutdown calls it after joining both workers).
; void engine_audio_runtime_capture_info(EngineAudioRuntimeInfo* info,
;                                        const RuntimeState* state)
engine_audio_runtime_capture_info:
        push    rdi
        mov     rdi, rcx
        xor     eax, eax
        mov     qword [rdi + ENGINE_AUDIO_RUNTIME_INFO_STRUCT_SIZE], rax
        mov     qword [rdi + ENGINE_AUDIO_RUNTIME_INFO_FLAGS], rax
        mov     qword [rdi + ENGINE_AUDIO_RUNTIME_INFO_MODPOS], rax
        mov     qword [rdi + 24], rax
        mov     qword [rdi + 32], rax
        mov     qword [rdi + ENGINE_AUDIO_RUNTIME_INFO_DEVICE_FRAMES], rax
        mov     qword [rdi + ENGINE_AUDIO_RUNTIME_INFO_MARKER_READ], rax
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_STRUCT_SIZE], ENGINE_AUDIO_RUNTIME_INFO_SIZE
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION

        mov     r10, rdx
        cmp     dword [r10 + RUNTIME_INITIALIZED], 0
        je      .capture_done

        mov     eax, ENGINE_AUDIO_RUNTIME_INITIALIZED
        cmp     dword [r10 + RUNTIME_PLAYING], 0
        je      .capture_paused
        or      eax, ENGINE_AUDIO_RUNTIME_PLAYING
.capture_paused:
        cmp     dword [r10 + RUNTIME_LAST_STATE], 0
        je      .capture_shutting_down
        or      eax, ENGINE_AUDIO_RUNTIME_PAUSED
.capture_shutting_down:
        cmp     dword [r10 + RUNTIME_SHUTTING_DOWN], 0
        je      .capture_flags_ready
        or      eax, ENGINE_AUDIO_RUNTIME_SHUTTING_DOWN
.capture_flags_ready:
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_FLAGS], eax

        mov     eax, dword [r10 + RUNTIME_STORAGE + STORAGE_ORDER_COUNT]
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_ORDER_COUNT], eax
        mov     eax, dword [r10 + RUNTIME_WORKER_STATE + ENGINE_AUDIO_WASAPI_STATE_MODPOS]
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_MODPOS], eax
        mov     eax, dword [r10 + RUNTIME_WORKER_STATE + ENGINE_AUDIO_WASAPI_STATE_STATUS]
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_PROVIDER_STATUS], eax
        mov     eax, dword [r10 + RUNTIME_WORKER_STATE + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR]
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_PROVIDER_ERROR], eax
        mov     eax, dword [r10 + RUNTIME_WORKER_STATE + ENGINE_AUDIO_WASAPI_STATE_SNAPSHOTS]
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_SNAPSHOT_UPDATES], eax

        mfence
        mov     eax, dword [r10 + RUNTIME_WORKER_STATE + ENGINE_AUDIO_WASAPI_STATE_PCM_FRAME]
        sub     eax, dword [r10 + RUNTIME_SEEK_BASE]
        jnc     .capture_elapsed_delta
        xor     eax, eax
.capture_elapsed_delta:
        cvtsi2sd xmm0, rax
        divsd   xmm0, [rel audio_runtime_sample_rate]
        addsd   xmm0, [r10 + RUNTIME_SEEK_TIME_BASE]
        movsd   qword [rdi + ENGINE_AUDIO_RUNTIME_INFO_ELAPSED_SECONDS], xmm0
        mov     eax, dword [r10 + RUNTIME_WORKER_STATE + ENGINE_AUDIO_WASAPI_STATE_DEVICE_FRAMES]
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_DEVICE_FRAMES], eax
        mov     eax, dword [r10 + RUNTIME_RING + RING_UNDERRUN]
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_UNDERRUN_EVENTS], eax
        mov     eax, dword [r10 + RUNTIME_RING + RING_MARKER_READ]
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_MARKER_READ], eax
        mov     eax, dword [r10 + RUNTIME_RING + RING_MARKER_WRITE]
        mov     dword [rdi + ENGINE_AUDIO_RUNTIME_INFO_MARKER_WRITE], eax

.capture_done:
        pop     rdi
        ret

; uint32_t engine_audio_runtime_query(EngineAudioRuntimeInfo* info)
engine_audio_runtime_query:
        test    rcx, rcx
        jz      .query_invalid
        cmp     dword [rcx + ENGINE_AUDIO_RUNTIME_INFO_STRUCT_SIZE], ENGINE_AUDIO_RUNTIME_INFO_SIZE
        jne     .query_invalid
        cmp     dword [rcx + ENGINE_AUDIO_RUNTIME_INFO_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        jne     .query_invalid

        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        sub     rsp, 0x20                    ; aligned call

        mov     r13, rcx
        lea     r12, [rel engine_audio_runtime_state]
        xor     eax, eax
        mov     edx, 1
        lock cmpxchg dword [r12 + RUNTIME_OPERATION_LOCK], edx
        jnz     .query_busy

        mov     rcx, r13
        mov     rdx, r12
        call    engine_audio_runtime_capture_info
        cmp     dword [r12 + RUNTIME_INITIALIZED], 0
        je      .query_not_initialized_unlock
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        xor     eax, eax
        jmp     .query_done

.query_not_initialized_unlock:
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        mov     eax, ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED
        jmp     .query_done
.query_busy:
        mov     eax, ENGINE_AUDIO_RUNTIME_BUSY
.query_done:
        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rbp
        ret

.query_invalid:
        mov     eax, ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
