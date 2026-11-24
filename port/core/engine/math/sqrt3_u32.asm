; Engine.Core version of the original three-step unsigned Newton sqrt.
; The fixed iteration count and 32-bit divisions preserve legacy normal
; normalization results; this is not an exact integer square root for every
; uint32 input.

BITS 64
DEFAULT REL

section .text

; uint32_t vk_engine_sqrt3_u32_v1(uint32_t value)
global vk_engine_sqrt3_u32_v1
vk_engine_sqrt3_u32_v1:
        mov     eax, ecx
        test    eax, eax
        jz      .zero
        mov     r8d, eax
        bsr     ecx, eax
        shr     cl, 1
        shr     eax, cl
        mov     ecx, eax
        xor     edx, edx
        mov     eax, r8d
        div     ecx
        add     ecx, eax
        shr     ecx, 1
        xor     edx, edx
        mov     eax, r8d
        div     ecx
        add     ecx, eax
        shr     ecx, 1
        xor     edx, edx
        mov     eax, r8d
        div     ecx
        add     ecx, eax
        shr     ecx, 1
        mov     eax, ecx
        ret
.zero:
        xor     eax, eax
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
