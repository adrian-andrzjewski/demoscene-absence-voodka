; voodka_product_entry.asm - exact product composition root.
;
; The shipped target enters through asm_voodka_process_entry with no CRT.
; Both entry paths bind DemoStart32 here and pass it through the generic host
; and mode layers as a fixed C ABI callback.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

%define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 -4
%define VOODKA_STARTUP_RESULT_RUN_V1 1
%define VOODKA_STARTUP_RESULT_ERROR_V1 -1

extern GetModuleHandleA
extern GetCommandLineA
extern GetProcAddress
extern LoadLibraryA
extern FreeLibrary
extern ExitProcess
extern asm_parse_command_line
extern asm_voodka_host_main
extern DemoStart32
extern vk_voodka_startup_configure_v1

global asm_voodka_winmain
global asm_voodka_process_entry

section .bss
align 8
asm_instance_storage:       resq 1

section .rdata
user32_dll_name:            db 'user32.dll', 0
dpi_v2_proc_name:           db 'SetProcessDpiAwarenessContext', 0
shcore_dll_name:            db 'shcore.dll', 0
dpi_legacy_proc_name:       db 'SetProcessDpiAwareness', 0
dpi_system_proc_name:       db 'SetProcessDPIAware', 0

section .text

; Resolve the DPI API at runtime. USER32 is already an import of the
; production image, but the DPI-V2 symbol itself is not present on earlier
; Windows 10 releases. Fall back to the Windows 8.1+ shcore API, then to the
; older user32 system-DPI API. Every path avoids a loader-time dependency and
; keeps the strongest DPI policy supported by the host.
asm_apply_dpi_awareness:
        push    rbp
        mov     rbp, rsp
        push    r12
        sub     rsp, 0x28                    ; RSP%16 == 0 at every CALL

        lea     rcx, [rel user32_dll_name]
        call    GetModuleHandleA
        mov     r12, rax                     ; retain USER32 for legacy fallback
        test    rax, rax
        jz      .legacy_shcore

        mov     rcx, rax
        lea     rdx, [rel dpi_v2_proc_name]
        call    GetProcAddress
        test    rax, rax
        jz      .legacy_shcore

        mov     rcx, DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        call    rax
        jmp     .done

.legacy_shcore:
        lea     rcx, [rel shcore_dll_name]
        call    LoadLibraryA
        test    rax, rax
        jz      .system_user32
        mov     [rbp - 0x10], rax

        mov     rcx, rax
        lea     rdx, [rel dpi_legacy_proc_name]
        call    GetProcAddress
        test    rax, rax
        jz      .free_shcore

        mov     ecx, 2                       ; PROCESS_PER_MONITOR_DPI_AWARE
        call    rax

.free_shcore:
        mov     rcx, [rbp - 0x10]
        call    FreeLibrary
        jmp     .done

.system_user32:
        test    r12, r12
        jnz     .system_proc
        lea     rcx, [rel user32_dll_name]
        call    GetModuleHandleA
        mov     r12, rax
        test    rax, rax
        jz      .done

.system_proc:
        mov     rcx, r12
        lea     rdx, [rel dpi_system_proc_name]
        call    GetProcAddress
        test    rax, rax
        jz      .done
        xor     ecx, ecx
        call    rax

.done:
        add     rsp, 0x28
        pop     r12
        pop     rbp
        ret

; int asm_voodka_winmain(HINSTANCE, HINSTANCE, LPSTR, int)
;
; The CRT-supplied command-line pointer is deliberately not trusted as the
; production source. GetCommandLineA gives the host the process command line
; directly, while GetModuleHandleA supplies the process instance handle.
asm_voodka_winmain:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x28                    ; RSP%16 == 0 at every CALL

        mov     r12, rcx                     ; CRT hInstance fallback

        xor     ecx, ecx                    ; GetModuleHandleA(NULL)
        call    GetModuleHandleA
        test    rax, rax
        cmovz   rax, r12
        mov     r13, rax

        call    GetCommandLineA
        mov     r14, rax
        mov     [rel asm_instance_storage], r13
        mov     rcx, r14
        call    asm_parse_command_line

        call    asm_apply_dpi_awareness

        mov     rcx, r13                     ; process instance
        xor     edx, edx                     ; classic shipped target
        call    vk_voodka_startup_configure_v1
        cmp     eax, VOODKA_STARTUP_RESULT_RUN_V1
        jne     .startup_not_running

        mov     rcx, r13                     ; HINSTANCE
        mov     rdx, r14                     ; raw command line
        xor     r8d, r8d                     ; nCmdShow is not used by host
        lea     r9, [rel DemoStart32]         ; product root binds the Demo
        call    asm_voodka_host_main
        jmp     .startup_return
.startup_not_running:
        cmp     eax, VOODKA_STARTUP_RESULT_ERROR_V1
        jne     .startup_cancelled
        mov     eax, 1
        jmp     .startup_return
.startup_cancelled:
        xor     eax, eax
.startup_return:

        add     rsp, 0x28
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

; Process entry used by the shipped /SUBSYSTEM:WINDOWS, /NODEFAULTLIB image.
; The OS does not provide WinMain arguments here, so acquire the two values
; required by the existing assembly host directly from Win32 and terminate
; through ExitProcess with the host result.  No return address is assumed.
asm_voodka_process_entry:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        and     rsp, -16
        sub     rsp, 0x20                    ; Win64 shadow space

        xor     ecx, ecx
        call    GetModuleHandleA
        mov     r12, rax

        call    GetCommandLineA
        mov     r13, rax
        mov     rcx, r13
        call    asm_parse_command_line

        call    asm_apply_dpi_awareness

        mov     rcx, r12                     ; process instance
        xor     edx, edx                     ; classic shipped target
        call    vk_voodka_startup_configure_v1
        cmp     eax, VOODKA_STARTUP_RESULT_RUN_V1
        jne     .process_startup_not_running

        mov     rcx, r12
        mov     rdx, r13
        xor     r8d, r8d                     ; nCmdShow is not used by host
        lea     r9, [rel DemoStart32]         ; product root binds the Demo
        call    asm_voodka_host_main
        jmp     .process_exit
.process_startup_not_running:
        cmp     eax, VOODKA_STARTUP_RESULT_ERROR_V1
        jne     .process_cancelled
        mov     eax, 1
        jmp     .process_exit
.process_cancelled:
        xor     eax, eax
.process_exit:

        mov     ecx, eax
        call    ExitProcess
        int3                                    ; ExitProcess is noreturn

section .note.GNU-stack noalloc noexec nowrite progbits
