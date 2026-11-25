; engine_log_sink_win32.asm - synchronized Engine executable-sidecar logger.
;
; Formatting and filename policy remain with the caller. This singleton owns
; only a UTF-16 sidecar path, one opaque Engine file-writer handle, and atomic
; message writes. SRWLOCK's zero initializer is valid for the process lifetime.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

%define LOG_PATH_WORDS 32768

extern GetModuleFileNameW
extern AcquireSRWLockExclusive
extern TryAcquireSRWLockExclusive
extern ReleaseSRWLockExclusive
extern vk_engine_win32_file_open_create_always_wide_v1
extern vk_engine_win32_file_write_all_v1
extern vk_engine_win32_file_flush_v1
extern vk_engine_win32_file_close_v1

global vk_engine_win32_log_open_executable_sidecar_v1
global vk_engine_win32_log_write_v1
global vk_engine_win32_log_flush_v1
global vk_engine_win32_log_close_v1
global engine_win32_log_crash_flush_internal
global engine_win32_log_crash_reporting_internal
global engine_win32_log_lock_active_internal

section .bss
align 8
engine_log_handle: resq 1
engine_log_lock:   resq 1
align 4
engine_win32_log_crash_reporting_internal: resd 1
engine_win32_log_lock_active_internal:     resd 1
align 8
engine_log_path:   resw LOG_PATH_WORDS

section .text

; int32_t open_executable_sidecar(const uint16_t* basename)
vk_engine_win32_log_open_executable_sidecar_v1:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    rdi
        push    rsi
        sub     rsp, 0x40                    ; aligned Win64 call area
        mov     r12, rcx
        test    r12, r12
        jz      .open_invalid

        ; Validate and measure a basename before acquiring the shared lock.
        xor     r13d, r13d
.basename_scan:
        movzx   eax, word [r12 + r13 * 2]
        test    eax, eax
        jz      .basename_done
        cmp     ax, 0x005C
        je      .open_invalid
        cmp     ax, 0x002F
        je      .open_invalid
        cmp     ax, 0x003A
        je      .open_invalid
        inc     r13d
        cmp     r13d, LOG_PATH_WORDS - 1
        jae     .open_invalid
        jmp     .basename_scan
.basename_done:
        test    r13d, r13d
        jz      .open_invalid
        cmp     r13d, 1
        jne     .check_parent_name
        cmp     word [r12], '.'
        je      .open_invalid
.check_parent_name:
        cmp     r13d, 2
        jne     .lock_open
        cmp     word [r12], '.'
        jne     .lock_open
        cmp     word [r12 + 2], '.'
        je      .open_invalid
.lock_open:
        lock    inc dword [rel engine_win32_log_lock_active_internal]
        lea     rcx, [rel engine_log_lock]
        call    AcquireSRWLockExclusive
        cmp     qword [rel engine_log_handle], 0
        jne     .already_open

        xor     ecx, ecx                    ; current executable module
        lea     rdx, [rel engine_log_path]
        mov     r8d, LOG_PATH_WORDS
        call    GetModuleFileNameW
        test    eax, eax
        jz      .unlock_open_fail
        cmp     eax, LOG_PATH_WORDS
        jae     .unlock_open_fail           ; truncated path is not usable

        ; Replace the executable leaf with the caller-supplied basename.
        lea     rsi, [rel engine_log_path]
        lea     rdi, [rsi + rax * 2]
.find_separator:
        cmp     rdi, rsi
        jbe     .path_start
        sub     rdi, 2
        cmp     word [rdi], 0x005C
        je      .separator_found
        cmp     word [rdi], 0x002F
        jne     .find_separator
.separator_found:
        add     rdi, 2
        jmp     .append_basename
.path_start:
        lea     rdi, [rsi]
.append_basename:
        lea     rax, [rdi + r13 * 2 + 2]
        lea     rdx, [rel engine_log_path + LOG_PATH_WORDS * 2]
        cmp     rax, rdx
        ja      .unlock_open_fail
        mov     rsi, r12
        mov     ecx, r13d
        cld
        rep     movsw
        mov     word [rdi], 0

        lea     rcx, [rel engine_log_path]
        lea     rdx, [rel engine_log_handle]
        call    vk_engine_win32_file_open_create_always_wide_v1
        mov     [rsp + 0x20], eax
        lea     rcx, [rel engine_log_lock]
        call    ReleaseSRWLockExclusive
        lock    dec dword [rel engine_win32_log_lock_active_internal]
        mov     eax, [rsp + 0x20]
        jmp     .open_return

.already_open:
        mov     dword [rsp + 0x20], 1        ; first successful name stays active
        lea     rcx, [rel engine_log_lock]
        call    ReleaseSRWLockExclusive
        lock    dec dword [rel engine_win32_log_lock_active_internal]
        mov     eax, [rsp + 0x20]
        jmp     .open_return
.unlock_open_fail:
        xor     eax, eax
        mov     [rsp + 0x20], eax
        lea     rcx, [rel engine_log_lock]
        call    ReleaseSRWLockExclusive
        lock    dec dword [rel engine_win32_log_lock_active_internal]
        mov     eax, [rsp + 0x20]
        jmp     .open_return
.open_invalid:
        xor     eax, eax
.open_return:
        add     rsp, 0x40
        pop     rsi
        pop     rdi
        pop     r13
        pop     r12
        pop     rbp
        ret

; int32_t write(bytes, byte_count); each call is one serialized message.
vk_engine_win32_log_write_v1:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        sub     rsp, 0x30
        mov     r12, rcx
        mov     r13d, edx
        test    r13d, r13d
        jz      .write_lock
        test    r12, r12
        jz      .write_fail
.write_lock:
        cmp     dword [rel engine_win32_log_crash_reporting_internal], 0
        jne     .write_crash_path
        lock    inc dword [rel engine_win32_log_lock_active_internal]
        lea     rcx, [rel engine_log_lock]
        call    AcquireSRWLockExclusive
        jmp     .write_have_lock
.write_crash_path:
        cmp     dword [rel engine_win32_log_lock_active_internal], 0
        jne     .write_fail
        lock    inc dword [rel engine_win32_log_lock_active_internal]
        cmp     dword [rel engine_win32_log_lock_active_internal], 1
        jne     .write_crash_busy
        lea     rcx, [rel engine_log_lock]
        call    TryAcquireSRWLockExclusive
        test    eax, eax
        jz      .write_crash_busy
.write_have_lock:
        lea     rcx, [rel engine_log_handle]
        mov     rdx, r12
        mov     r8d, r13d
        call    vk_engine_win32_file_write_all_v1
        mov     [rsp + 0x20], eax
        lea     rcx, [rel engine_log_lock]
        call    ReleaseSRWLockExclusive
        lock    dec dword [rel engine_win32_log_lock_active_internal]
        mov     eax, [rsp + 0x20]
        jmp     .write_return
.write_crash_busy:
        lock    dec dword [rel engine_win32_log_lock_active_internal]
.write_fail:
        xor     eax, eax
.write_return:
        add     rsp, 0x30
        pop     r13
        pop     r12
        pop     rbp
        ret

; int32_t flush(); a closed sink is already drained and is an idempotent no-op.
vk_engine_win32_log_flush_v1:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x30
        lock    inc dword [rel engine_win32_log_lock_active_internal]
        lea     rcx, [rel engine_log_lock]
        call    AcquireSRWLockExclusive
        mov     rcx, [rel engine_log_handle]
        test    rcx, rcx
        jz      .flush_closed
        call    vk_engine_win32_file_flush_v1
        mov     [rsp + 0x20], eax
        jmp     .flush_unlock
.flush_closed:
        mov     dword [rsp + 0x20], 1
.flush_unlock:
        lea     rcx, [rel engine_log_lock]
        call    ReleaseSRWLockExclusive
        lock    dec dword [rel engine_win32_log_lock_active_internal]
        mov     eax, [rsp + 0x20]
        add     rsp, 0x30
        pop     rbp
        ret

; Internal nonblocking flush for the unhandled-exception path. Never wait on a
; lock that may be owned by the faulting thread.
engine_win32_log_crash_flush_internal:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x30
        cmp     dword [rel engine_win32_log_lock_active_internal], 0
        jne     .crash_flush_busy
        lock    inc dword [rel engine_win32_log_lock_active_internal]
        cmp     dword [rel engine_win32_log_lock_active_internal], 1
        jne     .crash_flush_contention
        lea     rcx, [rel engine_log_lock]
        call    TryAcquireSRWLockExclusive
        test    eax, eax
        jz      .crash_flush_contention
        mov     rcx, [rel engine_log_handle]
        test    rcx, rcx
        jz      .crash_flush_closed
        call    vk_engine_win32_file_flush_v1
        mov     [rsp + 0x20], eax
        jmp     .crash_flush_unlock
.crash_flush_closed:
        mov     dword [rsp + 0x20], 1
.crash_flush_unlock:
        lea     rcx, [rel engine_log_lock]
        call    ReleaseSRWLockExclusive
        lock    dec dword [rel engine_win32_log_lock_active_internal]
        mov     eax, [rsp + 0x20]
        jmp     .crash_flush_return
.crash_flush_contention:
        lock    dec dword [rel engine_win32_log_lock_active_internal]
.crash_flush_busy:
        xor     eax, eax
.crash_flush_return:
        add     rsp, 0x30
        pop     rbp
        ret

; int32_t close(); clear-before-close and serialize against all writers.
vk_engine_win32_log_close_v1:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x30
        lock    inc dword [rel engine_win32_log_lock_active_internal]
        lea     rcx, [rel engine_log_lock]
        call    AcquireSRWLockExclusive
        lea     rcx, [rel engine_log_handle]
        call    vk_engine_win32_file_close_v1
        mov     [rsp + 0x20], eax
        lea     rcx, [rel engine_log_lock]
        call    ReleaseSRWLockExclusive
        lock    dec dword [rel engine_win32_log_lock_active_internal]
        mov     eax, [rsp + 0x20]
        add     rsp, 0x30
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
