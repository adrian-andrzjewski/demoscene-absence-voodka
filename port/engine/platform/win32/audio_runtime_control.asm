; Engine-owned pause/resume commands for the Win32 audio consumer.

BITS 64
DEFAULT REL

%include "engine_audio_runtime_abi.inc"
%include "engine_audio_runtime_state_abi.inc"
%include "engine_audio_transport_abi.inc"

extern engine_audio_runtime_state
extern engine_audio_issue_state

global engine_audio_runtime_set_paused

section .text

; uint32_t engine_audio_runtime_set_paused(uint32_t paused)
engine_audio_runtime_set_paused:
        cmp     ecx, 1
        ja      .pause_invalid

        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        sub     rsp, 0x38                    ; Win64 home + arg5, aligned call

        mov     r13d, ecx
        lea     r12, [rel engine_audio_runtime_state]
        xor     eax, eax
        mov     edx, 1
        lock cmpxchg dword [r12 + RUNTIME_OPERATION_LOCK], edx
        jnz     .pause_busy

        cmp     dword [r12 + RUNTIME_INITIALIZED], 0
        je      .pause_not_initialized
        cmp     dword [r12 + RUNTIME_SHUTTING_DOWN], 0
        jne     .pause_busy_unlock
        cmp     dword [r12 + RUNTIME_LAST_STATE], r13d
        je      .pause_success

        lea     rcx, [r12 + RUNTIME_CONTROL]
        mov     edx, r13d
        lea     r8, [r12 + RUNTIME_LAST_STATE]
        lea     r9, [r12 + RUNTIME_LAST_SEQUENCE]
        mov     qword [rsp + 0x20], 0
        call    engine_audio_issue_state
        test    eax, eax
        jz      .pause_control_failed

.pause_success:
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        xor     eax, eax
        jmp     .pause_done

.pause_not_initialized:
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        mov     eax, ENGINE_AUDIO_RUNTIME_NOT_INITIALIZED
        jmp     .pause_done
.pause_control_failed:
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
        mov     eax, ENGINE_AUDIO_RUNTIME_CONTROL_FAILED
        jmp     .pause_done
.pause_busy_unlock:
        mov     dword [r12 + RUNTIME_OPERATION_LOCK], 0
.pause_busy:
        mov     eax, ENGINE_AUDIO_RUNTIME_BUSY
.pause_done:
        add     rsp, 0x38
        pop     r13
        pop     r12
        pop     rbp
        ret

.pause_invalid:
        mov     eax, ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
