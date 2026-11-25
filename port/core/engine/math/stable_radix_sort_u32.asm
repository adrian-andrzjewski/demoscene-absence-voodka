; Stable, allocation-free ascending sort of unsigned 32-bit values.
; Engine uses a local histogram and only the caller-supplied bounded spans.

BITS 64
DEFAULT REL

%include "stable_radix_sort_u32_abi.inc"

; A forward counting scatter is stable for equal values and keeps each pass
; local to the supplied scratch/output spans.
%macro RADIX_SORT_PASS 3
        lea     rdi, [rsp]
        xor     eax, eax
        mov     ecx, 256
        rep stosd

        mov     rsi, %1
        mov     ecx, r15d
%%count_values:
        mov     eax, [rsi]
        mov     edx, eax
        shr     edx, %3
        and     edx, 0xff
        inc     dword [rsp + rdx*4]
        add     rsi, 4
        dec     ecx
        jnz     %%count_values

        xor     r9d, r9d
        xor     ecx, ecx
%%prefix_offsets:
        mov     eax, [rsp + rcx*4]
        mov     [rsp + rcx*4], r9d
        add     r9d, eax
        inc     ecx
        cmp     ecx, 256
        jne     %%prefix_offsets

        mov     rsi, %1
        mov     rdi, %2
        mov     ecx, r15d
%%scatter_values:
        mov     eax, [rsi]
        mov     edx, eax
        shr     edx, %3
        and     edx, 0xff
        mov     r8d, [rsp + rdx*4]
        mov     [rdi + r8*4], eax
        inc     dword [rsp + rdx*4]
        add     rsi, 4
        dec     ecx
        jnz     %%scatter_values
%endmacro

section .text

; uint32_t vk_engine_stable_radix_sort_u32_v1(const View* view)
global vk_engine_stable_radix_sort_u32_v1
vk_engine_stable_radix_sort_u32_v1:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x438                    ; 256 dword counters + range data
        cld

        mov     r11, rcx
        test    r11, r11
        jz      .invalid
        cmp     dword [r11 + VK_ENGINE_RADIX_SORT_VIEW_STRUCT_SIZE], \
                VK_ENGINE_STABLE_RADIX_SORT_U32_VIEW_V1_SIZE
        jb      .invalid
        cmp     dword [r11 + VK_ENGINE_RADIX_SORT_VIEW_VERSION], \
                VK_ENGINE_STABLE_RADIX_SORT_U32_ABI_VERSION
        jne     .invalid
        cmp     dword [r11 + VK_ENGINE_RADIX_SORT_VIEW_RESERVED], 0
        jne     .invalid

        mov     r15d, [r11 + VK_ENGINE_RADIX_SORT_VIEW_ELEMENT_COUNT]
        test    r15d, r15d
        jz      .success

        mov     r12, [r11 + VK_ENGINE_RADIX_SORT_VIEW_INPUT]
        mov     r13, [r11 + VK_ENGINE_RADIX_SORT_VIEW_OUTPUT]
        mov     r14, [r11 + VK_ENGINE_RADIX_SORT_VIEW_SCRATCH]
        test    r12, r12
        jz      .invalid
        test    r13, r13
        jz      .invalid
        test    r14, r14
        jz      .invalid
        test    r12b, 3
        jnz     .invalid
        test    r13b, 3
        jnz     .invalid
        test    r14b, 3
        jnz     .invalid

        mov     eax, r15d
        shl     rax, 2
        mov     [rsp + 0x400], rax            ; required span bytes
        cmp     qword [r11 + VK_ENGINE_RADIX_SORT_VIEW_INPUT_LENGTH], rax
        jb      .invalid
        cmp     qword [r11 + VK_ENGINE_RADIX_SORT_VIEW_OUTPUT_LENGTH], rax
        jb      .invalid
        cmp     qword [r11 + VK_ENGINE_RADIX_SORT_VIEW_SCRATCH_LENGTH], rax
        jb      .invalid

        mov     rax, r12
        add     rax, [rsp + 0x400]
        jc      .invalid
        mov     [rsp + 0x408], rax            ; input end
        mov     rax, r13
        add     rax, [rsp + 0x400]
        jc      .invalid
        mov     [rsp + 0x410], rax            ; output end
        mov     rax, r14
        add     rax, [rsp + 0x400]
        jc      .invalid
        mov     [rsp + 0x418], rax            ; scratch end

        ; Input/output overlap is safe: the first pass finishes reading input
        ; before output is touched. Scratch must remain separate from both.
        cmp     r14, [rsp + 0x408]
        jae     .scratch_input_disjoint
        cmp     r12, [rsp + 0x418]
        jb      .invalid
.scratch_input_disjoint:
        cmp     r14, [rsp + 0x410]
        jae     .scratch_output_disjoint
        cmp     r13, [rsp + 0x418]
        jb      .invalid
.scratch_output_disjoint:

        ; Four stable byte passes preserve the legacy ascending u32 ordering.
        RADIX_SORT_PASS r12, r14, 0
        RADIX_SORT_PASS r14, r13, 8
        RADIX_SORT_PASS r13, r14, 16
        RADIX_SORT_PASS r14, r13, 24

.success:
        mov     eax, VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_OK
        jmp     .done
.invalid:
        mov     eax, VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_INVALID_VIEW
.done:
        add     rsp, 0x438
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; A forward counting scatter is stable for equal values and keeps each pass
; local to the supplied scratch/output spans.
section .note.GNU-stack noalloc noexec nowrite progbits
