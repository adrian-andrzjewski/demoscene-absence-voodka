; Fixed-point camera matrix builder from VIRTUAL.INC MakeCameraMatrix.
; Angles and the 16-dword output matrix are caller supplied. The historical
; arithmetic (including low-32 products and arithmetic shifts) is preserved.

BITS 64
DEFAULT REL

%include "engine_math_abi.inc"

section .text
extern vkSin

; void vk_engine_camera_matrix_build_q15_v1(const int32_t angles[3],
;                                             int32_t matrix[16])
global vk_engine_camera_matrix_build_q15_v1
vk_engine_camera_matrix_build_q15_v1:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        sub     rsp, 0x48                    ; aligned frame; no nested calls
        mov     rsi, rcx                     ; angles
        mov     rdi, rdx                     ; output matrix
        lea     r10, [rel vkSin]

        xor     eax, eax
        mov     [rdi + 0], eax
        mov     [rdi + 4], eax
        mov     [rdi + 8], eax
        mov     [rdi + 12], eax
        mov     [rdi + 16], eax
        mov     [rdi + 20], eax
        mov     [rdi + 24], eax
        mov     [rdi + 28], eax
        mov     [rdi + 32], eax
        mov     [rdi + 36], eax
        mov     [rdi + 40], eax
        mov     [rdi + 44], eax
        mov     [rdi + 48], eax
        mov     [rdi + 52], eax
        mov     [rdi + 56], eax
        mov     [rdi + 60], eax

        mov     eax, [rsi]
        and     eax, 03ffh
        mov     ebx, [r10 + rax*4]
        mov     [rbp - 28], ebx              ; sin1
        add     eax, 256
        and     eax, 03ffh
        mov     ebx, [r10 + rax*4]
        mov     [rbp - 32], ebx              ; cos1

        mov     eax, [rsi + 4]
        and     eax, 03ffh
        mov     ebx, [r10 + rax*4]
        mov     [rbp - 36], ebx              ; sin2
        add     eax, 256
        and     eax, 03ffh
        mov     ebx, [r10 + rax*4]
        mov     [rbp - 40], ebx              ; cos2

        mov     eax, [rsi + 8]
        and     eax, 03ffh
        mov     ebx, [r10 + rax*4]
        mov     [rbp - 44], ebx              ; sin3
        add     eax, 256
        and     eax, 03ffh
        mov     ebx, [r10 + rax*4]
        mov     [rbp - 48], ebx              ; cos3

        ; mx11 = (cos2*cos3)>>15
        mov     eax, [rbp - 40]
        imul    dword [rbp - 48]
        sar     eax, 15
        mov     [rdi + 0], eax

        ; Keep low-32 products explicitly in the stack frame instead of patching
        ; code or sharing process-global scratch.
        mov     eax, [rbp - 44]
        imul    dword [rbp - 32]
        mov     [rbp - 52], eax              ; s3c1
        mov     eax, [rbp - 48]
        imul    dword [rbp - 28]
        mov     [rbp - 56], eax              ; c3s1
        ; mx21 = (-s3c1 - low((c3s1>>15)*sin2)) >> 15
        mov     ebx, [rbp - 56]
        sar     ebx, 15
        imul    ebx, [rbp - 36]
        mov     eax, [rbp - 52]
        neg     eax
        sub     eax, ebx
        sar     eax, 15
        mov     [rdi + 16], eax

        mov     eax, [rbp - 44]
        imul    dword [rbp - 28]
        mov     [rbp - 60], eax              ; s3s1
        mov     eax, [rbp - 48]
        imul    dword [rbp - 32]
        mov     [rbp - 64], eax              ; c3c1
        ; mx31 = (-s3s1 + low((c3c1>>15)*sin2)) >> 15
        mov     eax, [rbp - 64]
        sar     eax, 15
        imul    eax, [rbp - 36]
        sub     eax, [rbp - 60]
        sar     eax, 15
        mov     [rdi + 32], eax

        ; mx12 = (sin3*cos2)>>15
        mov     eax, [rbp - 44]
        imul    dword [rbp - 40]
        sar     eax, 15
        mov     [rdi + 4], eax
        ; mx22 = (c3c1 - low((s3s1>>15)*sin2)) >> 15
        mov     eax, [rbp - 60]
        sar     eax, 15
        imul    eax, [rbp - 36]
        mov     ebx, [rbp - 64]
        sub     ebx, eax
        sar     ebx, 15
        mov     [rdi + 20], ebx
        ; mx32 = (c3s1 + low((s3c1>>15)*sin2)) >> 15
        mov     eax, [rbp - 52]
        sar     eax, 15
        imul    eax, [rbp - 36]
        add     eax, [rbp - 56]
        sar     eax, 15
        mov     [rdi + 36], eax

        ; mx13 = -sin2
        mov     eax, [rbp - 36]
        neg     eax
        mov     [rdi + 8], eax
        ; mx23 = -((cos2*sin1)>>15)
        mov     eax, [rbp - 40]
        imul    dword [rbp - 28]
        sar     eax, 15
        neg     eax
        mov     [rdi + 24], eax
        ; mx33 = (cos2*cos1)>>15
        mov     eax, [rbp - 40]
        imul    dword [rbp - 32]
        sar     eax, 15
        mov     [rdi + 40], eax

        add     rsp, 0x48
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
