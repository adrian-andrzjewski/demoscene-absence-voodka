; bridge_arena.asm - exact product arena service ABI.
;
; The shipped target's arena implementation is already native in
; win32_arena.asm. This file exposes fixed C-callable services and preserves
; the production archive diagnostics.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

extern asm_arena_platform_init
extern asm_arena_platform_shutdown
extern asm_arena_base
extern asm_arena_size
extern asm_arena_alloc
extern asm_arena_free
extern asm_arena_load_internal_file
extern asm_arena_archive_base
extern asm_arena_archive_size
extern asm_arena_archive_path
extern vk_log_printf

global vk_platform_arena_base_impl
global vk_platform_arena_size_impl
global vk_arena_get
global vk_arena_size
global vk_platform_init_impl
global vk_platform_shutdown_impl
global vk_platform_arena_alloc_impl
global vk_platform_arena_free_impl
global vk_platform_load_internal_file_impl
global vk_platform_archive_bytes_impl
global vk_platform_archive_size_impl

section .rdata
arena_loaded_format: db "[arena] loaded archive %s (%u bytes)", 10, 0
arena_ready_format: db "[arena] arena ready, 64 MB, base=%p", 10, 0
arena_missing_format: db "[arena] warning: archive not found", 10, 0
arena_unknown_format: db "[arena] loadInternalFile: unknown internal file '%s'", 10, 0
arena_null_name: db "(null)", 0

section .text

; uint8_t* vk::arena(void)
vk_platform_arena_base_impl:
        jmp     asm_arena_base

; uint64_t vk_platform_arena_size_impl(void)
vk_platform_arena_size_impl:
        jmp     asm_arena_size

; uint64_t vk_arena_get(void) -- shared Engine base view for Demo entry.
vk_arena_get:
        sub     rsp, 0x28
        call    asm_arena_base
        add     rsp, 0x28
        ret

; uint64_t vk_arena_size(void) -- shared Engine capacity view.
vk_arena_size:
        jmp     asm_arena_size

; bool vk::platformInit(uint32_t reservedPrefixBytes)
vk_platform_init_impl:
        push    rbp
        mov     rbp, rsp
        push    r12
        sub     rsp, 0x28

        mov     edx, ecx                    ; reserved prefix supplied by the product root
        xor     ecx, ecx                    ; repository fallback is unused
        call    asm_arena_platform_init
        test    eax, eax
        jz      .failed

        call    asm_arena_archive_size
        test    eax, eax
        jz      .missing
        mov     r12d, eax
        call    asm_arena_archive_path
        mov     rdx, rax
        mov     r8d, r12d
        lea     rcx, [rel arena_loaded_format]
        call    vk_log_printf
        call    asm_arena_base
        mov     rdx, rax
        lea     rcx, [rel arena_ready_format]
        call    vk_log_printf
        mov     eax, 1
        jmp     .done

.missing:
        lea     rcx, [rel arena_missing_format]
        call    vk_log_printf
        mov     eax, 1
        jmp     .done

.failed:
        xor     eax, eax
.done:
        add     rsp, 0x28
        pop     r12
        pop     rbp
        ret

; void vk::platformShutdown(void)
vk_platform_shutdown_impl:
        jmp     asm_arena_platform_shutdown

; uint32_t vk::arenaAlloc(uint32_t bytes)
vk_platform_arena_alloc_impl:
        jmp     asm_arena_alloc

; void vk::arenaFree(uint32_t offset)
vk_platform_arena_free_impl:
        jmp     asm_arena_free

; uint32_t vk::loadInternalFile(const char* name)
vk_platform_load_internal_file_impl:
        push    rbp
        mov     rbp, rsp
        push    r12
        sub     rsp, 0x28
        mov     r12, rcx
        call    asm_arena_load_internal_file
        test    eax, eax
        jnz     .done

        mov     rdx, r12
        test    r12, r12
        jnz     .have_name
        lea     rdx, [rel arena_null_name]
.have_name:
        lea     rcx, [rel arena_unknown_format]
        call    vk_log_printf
        xor     eax, eax
.done:
        add     rsp, 0x28
        pop     r12
        pop     rbp
        ret

; const void* vk::archiveBytes(void)
vk_platform_archive_bytes_impl:
        jmp     asm_arena_archive_base

; size_t vk::archiveSize(void)
vk_platform_archive_size_impl:
        jmp     asm_arena_archive_size

section .note.GNU-stack noalloc noexec nowrite progbits
