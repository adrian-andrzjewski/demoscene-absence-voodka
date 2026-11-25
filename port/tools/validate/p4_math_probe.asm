BITS 64
DEFAULT REL

%include "projection_math.inc"

section .text
global vk_p4_face_material_index_probe
vk_p4_face_material_index_probe:
        movzx   eax, cx
        VK_P4_FACE_INDEX_FROM_OFFSET_V1 eax
        ret

; Exact two-axis P4 projection kernel from the production shared-vertex path.
; uint32_t project(const int32_t* xyzTriples, int16_t* outputXY,
;                  uint32_t count, uint32_t repetitions)
global vk_p4_projection_v1
vk_p4_projection_v1:
        push    rbp
        push    rbx
        push    rdi
        push    rsi
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r14, rcx
        mov     r15, rdx
        mov     r13d, r8d
        mov     ebx, r9d
        xor     r12d, r12d
.projection_outer:
        test    ebx, ebx
        jz      .projection_done
        mov     rsi, r14
        mov     rdi, r15
        mov     ecx, r13d
.projection_inner:
        test    ecx, ecx
        jz      .projection_next
        VK_P4_PROJECT_XY_V1 dword [rsi], dword [rsi + 4], \
                dword [rsi + 8], rdi
        movsx   eax, word [rdi]
        add     r12d, eax
        movsx   eax, word [rdi + 2]
        add     r12d, eax
        add     rsi, 12
        add     rdi, 4
        dec     ecx
        jnz     .projection_inner
.projection_next:
        dec     ebx
        jmp     .projection_outer
.projection_done:
        mov     eax, r12d
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rsi
        pop     rdi
        pop     rbx
        pop     rbp
        ret

; uint32_t old(const uint16_t* offsets, const P4Record* records,
;              uint32_t count, uint32_t repetitions)
; Keep the old two-DIV/same-word-load sequence as a benchmark-only control.
global vk_p4_face_lookup_divide_bench
vk_p4_face_lookup_divide_bench:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r12, rcx
        mov     r14, rdx
        mov     r15d, r8d
        mov     ebp, r9d
        xor     r13d, r13d
        mov     r10d, 6
.divide_outer:
        test    ebp, ebp
        jz      .divide_done
        mov     rsi, r12
        mov     ebx, r15d
.divide_inner:
        test    ebx, ebx
        jz      .divide_next
        movzx   eax, word [rsi]
        xor     edx, edx
        div     r10d
        shl     eax, 3
        mov     eax, [r14 + rax]
        add     r13d, eax
        movzx   edi, word [rsi]
        movzx   eax, word [rsi]
        xor     edx, edx
        div     r10d
        shl     eax, 3
        movzx   ecx, word [r14 + rax + 4]
        movzx   edx, byte [r14 + rax + 6]
        movzx   eax, byte [r14 + rax + 7]
        add     r13d, ecx
        add     r13d, edx
        add     r13d, eax
        add     r13d, edi
        add     rsi, 2
        dec     ebx
        jnz     .divide_inner
.divide_next:
        dec     ebp
        jmp     .divide_outer
.divide_done:
        mov     eax, r13d
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; Same record work using the production multiply/shift macro and a retained
; face offset, rather than the old duplicate divides and word reloads.
global vk_p4_face_lookup_multiply_bench
vk_p4_face_lookup_multiply_bench:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r12, rcx
        mov     r14, rdx
        mov     r15d, r8d
        mov     ebp, r9d
        xor     r13d, r13d
.multiply_outer:
        test    ebp, ebp
        jz      .multiply_done
        mov     rsi, r12
        mov     ebx, r15d
.multiply_inner:
        test    ebx, ebx
        jz      .multiply_next
        movzx   eax, word [rsi]
        mov     edi, eax
        VK_P4_FACE_INDEX_FROM_OFFSET_V1 eax
        mov     r11d, eax
        shl     eax, 3
        mov     eax, [r14 + rax]
        add     r13d, eax
        movzx   ecx, word [r14 + r11*8 + 4]
        movzx   edx, byte [r14 + r11*8 + 6]
        movzx   eax, byte [r14 + r11*8 + 7]
        add     r13d, ecx
        add     r13d, edx
        add     r13d, eax
        add     r13d, edi
        add     rsi, 2
        dec     ebx
        jnz     .multiply_inner
.multiply_next:
        dec     ebp
        jmp     .multiply_outer
.multiply_done:
        mov     eax, r13d
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
