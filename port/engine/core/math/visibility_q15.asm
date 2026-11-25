; Engine.Core camera-space depth/visibility kernel.
; All camera and output storage plus the selected CPU backend are explicit.

BITS 64
DEFAULT REL

%include "engine_math_abi.inc"

section .text

; void vk_engine_visibility_q15_v1(const int32_t* world_xyz, int32_t count,
;                                  const int32_t camera_position_xyz[3],
;                                  const int32_t camera_matrix[16],
;                                  int32_t* depth_out, uint8_t* visible_out,
;                                  int32_t backend)
; Win64 stack arguments: depth_out=[rsp+28h], visible_out=[rsp+30h],
; backend=[rsp+38h]. Internal scalar/AVX code shares a private register ABI.
global vk_engine_visibility_q15_v1
vk_engine_visibility_q15_v1:
        test    edx, edx
        jle     .empty
        cmp     dword [rsp + 0x38], VK_ENGINE_CPU_BACKEND_AVX2
        jne     .scalar_entry
        cmp     edx, 4
        jb      .scalar_entry

        mov     r10, rcx                    ; world XYZ
        mov     r11d, edx                   ; remaining vertex count
        mov     rcx, r8                     ; camera position XYZ
        mov     rdx, r9                     ; camera matrix
        mov     r8, [rsp + 0x28]            ; depth output
        mov     r9, [rsp + 0x30]            ; visibility output
        jmp     .avx2_impl

.scalar_entry:
        mov     r10, rcx
        mov     r11d, edx
        mov     rcx, r8
        mov     rdx, r9
        mov     r8, [rsp + 0x28]
        mov     r9, [rsp + 0x30]
        jmp     .scalar_impl

.scalar_impl:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r14d, [rcx]                 ; camera X
        mov     r15d, [rcx + 4]             ; camera Y
        mov     ebx, [rcx + 8]              ; camera Z
        mov     rsi, r10                    ; world XYZ
        mov     rdi, r8                     ; depth output
        mov     r12, r9                     ; visibility output
        mov     r13, rdx                    ; camera matrix
        mov     ecx, r11d                   ; remaining count
        test    ecx, ecx
        jle     .scalar_done
.scalar_loop:
        mov     eax, [rsi]
        sub     eax, r14d
        imul    dword [r13 + 8]              ; matrix m13
        shrd    eax, edx, 15
        mov     ebp, eax

        mov     eax, [rsi + 4]
        sub     eax, r15d
        imul    dword [r13 + 24]             ; matrix m23
        shrd    eax, edx, 15
        add     ebp, eax

        mov     eax, [rsi + 8]
        sub     eax, ebx
        imul    dword [r13 + 40]             ; matrix m33
        shrd    eax, edx, 15
        add     ebp, eax

        mov     [rdi], ebp
        xor     eax, eax
        cmp     ebp, 1
        setge   al
        mov     [r12], al
        add     rsi, 12
        add     rdi, 4
        inc     r12
        dec     ecx
        jnz     .scalar_loop
.scalar_done:
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
.empty:
        ret

; Four camera-space depth values are accumulated as signed 64-bit products.
; Duplicated gather lanes place one vertex in every even dword lane consumed
; by VPMULDQ. The low dwords match the legacy SHRD/add wrap exactly. Only
; YMM0-YMM5 are used because Windows x64 preserves XMM6-XMM15.
.avx2_impl:
        vmovdqa ymm5, [rel visibility_xyz_indices]
.avx_block:
        cmp     r11d, 4
        jb      .avx_tail

        vpcmpeqd ymm4, ymm4, ymm4
        vpgatherdd ymm0, [r10 + ymm5*4], ymm4
        vpbroadcastd ymm4, [rcx]
        vpsubd  ymm0, ymm0, ymm4
        vpbroadcastd ymm4, [rdx + 8]
        vpmuldq ymm3, ymm0, ymm4
        vpsrlq  ymm3, ymm3, 15

        vpaddd  ymm5, ymm5, [rel visibility_index_one]
        vpcmpeqd ymm4, ymm4, ymm4
        vpgatherdd ymm1, [r10 + ymm5*4], ymm4
        vpbroadcastd ymm4, [rcx + 4]
        vpsubd  ymm1, ymm1, ymm4
        vpbroadcastd ymm4, [rdx + 24]
        vpmuldq ymm4, ymm1, ymm4
        vpsrlq  ymm4, ymm4, 15
        vpaddq  ymm3, ymm3, ymm4

        vpaddd  ymm5, ymm5, [rel visibility_index_one]
        vpcmpeqd ymm4, ymm4, ymm4
        vpgatherdd ymm2, [r10 + ymm5*4], ymm4
        vpbroadcastd ymm4, [rcx + 8]
        vpsubd  ymm2, ymm2, ymm4
        vpbroadcastd ymm4, [rdx + 40]
        vpmuldq ymm4, ymm2, ymm4
        vpsrlq  ymm4, ymm4, 15
        vpaddq  ymm3, ymm3, ymm4

        vmovdqa ymm5, [rel visibility_low_dwords]
        vpermd  ymm4, ymm5, ymm3
        vmovdqu [r8], xmm4
        vpxor   ymm0, ymm0, ymm0
        vpcmpgtd ymm0, ymm4, ymm0
        vpsrld  ymm0, ymm0, 31
        vpackssdw ymm0, ymm0, ymm0
        vpackuswb ymm0, ymm0, ymm0
        vmovd   eax, xmm0
        mov     [r9], eax

        add     r10, 48
        add     r8, 16
        add     r9, 4
        sub     r11d, 4
        vmovdqa ymm5, [rel visibility_xyz_indices]
        jmp     .avx_block
.avx_tail:
        vzeroupper
        test    r11d, r11d
        jz      .avx_done
        jmp     .scalar_impl
.avx_done:
        vzeroupper
        ret

section .rdata align=32
visibility_xyz_indices: dd 0, 0, 3, 3, 6, 6, 9, 9
visibility_index_one:   dd 1, 1, 1, 1, 1, 1, 1, 1
visibility_low_dwords:  dd 0, 2, 4, 6, 0, 0, 0, 0

section .note.GNU-stack noalloc noexec nowrite progbits
