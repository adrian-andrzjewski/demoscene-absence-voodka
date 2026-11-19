; Exact scalar/AVX2 implementation of P7's nonzero-overlay palette-index mix.
; The effect is byte-exact: overlay wins when it is nonzero, otherwise base.

BITS 64
DEFAULT REL

extern vk_simd_p7_mix_enabled

section .text
global vk_p7_mix
global vk_p7_mix_scalar
global vk_p7_mix_avx2

; void vk_p7_mix(uint8_t* dst, const uint8_t* overlay,
;                const uint8_t* base, uint32_t count)
vk_p7_mix:
        cmp     dword [rel vk_simd_p7_mix_enabled], 0
        je      vk_p7_mix_scalar
        cmp     r9d, 32
        jb      vk_p7_mix_scalar
        jmp     vk_p7_mix_avx2

vk_p7_mix_scalar:
        mov     r10, rcx
        mov     r11, rdx
        mov     rax, r8
        mov     ecx, r9d
        test    ecx, ecx
        jz      .scalar_done
.scalar_loop:
        mov     dl, [r11]
        test    dl, dl
        jnz     .scalar_overlay
        mov     dl, [rax]
.scalar_overlay:
        mov     [r10], dl
        inc     r10
        inc     r11
        inc     rax
        dec     ecx
        jnz     .scalar_loop
.scalar_done:
        ret

vk_p7_mix_avx2:
        test    r9d, r9d
        jz      .empty
        mov     r10, rcx
        mov     r11, rdx
        mov     rax, r8
.vector_loop:
        cmp     r9d, 32
        jb      .tail
        vmovdqu ymm0, [r11]
        vmovdqu ymm1, [rax]
        vpxor   ymm2, ymm2, ymm2
        vpcmpeqb ymm3, ymm0, ymm2
        vpblendvb ymm0, ymm0, ymm1, ymm3
        vmovdqu [r10], ymm0
        add     r10, 32
        add     r11, 32
        add     rax, 32
        sub     r9d, 32
        jmp     .vector_loop
.tail:
        vzeroupper
        test    r9d, r9d
        jz      .return
        mov     rcx, r10
        mov     rdx, r11
        mov     r8, rax
        jmp     vk_p7_mix_scalar
.empty:
        vzeroupper
.return:
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
