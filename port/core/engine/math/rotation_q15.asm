; Fixed-point 3D rotation kernels from CODE/INC/MROTATE.PM.
; Public state is entirely caller supplied: angle[3], rotation[12], and the
; vertex/normal spans. The final three rotation dwords preserve the original
; low-32 unshifted cross terms used by the legacy recurrence.

BITS 64
DEFAULT REL

%include "engine_math_abi.inc"

%define ROT_AB1 (9 * 4)
%define ROT_AB2 (10 * 4)
%define ROT_AB3 (11 * 4)

section .text
extern vkSin

; void vk_engine_rotation_matrix_build_q15_v1(const int32_t angles[3],
;                                               int32_t rotation[12])
global vk_engine_rotation_matrix_build_q15_v1
vk_engine_rotation_matrix_build_q15_v1:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        sub     rsp, 0x48                    ; aligned frame; no nested calls
        mov     rsi, rcx                     ; angles
        mov     rdi, rdx                     ; matrix + cross terms
        lea     r10, [rel vkSin]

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

        ; matrix[0] = cos3*cos2 >> 15 (logical 64-bit shift)
        mov     eax, [rbp - 48]
        imul    dword [rbp - 40]
        shrd    eax, edx, 15
        mov     [rdi + 0], eax
        ; matrix[6] = -sin2
        mov     eax, [rbp - 36]
        neg     eax
        mov     [rdi + 24], eax
        ; matrix[3] = sin3*cos2 >> 15
        mov     eax, [rbp - 44]
        imul    dword [rbp - 40]
        shrd    eax, edx, 15
        mov     [rdi + 12], eax
        ; s3c1 = sin3*cos1 >> 15
        mov     eax, [rbp - 44]
        imul    dword [rbp - 32]
        shrd    eax, edx, 15
        mov     [rbp - 52], eax
        ; s3s1 = sin3*sin1 >> 15
        mov     eax, [rbp - 44]
        imul    dword [rbp - 28]
        shrd    eax, edx, 15
        mov     [rbp - 56], eax
        ; c3s2 = cos3*sin2 >> 15
        mov     eax, [rbp - 48]
        imul    dword [rbp - 36]
        shrd    eax, edx, 15
        mov     [rbp - 60], eax

        ; matrix[1] = -(c3s2*sin1 >> 15) - s3c1
        mov     eax, [rbp - 60]
        imul    dword [rbp - 28]
        shrd    eax, edx, 15
        neg     eax
        sub     eax, [rbp - 52]
        mov     [rdi + 4], eax
        ; matrix[2] = (c3s2*cos1 >> 15) - s3s1
        mov     eax, [rbp - 60]
        imul    dword [rbp - 32]
        shrd    eax, edx, 15
        sub     eax, [rbp - 56]
        mov     [rdi + 8], eax
        ; matrix[4] = (cos3*cos1 >> 15) - (s3s1*sin2 >> 15)
        mov     eax, [rbp - 56]
        imul    dword [rbp - 36]
        shrd    eax, edx, 15
        mov     ebx, eax
        mov     eax, [rbp - 48]
        imul    dword [rbp - 32]
        shrd    eax, edx, 15
        sub     eax, ebx
        mov     [rdi + 16], eax
        ; matrix[7] = -(cos2*sin1 >> 15)
        mov     eax, [rbp - 40]
        imul    dword [rbp - 28]
        shrd    eax, edx, 15
        neg     eax
        mov     [rdi + 28], eax
        ; matrix[8] = cos2*cos1 >> 15
        mov     eax, [rbp - 40]
        imul    dword [rbp - 32]
        shrd    eax, edx, 15
        mov     [rdi + 32], eax
        ; matrix[5] = (s3c1*sin2 >> 15) + (cos3*sin1 >> 15)
        mov     eax, [rbp - 52]
        imul    dword [rbp - 36]
        shrd    eax, edx, 15
        mov     ebx, eax
        mov     eax, [rbp - 48]
        imul    dword [rbp - 28]
        shrd    eax, edx, 15
        add     eax, ebx
        mov     [rdi + 20], eax

        ; ab1..3 = low32 of the respective unshifted products
        mov     eax, [rdi + 0]
        imul    dword [rdi + 4]
        mov     [rdi + ROT_AB1], eax
        mov     eax, [rdi + 12]
        imul    dword [rdi + 16]
        mov     [rdi + ROT_AB2], eax
        mov     eax, [rdi + 24]
        imul    dword [rdi + 28]
        mov     [rdi + ROT_AB3], eax

        add     rsp, 0x48
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; void vk_engine_rotate_vertices_q15_v1(int32_t* xyz, int32_t count,
;                                        const int32_t rotation[12])
global vk_engine_rotate_vertices_q15_v1
vk_engine_rotate_vertices_q15_v1:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x28                    ; aligned leaf frame
        mov     rsi, rcx
        mov     ecx, edx
        mov     rdi, r8
        test    ecx, ecx
        jle     .vertices_done
.vertices_loop:
        mov     eax, [rsi]
        mov     ebx, [rsi + 4]
        imul    ebx
        mov     r12d, eax                    ; low32(x*y)

        mov     eax, [rsi]
        mov     ebx, [rsi + 4]
        add     eax, [rdi + 4]
        add     ebx, [rdi + 0]
        imul    ebx
        sub     eax, r12d
        sub     eax, [rdi + ROT_AB1]
        sar     eax, 15
        mov     ebx, eax
        mov     eax, [rsi + 8]
        imul    dword [rdi + 8]
        sar     eax, 15
        add     ebx, eax

        mov     eax, [rsi]
        mov     r13d, [rsi + 4]
        add     eax, [rdi + 16]
        add     r13d, [rdi + 12]
        imul    r13d
        sub     eax, r12d
        sub     eax, [rdi + ROT_AB2]
        sar     eax, 15
        mov     r13d, eax
        mov     eax, [rsi + 8]
        imul    dword [rdi + 20]
        sar     eax, 15
        add     r13d, eax

        mov     eax, [rsi]
        mov     r14d, [rsi + 4]
        add     eax, [rdi + 28]
        add     r14d, [rdi + 24]
        imul    r14d
        sub     eax, r12d
        sub     eax, [rdi + ROT_AB3]
        sar     eax, 15
        mov     r14d, eax
        mov     eax, [rsi + 8]
        imul    dword [rdi + 32]
        sar     eax, 15
        add     r14d, eax

        mov     [rsi], ebx
        mov     [rsi + 4], r13d
        mov     [rsi + 8], r14d
        add     rsi, 12
        dec     ecx
        jnz     .vertices_loop
.vertices_done:
        add     rsp, 0x28
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; void vk_engine_rotate_normals_xy_q15_v1(int32_t* xyz, int32_t count,
;                                          const int32_t rotation[12])
; Legacy normal records are 3 dwords: update x/y and retain z.
global vk_engine_rotate_normals_xy_q15_v1
vk_engine_rotate_normals_xy_q15_v1:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x28
        mov     rsi, rcx
        mov     ecx, edx
        mov     rdi, r8
        test    ecx, ecx
        jle     .normals_done
.normals_loop:
        mov     eax, [rsi]
        mov     ebx, [rsi + 4]
        imul    ebx
        mov     r12d, eax

        mov     eax, [rsi]
        mov     ebx, [rsi + 4]
        add     eax, [rdi + 4]
        add     ebx, [rdi + 0]
        imul    ebx
        sub     eax, r12d
        sub     eax, [rdi + ROT_AB1]
        sar     eax, 15
        mov     ebx, eax
        mov     eax, [rsi + 8]
        imul    dword [rdi + 8]
        sar     eax, 15
        add     ebx, eax

        mov     eax, [rsi]
        mov     r13d, [rsi + 4]
        add     eax, [rdi + 16]
        add     r13d, [rdi + 12]
        imul    r13d
        sub     eax, r12d
        sub     eax, [rdi + ROT_AB2]
        sar     eax, 15
        mov     r13d, eax
        mov     eax, [rsi + 8]
        imul    dword [rdi + 20]
        sar     eax, 15
        add     r13d, eax

        mov     [rsi], ebx
        mov     [rsi + 4], r13d
        add     rsi, 12
        dec     ecx
        jnz     .normals_loop
.normals_done:
        add     rsp, 0x28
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
