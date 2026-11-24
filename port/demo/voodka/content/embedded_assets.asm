; embedded_assets.asm - exact Demo archive/module content service.
;
; The generated embedded_runtime.asm owns the single compressed VPK1 payload.
; Engine.Memory owns the arena lifetime and bounded allocation. This Demo
; adapter decodes vodka.dat into one arena allocation and keeps the EOS
; archive/cache contract used by the demo core. No runtime filesystem lookup
; is part of the shipped image.

BITS 64
DEFAULT REL

%include "voodka_abi.inc"

extern vk_arena_get
extern vk_engine_memory_initialize_v1
extern vk_engine_memory_shutdown_v1
extern vk_engine_memory_allocate_v1
extern vk_engine_memory_release_v1
extern MessageBoxA
extern ExitProcess
extern voodka_embedded_payload
extern voodka_embedded_payload_size
extern voodka_embedded_archive_size
extern voodka_embedded_module_size
extern voodka_embedded_module_decoded
extern voodka_decode_embedded_asset

global asm_arena_platform_init
global asm_arena_platform_shutdown
global asm_arena_base
global asm_arena_alloc
global asm_arena_free
global asm_arena_load_internal_file
global asm_arena_archive_base
global asm_arena_archive_size
global asm_arena_archive_path

section .bss
align 8
asm_arena_archive_ptr:    resq 1
asm_arena_archive_bytes:  resd 1
asm_arena_archive_offset: resd 1
asm_arena_archive_loaded: resd 1

section .rdata
arena_embedded_path: db "embedded:vodka.dat", 0
arena_no_memory:   db "VOODKA arena exhausted; refusing to grow.", 0
arena_title:       db "arena", 0

section .text

; int asm_arena_platform_init(const char* repositoryRoot,
;                             uint32_t reservedPrefixBytes)
; repositoryRoot is retained by the existing product-service ABI, but this
; exact adapter ignores it because the archive is embedded in the image.
asm_arena_platform_init:
        push    rbp
        mov     rbp, rsp
        push    r12
        sub     rsp, 0x28                    ; aligned, with stack arg for decoder
        mov     r12d, edx
        mov     ecx, r12d
        call    vk_engine_memory_initialize_v1
        test    eax, eax
        jnz     .failed
        cmp     qword [rel asm_arena_archive_ptr], 0
        jne     .already_ready

        ; Allocate and decode the archive directly into the arena.  The
        ; decompressed bytes are now the one runtime copy used by the demo.
        mov     ecx, dword [rel voodka_embedded_archive_size]
        call    asm_arena_alloc
        mov     dword [rel asm_arena_archive_offset], eax
        call    vk_arena_get
        mov     r10, rax
        mov     edx, dword [rel asm_arena_archive_offset]
        add     r10, rdx
        mov     [rel asm_arena_archive_ptr], r10
        mov     eax, dword [rel voodka_embedded_archive_size]
        mov     [rel asm_arena_archive_bytes], eax
        mov     ecx, 1                       ; VPK1 asset id: vodka.dat
        lea     rdx, [rel voodka_embedded_payload]
        mov     r8d, dword [rel voodka_embedded_payload_size]
        mov     r9, r10
        mov     eax, dword [rel asm_arena_archive_bytes]
        mov     dword [rsp + 0x20], eax
        call    voodka_decode_embedded_asset
        test    eax, eax
        jz      .decode_failed
        mov     dword [rel asm_arena_archive_loaded], 1

        ; Decode the module once into its persistent BSS destination.  The
        ; audio service retains this pointer for the complete soundtrack.
        mov     ecx, 2                       ; VPK1 asset id: amnezja2.mod
        lea     rdx, [rel voodka_embedded_payload]
        mov     r8d, dword [rel voodka_embedded_payload_size]
        lea     r9, [rel voodka_embedded_module_decoded]
        mov     eax, dword [rel voodka_embedded_module_size]
        mov     dword [rsp + 0x20], eax
        call    voodka_decode_embedded_asset
        test    eax, eax
        jz      .decode_failed
        mov     eax, 1
        jmp     .return

.already_ready:
        mov     eax, 1
        jmp     .return
.failed:
        xor     eax, eax
        jmp     .return
.decode_failed:
        call    vk_engine_memory_shutdown_v1
        mov     qword [rel asm_arena_archive_ptr], 0
        mov     dword [rel asm_arena_archive_bytes], 0
        mov     dword [rel asm_arena_archive_offset], 0
        mov     dword [rel asm_arena_archive_loaded], 0
        xor     eax, eax
.return:
        add     rsp, 0x28
        pop     r12
        pop     rbp
        ret

; void asm_arena_platform_shutdown(void)
asm_arena_platform_shutdown:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        call    vk_engine_memory_shutdown_v1
        mov     qword [rel asm_arena_archive_ptr], 0
        mov     dword [rel asm_arena_archive_bytes], 0
        mov     dword [rel asm_arena_archive_offset], 0
        mov     dword [rel asm_arena_archive_loaded], 0
        add     rsp, 0x20
        pop     rbp
        ret

; uint8_t* asm_arena_base(void)
asm_arena_base:
        jmp     vk_arena_get

; uint32_t asm_arena_alloc(uint32_t bytes)
asm_arena_alloc:
        push    rbp
        mov     rbp, rsp
        push    rdi
        sub     rsp, 0x28
        lea     rdx, [rsp + 0x20]            ; output offset after shadow space
        call    vk_engine_memory_allocate_v1
        test    eax, eax
        jnz     .exhausted
        mov     eax, dword [rsp + 0x20]
        jmp     .done
.done:
        add     rsp, 0x28
        pop     rdi
        pop     rbp
        ret
.exhausted:
        xor     ecx, ecx
        lea     rdx, [rel arena_no_memory]
        lea     r8, [rel arena_title]
        mov     r9d, 0x10
        call    MessageBoxA
        mov     ecx, 1
        call    ExitProcess
        xor     eax, eax
        jmp     .done

; void asm_arena_free(uint32_t offset) -- bump allocator, intentionally no-op.
asm_arena_free:
        jmp     vk_engine_memory_release_v1

; uint32_t asm_arena_load_internal_file(const char* name)
asm_arena_load_internal_file:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    rdi
        push    rsi
        sub     rsp, 0x38
        mov     r12, rcx
        test    r12, r12
        jz      .unknown

        ; Accept both historical spellings, case-insensitively, without a
        ; helper call or a runtime string copy.
        movzx   eax, byte [r12 + 0]
        or      al, 0x20
        cmp     al, 'v'
        jne     .unknown
        movzx   eax, byte [r12 + 1]
        or      al, 0x20
        cmp     al, 'o'
        jne     .unknown
        movzx   eax, byte [r12 + 2]
        or      al, 0x20
        cmp     al, 'o'
        je      .long_name
        cmp     al, 'd'
        jne     .unknown

        ; vodka.dat
        movzx   eax, byte [r12 + 3]
        or      al, 0x20
        cmp     al, 'k'
        jne     .unknown
        movzx   eax, byte [r12 + 4]
        or      al, 0x20
        cmp     al, 'a'
        jne     .unknown
        cmp     byte [r12 + 5], '.'
        jne     .unknown
        movzx   eax, byte [r12 + 6]
        or      al, 0x20
        cmp     al, 'd'
        jne     .unknown
        movzx   eax, byte [r12 + 7]
        or      al, 0x20
        cmp     al, 'a'
        jne     .unknown
        movzx   eax, byte [r12 + 8]
        or      al, 0x20
        cmp     al, 't'
        jne     .unknown
        cmp     byte [r12 + 9], 0
        je      .known
        jmp     .unknown

.long_name:
        ; voodka.dat
        movzx   eax, byte [r12 + 3]
        or      al, 0x20
        cmp     al, 'd'
        jne     .unknown
        movzx   eax, byte [r12 + 4]
        or      al, 0x20
        cmp     al, 'k'
        jne     .unknown
        movzx   eax, byte [r12 + 5]
        or      al, 0x20
        cmp     al, 'a'
        jne     .unknown
        cmp     byte [r12 + 6], '.'
        jne     .unknown
        movzx   eax, byte [r12 + 7]
        or      al, 0x20
        cmp     al, 'd'
        jne     .unknown
        movzx   eax, byte [r12 + 8]
        or      al, 0x20
        cmp     al, 'a'
        jne     .unknown
        movzx   eax, byte [r12 + 9]
        or      al, 0x20
        cmp     al, 't'
        jne     .unknown
        cmp     byte [r12 + 10], 0
        jne     .unknown
.known:
        cmp     dword [rel asm_arena_archive_loaded], 0
        je      .unknown
        mov     eax, dword [rel asm_arena_archive_offset]
        jmp     .return
.unknown:
        xor     eax, eax
.return:
        add     rsp, 0x38
        pop     rsi
        pop     rdi
        pop     r12
        pop     rbp
        ret

; const void* asm_arena_archive_base(void)
asm_arena_archive_base:
        mov     rax, [rel asm_arena_archive_ptr]
        ret

; uint32_t asm_arena_archive_size(void)
asm_arena_archive_size:
        mov     eax, [rel asm_arena_archive_bytes]
        ret

; const char* asm_arena_archive_path(void)
asm_arena_archive_path:
        lea     rax, [rel arena_embedded_path]
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
