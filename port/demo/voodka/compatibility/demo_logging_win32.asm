; demo_logging_win32.asm - VOODKA filename and compatibility log adapters.
;
; Engine owns the synchronized file sink. This Demo adapter selects the
; executable-sidecar name and preserves the legacy session line and vk_* API.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

extern vk_engine_win32_log_open_executable_sidecar_v1
extern vk_engine_win32_log_flush_v1
extern vk_engine_win32_log_close_v1
extern vk_log_printf

global vk_log_init
global vk_log_flush
global vk_log_shutdown

section .data
log_filename:       dw 'v','o','o','d','k','a','.','l','o','g',0
log_session_message: db "---- VOODKA x64 port session ----", 10, 0

section .text

; void vk::logInit(void)
vk_log_init:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        lea     rcx, [rel log_filename]
        call    vk_engine_win32_log_open_executable_sidecar_v1
        lea     rcx, [rel log_session_message]
        call    vk_log_printf
        add     rsp, 0x20
        pop     rbp
        ret

; void vk::logFlush(void)
vk_log_flush:
        jmp     vk_engine_win32_log_flush_v1

; void vk::logShutdown(void)
vk_log_shutdown:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        call    vk_engine_win32_log_flush_v1
        call    vk_engine_win32_log_close_v1
        add     rsp, 0x20
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
