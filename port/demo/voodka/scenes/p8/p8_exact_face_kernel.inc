; ===================== face ==================================================
; Textured triangle rasterizer. Triangle/material records and the frame target
; come from the worker context. Uses bp (16-bit) as span counter, si = texel step (16.16),
; di = screen offset, cx = col like the original TASM.
; Texture and destination pointers are resolved once for each face.
global p8_exact_face_kernel
p8_exact_face_kernel:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        sub     rsp, 0x20
        mov     rax, [rbp + P8_FRAME]
        mov     r12, [rax + RF_CURRENT_TARGET]
        mov     r13, [rbp + P8_MATERIAL + RM_TEXTURE0]
        VK_SCANLINE_SORT3_Y_V1 1, \
            [rbp + P8_TRIANGLE + RT_XY + 0], [rbp + P8_TRIANGLE + RT_XY + 4], \
            [rbp + P8_TRIANGLE + RT_ATTR0 + 0], [rbp + P8_TRIANGLE + RT_ATTR0 + 0], \
            [rbp + P8_TRIANGLE + RT_XY + 8], [rbp + P8_TRIANGLE + RT_XY + 12], \
            [rbp + P8_TRIANGLE + RT_ATTR0 + 4], [rbp + P8_TRIANGLE + RT_ATTR0 + 4], \
            [rbp + P8_TRIANGLE + RT_XY + 16], [rbp + P8_TRIANGLE + RT_XY + 20], \
            [rbp + P8_TRIANGLE + RT_ATTR0 + 8], [rbp + P8_TRIANGLE + RT_ATTR0 + 8]
        cmp     word [rbp + P8_TRIANGLE + RT_XY + 4], y2_max-1
        jge     .sk
        cmp     word [rbp + P8_TRIANGLE + RT_XY + 20], y2_min
        jl      .sk
        VK_SCANLINE_EDGE_SETUP_V1 1, \
            rbp + P8_TRIANGLE + RT_XY + 0, rbp + P8_TRIANGLE + RT_XY + 4, \
            rbp + P8_TRIANGLE + RT_ATTR0 + 0, rbp + P8_TRIANGLE + RT_ATTR0 + 0, \
            rbp + P8_TRIANGLE + RT_XY + 8, rbp + P8_TRIANGLE + RT_XY + 12, \
            rbp + P8_TRIANGLE + RT_ATTR0 + 4, rbp + P8_TRIANGLE + RT_ATTR0 + 4, \
            rbp + P8_TRIANGLE + RT_XY + 16, rbp + P8_TRIANGLE + RT_XY + 20, \
            rbp + P8_TRIANGLE + RT_ATTR0 + 8, rbp + P8_TRIANGLE + RT_ATTR0 + 8, \
            rbp + P8_DY1, rbp + P8_DY2, rbp + P8_DY3, rbp + P8_DX1, rbp + P8_DX2, \
            rbp + P8_PD1, rbp + P8_PD2, rbp + P8_PD1, rbp + P8_PD2, \
            rbp + P8_POM, rbp + P8_XS, rbp + P8_MEM, rbp + P8_MEM
        mov     eax, [rbp + P8_TRIANGLE + RT_XY + 4]
        imul    eax, 320
        mov     [rbp + P8_TRIANGLE + RT_XY + 4], eax
        mov     eax, [rbp + P8_TRIANGLE + RT_XY + 12]
        imul    eax, 320
        mov     [rbp + P8_TRIANGLE + RT_XY + 12], eax
        mov     ax, word [rbp + P8_TRIANGLE + RT_ATTR0 + 0]
        xchg    word [rbp + P8_TRIANGLE + RT_ATTR0 + 2], ax
        mov     word [rbp + P8_TRIANGLE + RT_ATTR0 + 0], ax
        cmp     dword [rbp + P8_TRIANGLE + RT_XY + 20], y2_max-1
        jl      .no_da
        sub     dword [rbp + P8_TRIANGLE + RT_XY + 20], y2_max-1
        mov     eax, [rbp + P8_TRIANGLE + RT_XY + 20]
        sub     [rbp + P8_DY3], eax
.no_da:
        xor     ebx, ebx
        mov     bx, word [rbp + P8_TRIANGLE + RT_XY + 8]
        sub     bx, word [rbp + P8_POM]
        jnz     .okay
        inc     bx
.okay:
        jg      .norm
        neg     bx
        VK_SCANLINE_PACKED_UV_STEP_V1 \
            word [rbp + P8_MEM], word [rbp + P8_MEM + 2], \
            word [rbp + P8_TRIANGLE + RT_ATTR0 + 4], \
            word [rbp + P8_TRIANGLE + RT_ATTR0 + 6], ebx, si, esi
        mov     cx, word [rbp + P8_MATERIAL + RM_COLOR_OFFSET]
.draw_1:
        mov     ebx, [rbp + P8_TRIANGLE + RT_XY + 4]
        cmp     [rbp + P8_TRIANGLE + RT_XY + 12], ebx
        jne     .no_1
        mov     eax, [rbp + P8_TRIANGLE + RT_XY + 16]
        sub     eax, [rbp + P8_TRIANGLE + RT_XY + 8]
        shl     eax, 16
        cdq
        idiv    dword [rbp + P8_DY2]
        mov     [rbp + P8_DX1], eax
.no_1:
        cmp     ebx, y2_min*320
        jl      .go_1
        movsx   edi, word [rbp + P8_TRIANGLE + RT_XY + 2]
        movsx   r14d, word [rbp + P8_XS + 2]
        cmp     edi, x2_max
        jge     .go_1
        cmp     r14d, x2_min
        jl      .go_1
        mov     edx, dword [rbp + P8_TRIANGLE + RT_ATTR0 + 0]
        cmp     r14d, x2_max-1
        jl      .no_c3
.add_2:
        add     edx, esi
        dec     r14d
        cmp     r14d, x2_max-1
        jg      .add_2
.no_c3:
        cmp     edi, x2_min
        jge     .no_c4
        mov     edi, x2_min
.no_c4:
        sub     r14d, edi
        jl      .go_1
        add     edi, r14d
        add     edi, [rbp + P8_TRIANGLE + RT_XY + 4]
        inc     r14d
.fo_1:
        mov     bl, dh
        shld    ebx, edx, 8
        movzx   rbx, bx
        mov     al, [r13 + rbx]
        add     al, cl
        mov     r15d, edi
        mov     [r12 + r15], al
        dec     edi
        add     edx, esi
        dec     r14d
        jnz     .fo_1
.go_1:
        mov     eax, [rbp + P8_DX1]
        add     [rbp + P8_TRIANGLE + RT_XY + 0], eax
        mov     eax, [rbp + P8_DX2]
        add     [rbp + P8_XS], eax
        mov     ax, word [rbp + P8_PD2]
        add     word [rbp + P8_TRIANGLE + RT_ATTR0 + 0], ax
        mov     ax, word [rbp + P8_PD1]
        add     word [rbp + P8_TRIANGLE + RT_ATTR0 + 2], ax
        add     dword [rbp + P8_TRIANGLE + RT_XY + 4], 320
        dec     dword [rbp + P8_DY3]
        jne     .draw_1
.sk:
        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret
.norm:
        VK_SCANLINE_PACKED_UV_STEP_V1 \
            word [rbp + P8_MEM], word [rbp + P8_MEM + 2], \
            word [rbp + P8_TRIANGLE + RT_ATTR0 + 4], \
            word [rbp + P8_TRIANGLE + RT_ATTR0 + 6], ebx, si, esi
        mov     cx, word [rbp + P8_MATERIAL + RM_COLOR_OFFSET]
.draw_2:
        mov     ebx, [rbp + P8_TRIANGLE + RT_XY + 4]
        cmp     [rbp + P8_TRIANGLE + RT_XY + 12], ebx
        jne     .no_2
        mov     eax, [rbp + P8_TRIANGLE + RT_XY + 16]
        sub     eax, [rbp + P8_TRIANGLE + RT_XY + 8]
        shl     eax, 16
        cdq
        idiv    dword [rbp + P8_DY2]
        mov     [rbp + P8_DX1], eax
.no_2:
        cmp     ebx, y2_min*320
        jl      .go_2
        movsx   edi, word [rbp + P8_XS + 2]
        movsx   r14d, word [rbp + P8_TRIANGLE + RT_XY + 2]
        cmp     edi, x2_max
        jge     .go_2
        cmp     r14d, x2_min
        jl      .go_2
        mov     edx, dword [rbp + P8_TRIANGLE + RT_ATTR0 + 0]
        cmp     edi, x2_min
        jge     .no_c1
.add_1:
        add     edx, esi
        inc     edi
        jl      .add_1
.no_c1:
        cmp     r14d, x2_max-1
        jl      .no_c2
        mov     r14d, x2_max-1
.no_c2:
        sub     r14d, edi
        jl      .go_2
        add     edi, [rbp + P8_TRIANGLE + RT_XY + 4]
        inc     r14d
.fo_2:
        mov     bl, dh
        shld    ebx, edx, 8
        movzx   rbx, bx
        mov     al, [r13 + rbx]
        add     al, cl
        mov     r15d, edi
        mov     [r12 + r15], al
        inc     edi
        add     edx, esi
        dec     r14d
        jnz     .fo_2
.go_2:
        mov     eax, [rbp + P8_DX1]
        add     [rbp + P8_TRIANGLE + RT_XY + 0], eax
        mov     eax, [rbp + P8_DX2]
        add     [rbp + P8_XS], eax
        mov     ax, word [rbp + P8_PD2]
        add     word [rbp + P8_TRIANGLE + RT_ATTR0 + 0], ax
        mov     ax, word [rbp + P8_PD1]
        add     word [rbp + P8_TRIANGLE + RT_ATTR0 + 2], ax
        add     dword [rbp + P8_TRIANGLE + RT_XY + 4], 320
        dec     dword [rbp + P8_DY3]
        jne     .draw_2
        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret
