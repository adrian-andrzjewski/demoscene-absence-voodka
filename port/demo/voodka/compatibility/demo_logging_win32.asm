; demo_logging_win32.asm - Demo-owned Win32 logging service adapters.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

extern asm_log_init
extern asm_log_flush
extern asm_log_shutdown
extern vk_log_printf

global vk_log_init
global vk_log_flush
global vk_log_shutdown

section .data
log_session_message: db "---- VOODKA x64 port session ----", 10, 0

section .text

; void vk::logInit(void)
vk_log_init:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        call    asm_log_init
        lea     rcx, [rel log_session_message]
        call    vk_log_printf
        add     rsp, 0x20
        pop     rbp
        ret

; void vk::logFlush(void)
vk_log_flush:
        jmp     asm_log_flush

; void vk::logShutdown(void)
vk_log_shutdown:
        jmp     asm_log_shutdown

section .note.GNU-stack noalloc noexec nowrite progbits
