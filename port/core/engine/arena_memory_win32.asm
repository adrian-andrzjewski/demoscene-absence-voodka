; arena_memory_win32.asm - exact Engine.Memory Win32 arena provider.
;
; This provider owns only the fixed-size arena lifetime and bounded bump
; allocation. Demo archive/module loading and EOS fatal-error policy live in
; Demo adapters. The Engine.Memory status values are in engine_memory_abi.h/.inc.

BITS 64
DEFAULT REL

%include "engine_memory_abi.inc"

%define MEM_COMMIT      0x00001000
%define MEM_RESERVE     0x00002000
%define MEM_RELEASE     0x00008000
%define PAGE_READWRITE  4

extern VirtualAlloc
extern VirtualFree

global vk_arena_get
global vk_arena_size
global vk_engine_memory_initialize_v1
global vk_engine_memory_shutdown_v1
global vk_engine_memory_allocate_v1
global vk_engine_memory_release_v1

section .bss
align 8
arena_base:             resq 1
arena_cursor:           resd 1
arena_reserved_prefix:  resd 1

section .text

; uint32_t vk_engine_memory_initialize_v1(uint32_t reservedPrefixBytes)
vk_engine_memory_initialize_v1:
        push    rbp
        mov     rbp, rsp
        push    r12
        sub     rsp, 0x28                    ; aligned for VirtualAlloc
        mov     r12d, ecx

        test    r12d, 15
        jnz     .invalid_argument
        cmp     r12d, ENGINE_MEMORY_ARENA_SIZE_BYTES
        jae     .invalid_argument

        cmp     qword [rel arena_base], 0
        je      .allocate
        cmp     dword [rel arena_reserved_prefix], r12d
        jne     .already_initialized
        xor     eax, eax
        jmp     .return

.allocate:
        xor     ecx, ecx
        mov     edx, ENGINE_MEMORY_ARENA_SIZE_BYTES
        mov     r8d, MEM_RESERVE | MEM_COMMIT
        mov     r9d, PAGE_READWRITE
        call    VirtualAlloc
        test    rax, rax
        jz      .out_of_memory

        mov     [rel arena_base], rax
        mov     dword [rel arena_cursor], r12d
        mov     dword [rel arena_reserved_prefix], r12d
        xor     eax, eax
        jmp     .return

.invalid_argument:
        mov     eax, ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1
        jmp     .return
.already_initialized:
        mov     eax, ENGINE_MEMORY_STATUS_ALREADY_INITIALIZED_V1
        jmp     .return
.out_of_memory:
        mov     eax, ENGINE_MEMORY_STATUS_OUT_OF_MEMORY_V1
.return:
        add     rsp, 0x28
        pop     r12
        pop     rbp
        ret

; void vk_engine_memory_shutdown_v1(void)
vk_engine_memory_shutdown_v1:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        mov     rcx, [rel arena_base]
        test    rcx, rcx
        jz      .clear
        xor     edx, edx
        mov     r8d, MEM_RELEASE
        call    VirtualFree
.clear:
        mov     qword [rel arena_base], 0
        mov     dword [rel arena_cursor], 0
        mov     dword [rel arena_reserved_prefix], 0
        add     rsp, 0x20
        pop     rbp
        ret

; uint64_t vk_arena_get(void) -- borrowed Engine memory view.
vk_arena_get:
        mov     rax, [rel arena_base]
        ret

; uint64_t vk_arena_size(void) -- zero outside the provider lifetime.
vk_arena_size:
        cmp     qword [rel arena_base], 0
        je      .inactive
        mov     eax, ENGINE_MEMORY_ARENA_SIZE_BYTES
        ret
.inactive:
        xor     eax, eax
        ret

; uint32_t vk_engine_memory_allocate_v1(uint32_t byteCount,
;                                       uint32_t* outOffset)
; Returns a status independently from the offset, so offset zero is valid.
; Failure leaves the cursor and *outOffset unchanged.
vk_engine_memory_allocate_v1:
        push    rbp
        mov     rbp, rsp
        push    rdi
        sub     rsp, 0x28                    ; shadow space + offset local
        mov     r10, rdx                     ; output pointer, no calls below
        test    r10, r10
        jz      .invalid_argument
        cmp     qword [rel arena_base], 0
        je      .not_initialized

        mov     eax, ecx
        add     eax, 15
        jc      .out_of_memory
        and     eax, ~15
        mov     r11d, eax                    ; aligned byte count
        mov     eax, dword [rel arena_cursor]
        mov     dword [rsp + 0x20], eax      ; candidate offset
        mov     edx, eax
        add     edx, r11d
        jc      .out_of_memory
        cmp     edx, ENGINE_MEMORY_ARENA_SIZE_BYTES
        ja      .out_of_memory

        mov     dword [rel arena_cursor], edx
        mov     rdi, [rel arena_base]
        add     rdi, rax
        mov     ecx, r11d
        xor     eax, eax
        cld
        rep     stosb
        mov     eax, dword [rsp + 0x20]
        mov     dword [r10], eax
        xor     eax, eax
        jmp     .return

.invalid_argument:
        mov     eax, ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1
        jmp     .return
.not_initialized:
        mov     eax, ENGINE_MEMORY_STATUS_NOT_INITIALIZED_V1
        jmp     .return
.out_of_memory:
        mov     eax, ENGINE_MEMORY_STATUS_OUT_OF_MEMORY_V1
.return:
        add     rsp, 0x28
        pop     rdi
        pop     rbp
        ret

; void vk_engine_memory_release_v1(uint32_t offset)
; Monotonic allocations are retained until provider shutdown.
vk_engine_memory_release_v1:
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
