; Bounded scalar INDEX8 sprite kernel shared by exact and reference builds.
; Pixel values, key comparisons, and modulo-256 offsets retain their legacy
; semantics. Clipping is resolved before forming either row pointer.

BITS 64
DEFAULT REL

%include "software_sprite_compositor.inc"

section .text
global voodka_indexed_sprite_blit_v1
global voodka_indexed_sprite_backend_v1

; Runtime selection is shared by exact and reference builds. SSE2 is the x64
; baseline; AVX2 is enabled only when both CPU and OS YMM state are present.
voodka_indexed_sprite_backend_v1:
        movzx   eax, byte [rel sprite_backend]
        test    eax, eax
        jnz     .backend_return
        push    rbx
        xor     eax, eax
        cpuid
        cmp     eax, 7
        jb      .backend_sse2
        mov     eax, 1
        xor     ecx, ecx
        cpuid
        mov     r8d, ecx
        and     ecx, (1 << 27) | (1 << 28) ; OSXSAVE and AVX
        cmp     ecx, (1 << 27) | (1 << 28)
        jne     .backend_sse2
        xor     ecx, ecx
        xgetbv
        and     eax, 6                     ; XMM + YMM state enabled
        cmp     eax, 6
        jne     .backend_sse2
        mov     eax, 7
        xor     ecx, ecx
        cpuid
        test    ebx, (1 << 5)              ; AVX2
        jz      .backend_sse2
        mov     r10d, VOODKA_SPRITE_SIMD_BACKEND_AVX2
        jmp     .cache_backend
.backend_sse2:
        mov     r10d, VOODKA_SPRITE_SIMD_BACKEND_SSE2
.cache_backend:
        xor     eax, eax
        lock cmpxchg byte [rel sprite_backend], r10b
        movzx   eax, byte [rel sprite_backend]
        pop     rbx
.backend_return:
        ret

voodka_indexed_sprite_blit_v1:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15

        test    rcx, rcx
        jz      .invalid
        mov     r12, rcx
        cmp     byte [rel sprite_backend], 0
        jne     .backend_ready
        sub     rsp, 0x28                    ; aligned call + Win64 shadow space
        call    voodka_indexed_sprite_backend_v1
        add     rsp, 0x28
.backend_ready:
        cmp     dword [r12 + LSB1_SIZE], LSB1_BYTES
        jne     .invalid
        cmp     dword [r12 + LSB1_VERSION], 1
        jne     .invalid
        cmp     qword [r12 + LSB1_SOURCE], 0
        je      .invalid
        cmp     qword [r12 + LSB1_TARGET], 0
        je      .invalid
        cmp     dword [r12 + LSB1_RESERVED], 0
        jne     .invalid
        cmp     dword [r12 + LSB1_RESERVED1], 0
        jne     .invalid
        cmp     dword [r12 + LSB1_KEY_MODE], SPRITE_ALPHA_COLOR_KEY
        ja      .invalid
        cmp     dword [r12 + LSB1_KEY_MODE], SPRITE_ALPHA_COLOR_KEY
        jne     .key_valid
        cmp     dword [r12 + LSB1_KEY_INDEX], 255
        ja      .invalid
.key_valid:
        cmp     dword [r12 + LSB1_INDEX_OPERATION], SPRITE_INDEX_ADD_OFFSET
        ja      .invalid

        mov     eax, [r12 + LSB1_SOURCE_WIDTH]
        test    eax, eax
        jz      .invalid
        cmp     eax, 0x7fffffff
        ja      .invalid
        cmp     eax, [r12 + LSB1_SOURCE_STRIDE]
        ja      .invalid
        mov     eax, [r12 + LSB1_SOURCE_HEIGHT]
        test    eax, eax
        jz      .invalid
        cmp     eax, 0x7fffffff
        ja      .invalid
        mov     eax, [r12 + LSB1_TARGET_WIDTH]
        test    eax, eax
        jz      .invalid
        cmp     eax, 0x7fffffff
        ja      .invalid
        cmp     eax, [r12 + LSB1_TARGET_STRIDE]
        ja      .invalid
        mov     eax, [r12 + LSB1_TARGET_HEIGHT]
        test    eax, eax
        jz      .invalid
        cmp     eax, 0x7fffffff
        ja      .invalid

        ; Check (height - 1) * stride + width <= declared source extent.
        mov     eax, [r12 + LSB1_SOURCE_HEIGHT]
        dec     eax
        mov     ecx, [r12 + LSB1_SOURCE_STRIDE]
        mul     rcx
        test    rdx, rdx
        jnz     .invalid
        mov     ecx, [r12 + LSB1_SOURCE_WIDTH]
        add     rax, rcx
        jc      .invalid
        cmp     rax, [r12 + LSB1_SOURCE_BYTES]
        ja      .invalid

        ; Check the same extent for the writable destination view.
        mov     eax, [r12 + LSB1_TARGET_HEIGHT]
        dec     eax
        mov     ecx, [r12 + LSB1_TARGET_STRIDE]
        mul     rcx
        test    rdx, rdx
        jnz     .invalid
        mov     ecx, [r12 + LSB1_TARGET_WIDTH]
        add     rax, rcx
        jc      .invalid
        cmp     rax, [r12 + LSB1_TARGET_BYTES]
        ja      .invalid

        ; All declared views must fit in the process address space, and the
        ; source must not overlap the writable target. These checks happen
        ; before either pointer is offset by a clipped coordinate.
        mov     r8, [r12 + LSB1_SOURCE]
        mov     r9, [r12 + LSB1_TARGET]
        mov     rax, r8
        add     rax, [r12 + LSB1_SOURCE_BYTES]
        jc      .invalid
        mov     rdx, r9
        add     rdx, [r12 + LSB1_TARGET_BYTES]
        jc      .invalid
        cmp     r8, rdx
        jae     .ranges_disjoint
        cmp     r9, rax
        jae     .ranges_disjoint
        jmp     .invalid
.ranges_disjoint:

        ; Destination X clip; retain left and span in volatile registers.
        movsxd  rax, dword [r12 + LSB1_DESTINATION_X]
        mov     edx, [r12 + LSB1_SOURCE_WIDTH]
        lea     rdx, [rax + rdx]
        test    rdx, rdx
        jle     .clipped
        mov     ecx, [r12 + LSB1_TARGET_WIDTH]
        cmp     rax, rcx
        jge     .clipped
        xor     r8d, r8d
        test    rax, rax
        jns     .x_left_ready
        jmp     .x_left_done
.x_left_ready:
        mov     r8, rax
.x_left_done:
        mov     r9d, [r12 + LSB1_TARGET_WIDTH]
        cmp     rdx, r9
        jle     .x_right_ready
        mov     rdx, r9
.x_right_ready:
        cmp     r8, rdx
        jge     .clipped
        sub     rdx, r8
        mov     r10d, edx

        ; Destination Y clip; top stays in R9, height in R11D.
        movsxd  rax, dword [r12 + LSB1_DESTINATION_Y]
        mov     edx, [r12 + LSB1_SOURCE_HEIGHT]
        lea     rdx, [rax + rdx]
        test    rdx, rdx
        jle     .clipped
        mov     ecx, [r12 + LSB1_TARGET_HEIGHT]
        cmp     rax, rcx
        jge     .clipped
        xor     r9d, r9d
        test    rax, rax
        jns     .y_top_ready
        jmp     .y_top_done
.y_top_ready:
        mov     r9, rax
.y_top_done:
        mov     ecx, [r12 + LSB1_TARGET_HEIGHT]
        cmp     rdx, rcx
        jle     .y_bottom_ready
        mov     rdx, rcx
.y_bottom_ready:
        cmp     r9, rdx
        jge     .clipped
        sub     rdx, r9
        mov     r11d, edx

        ; Convert clipped logical coordinates to valid row pointers.
        mov     r13, [r12 + LSB1_SOURCE]
        mov     r14, [r12 + LSB1_TARGET]
        mov     r15d, [r12 + LSB1_SOURCE_STRIDE]
        mov     ebx, [r12 + LSB1_TARGET_STRIDE]

        movsxd  rax, dword [r12 + LSB1_DESTINATION_Y]
        mov     rcx, r9
        sub     rcx, rax
        mov     rax, rcx
        imul    rax, r15
        movsxd  rdx, dword [r12 + LSB1_DESTINATION_X]
        mov     rcx, r8
        sub     rcx, rdx
        add     rax, rcx
        add     r13, rax

        mov     rax, r9
        imul    rax, rbx
        add     rax, r8
        add     r14, rax
        mov     rsi, r13
        mov     rdi, r14

        ; Reuse caller-saved registers for key policy and byte offset.
        mov     r8d, [r12 + LSB1_KEY_MODE]
        mov     r9d, [r12 + LSB1_KEY_INDEX]
        mov     r13d, [r12 + LSB1_INDEX_OFFSET]
        xor     r14d, r14d                  ; 0 scalar, 16 SSE2, 32 AVX2
        cmp     r10d, 16
        jb      .row
        mov     r14d, 16
        mov     eax, r9d
        imul    eax, eax, 0x01010101
        movd    xmm2, eax
        pshufd  xmm2, xmm2, 0
        mov     eax, r13d
        imul    eax, eax, 0x01010101
        movd    xmm3, eax
        pshufd  xmm3, xmm3, 0
        cmp     byte [rel sprite_backend], VOODKA_SPRITE_SIMD_BACKEND_AVX2
        jne     .row
        cmp     r10d, 32
        jb      .row
        mov     r14d, 32
        mov     eax, r9d
        imul    eax, eax, 0x01010101
        vmovd   xmm5, eax
        vpbroadcastb ymm2, xmm5
        mov     eax, r13d
        imul    eax, eax, 0x01010101
        vmovd   xmm5, eax
        vpbroadcastb ymm3, xmm5
.row:
        mov     ecx, r10d
        cmp     r14d, 32
        je      .vector256_dispatch
        cmp     r14d, 16
        je      .sse_row
        jmp     .scalar_tail
.vector256_dispatch:
        cmp     r8d, SPRITE_ALPHA_COLOR_KEY
        je      .vector256_key
        cmp     dword [r12 + LSB1_INDEX_OPERATION], SPRITE_INDEX_ADD_OFFSET
        je      .vector256_add
.vector256_copy:
        vmovdqu ymm0, [rsi]
        vmovdqu [rdi], ymm0
        add     rsi, 32
        add     rdi, 32
        sub     ecx, 32
        cmp     ecx, 32
        jae     .vector256_copy
        jmp     .sse_row
.vector256_add:
        vmovdqu ymm0, [rsi]
        vpaddb  ymm0, ymm0, ymm3
        vmovdqu [rdi], ymm0
        add     rsi, 32
        add     rdi, 32
        sub     ecx, 32
        cmp     ecx, 32
        jae     .vector256_add
        jmp     .sse_row
.vector256_key:
        cmp     dword [r12 + LSB1_INDEX_OPERATION], SPRITE_INDEX_ADD_OFFSET
        je      .vector256_key_add
.vector256_key_copy:
        vmovdqu ymm0, [rsi]
        vpcmpeqb ymm1, ymm0, ymm2
        vmovdqu ymm4, [rdi]
        vpand   ymm4, ymm4, ymm1
        vpandn  ymm1, ymm1, ymm0
        vpor    ymm1, ymm1, ymm4
        vmovdqu [rdi], ymm1
        add     rsi, 32
        add     rdi, 32
        sub     ecx, 32
        cmp     ecx, 32
        jae     .vector256_key_copy
        jmp     .sse_row
.vector256_key_add:
        vmovdqu ymm0, [rsi]
        vpcmpeqb ymm1, ymm0, ymm2
        vpaddb  ymm0, ymm0, ymm3
        vmovdqu ymm4, [rdi]
        vpand   ymm4, ymm4, ymm1
        vpandn  ymm1, ymm1, ymm0
        vpor    ymm1, ymm1, ymm4
        vmovdqu [rdi], ymm1
        add     rsi, 32
        add     rdi, 32
        sub     ecx, 32
        cmp     ecx, 32
        jae     .vector256_key_add
.sse_row:
        cmp     ecx, 16
        jb      .scalar_tail
        cmp     r8d, SPRITE_ALPHA_COLOR_KEY
        je      .vector_key
        cmp     dword [r12 + LSB1_INDEX_OPERATION], SPRITE_INDEX_ADD_OFFSET
        je      .vector_add
.vector_copy:
        movdqu  xmm0, [rsi]
        movdqu  [rdi], xmm0
        add     rsi, 16
        add     rdi, 16
        sub     ecx, 16
        cmp     ecx, 16
        jae     .vector_copy
        jmp     .scalar_tail
.vector_add:
        movdqu  xmm0, [rsi]
        paddb   xmm0, xmm3
        movdqu  [rdi], xmm0
        add     rsi, 16
        add     rdi, 16
        sub     ecx, 16
        cmp     ecx, 16
        jae     .vector_add
        jmp     .scalar_tail
.vector_key:
        cmp     dword [r12 + LSB1_INDEX_OPERATION], SPRITE_INDEX_ADD_OFFSET
        je      .vector_key_add
.vector_key_copy:
        movdqu  xmm0, [rsi]
        movdqa  xmm1, xmm0
        pcmpeqb xmm1, xmm2
        movdqu  xmm4, [rdi]
        pand    xmm4, xmm1
        pandn   xmm1, xmm0
        por     xmm1, xmm4
        movdqu  [rdi], xmm1
        add     rsi, 16
        add     rdi, 16
        sub     ecx, 16
        cmp     ecx, 16
        jae     .vector_key_copy
        jmp     .scalar_tail
.vector_key_add:
        movdqu  xmm0, [rsi]
        movdqa  xmm1, xmm0
        pcmpeqb xmm1, xmm2
        paddb   xmm0, xmm3
        movdqu  xmm4, [rdi]
        pand    xmm4, xmm1
        pandn   xmm1, xmm0
        por     xmm1, xmm4
        movdqu  [rdi], xmm1
        add     rsi, 16
        add     rdi, 16
        sub     ecx, 16
        cmp     ecx, 16
        jae     .vector_key_add
.scalar_tail:
        test    ecx, ecx
        jz      .row_done
.pixel:
        mov     al, [rsi]
        cmp     r8d, SPRITE_ALPHA_COLOR_KEY
        jne     .visible
        cmp     al, r9b
        je      .skip
.visible:
        cmp     dword [r12 + LSB1_INDEX_OPERATION], SPRITE_INDEX_ADD_OFFSET
        jne     .store
        add     al, r13b
.store:
        mov     [rdi], al
.skip:
        inc     rsi
        inc     rdi
        dec     ecx
        jnz     .pixel
.row_done:
        add     rsi, r15
        sub     rsi, r10
        add     rdi, rbx
        sub     rdi, r10
        dec     r11d
        jnz     .row
        mov     eax, SPRITE_STATUS_DRAWN
        jmp     .return

.clipped:
        mov     eax, SPRITE_STATUS_CLIPPED
        jmp     .return
.invalid:
        xor     eax, eax
.return:
        cmp     byte [rel sprite_backend], VOODKA_SPRITE_SIMD_BACKEND_AVX2
        jne     .return_scalar_state
        vzeroupper
.return_scalar_state:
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

section .bss align=1
sprite_backend: resb 1
