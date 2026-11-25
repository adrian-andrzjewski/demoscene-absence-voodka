; demo_pause_policy.asm - Demo pause diagnostics and audio handoff.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

extern vk_engine_win32_pause_state_v1
extern vk_engine_win32_pause_toggle_v1
extern vk_audio_get_modpos_impl
extern vk_audio_elapsed_seconds_impl
extern vk_audio_pump_impl
extern vk_log_printf

global vk_audio_is_paused
global vk_pause_toggle_impl

section .rdata
pause_paused_format:  db "[pause] PAUSED  ModPos=0x%x elapsed=%.2fs toggle=%ld", 10, 0
pause_resumed_format: db "[pause] RESUMED ModPos=0x%x elapsed=%.2fs toggle=%ld", 10, 0

section .text

; bool vk::isPaused(void) - Engine owns the atomic state.
vk_audio_is_paused:
        jmp     vk_engine_win32_pause_state_v1

; void vk::pauseToggle(void) - Demo owns the diagnostic/audio response.
vk_pause_toggle_impl:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x30                    ; aligned before each CALL

        lea     rcx, [rsp + 0x20]
        call    vk_engine_win32_pause_toggle_v1
        mov     r12d, eax                    ; new pause state
        mov     r13d, [rsp + 0x20]           ; transition count
        call    vk_audio_get_modpos_impl
        mov     r14d, eax
        call    vk_audio_elapsed_seconds_impl
        movq    r15, xmm0                    ; duplicate FP vararg in GP slot
        test    r12d, r12d
        jz      .resumed

        lea     rcx, [rel pause_paused_format]
        jmp     .log_transition
.resumed:
        lea     rcx, [rel pause_resumed_format]
.log_transition:
        mov     edx, r14d
        mov     r8, r15
        mov     r9d, r13d
        call    vk_log_printf
        call    vk_audio_pump_impl

        add     rsp, 0x30
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
