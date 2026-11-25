; engine_crash_filter_win32.asm - generic Engine exception-filter adapter.
;
; Engine owns process-level filter installation and forwarding. Products own
; their callback's report format and EXCEPTION_CONTINUE_* policy.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

extern SetUnhandledExceptionFilter
extern engine_win32_log_crash_flush_internal
extern engine_win32_log_crash_reporting_internal

global vk_engine_win32_crash_filter_install_v1

section .bss
align 8
engine_crash_callback: resq 1
engine_crash_context:  resq 1

section .text

; int32_t install(callback, context)
vk_engine_win32_crash_filter_install_v1:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        test    rcx, rcx
        jz      .install_fail
        mov     [rel engine_crash_callback], rcx
        mov     [rel engine_crash_context], rdx
        lea     rcx, [rel engine_unhandled_exception_filter]
        call    SetUnhandledExceptionFilter
        mov     eax, 1
        jmp     .install_return
.install_fail:
        xor     eax, eax
.install_return:
        add     rsp, 0x20
        pop     rbp
        ret

; LONG WINAPI engine_unhandled_exception_filter(EXCEPTION_POINTERS*)
engine_unhandled_exception_filter:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x28                    ; shadow space; aligned before calls
        mov     r12, rcx
        mov     r13, [rel engine_crash_callback]
        xor     r14d, r14d                  ; EXCEPTION_CONTINUE_SEARCH fallback
        test    r13, r13
        jz      .flush_log
        mov     dword [rel engine_win32_log_crash_reporting_internal], 1
        mov     rcx, r12
        mov     rdx, [rel engine_crash_context]
        call    r13
        mov     r14d, eax
.flush_log:
        call    engine_win32_log_crash_flush_internal
        mov     dword [rel engine_win32_log_crash_reporting_internal], 0
        mov     eax, r14d
        add     rsp, 0x28
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
