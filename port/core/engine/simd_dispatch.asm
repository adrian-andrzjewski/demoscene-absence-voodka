; Runtime CPU feature detection and backend selection for the software renderer.
; AVX2 is entered only when both hardware and Windows XMM/YMM state are enabled.

BITS 64
DEFAULT REL

section .bss align=16
global vk_simd_selected
vk_simd_selected:       resd 1
global vk_simd_transform_enabled
vk_simd_transform_enabled: resd 1
global vk_simd_visibility_enabled
vk_simd_visibility_enabled: resd 1
global vk_simd_p7_mix_enabled
vk_simd_p7_mix_enabled: resd 1
simd_features:          resd 4

section .text
global vk_simd_supports_avx2
global vk_simd_choose_backend
global vk_simd_init
global vk_simd_set_backend_for_test

; int vk_simd_supports_avx2(const uint32_t features[4])
; Feature layout is documented in cpu_renderer.h. No host instructions are
; executed here, which makes the selector directly testable with fake CPUs.
vk_simd_supports_avx2:
        test    rcx, rcx
        jz      .no
        cmp     dword [rcx], 7
        jb      .no
        mov     eax, [rcx + 4]
        and     eax, (1 << 27) | (1 << 28) ; OSXSAVE + AVX
        cmp     eax, (1 << 27) | (1 << 28)
        jne     .no
        test    dword [rcx + 8], (1 << 5)  ; AVX2
        jz      .no
        mov     eax, [rcx + 12]
        and     eax, 6                     ; XMM + YMM enabled by OS
        cmp     eax, 6
        jne     .no
        mov     eax, 1
        ret
.no:
        xor     eax, eax
        ret

; int vk_simd_choose_backend(int request, const uint32_t* features, int* selected)
; request: 0 auto, 1 scalar, 2 AVX2. Return VK_CPU_RENDERER_* status.
vk_simd_choose_backend:
        test    r8, r8
        jz      .invalid
        cmp     ecx, 1
        je      .scalar
        cmp     ecx, 2
        je      .require_avx2
        test    ecx, ecx
        jnz     .invalid
        sub     rsp, 0x28                    ; aligned internal call + shadow space
        mov     [rsp + 0x20], r8
        mov     rcx, rdx
        call    vk_simd_supports_avx2
        mov     r8, [rsp + 0x20]
        mov     [r8], eax
        add     rsp, 0x28
        xor     eax, eax
        ret
.scalar:
        mov     dword [r8], 0
        xor     eax, eax
        ret
.require_avx2:
        sub     rsp, 0x28                    ; aligned internal call + shadow space
        mov     [rsp + 0x20], r8
        mov     rcx, rdx
        call    vk_simd_supports_avx2
        mov     r8, [rsp + 0x20]
        add     rsp, 0x28
        test    eax, eax
        jz      .unavailable
        mov     dword [r8], 1
        xor     eax, eax
        ret
.invalid:
        mov     eax, 1
        ret
.unavailable:
        mov     eax, 2
        ret

; int vk_simd_init(int request)
; Returns 0/1 on success, -1 invalid, -2 forced AVX2 unavailable.
vk_simd_init:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    r12
        sub     rsp, 0x20                    ; aligned call frame + shadow space
        mov     r12d, ecx
        mov     dword [rel vk_simd_selected], 0
        mov     dword [rel vk_simd_transform_enabled], 0
        mov     dword [rel vk_simd_visibility_enabled], 0
        mov     dword [rel vk_simd_p7_mix_enabled], 0

        xor     eax, eax
        cpuid
        mov     [rel simd_features], eax
        mov     dword [rel simd_features + 4], 0
        mov     dword [rel simd_features + 8], 0
        mov     dword [rel simd_features + 12], 0
        cmp     eax, 1
        jb      .select

        mov     eax, 1
        xor     ecx, ecx
        cpuid
        mov     [rel simd_features + 4], ecx
        mov     eax, ecx
        and     eax, (1 << 27) | (1 << 28)
        cmp     eax, (1 << 27) | (1 << 28)
        jne     .leaf7

        xor     ecx, ecx
        xgetbv
        mov     [rel simd_features + 12], eax

.leaf7:
        cmp     dword [rel simd_features], 7
        jb      .select
        mov     eax, 7
        xor     ecx, ecx
        cpuid
        mov     [rel simd_features + 8], ebx

.select:
        mov     ecx, r12d
        lea     rdx, [rel simd_features]
        lea     r8, [rel vk_simd_selected]
        call    vk_simd_choose_backend
        test    eax, eax
        jz      .success
        cmp     eax, 1
        je      .invalid
        mov     eax, -2
        jmp     .done
.invalid:
        mov     eax, -1
        jmp     .done
.success:
        cmp     dword [rel vk_simd_selected], 0
        je      .return_backend
        cmp     r12d, 2
        je      .enable_all
        ; Auto policy is based on the paired Release benchmark: the P7
        ; contiguous mix wins decisively, while AoS transform/visibility
        ; gather/scatter kernels are slower and remain scalar.
        mov     dword [rel vk_simd_p7_mix_enabled], 1
        jmp     .return_backend
.enable_all:
        mov     dword [rel vk_simd_transform_enabled], 1
        mov     dword [rel vk_simd_visibility_enabled], 1
        mov     dword [rel vk_simd_p7_mix_enabled], 1
.return_backend:
        mov     eax, [rel vk_simd_selected]
.done:
        add     rsp, 0x20
        pop     r12
        pop     rbx
        pop     rbp
        ret

; Test-only control for comparing the scalar oracle and SIMD implementation.
vk_simd_set_backend_for_test:
        cmp     ecx, 1
        ja      .ignore
        mov     [rel vk_simd_selected], ecx
        mov     [rel vk_simd_transform_enabled], ecx
        mov     [rel vk_simd_visibility_enabled], ecx
        mov     [rel vk_simd_p7_mix_enabled], ecx
.ignore:
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
