; Engine-owned timeline selection and cross-thread audio seek orchestration.

BITS 64
DEFAULT REL

%include "engine_audio_runtime_abi.inc"
%include "engine_audio_runtime_state_abi.inc"
%include "engine_audio_seek_abi.inc"
%include "engine_audio_service_abi.inc"
%include "engine_audio_transport_abi.inc"

extern engine_audio_runtime_state
extern engine_audio_lower_bound_u32
extern engine_audio_seek_transaction

global engine_audio_runtime_seek_rows
global engine_audio_runtime_seek_ms
global engine_audio_runtime_seek_order

section .rdata align=8
audio_runtime_seek_sample_rate:
        dq 44100.0

section .text

; Internal seek after the public entry has acquired RUNTIME_OPERATION_LOCK.
; uint32_t audio_runtime_seek_tick(RuntimeState* state, uint32_t tick,
;                                  EngineAudioSeekResult* result)
audio_runtime_seek_tick:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x88                    ; aligned call + locals + args

        mov     r12, rcx
        mov     r14d, edx
        mov     r13, r8
        mov     dword [rsp + 0x20], 0        ; base consumed frames
        mov     dword [rsp + 0x24], 0        ; unused seek sequence output

        lea     r10, [rsp + 0x40]
        lea     rax, [r12 + RUNTIME_CONTROL]
        mov     [r10 + SEEK_CONTROL], rax
        lea     rax, [r12 + RUNTIME_RING]
        mov     [r10 + SEEK_RING], rax
        lea     rax, [r12 + RUNTIME_PRODUCER_FAILED]
        mov     [r10 + SEEK_PRODUCER_FAILED], rax
        mov     dword [r10 + SEEK_TARGET_TICK], r14d
        mov     dword [r10 + 28], 0
        lea     rax, [r12 + RUNTIME_LAST_STATE]
        mov     [r10 + SEEK_LAST_STATE], rax
        lea     rax, [r12 + RUNTIME_LAST_SEQUENCE]
        mov     [r10 + SEEK_LAST_SEQUENCE], rax
        lea     rax, [rsp + 0x20]
        mov     [r10 + SEEK_BASE_OUT], rax
        mov     qword [r10 + SEEK_SEQUENCE_OUT], 0

        mov     rcx, r10
        call    engine_audio_seek_transaction
        mov     r15d, eax
        test    r15d, r15d
        jz      .seek_not_committed

        mov     eax, dword [rsp + 0x20]
        mov     dword [r12 + RUNTIME_SEEK_BASE], eax
        mov     dword [r12 + RUNTIME_SEEK_SOURCE], r14d
        mov     rdx, [r12 + RUNTIME_STORAGE + STORAGE_TICK_STARTS]
        mov     eax, dword [rdx + r14 * 4]
        cvtsi2sd xmm0, rax
        divsd   xmm0, [rel audio_runtime_seek_sample_rate]
        movsd   qword [r12 + RUNTIME_SEEK_TIME_BASE], xmm0

        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_TRANSACTION_STATUS], r15d
        mov     rdx, [r12 + RUNTIME_STORAGE + STORAGE_MODPOS_BY_TICK]
        mov     eax, dword [rdx + r14 * 4]
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_REACHED_MODPOS], eax
        cmp     r15d, ENGINE_AUDIO_SEEK_COMMITTED_PAUSED
        je      .seek_committed_paused
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_STATUS], ENGINE_AUDIO_RUNTIME_OK
        xor     eax, eax
        jmp     .seek_done

.seek_committed_paused:
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_STATUS], ENGINE_AUDIO_RUNTIME_SEEK_COMMITTED_PAUSED
        mov     eax, ENGINE_AUDIO_RUNTIME_SEEK_COMMITTED_PAUSED
        jmp     .seek_done

.seek_not_committed:
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_TRANSACTION_STATUS], ENGINE_AUDIO_SEEK_NOT_COMMITTED
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_REACHED_MODPOS], 0
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_STATUS], ENGINE_AUDIO_RUNTIME_SEEK_FAILED
        mov     eax, ENGINE_AUDIO_RUNTIME_SEEK_FAILED
.seek_done:
        add     rsp, 0x88
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbx
        pop     rbp
        ret

; uint32_t engine_audio_runtime_seek_rows(uint32_t requestedModPos,
;                                         EngineAudioSeekResult* result)
engine_audio_runtime_seek_rows:
        test    rdx, rdx
        jz      .rows_invalid_no_result
        cmp     dword [rdx + ENGINE_AUDIO_SEEK_RESULT_STRUCT_SIZE], ENGINE_AUDIO_SEEK_RESULT_SIZE
        jne     .rows_invalid_no_result
        cmp     dword [rdx + ENGINE_AUDIO_SEEK_RESULT_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        jne     .rows_invalid_no_result

        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x28                    ; aligned call
        mov     r14d, ecx
        mov     r13, rdx
        lea     r12, [rel engine_audio_runtime_state]
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_STATUS], ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_TRANSACTION_STATUS], ENGINE_AUDIO_SEEK_NOT_COMMITTED
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_REACHED_MODPOS], 0

        xor     eax, eax
        mov     edx, 1
        lock cmpxchg dword [r12 + RUNTIME_OPERATION_LOCK], edx
        jnz     .rows_busy
        cmp     dword [r12 + RUNTIME_INITIALIZED], 0
        je      .rows_not_initialized

        mov     rcx, [r12 + RUNTIME_STORAGE + STORAGE_MODPOS_BY_TICK]
        mov     edx, dword [r12 + RUNTIME_STORAGE + STORAGE_STATE_FRAMES]
        mov     r8d, r14d
        call    engine_audio_lower_bound_u32
        mov     edx, eax
        mov     rcx, r12
        mov     r8, r13
        call    audio_runtime_seek_tick
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        jmp     .rows_done

.rows_not_initialized:
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        mov     eax, ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED
        jmp     .rows_store_status
.rows_busy:
        mov     eax, ENGINE_AUDIO_RUNTIME_BUSY
.rows_store_status:
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_STATUS], eax
.rows_done:
        add     rsp, 0x28
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret
.rows_invalid_no_result:
        mov     eax, ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        ret

; uint32_t engine_audio_runtime_seek_ms(int32_t milliseconds,
;                                       EngineAudioSeekResult* result)
engine_audio_runtime_seek_ms:
        test    rdx, rdx
        jz      .ms_invalid_no_result
        cmp     dword [rdx + ENGINE_AUDIO_SEEK_RESULT_STRUCT_SIZE], ENGINE_AUDIO_SEEK_RESULT_SIZE
        jne     .ms_invalid_no_result
        cmp     dword [rdx + ENGINE_AUDIO_SEEK_RESULT_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        jne     .ms_invalid_no_result

        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x28                    ; aligned call
        mov     r14d, ecx
        mov     r13, rdx
        lea     r12, [rel engine_audio_runtime_state]
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_STATUS], ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_TRANSACTION_STATUS], ENGINE_AUDIO_SEEK_NOT_COMMITTED
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_REACHED_MODPOS], 0

        test    r14d, r14d
        js      .ms_invalid_value
        xor     eax, eax
        mov     edx, 1
        lock cmpxchg dword [r12 + RUNTIME_OPERATION_LOCK], edx
        jnz     .ms_busy
        cmp     dword [r12 + RUNTIME_INITIALIZED], 0
        je      .ms_not_initialized

        mov     rcx, [r12 + RUNTIME_STORAGE + STORAGE_TICK_TIMES_MS]
        mov     edx, dword [r12 + RUNTIME_STORAGE + STORAGE_STATE_FRAMES]
        mov     r8d, r14d
        call    engine_audio_lower_bound_u32
        mov     edx, eax
        mov     rcx, r12
        mov     r8, r13
        call    audio_runtime_seek_tick
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        jmp     .ms_done

.ms_invalid_value:
        mov     eax, ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        jmp     .ms_store_status
.ms_not_initialized:
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        mov     eax, ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED
        jmp     .ms_store_status
.ms_busy:
        mov     eax, ENGINE_AUDIO_RUNTIME_BUSY
.ms_store_status:
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_STATUS], eax
.ms_done:
        add     rsp, 0x28
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret
.ms_invalid_no_result:
        mov     eax, ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        ret

; uint32_t engine_audio_runtime_seek_order(int32_t order,
;                                          EngineAudioSeekResult* result)
engine_audio_runtime_seek_order:
        test    rdx, rdx
        jz      .order_invalid_no_result
        cmp     dword [rdx + ENGINE_AUDIO_SEEK_RESULT_STRUCT_SIZE], ENGINE_AUDIO_SEEK_RESULT_SIZE
        jne     .order_invalid_no_result
        cmp     dword [rdx + ENGINE_AUDIO_SEEK_RESULT_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        jne     .order_invalid_no_result

        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x28                    ; aligned call
        mov     r14d, ecx
        mov     r13, rdx
        lea     r12, [rel engine_audio_runtime_state]
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_STATUS], ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_TRANSACTION_STATUS], ENGINE_AUDIO_SEEK_NOT_COMMITTED
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_REACHED_MODPOS], 0

        test    r14d, r14d
        js      .order_invalid_value
        xor     eax, eax
        mov     edx, 1
        lock cmpxchg dword [r12 + RUNTIME_OPERATION_LOCK], edx
        jnz     .order_busy
        cmp     dword [r12 + RUNTIME_INITIALIZED], 0
        je      .order_not_initialized
        cmp     r14d, dword [r12 + RUNTIME_STORAGE + STORAGE_ORDER_COUNT]
        jae     .order_invalid_locked

        mov     rcx, [r12 + RUNTIME_STORAGE + STORAGE_MODPOS_BY_TICK]
        mov     edx, dword [r12 + RUNTIME_STORAGE + STORAGE_STATE_FRAMES]
        mov     r8d, r14d
        shl     r8d, 8
        call    engine_audio_lower_bound_u32
        mov     edx, eax
        mov     rcx, r12
        mov     r8, r13
        call    audio_runtime_seek_tick
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        jmp     .order_done

.order_invalid_value:
        mov     eax, ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        jmp     .order_store_status
.order_invalid_locked:
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        mov     eax, ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        jmp     .order_store_status
.order_not_initialized:
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        mov     eax, ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED
        jmp     .order_store_status
.order_busy:
        mov     eax, ENGINE_AUDIO_RUNTIME_BUSY
.order_store_status:
        mov     dword [r13 + ENGINE_AUDIO_SEEK_RESULT_STATUS], eax
.order_done:
        add     rsp, 0x28
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret
.order_invalid_no_result:
        mov     eax, ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
