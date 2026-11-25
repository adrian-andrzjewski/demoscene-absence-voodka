; engine_file_writer.asm - Engine.Platform.Win32 synchronous byte writer.
;
; The Engine exposes opaque handles and owns all Win32 file operations. Callers
; choose the path and write boundaries; the provider holds no process-global
; file state, so independent writers do not alias one another.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

%define GENERIC_WRITE               0x40000000
%define FILE_SHARE_READ             0x00000001
%define CREATE_ALWAYS               2
%define FILE_ATTRIBUTE_NORMAL       0x00000080
%define INVALID_HANDLE_VALUE        0xFFFFFFFFFFFFFFFF

extern CreateFileA
extern CreateFileW
extern WriteFile
extern FlushFileBuffers
extern CloseHandle

global vk_engine_win32_file_open_create_always_ansi_v1
global vk_engine_win32_file_open_create_always_wide_v1
global vk_engine_win32_file_write_all_v1
global vk_engine_win32_file_flush_v1
global vk_engine_win32_file_close_v1

section .text

; int32_t open(const char* path, void** outHandle)
vk_engine_win32_file_open_create_always_ansi_v1:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x40
        mov     [rsp + 0x38], rdx
        test    rdx, rdx
        jz      .open_fail
        mov     qword [rdx], 0
        test    rcx, rcx
        jz      .open_fail
        cmp     byte [rcx], 0
        je      .open_fail

        mov     edx, GENERIC_WRITE
        mov     r8d, FILE_SHARE_READ
        xor     r9d, r9d
        mov     qword [rsp + 0x20], CREATE_ALWAYS
        mov     qword [rsp + 0x28], FILE_ATTRIBUTE_NORMAL
        mov     qword [rsp + 0x30], 0
        call    CreateFileA
        cmp     rax, INVALID_HANDLE_VALUE
        je      .open_fail
        test    rax, rax
        jz      .open_fail
        mov     rdx, [rsp + 0x38]
        mov     [rdx], rax
        mov     eax, 1
        jmp     .open_return
.open_fail:
        xor     eax, eax
.open_return:
        add     rsp, 0x40
        pop     rbp
        ret

; int32_t open_create_always_wide(const uint16_t* path, void** outHandle)
vk_engine_win32_file_open_create_always_wide_v1:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x40
        mov     [rsp + 0x38], rdx
        test    rdx, rdx
        jz      .wide_open_fail
        mov     qword [rdx], 0
        test    rcx, rcx
        jz      .wide_open_fail
        cmp     word [rcx], 0
        je      .wide_open_fail

        mov     edx, GENERIC_WRITE
        mov     r8d, FILE_SHARE_READ
        xor     r9d, r9d
        mov     qword [rsp + 0x20], CREATE_ALWAYS
        mov     qword [rsp + 0x28], FILE_ATTRIBUTE_NORMAL
        mov     qword [rsp + 0x30], 0
        call    CreateFileW
        cmp     rax, INVALID_HANDLE_VALUE
        je      .wide_open_fail
        test    rax, rax
        jz      .wide_open_fail
        mov     rdx, [rsp + 0x38]
        mov     [rdx], rax
        mov     eax, 1
        jmp     .wide_open_return
.wide_open_fail:
        xor     eax, eax
.wide_open_return:
        add     rsp, 0x40
        pop     rbp
        ret

; int32_t write_all(void** handle, const void* bytes, uint32_t byteCount)
vk_engine_win32_file_write_all_v1:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x50
        mov     [rsp + 0x28], rcx             ; caller's handle slot
        mov     [rsp + 0x30], rdx
        mov     [rsp + 0x38], r8d
        test    rcx, rcx
        jz      .write_fail
        mov     rax, [rcx]
        mov     [rsp + 0x48], rax             ; opaque Win32 handle
        test    rax, rax
        jz      .write_fail
        cmp     rax, INVALID_HANDLE_VALUE
        je      .write_fail
        test    r8d, r8d
        jz      .write_success
        test    rdx, rdx
        jz      .write_fail

        mov     rcx, [rsp + 0x48]
        mov     rdx, [rsp + 0x30]
        mov     r8d, [rsp + 0x38]
        lea     r9, [rsp + 0x40]
        mov     qword [rsp + 0x20], 0
        call    WriteFile
        test    eax, eax
        jz      .write_os_fail
        mov     eax, [rsp + 0x40]
        cmp     eax, [rsp + 0x38]
        jne     .write_os_fail
.write_success:
        mov     eax, 1
        jmp     .write_return
.write_os_fail:
        mov     rcx, [rsp + 0x28]
        call    vk_engine_win32_file_close_v1
.write_fail:
        xor     eax, eax
.write_return:
        add     rsp, 0x50
        pop     rbp
        ret

; int32_t flush(void* handle)
vk_engine_win32_file_flush_v1:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        test    rcx, rcx
        jz      .flush_fail
        cmp     rcx, INVALID_HANDLE_VALUE
        je      .flush_fail
        call    FlushFileBuffers
        test    eax, eax
        setnz   al
        movzx   eax, al
        jmp     .flush_return
.flush_fail:
        xor     eax, eax
.flush_return:
        add     rsp, 0x20
        pop     rbp
        ret

; int32_t close(void** handle); the handle slot is cleared before CloseHandle.
vk_engine_win32_file_close_v1:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        test    rcx, rcx
        jz      .close_fail
        mov     rdx, [rcx]
        mov     qword [rcx], 0
        test    rdx, rdx
        jz      .close_success
        cmp     rdx, INVALID_HANDLE_VALUE
        je      .close_fail
        mov     rcx, rdx
        call    CloseHandle
        test    eax, eax
        setnz   al
        movzx   eax, al
        jmp     .close_return
.close_success:
        mov     eax, 1
        jmp     .close_return
.close_fail:
        xor     eax, eax
.close_return:
        add     rsp, 0x20
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
