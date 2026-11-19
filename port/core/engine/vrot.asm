; vrot.asm - native x64 port of the VR rotation/transform glue:
;   Transform  (INC/PLE2)  - camera-space matrix-vector multiply
;   RotateObj  (OBJECTS.PM) - rotate an object's working vertices (+ normals)
;
; Win64 C ABI:
;     void vk_transform(int32_t* vecs, int count)              [rcx, edx]
;       per axis: sum(x*m1 + y*m2 + z*m3), each product >>15 (arith), int32.
;     void vk_rotate_object(int32_t* vertices, int nverts,     [rcx, edx]
;                           int32_t* normals,                  [r8  (or 0)]
;                           int ax, int ay, int az)            [r9d, rsp+40, rsp+48]
;       builds rotation matrix (unit 1) from ax/ay/az, rotates vertices in
;       place; rotates normals too when normals != 0.

BITS 64
DEFAULT REL

section .text
extern cam_matrix
extern vk_prep_rot_matrix
extern vk_mrotate
extern vk_mrotate_normals
extern vk_simd_transform_enabled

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

global vk_transform
vk_transform:
        cmp     dword [rel vk_simd_transform_enabled], 0
        je      vk_transform_scalar
        cmp     edx, 4
        jb      vk_transform_scalar
        jmp     vk_transform_avx2

global vk_transform_scalar
vk_transform_scalar:
        push    rbx
        push    rsi
        push    rdi
        push    rbp
        push    r12
        mov     rsi, rcx
        mov     ecx, edx
        lea     r12, [rel cam_matrix]
        test    ecx, ecx
        jle     .done
.loop:
        mov     ebx, [rsi]              ; x
        mov     edi, [rsi + 4]          ; y
        mov     ebp, [rsi + 8]          ; z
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
        jnz     .loop
.done:
        pop     r12
        pop     rbp
        pop     rdi
        pop     rsi
        pop     rbx
        ret

; Four AoS vertices are gathered into lanes, transformed in parallel, then
; written back as dwords. The scalar tail keeps the legacy 12-byte layout and
; its low-32-bit multiply/wrap behavior exactly.
global vk_transform_avx2
vk_transform_avx2:
        test    edx, edx
        jle     .empty
        mov     r10, rcx
        mov     r11d, edx
        lea     r8, [rel cam_matrix]
        vmovdqa ymm5, [rel transform_xyz_indices]
.block:
        cmp     r11d, 4
        jb      .tail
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
        jmp     .block
.tail:
        vzeroupper
        test    r11d, r11d
        jz      .return
        mov     rcx, r10
        mov     edx, r11d
        jmp     vk_transform_scalar
.empty:
        vzeroupper
.return:
        ret

section .rdata align=32
transform_xyz_indices: dd 0, 3, 6, 9, 6, 9, 6, 9

section .text

global vk_rotate_object
vk_rotate_object:
        push    rbx
        push    rsi
        push    rdi
        mov     rbx, rcx                ; vertices
        mov     esi, edx                ; nverts
        mov     rdi, r8                 ; normals (or 0)
        ; vk_prep_rot_matrix(ax=r9d, ay=[rsp+40], az=[rsp+48], +24 pushes)
        mov     ecx, r9d
        mov     edx, [rsp + 40 + 24]
        mov     r8d, [rsp + 48 + 24]
        call    vk_prep_rot_matrix
        mov     rcx, rbx
        mov     edx, esi
        call    vk_mrotate
        test    rdi, rdi
        jz      .done
        mov     rcx, rdi
        mov     edx, esi
        call    vk_mrotate_normals
.done:
        pop     rdi
        pop     rsi
        pop     rbx
        ret
