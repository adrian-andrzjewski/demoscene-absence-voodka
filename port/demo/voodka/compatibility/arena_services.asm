; arena_services.asm - legacy Demo arena service adapters.
;
; These adapters are shared by the exact NASM demo and the reference demo.
; They expose the legacy offset ABI while delegating storage to Engine.Memory.
; Embedded payload loading and VPK1 policy live in content/embedded_assets.asm.

BITS 64
DEFAULT REL

extern vk_arena_get
extern vk_engine_memory_allocate_v1
extern vk_engine_memory_release_v1
extern MessageBoxA
extern ExitProcess

global asm_arena_base
global asm_arena_alloc
global asm_arena_free

section .rdata
arena_no_memory: db "VOODKA arena exhausted; refusing to grow.", 0
arena_title:     db "arena", 0

section .text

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

section .note.GNU-stack noalloc noexec nowrite progbits
