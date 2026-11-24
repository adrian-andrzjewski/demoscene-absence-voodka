; Fixed-point camera transform from the VR PLE2 Transform kernel.
; Matrix and backend are explicit arguments; this Engine code has no dependency
; on Demo camera state. AVX2 is used only when selected by the caller.

BITS 64
DEFAULT REL

%include "engine_math_abi.inc"

extern vk_engine_rotation_matrix_build_q15_v1
extern vk_engine_rotate_vertices_q15_v1
extern vk_engine_rotate_normals_xy_q15_v1

%macro TRANSFORM_AXIS 3
        vpbroadcastd ymm3, [r8 + %1]
        vpmulld ymm3, ymm0, ymm3
        vpsrad  ymm3, ymm3, 15
        vpbroadcastd ymm4, [r8 + %2]
        vpmulld ymm4, ymm1, ymm4
        vpsrad  ymm4, ymm4, 15
        vpaddd  ymm3, ymm3, ymm4
        vpbroadcastd ymm4, [r8 + %3]
        vpmulld ymm4, ymm2, ymm4
        vpsrad  ymm4, ymm4, 15
        vpaddd  ymm3, ymm3, ymm4
        vpextrd eax, xmm3, 0
        mov     [r10 + %1], eax
        vpextrd eax, xmm3, 1
        mov     [r10 + 12 + %1], eax
        vextracti128 xmm4, ymm3, 1
        vpextrd eax, xmm4, 0
        mov     [r10 + 24 + %1], eax
        vpextrd eax, xmm4, 1
        mov     [r10 + 36 + %1], eax
%endmacro

; void vk_engine_transform_xyz_q15_v1(int32_t* xyz, int32_t count,
;                                      const int32_t matrix[16], int backend)
global vk_engine_transform_xyz_q15_v1
vk_engine_transform_xyz_q15_v1:
        cmp     r9d, VK_ENGINE_CPU_BACKEND_AVX2
        jne     vk_engine_transform_xyz_scalar_q15_v1
        cmp     edx, 4
        jb      vk_engine_transform_xyz_scalar_q15_v1
        jmp     vk_engine_transform_xyz_avx2_q15_v1

; Scalar oracle and fallback. Matrix indices are the legacy column layout.
global vk_engine_transform_xyz_scalar_q15_v1
vk_engine_transform_xyz_scalar_q15_v1:
        push    rbx
        push    rsi
        push    rdi
        push    rbp
        push    r12
        mov     rsi, rcx
        mov     ecx, edx
        mov     r12, r8
        test    ecx, ecx
        jle     .scalar_done
.scalar_loop:
        mov     ebx, [rsi]                ; x
        mov     edi, [rsi + 4]            ; y
        mov     ebp, [rsi + 8]            ; z
        ; x'
        mov     eax, ebx
        imul    dword [r12 + 0]
        sar     eax, 15
        mov     r9d, eax
        mov     eax, edi
        imul    dword [r12 + 16]
        sar     eax, 15
        add     r9d, eax
        mov     eax, ebp
        imul    dword [r12 + 32]
        sar     eax, 15
        add     r9d, eax
        mov     [rsi], r9d
        ; y'
        mov     eax, ebx
        imul    dword [r12 + 4]
        sar     eax, 15
        mov     r9d, eax
        mov     eax, edi
        imul    dword [r12 + 20]
        sar     eax, 15
        add     r9d, eax
        mov     eax, ebp
        imul    dword [r12 + 36]
        sar     eax, 15
        add     r9d, eax
        mov     [rsi + 4], r9d
        ; z'
        mov     eax, ebx
        imul    dword [r12 + 8]
        sar     eax, 15
        mov     r9d, eax
        mov     eax, edi
        imul    dword [r12 + 24]
        sar     eax, 15
        add     r9d, eax
        mov     eax, ebp
        imul    dword [r12 + 40]
        sar     eax, 15
        add     r9d, eax
        mov     [rsi + 8], r9d
        add     rsi, 12
        dec     ecx
        jnz     .scalar_loop
.scalar_done:
        pop     r12
        pop     rbp
        pop     rdi
        pop     rsi
        pop     rbx
        ret

; Four AoS vertices are gathered into lanes, transformed in parallel, then
; written back as dwords. The scalar tail preserves the 12-byte record layout.
global vk_engine_transform_xyz_avx2_q15_v1
vk_engine_transform_xyz_avx2_q15_v1:
        test    edx, edx
        jle     .avx_empty
        mov     r10, rcx
        mov     r11d, edx
        vmovdqa ymm5, [rel transform_xyz_indices]
.avx_block:
        cmp     r11d, 4
        jb      .avx_tail
        vpcmpeqd ymm4, ymm4, ymm4
        vpgatherdd ymm0, [r10 + ymm5*4], ymm4 ; x
        vpcmpeqd ymm4, ymm4, ymm4
        vpgatherdd ymm1, [r10 + ymm5*4 + 4], ymm4 ; y
        vpcmpeqd ymm4, ymm4, ymm4
        vpgatherdd ymm2, [r10 + ymm5*4 + 8], ymm4 ; z

        TRANSFORM_AXIS 0, 16, 32
        TRANSFORM_AXIS 4, 20, 36
        TRANSFORM_AXIS 8, 24, 40

        add     r10, 48
        sub     r11d, 4
        jmp     .avx_block
.avx_tail:
        vzeroupper
        test    r11d, r11d
        jz      .avx_return
        mov     rcx, r10
        mov     edx, r11d
        jmp     vk_engine_transform_xyz_scalar_q15_v1
.avx_empty:
        vzeroupper
.avx_return:
        ret

section .rdata align=32
transform_xyz_indices: dd 0, 3, 6, 9, 6, 9, 6, 9

section .text

; void vk_engine_rotate_object_q15_v1(int32_t* vertices, int32_t count,
;                                      int32_t* normals_or_null,
;                                      const int32_t angles[3])
; Composition uses a 48-byte caller-local rotation record. Engine owns the
; reusable algorithms; Demo owns the object records and their arena adapters.
global vk_engine_rotate_object_q15_v1
vk_engine_rotate_object_q15_v1:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        sub     rsp, 0x50                    ; shadow space + 12 local dwords
        mov     rbx, rcx                     ; vertices
        mov     esi, edx                     ; count
        mov     rdi, r8                      ; normals, optional
        mov     r12, r9                      ; angle triple

        mov     rcx, r12
        lea     rdx, [rsp + 0x20]
        call    vk_engine_rotation_matrix_build_q15_v1
        mov     rcx, rbx
        mov     edx, esi
        lea     r8, [rsp + 0x20]
        call    vk_engine_rotate_vertices_q15_v1
        test    rdi, rdi
        jz      .object_done
        mov     rcx, rdi
        mov     edx, esi
        lea     r8, [rsp + 0x20]
        call    vk_engine_rotate_normals_xy_q15_v1
.object_done:
        add     rsp, 0x50
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
