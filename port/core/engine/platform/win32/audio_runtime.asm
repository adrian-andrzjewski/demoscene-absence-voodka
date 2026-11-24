; audio_runtime.asm - Engine-owned process-singleton audio lifecycle.
;
; Demo supplies immutable module bytes and a supported profile. This module
; owns runtime state, ring/worker startup, rollback, play/stop, and shutdown.

BITS 64
DEFAULT REL

%include "engine_audio_abi.inc"
%include "engine_audio_runtime_abi.inc"
%include "engine_audio_runtime_state_abi.inc"
%include "engine_audio_service_abi.inc"
%include "engine_audio_transport_abi.inc"
%include "engine_audio_wasapi_abi.inc"

extern engine_audio_runtime_state
extern engine_audio_storage_prepare
extern asm_audio_ring_init
extern asm_audio_ring_close
extern engine_audio_start_workers
extern engine_audio_stop_workers
extern engine_audio_producer_thread
extern engine_audio_wasapi_ring_worker
extern engine_audio_runtime_capture_info

global engine_audio_runtime_init
global engine_audio_runtime_shutdown
global engine_audio_runtime_play
global engine_audio_runtime_stop

section .text

; Close and clear the non-lock portion of the runtime after all workers have
; joined. The operation lock remains held by the caller until cleanup ends.
audio_runtime_clear_data:
        push    rbp
        mov     rbp, rsp
        push    rdi
        sub     rsp, 0x28                    ; RSP%16 == 0 at CALL

        lea     rax, [rel engine_audio_runtime_state]
        cmp     qword [rax + RUNTIME_RING + RING_SAMPLES], 0
        je      .clear_fields
        lea     rcx, [rax + RUNTIME_RING]
        call    asm_audio_ring_close
.clear_fields:
        lea     rdi, [rel engine_audio_runtime_state]
        xor     eax, eax
        mov     ecx, RUNTIME_DATA_BYTES / 8
        rep     stosq

        add     rsp, 0x28
        pop     rdi
        pop     rbp
        ret

; uint32_t engine_audio_runtime_init(module, config, optional result)
engine_audio_runtime_init:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0xB8                    ; aligned calls + worker record

        mov     r12, rcx                    ; borrowed module view
        mov     r13, rdx                    ; supported playback profile
        mov     r14, r8                     ; optional init result
        lea     r15, [rel engine_audio_runtime_state]
        mov     dword [rsp + 0x28], ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        mov     dword [rsp + 0x2C], ENGINE_AUDIO_RUNTIME_INIT_STAGE_ARGUMENT
        mov     dword [rsp + 0x30], 0

        test    r14, r14
        jz      .init_result_ready
        cmp     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STRUCT_SIZE], ENGINE_AUDIO_RUNTIME_INIT_RESULT_SIZE
        jne     .init_invalid_result
        cmp     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        jne     .init_invalid_result
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STATUS], ENGINE_AUDIO_RUNTIME_OK
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STAGE], ENGINE_AUDIO_RUNTIME_INIT_STAGE_NONE
        mov     qword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_DETAIL], 0
        mov     qword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PRODUCER_DONE], 0
        mov     qword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_RING_WRITE], 0
        mov     qword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PROVIDER_STATUS], 0

.init_result_ready:
        test    r12, r12
        jz      .init_report_failure
        test    r13, r13
        jz      .init_report_failure

        ; Serialize lifecycle mutations and reject a second active runtime.
        xor     eax, eax
        mov     edx, 1
        lock cmpxchg dword [r15 + RUNTIME_OPERATION_LOCK], edx
        jnz     .init_busy
        cmp     dword [r15 + RUNTIME_INITIALIZED], 0
        jne     .init_busy_unlock

        call    audio_runtime_clear_data

        mov     rcx, r12
        mov     rdx, r13
        lea     r8, [r15 + RUNTIME_STORAGE]
        call    engine_audio_storage_prepare
        test    eax, eax
        jnz     .init_storage_failed

        mov     rcx, r15
        add     rcx, RUNTIME_RING
        mov     rdx, [r15 + RUNTIME_STORAGE + STORAGE_RING_SAMPLES]
        mov     r8d, AUDIO_RING_CAPACITY
        mov     r9, [r15 + RUNTIME_STORAGE + STORAGE_RING_MARKERS]
        mov     qword [rsp + 0x20], AUDIO_MARKER_CAPACITY
        call    asm_audio_ring_init
        test    eax, eax
        jnz     .init_ring_failed

        ; Construct the producer argument view from Engine-owned tables.
        lea     rax, [r15 + RUNTIME_STORAGE]
        mov     rdx, [rax + STORAGE_MODULE]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_MODULE], rdx
        mov     edx, [rax + STORAGE_MODULE_SIZE]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_MODULE_SIZE], edx
        mov     edx, [rax + STORAGE_STATE_FRAMES]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_STATE_FRAMES], edx
        mov     edx, [rax + STORAGE_MAX_TICK_FRAMES]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_MAX_TICK_FRAMES], edx
        mov     edx, [rax + STORAGE_SCRATCH_FRAMES]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_SCRATCH_FRAMES], edx
        mov     rdx, [rax + STORAGE_TICK_STARTS]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_TICK_STARTS], rdx
        mov     rdx, [rax + STORAGE_MODPOS_BY_TICK]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_MODPOS_BY_TICK], rdx
        lea     rdx, [r15 + RUNTIME_RING]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_RING], rdx
        lea     rdx, [r15 + RUNTIME_CONTROL]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_CONTROL], rdx
        mov     rdx, [rax + STORAGE_PRODUCER_STATES]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_STATES], rdx
        mov     rdx, [rax + STORAGE_PRODUCER_PCM]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_PCM], rdx
        mov     rdx, [rax + STORAGE_PRODUCER_HISTORY]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_HISTORY], rdx
        lea     rdx, [r15 + RUNTIME_PRODUCER_STOP]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_STOP], rdx
        lea     rdx, [r15 + RUNTIME_PRODUCER_FAILED]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_FAILED], rdx
        lea     rdx, [r15 + RUNTIME_PRODUCER_DONE]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_DONE], rdx
        lea     rdx, [r15 + RUNTIME_PRODUCER_ERROR]
        mov     [r15 + RUNTIME_PRODUCER_ARGS + PROD_ERROR], rdx

        ; Configure the versioned Engine WASAPI worker view. Production does
        ; not supply a Toolset PCM observer.
        lea     rdx, [r15 + RUNTIME_RING]
        mov     [r15 + RUNTIME_WORKER_ARGS + ENGINE_AUDIO_WASAPI_ARGS_RING], rdx
        lea     rdx, [r15 + RUNTIME_CONTROL]
        mov     [r15 + RUNTIME_WORKER_ARGS + ENGINE_AUDIO_WASAPI_ARGS_CONTROL], rdx
        lea     rdx, [r15 + RUNTIME_WORKER_STATE]
        mov     [r15 + RUNTIME_WORKER_ARGS + ENGINE_AUDIO_WASAPI_ARGS_RUNTIME], rdx
        mov     dword [r15 + RUNTIME_WORKER_ARGS], ENGINE_AUDIO_WASAPI_ARGS_SIZE
        mov     dword [r15 + RUNTIME_WORKER_ARGS + ENGINE_AUDIO_WASAPI_ARGS_ABI_VERSION], ENGINE_AUDIO_WASAPI_ABI_VERSION
        mov     qword [r15 + RUNTIME_WORKER_ARGS + ENGINE_AUDIO_WASAPI_ARGS_OBSERVER], 0
        mov     qword [r15 + RUNTIME_WORKER_ARGS + ENGINE_AUDIO_WASAPI_ARGS_OBSERVER_CTX], 0
        mov     dword [r15 + RUNTIME_WORKER_STATE], ENGINE_AUDIO_WASAPI_STATE_SIZE
        mov     dword [r15 + RUNTIME_WORKER_STATE + ENGINE_AUDIO_WASAPI_STATE_ABI_VERSION], ENGINE_AUDIO_WASAPI_ABI_VERSION

        ; AudioWorkerLifecycleArgs is borrowed only for the synchronous start
        ; helper; all thread state it references lives in Engine-owned memory.
        lea     r10, [rsp + 0x60]
        lea     rax, [r15 + RUNTIME_PRODUCER_HANDLE]
        mov     [r10 + LIFECYCLE_PRODUCER_HANDLE], rax
        lea     rax, [rel engine_audio_producer_thread]
        mov     [r10 + LIFECYCLE_PRODUCER_ENTRY], rax
        lea     rax, [r15 + RUNTIME_PRODUCER_ARGS]
        mov     [r10 + LIFECYCLE_PRODUCER_ARGS], rax
        lea     rax, [r15 + RUNTIME_RING]
        mov     [r10 + LIFECYCLE_RING], rax
        lea     rax, [r15 + RUNTIME_PRODUCER_FAILED]
        mov     [r10 + LIFECYCLE_PRODUCER_FAILED], rax
        lea     rax, [r15 + RUNTIME_WORKER_HANDLE]
        mov     [r10 + LIFECYCLE_WORKER_HANDLE], rax
        lea     rax, [rel engine_audio_wasapi_ring_worker]
        mov     [r10 + LIFECYCLE_WORKER_ENTRY], rax
        lea     rax, [r15 + RUNTIME_WORKER_ARGS]
        mov     [r10 + LIFECYCLE_WORKER_ARGS], rax
        lea     rax, [r15 + RUNTIME_CONTROL]
        mov     [r10 + LIFECYCLE_CONTROL], rax
        lea     rax, [r15 + RUNTIME_PRODUCER_STOP]
        mov     [r10 + LIFECYCLE_PRODUCER_STOP], rax

        mov     rcx, r10
        call    engine_audio_start_workers
        mov     dword [r15 + RUNTIME_WORKER_RESULT], eax
        test    eax, eax
        jz      .init_success
        cmp     eax, 1
        je      .init_producer_failed
        cmp     eax, 2
        je      .init_output_start_failed

        mov     dword [rsp + 0x28], ENGINE_AUDIO_RUNTIME_OUTPUT_START_FAILED
        mov     dword [rsp + 0x2C], ENGINE_AUDIO_RUNTIME_INIT_STAGE_OUTPUT_EXIT
        mov     dword [rsp + 0x30], eax
        jmp     .init_rollback

.init_producer_failed:
        mov     dword [rsp + 0x28], ENGINE_AUDIO_RUNTIME_PRODUCER_START_FAILED
        mov     dword [rsp + 0x2C], ENGINE_AUDIO_RUNTIME_INIT_STAGE_PRODUCER
        mov     dword [rsp + 0x30], eax
        jmp     .init_rollback
.init_output_start_failed:
        mov     dword [rsp + 0x28], ENGINE_AUDIO_RUNTIME_OUTPUT_START_FAILED
        mov     dword [rsp + 0x2C], ENGINE_AUDIO_RUNTIME_INIT_STAGE_OUTPUT_START
        mov     dword [rsp + 0x30], eax
        jmp     .init_rollback

.init_storage_failed:
        mov     dword [rsp + 0x28], ENGINE_AUDIO_RUNTIME_STORAGE_FAILED
        mov     dword [rsp + 0x2C], ENGINE_AUDIO_RUNTIME_INIT_STAGE_STORAGE
        mov     dword [rsp + 0x30], eax
        jmp     .init_rollback
.init_ring_failed:
        mov     dword [rsp + 0x28], ENGINE_AUDIO_RUNTIME_RING_FAILED
        mov     dword [rsp + 0x2C], ENGINE_AUDIO_RUNTIME_INIT_STAGE_RING
        mov     dword [rsp + 0x30], eax

.init_rollback:
        mov     ebx, dword [rsp + 0x28]
        test    r14, r14
        jz      .init_rollback_workers
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STATUS], ebx
        mov     eax, dword [rsp + 0x2C]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STAGE], eax
        mov     eax, dword [rsp + 0x30]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_DETAIL], eax
        mov     eax, dword [r15 + RUNTIME_PRODUCER_FAILED]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PRODUCER_FAILED], eax
        mov     eax, dword [r15 + RUNTIME_PRODUCER_DONE]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PRODUCER_DONE], eax
        mov     eax, dword [r15 + RUNTIME_PRODUCER_ERROR]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PRODUCER_ERROR], eax
        mov     eax, dword [r15 + RUNTIME_RING + RING_WRITE]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_RING_WRITE], eax
        mov     eax, dword [r15 + RUNTIME_RING + RING_READ]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_RING_READ], eax
        mov     eax, dword [r15 + RUNTIME_WORKER_STATE + ENGINE_AUDIO_WASAPI_STATE_STATUS]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PROVIDER_STATUS], eax
        mov     eax, dword [r15 + RUNTIME_WORKER_STATE + ENGINE_AUDIO_WASAPI_STATE_NATIVE_ERROR]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PROVIDER_ERROR], eax

.init_rollback_workers:
        lea     r10, [rsp + 0x60]
        lea     rax, [r15 + RUNTIME_PRODUCER_HANDLE]
        mov     [r10 + LIFECYCLE_PRODUCER_HANDLE], rax
        mov     qword [r10 + LIFECYCLE_PRODUCER_ENTRY], 0
        mov     qword [r10 + LIFECYCLE_PRODUCER_ARGS], 0
        mov     qword [r10 + LIFECYCLE_RING], 0
        lea     rax, [r15 + RUNTIME_PRODUCER_FAILED]
        mov     [r10 + LIFECYCLE_PRODUCER_FAILED], rax
        lea     rax, [r15 + RUNTIME_WORKER_HANDLE]
        mov     [r10 + LIFECYCLE_WORKER_HANDLE], rax
        mov     qword [r10 + LIFECYCLE_WORKER_ENTRY], 0
        mov     qword [r10 + LIFECYCLE_WORKER_ARGS], 0
        lea     rax, [r15 + RUNTIME_CONTROL]
        mov     [r10 + LIFECYCLE_CONTROL], rax
        lea     rax, [r15 + RUNTIME_PRODUCER_STOP]
        mov     [r10 + LIFECYCLE_PRODUCER_STOP], rax
        mov     rcx, r10
        call    engine_audio_stop_workers
        call    audio_runtime_clear_data
        mov     dword [r15 + RUNTIME_OPERATION_LOCK], 0
        mov     eax, ebx
        jmp     .init_done

.init_success:
        mov     dword [r15 + RUNTIME_PLAYING], 1
        mov     dword [r15 + RUNTIME_INITIALIZED], 1
        test    r14, r14
        jz      .init_success_unlock
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STATUS], ENGINE_AUDIO_RUNTIME_OK
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STAGE], ENGINE_AUDIO_RUNTIME_INIT_STAGE_NONE
.init_success_unlock:
        mov     dword [r15 + RUNTIME_OPERATION_LOCK], 0
        xor     eax, eax
        jmp     .init_done

.init_busy_unlock:
        mov     dword [r15 + RUNTIME_OPERATION_LOCK], 0
.init_busy:
        mov     ebx, ENGINE_AUDIO_RUNTIME_BUSY
        mov     dword [rsp + 0x28], ebx
        mov     dword [rsp + 0x2C], ENGINE_AUDIO_RUNTIME_INIT_STAGE_BUSY
        mov     dword [rsp + 0x30], 0
        jmp     .init_report_failure
.init_report_failure:
        test    r14, r14
        jz      .init_report_return
        mov     eax, dword [rsp + 0x28]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STATUS], eax
        mov     eax, dword [rsp + 0x2C]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STAGE], eax
        mov     eax, dword [rsp + 0x30]
        mov     dword [r14 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_DETAIL], eax
.init_report_return:
        mov     eax, dword [rsp + 0x28]
        jmp     .init_done
.init_invalid_result:
        mov     eax, ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
.init_done:
        add     rsp, 0xB8
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbx
        pop     rbp
        ret

; Idempotently stop both workers and return the final snapshot after the
; consumer and producer have joined but before their ring/storage is cleared.
engine_audio_runtime_shutdown:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x88                    ; lifecycle record + aligned calls

        mov     r14, rcx                    ; optional final snapshot
        lea     r15, [rel engine_audio_runtime_state]
        test    r14, r14
        jz      .shutdown_info_ready
        cmp     dword [r14 + ENGINE_AUDIO_RUNTIME_INFO_STRUCT_SIZE], ENGINE_AUDIO_RUNTIME_INFO_SIZE
        jne     .shutdown_invalid_info
        cmp     dword [r14 + ENGINE_AUDIO_RUNTIME_INFO_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        jne     .shutdown_invalid_info

.shutdown_info_ready:
        xor     eax, eax
        mov     edx, 1
        lock cmpxchg dword [r15 + RUNTIME_OPERATION_LOCK], edx
        jnz     .shutdown_busy
        cmp     dword [r15 + RUNTIME_INITIALIZED], 0
        je      .shutdown_empty

        mov     dword [r15 + RUNTIME_SHUTTING_DOWN], 1
        mov     dword [r15 + RUNTIME_PLAYING], 0

        lea     r10, [rsp + 0x30]
        lea     rax, [r15 + RUNTIME_PRODUCER_HANDLE]
        mov     [r10 + LIFECYCLE_PRODUCER_HANDLE], rax
        mov     qword [r10 + LIFECYCLE_PRODUCER_ENTRY], 0
        mov     qword [r10 + LIFECYCLE_PRODUCER_ARGS], 0
        mov     qword [r10 + LIFECYCLE_RING], 0
        lea     rax, [r15 + RUNTIME_PRODUCER_FAILED]
        mov     [r10 + LIFECYCLE_PRODUCER_FAILED], rax
        lea     rax, [r15 + RUNTIME_WORKER_HANDLE]
        mov     [r10 + LIFECYCLE_WORKER_HANDLE], rax
        mov     qword [r10 + LIFECYCLE_WORKER_ENTRY], 0
        mov     qword [r10 + LIFECYCLE_WORKER_ARGS], 0
        lea     rax, [r15 + RUNTIME_CONTROL]
        mov     [r10 + LIFECYCLE_CONTROL], rax
        lea     rax, [r15 + RUNTIME_PRODUCER_STOP]
        mov     [r10 + LIFECYCLE_PRODUCER_STOP], rax
        mov     rcx, r10
        call    engine_audio_stop_workers
        mov     ebx, eax

        test    r14, r14
        jz      .shutdown_clear
        mov     rcx, r14
        mov     rdx, r15
        call    engine_audio_runtime_capture_info

.shutdown_clear:
        call    audio_runtime_clear_data
        mov     dword [r15 + RUNTIME_OPERATION_LOCK], 0
        test    ebx, ebx
        jnz     .shutdown_ok
        mov     eax, ENGINE_AUDIO_RUNTIME_CONTROL_FAILED
        jmp     .shutdown_done
.shutdown_ok:
        xor     eax, eax
        jmp     .shutdown_done

.shutdown_empty:
        test    r14, r14
        jz      .shutdown_empty_unlock
        mov     rcx, r14
        mov     rdx, r15
        call    engine_audio_runtime_capture_info
.shutdown_empty_unlock:
        mov     dword [r15 + RUNTIME_OPERATION_LOCK], 0
        xor     eax, eax
        jmp     .shutdown_done
.shutdown_busy:
        mov     eax, ENGINE_AUDIO_RUNTIME_BUSY
        jmp     .shutdown_done
.shutdown_invalid_info:
        mov     eax, ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
.shutdown_done:
        add     rsp, 0x88
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbx
        pop     rbp
        ret

; Play/stop are Demo-independent policy flags. The Demo pump translates the
; current application pause state into engine_audio_runtime_set_paused.
engine_audio_runtime_play:
        mov     edx, 1
        jmp     audio_runtime_set_playing

engine_audio_runtime_stop:
        xor     edx, edx

audio_runtime_set_playing:
        lea     r10, [rel engine_audio_runtime_state]
        xor     eax, eax
        mov     r11d, 1
        lock cmpxchg dword [r10 + RUNTIME_OPERATION_LOCK], r11d
        jnz     .playing_busy
        cmp     dword [r10 + RUNTIME_INITIALIZED], 0
        je      .playing_not_initialized
        mov     dword [r10 + RUNTIME_PLAYING], edx
        mov     dword [r10 + RUNTIME_OPERATION_LOCK], 0
        xor     eax, eax
        ret
.playing_not_initialized:
        mov     dword [r10 + RUNTIME_OPERATION_LOCK], 0
        mov     eax, ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED
        ret
.playing_busy:
        mov     eax, ENGINE_AUDIO_RUNTIME_BUSY
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
