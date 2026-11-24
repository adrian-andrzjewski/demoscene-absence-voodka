;
; Public controller/query ABI for the dedicated assembly player. The runtime
; block is initialized and cleared by audio_lifecycle.asm; these steady-state
; query and control paths require no C++ implementation body.

BITS 64
DEFAULT REL

%include "engine_audio_wasapi_abi.inc"

%define RUNTIME_STORAGE             0
%define RUNTIME_CONTROL           288
%define RUNTIME_RING              224
%define RUNTIME_WORKER_STATE      376
%define RUNTIME_INITIALIZED       564
%define RUNTIME_SHUTTING_DOWN     568
%define RUNTIME_PLAYING           572
%define RUNTIME_LAST_STATE        576
%define RUNTIME_LAST_SEQUENCE     580
%define RUNTIME_SEEK_BASE         584
%define RUNTIME_SEEK_TIME_BASE    592

%define STORAGE_ORDER_COUNT         24

%define STATE_STATUS                8
%define STATE_DEVICE_FRAMES        20
%define STATE_PUBLISHED_MODPOS     24
%define STATE_PUBLISHED_FRAME      28
%define STATE_SNAPSHOT_UPDATES     32

extern Sleep
extern asm_audio_runtime_state
extern asm_audio_issue_state
extern vk_audio_is_paused
extern vk_timer_get_qpc_us
extern vk_platform_update_input
extern vk_platform_quit_requested
extern vk_app_shutdown_and_exit
extern vk_log_printf

global vk_audio_backend_modpos
global vk_audio_backend_mod_length
global vk_audio_backend_elapsed_seconds
global vk_audio_backend_pump
global vk_audio_backend_self_check

section .data
audio_self_check_format:
        db "[audio-asm] self-check: %.2fs device_frames=%u "
        db "underruns=%u markers=%u worker_exit=%u", 10, 0
audio_sample_rate:
        dq 44100.0

section .text

; uint32_t vk::audioAsmModPos(void)
vk_audio_backend_modpos:
        lea     rax, [rel asm_audio_runtime_state]
        cmp     dword [rax + RUNTIME_INITIALIZED], 0
        je      .modpos_zero
        mfence
        mov     eax, dword [rax + RUNTIME_WORKER_STATE + STATE_PUBLISHED_MODPOS]
        ret
.modpos_zero:
        xor     eax, eax
        ret

; uint32_t vk::audioAsmModLength(void)
vk_audio_backend_mod_length:
        lea     rax, [rel asm_audio_runtime_state]
        cmp     dword [rax + RUNTIME_INITIALIZED], 0
        je      .modlength_zero
        mov     eax, dword [rax + RUNTIME_STORAGE + STORAGE_ORDER_COUNT]
        ret
.modlength_zero:
        xor     eax, eax
        ret

; double vk::audioAsmElapsedSec(void)
vk_audio_backend_elapsed_seconds:
        lea     r10, [rel asm_audio_runtime_state]
        cmp     dword [r10 + RUNTIME_INITIALIZED], 0
        je      .elapsed_zero
        mfence
        mov     eax, dword [r10 + RUNTIME_WORKER_STATE + STATE_PUBLISHED_FRAME]
        sub     eax, dword [r10 + RUNTIME_SEEK_BASE]
        jnc     .elapsed_delta_ready
        xor     eax, eax
.elapsed_delta_ready:
        movsxd  rax, eax
        cvtsi2sd xmm0, rax
        divsd   xmm0, [rel audio_sample_rate]
        movsd   xmm1, [r10 + RUNTIME_SEEK_TIME_BASE]
        addsd   xmm0, xmm1
        ret
.elapsed_zero:
        pxor    xmm0, xmm0
        ret

; void vk::audioAsmPump(void)
vk_audio_backend_pump:
        push    rbp
        mov     rbp, rsp
        push    r12
        sub     rsp, 0x28                    ; RSP%16 == 0 at CALL

        lea     r12, [rel asm_audio_runtime_state]
        cmp     dword [r12 + RUNTIME_INITIALIZED], 0
        je      .pump_done
        cmp     dword [r12 + RUNTIME_SHUTTING_DOWN], 0
        jne     .pump_done

        cmp     dword [r12 + RUNTIME_PLAYING], 0
        je      .pump_paused
        call    vk_audio_is_paused
        test    al, al                         ; MSVC bool result is AL
        jnz     .pump_paused
        xor     edx, edx                    ; desired running state
        jmp     .pump_state_ready
.pump_paused:
        mov     edx, 1                      ; desired paused state
.pump_state_ready:
        cmp     edx, dword [r12 + RUNTIME_LAST_STATE]
        je      .pump_done

        mov     rcx, r12
        add     rcx, RUNTIME_CONTROL
        mov     r8, r12
        add     r8, RUNTIME_LAST_STATE
        mov     r9, r12
        add     r9, RUNTIME_LAST_SEQUENCE
        mov     qword [rsp + 0x20], 0
        call    asm_audio_issue_state

.pump_done:
        add     rsp, 0x28
        pop     r12
        pop     rbp
        ret

; int vk::audioAsmSelfCheck(int seconds)
vk_audio_backend_self_check:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x30                    ; RSP%16 == 0 at CALL

        lea     r14, [rel asm_audio_runtime_state]
        cmp     dword [r14 + RUNTIME_INITIALIZED], 0
        je      .selfcheck_not_initialized
        test    ecx, ecx
        jg      .selfcheck_seconds_ready
        mov     ecx, 20
.selfcheck_seconds_ready:
        movsxd  r13, ecx
        imul    r13, 1000000
        call    vk_timer_get_qpc_us
        add     r13, rax                    ; deadline in microseconds

.selfcheck_loop:
        call    vk_timer_get_qpc_us
        cmp     rax, r13
        jae     .selfcheck_report
        call    vk_platform_update_input
        call    vk_platform_quit_requested
        test    al, al                         ; MSVC bool result is AL
        jz      .selfcheck_no_quit
        call    vk_app_shutdown_and_exit
.selfcheck_no_quit:
        call    vk_audio_backend_pump
        mov     ecx, 10
        call    Sleep
        jmp     .selfcheck_loop

.selfcheck_report:
        lea     r15, [r14 + RUNTIME_WORKER_STATE]
        lea     r13, [r14 + RUNTIME_RING]
        call    vk_audio_backend_elapsed_seconds
        movq    rdx, xmm0                   ; duplicate vararg FP in GPR
        mov     r8d, dword [r15 + STATE_DEVICE_FRAMES]
        mov     r9d, dword [r13 + RING_UNDERRUN]
        mov     eax, dword [r15 + STATE_SNAPSHOT_UPDATES]
        mov     dword [rsp + 0x20], eax
        mov     eax, dword [r15 + STATE_STATUS]
        mov     dword [rsp + 0x28], eax
        lea     rcx, [rel audio_self_check_format]
        call    vk_log_printf

        cmp     dword [r13 + RING_UNDERRUN], 0
        jne     .selfcheck_failed
        cmp     dword [r15 + STATE_STATUS], ENGINE_AUDIO_WASAPI_OK
        je      .selfcheck_success
        cmp     dword [r15 + STATE_STATUS], ENGINE_AUDIO_WASAPI_RUNNING
        jne     .selfcheck_failed
.selfcheck_success:
        xor     eax, eax
        jmp     .selfcheck_done
.selfcheck_failed:
        mov     eax, 1
        jmp     .selfcheck_done
.selfcheck_not_initialized:
        mov     eax, 1
.selfcheck_done:
        add     rsp, 0x30
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
