; demo_crash_report.asm - exact VOODKA crash formatting and filter adapter.
;
; The Engine installs and dispatches the generic Windows filter. This callback
; owns the legacy three-line report and EXCEPTION_CONTINUE_SEARCH disposition.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

extern vk_engine_win32_crash_filter_install_v1
extern vk_log_printf

; EXCEPTION_POINTERS: ExceptionRecord at +0, ContextRecord at +8.
%define ER_EXCEPTION_CODE         0
%define ER_EXCEPTION_ADDRESS      16

; AMD64 CONTEXT register offsets from WinNT.h.
%define CX_RAX                     120
%define CX_RCX                     128
%define CX_RDX                     136
%define CX_RBX                     144
%define CX_RSP                     152
%define CX_RBP                     160
%define CX_RSI                     168
%define CX_RDI                     176
%define CX_RIP                     248

global vk_demo_install_crash_filter_v1

section .data
crash_line_code: db "[CRASH] code=0x%08x at %p", 10, 0
crash_line_low:  db "[CRASH] rax=%p rbx=%p rcx=%p rdx=%p", 10, 0
crash_line_high: db "[CRASH] rsi=%p rdi=%p rbp=%p rsp=%p rip=%p", 10, 0

section .text

; int32_t vk_demo_install_crash_filter_v1(void)
vk_demo_install_crash_filter_v1:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        lea     rcx, [rel demo_crash_report_callback]
        xor     edx, edx
        call    vk_engine_win32_crash_filter_install_v1
        add     rsp, 0x20
        pop     rbp
        ret

; int32_t demo_crash_report_callback(void* exceptionPointers, void* context)
demo_crash_report_callback:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x38                    ; shadow space, two arguments, aligned
        mov     r12, rcx
        test    r12, r12
        jz      .return_search
        mov     r13, [r12 + 0]               ; EXCEPTION_RECORD*
        mov     r14, [r12 + 8]               ; CONTEXT*
        test    r13, r13
        jz      .return_search
        test    r14, r14
        jz      .return_search

        lea     rcx, [rel crash_line_code]
        mov     edx, [r13 + ER_EXCEPTION_CODE]
        mov     r8,  [r13 + ER_EXCEPTION_ADDRESS]
        call    vk_log_printf

        lea     rcx, [rel crash_line_low]
        mov     rdx, [r14 + CX_RAX]
        mov     r8,  [r14 + CX_RBX]
        mov     r9,  [r14 + CX_RCX]
        mov     rax, [r14 + CX_RDX]
        mov     [rsp + 0x20], rax
        call    vk_log_printf

        lea     rcx, [rel crash_line_high]
        mov     rdx, [r14 + CX_RSI]
        mov     r8,  [r14 + CX_RDI]
        mov     r9,  [r14 + CX_RBP]
        mov     rax, [r14 + CX_RSP]
        mov     [rsp + 0x20], rax
        mov     rax, [r14 + CX_RIP]
        mov     [rsp + 0x28], rax
        call    vk_log_printf
.return_search:
        xor     eax, eax                    ; EXCEPTION_CONTINUE_SEARCH
        add     rsp, 0x38
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
