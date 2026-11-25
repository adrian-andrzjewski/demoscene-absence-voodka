; timeline_trace_win32.asm - Demo.Timeline exact Win32 trace adapter.
;
; Formatting, the output path, audio snapshot choice, and write boundaries are
; Demo policy. Engine.Platform.Win32 owns the opaque file handle and Win32 I/O.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

extern asm_log_vformat
extern vk_log_printf
extern vk_audio_elapsed_us
extern vk_engine_win32_file_open_create_always_ansi_v1
extern vk_engine_win32_file_write_all_v1
extern vk_engine_win32_file_flush_v1
extern vk_engine_win32_file_close_v1

global vk_timeline_init
global vk_timeline_frame
global vk_timeline_close

section .data
timeline_header: db "# frame qpc_us modpos audio_elapsed_us", 10, 0
timeline_write_message: db "[timeline] writing '%s'", 10, 0
timeline_open_message: db "[timeline] cannot open '%s'", 10, 0
timeline_frame_format: db "%llu %llu %u %llu", 10, 0

section .bss
align 8
timeline_file_handle: resq 1

section .text

; void vk::timelineInit(const char* path)
vk_timeline_init:
        push    rbp
        mov     rbp, rsp
        push    r12
        sub     rsp, 0x28                    ; RSP%16 == 0 at every CALL
        mov     r12, rcx
        test    r12, r12
        jz      .timeline_init_done
        cmp     byte [r12], 0
        je      .timeline_init_done

        mov     rcx, r12
        lea     rdx, [rel timeline_file_handle]
        call    vk_engine_win32_file_open_create_always_ansi_v1
        test    eax, eax
        jnz     .timeline_open
        lea     rcx, [rel timeline_open_message]
        mov     rdx, r12
        call    vk_log_printf
        jmp     .timeline_init_done

.timeline_open:
        lea     rcx, [rel timeline_file_handle]
        lea     rdx, [rel timeline_header]
        mov     r8d, 39                     ; byte length, excluding NUL
        call    vk_engine_win32_file_write_all_v1
        mov     rcx, [rel timeline_file_handle]
        call    vk_engine_win32_file_flush_v1
        lea     rcx, [rel timeline_write_message]
        mov     rdx, r12
        call    vk_log_printf
.timeline_init_done:
        add     rsp, 0x28
        pop     r12
        pop     rbp
        ret

; void vk::timelineFrame(uint64_t frame, uint64_t qpcUs, uint32_t modpos)
vk_timeline_frame:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0xC0                    ; RSP%16 == 0 at every CALL
        mov     r12, rcx                     ; frame
        mov     r13, rdx                     ; qpcUs
        mov     r14d, r8d                    ; ModPos

        call    vk_audio_elapsed_us
        mov     r15, rax
        mov     [rsp + 0x20], r12
        mov     [rsp + 0x28], r13
        mov     [rsp + 0x30], r14
        mov     [rsp + 0x38], r15
        lea     rcx, [rsp + 0x40]
        mov     edx, 128
        lea     r8, [rel timeline_frame_format]
        lea     r9, [rsp + 0x20]              ; MS x64 va_list slots
        call    asm_log_vformat
        test    eax, eax
        js      .timeline_frame_done
        mov     r8d, eax
        lea     rcx, [rel timeline_file_handle]
        lea     rdx, [rsp + 0x40]
        call    vk_engine_win32_file_write_all_v1
.timeline_frame_done:
        add     rsp, 0xC0
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

; void vk::timelineClose(void)
vk_timeline_close:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        mov     rcx, [rel timeline_file_handle]
        call    vk_engine_win32_file_flush_v1
        lea     rcx, [rel timeline_file_handle]
        call    vk_engine_win32_file_close_v1
        add     rsp, 0x20
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
