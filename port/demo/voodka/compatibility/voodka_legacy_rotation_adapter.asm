; Adapts the legacy P1/P3/P4/P8 signed-word rotation entry points to Engine.Core.
; Demo retains mutable angles and arena-offset translation; Engine receives
; bounded spans and owns the reusable fixed-point matrix/record algorithms.

BITS 64
DEFAULT REL

%include "fixed_rotation_abi.inc"

extern Code32_addr
extern shape_addr
extern srot_addr
extern n_addr
extern nrot_addr
extern points
extern vk_engine_fixed_rotation_matrix_q15_v1
extern vk_engine_rotate_i16_xyz_q15_v1
extern vk_engine_rotate_i16_normals_xy_q15_v1

section .bss align=2
global r_x
global r_y
global r_z
r_x: resw 1
r_y: resw 1
r_z: resw 1

section .text

; One stack frame holds the two views, matrix output, and a snapshot of the
; mutable Demo angles. Entry RSP is restored exactly for legacy callers.
%macro LEGACY_ROTATION_ADAPTER 5
global %1
%1:
        push    rbp
        mov     rbp, rsp
        and     rsp, -16
        sub     rsp, 0xd0

        mov     dword [rsp + 0x20 + VK_ENGINE_FIXED_ROTATION_BUILD_STRUCT_SIZE], \
                VK_ENGINE_FIXED_ROTATION_BUILD_VIEW_V1_SIZE
        mov     dword [rsp + 0x20 + VK_ENGINE_FIXED_ROTATION_BUILD_VERSION], \
                VK_ENGINE_FIXED_ROTATION_ABI_VERSION
        lea     rax, [rsp + 0xb8]
        mov     [rsp + 0x20 + VK_ENGINE_FIXED_ROTATION_BUILD_ANGLES], rax
        mov     qword [rsp + 0x20 + VK_ENGINE_FIXED_ROTATION_BUILD_ANGLES_LENGTH], 6
        lea     rax, [rsp + 0x90]
        mov     [rsp + 0x20 + VK_ENGINE_FIXED_ROTATION_BUILD_MATRIX], rax
        mov     qword [rsp + 0x20 + VK_ENGINE_FIXED_ROTATION_BUILD_MATRIX_LENGTH], 36

        mov     ax, [rel r_x]
        mov     [rsp + 0xb8], ax
        mov     ax, [rel r_y]
        mov     [rsp + 0xba], ax
        mov     ax, [rel r_z]
        mov     [rsp + 0xbc], ax

        lea     rcx, [rsp + 0x20]
        call    vk_engine_fixed_rotation_matrix_q15_v1
        test    eax, eax
        jnz     %%done

        mov     dword [rsp + 0x50 + VK_ENGINE_FIXED_ROTATION_APPLY_STRUCT_SIZE], \
                VK_ENGINE_FIXED_ROTATION_APPLY_VIEW_V1_SIZE
        mov     dword [rsp + 0x50 + VK_ENGINE_FIXED_ROTATION_APPLY_VERSION], \
                VK_ENGINE_FIXED_ROTATION_ABI_VERSION
        mov     eax, [rel %2]
        add     rax, qword [rel Code32_addr]
        mov     [rsp + 0x50 + VK_ENGINE_FIXED_ROTATION_APPLY_INPUT], rax
        mov     eax, [rel points]
        imul    rax, rax, 6
        mov     [rsp + 0x50 + VK_ENGINE_FIXED_ROTATION_APPLY_INPUT_LENGTH], rax
        mov     eax, [rel %3]
        add     rax, qword [rel Code32_addr]
        mov     [rsp + 0x50 + VK_ENGINE_FIXED_ROTATION_APPLY_OUTPUT], rax
        mov     eax, [rel points]
        imul    rax, rax, %4
        mov     [rsp + 0x50 + VK_ENGINE_FIXED_ROTATION_APPLY_OUTPUT_LENGTH], rax
        lea     rax, [rsp + 0x90]
        mov     [rsp + 0x50 + VK_ENGINE_FIXED_ROTATION_APPLY_MATRIX], rax
        mov     qword [rsp + 0x50 + VK_ENGINE_FIXED_ROTATION_APPLY_MATRIX_LENGTH], 36
        mov     eax, [rel points]
        mov     [rsp + 0x50 + VK_ENGINE_FIXED_ROTATION_APPLY_RECORD_COUNT], eax
        mov     dword [rsp + 0x50 + VK_ENGINE_FIXED_ROTATION_APPLY_RESERVED], 0

        lea     rcx, [rsp + 0x50]
        call    %5
%%done:
        mov     rsp, rbp
        pop     rbp
        ret
%endmacro

LEGACY_ROTATION_ADAPTER rotate_shape, shape_addr, srot_addr, 6, \
        vk_engine_rotate_i16_xyz_q15_v1
LEGACY_ROTATION_ADAPTER rotate_normals, n_addr, nrot_addr, 4, \
        vk_engine_rotate_i16_normals_xy_q15_v1

section .note.GNU-stack noalloc noexec nowrite progbits
