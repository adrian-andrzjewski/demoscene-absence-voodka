; Demo.SharedVR adapters for legacy visibility and painter-sort call sites.
; Camera and profile policy remain Demo-owned; Engine receives explicit views.

BITS 64
DEFAULT REL

%include "engine_math_abi.inc"

section .text
extern cam_cameraX
extern cam_matrix
extern vk_simd_visibility_enabled
extern virsort_shift
extern vk_engine_visibility_q15_v1
extern vk_engine_stable_depth_sort_q15_v1

%macro VISIBILITY_ADAPTER 2
global %1
%1:
        sub     rsp, 0x38                    ; shadow space + three stack args
        mov     [rsp + 0x20], r8             ; depth output
        mov     [rsp + 0x28], r9             ; visibility output
        lea     r8, [rel cam_cameraX]        ; contiguous Demo-owned XYZ
        lea     r9, [rel cam_matrix]
        mov     dword [rsp + 0x30], %2
        call    vk_engine_visibility_q15_v1
        add     rsp, 0x38
        ret
%endmacro

; Legacy entry selects AVX2 only when Demo initialization enabled it.
global vk_calc_visibility
vk_calc_visibility:
        sub     rsp, 0x38
        mov     [rsp + 0x20], r8
        mov     [rsp + 0x28], r9
        lea     r8, [rel cam_cameraX]
        lea     r9, [rel cam_matrix]
        mov     eax, [rel vk_simd_visibility_enabled]
        mov     [rsp + 0x30], eax
        call    vk_engine_visibility_q15_v1
        add     rsp, 0x38
        ret

VISIBILITY_ADAPTER vk_calc_visibility_scalar, VK_ENGINE_CPU_BACKEND_SCALAR
VISIBILITY_ADAPTER vk_calc_visibility_avx2, VK_ENGINE_CPU_BACKEND_AVX2

; Old callers retain the mutable shift selector, now owned by Demo state.
global vk_virsort
vk_virsort:
        movzx   r9d, byte [rel virsort_shift]  ; preserve the legacy byte selector
        sub     rsp, 0x28                    ; shadow space + fifth argument
        mov     dword [rsp + 0x20], VK_ENGINE_SORT_DIRECTION_FAR_TO_NEAR
        call    vk_engine_stable_depth_sort_q15_v1
        add     rsp, 0x28
        ret

; Shared world traversal already supplies the immutable scene profile values.
global vk_virsort_profiled
vk_virsort_profiled:
        jmp     vk_engine_stable_depth_sort_q15_v1

section .note.GNU-stack noalloc noexec nowrite progbits
