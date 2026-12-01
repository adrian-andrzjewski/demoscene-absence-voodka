; P3 exact dual-texture face rasterizer and packed interpolation helper.
; Included by the production scene object and isolated kernel tests.
%define p3_x_1       r12 + RT_XY + 0
%define p3_y_1       r12 + RT_XY + 4
%define p3_x_2       r12 + RT_XY + 8
%define p3_y_2       r12 + RT_XY + 12
%define p3_x_3       r12 + RT_XY + 16
%define p3_y_3       r12 + RT_XY + 20
%define p3_p_1       r12 + RT_ATTR0 + 0
%define p3_p_2       r12 + RT_ATTR0 + 4
%define p3_p_3       r12 + RT_ATTR0 + 8
%define p3_m_1       r12 + RT_ATTR1 + 0
%define p3_m_2       r12 + RT_ATTR1 + 4
%define p3_m_3       r12 + RT_ATTR1 + 8
%define p3_x_s       r15 + P3_XS
%define p3_dx_1      r15 + P3_DX1
%define p3_dy_1      r15 + P3_DY1
%define p3_dx_2      r15 + P3_DX2
%define p3_dy_2      r15 + P3_DY2
%define p3_dy_3      r15 + P3_DY3
%define p3_pd_1      r15 + P3_PD1
%define p3_md_1      r15 + P3_MD1
%define p3_pd_2      r15 + P3_PD2
%define p3_md_2      r15 + P3_MD2
%define p3_pom       r15 + P3_POM
%define p3_mem       r15 + P3_MEM
%define p3_f_pstep   r15 + P3_PSTEP
%define p3_f_estep   r15 + P3_ESTEP
global p3_exact_face_kernel
p3_exact_face_kernel:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x28

        mov     r12, rdx           ; immutable triangle record
        mov     r15, rcx
        add     r15, RW_SCRATCH + RWS_P3
        mov     rax, [rcx + RW_FRAME]
        mov     r9, [rax + RF_CURRENT_TARGET]
        mov     r13, [r8 + RM_TEXTURE0]
        mov     r14, [r8 + RM_TEXTURE1]

        VK_SCANLINE_SORT3_Y_V1 2, \
            [p3_x_1], [p3_y_1], [p3_p_1], [p3_m_1], \
            [p3_x_2], [p3_y_2], [p3_p_2], [p3_m_2], \
            [p3_x_3], [p3_y_3], [p3_p_3], [p3_m_3]
        cmp     word [p3_y_1], y2_max-1
        jge     .sk
        cmp     word [p3_y_3], y2_min
        jl      .sk
        VK_SCANLINE_EDGE_SETUP_V1 2, \
            p3_x_1, p3_y_1, p3_p_1, p3_m_1, \
            p3_x_2, p3_y_2, p3_p_2, p3_m_2, \
            p3_x_3, p3_y_3, p3_p_3, p3_m_3, \
            p3_dy_1, p3_dy_2, p3_dy_3, p3_dx_1, p3_dx_2, \
            p3_pd_1, p3_pd_2, p3_md_1, p3_md_2, \
            p3_pom, p3_x_s, p3_mem, p3_mem + 4
        mov     eax, [p3_y_1]
        imul    eax, 320
        mov     [p3_y_1], eax
        mov     eax, [p3_y_2]
        imul    eax, 320
        mov     [p3_y_2], eax
        mov     ax, word [p3_p_1]
        xchg    ax, word [p3_p_1+2]
        mov     word [p3_p_1], ax
        mov     ax, word [p3_m_1]
        xchg    ax, word [p3_m_1+2]
        mov     word [p3_m_1], ax

        cmp     dword [p3_y_3], y2_max-1
        jl      .no_da
        sub     dword [p3_y_3], y2_max-1
        mov     eax, [p3_y_3]
        mov     ebx, [p3_dy_3]
        sub     ebx, eax
        mov     [p3_dy_3], ebx
.no_da:
        xor     ebx, ebx
        mov     bx, word [p3_x_2]
        sub     bx, word [p3_pom]
        jnz     .okay
        inc     bx
.okay:
        jg      .norm
        neg     bx
        call    p3_slope
        jmp     .draw_1
.norm:
        ; x_2 > pom: middle vertex is RIGHT of the long edge -> the span runs
        ; left->right (draw_2). The original has a second raster path here
        ; (draw_2 with its own a2/v3/v4 patch); the port used to fall back to
        ; draw_1, which misreads x_1 as the left edge and x_s as the right,
        ; so `sub ebp,edi` came out negative and EVERY row of these faces was
        ; skipped (roughly half the hero object's faces never drew).
        call    p3_slope
        jmp     .draw_2

.draw_1:
        mov     ebx, [p3_y_1]
        cmp     [p3_y_2], ebx
        jne     .no_1
        mov     eax, [p3_x_3]
        sub     eax, [p3_x_2]
        shl     eax, 16
        cdq
        idiv    dword [p3_dy_2]
        mov     [p3_dx_1], eax
.no_1:
        cmp     ebx, y2_min*320
        jl      .go_1
        ; signed 16-bit edge reads like the original `mov di,w x_1+2` /
        ; `mov bp,w x_s+2` (movsx, not movzx): a left edge off-screen-LEFT has
        ; a negative integer part, which the signed compare keeps in the row
        ; (clamped to 0 below); movzx turned it into ~65000 and `je .go_1`
        ; dropped the whole row - visible missing geometry on the left side.
        movsx   edi, word [p3_x_1+2]
        movsx   ebp, word [p3_x_s+2]
        cmp     edi, x2_max
        jge     .go_1
        cmp     ebp, x2_min
        jl      .go_1
        mov     edx, dword [p3_p_1]
        mov     ecx, dword [p3_m_1]
        cmp     ebp, x2_max-1
        jl      .no_c3
.add_2:
        add     edx, [p3_f_pstep]
        add     ecx, [p3_f_estep]
        dec     ebp
        cmp     ebp, x2_max-1
        jg      .add_2
.no_c3:
        cmp     edi, x2_min
        jge     .no_c4
        mov     edi, x2_min
.no_c4:
        sub     ebp, edi
        jl      .go_1
        add     edi, ebp
        add     edi, [p3_y_1]
        inc     ebp
.fo_1:
        ; original fo_1/fo_2 (P3.ASM:1055/1168): al = lgmap[edx>>16] (es),
        ; ah = map[ecx>>16] (fs), sum -> screen. The port had these swapped
        ; (map sampled by the p/n_rot coordinate, lgmap by the m/pos
        ; coordinate), which changed the color of every shaded tunnel face.
        ; es = lgmap base is r14 (gsq), fs = map base is r13 (fsq).
        mov     bl, dh
        shld    ebx, edx, 8
        movzx   ebx, bx
        movzx   r8d, byte [r14 + rbx]    ; lgmap (es) sampled by p (edx)
        mov     bl, ch
        shld    ebx, ecx, 8
        movzx   ebx, bx
        movzx   eax, byte [r13 + rbx]    ; map (fs) sampled by m (ecx)
        add     al, r8b
        mov     r10, rdi
        mov     byte [r9 + r10], al
        dec     edi
        add     edx, [p3_f_pstep]
        add     ecx, [p3_f_estep]
        dec     ebp
        jnz     .fo_1
.go_1:
        mov     eax, [p3_dx_1]
        add     [p3_x_1], eax
        mov     eax, [p3_dx_2]
        add     [p3_x_s], eax
        mov     ax, word [p3_pd_2]
        add     word [p3_p_1], ax
        mov     ax, word [p3_pd_1]
        add     word [p3_p_1+2], ax
        mov     ax, word [p3_md_2]
        add     word [p3_m_1], ax
        mov     ax, word [p3_md_1]
        add     word [p3_m_1+2], ax
        add     dword [p3_y_1], 320
        dec     dword [p3_dy_3]
        jne     .draw_1
        jmp     .sk

; -------------------------------------------------------------- draw_2 ------
; Positive-span path (x_2 > pom): middle vertex is right of the long edge.
; Faithful port of the original draw_2 (P3.ASM:1106-1167). Here the LEFT edge
; is the v1->v3 interpolant x_s and the RIGHT edge is x_1 (v1->v2->v3), so:
;   .add_1  virtually scans the left edge inward while it is off-screen left,
;           stepping the texture so it stays aligned at x=0;
;   .fo_2   fills the span left->right (inc edi) from x_s to x_1.
; Both draw paths share the slope computed by p3_slope (f_pstep/f_estep) and
; the same per-row interpolant advance; the original kept two code copies only
; because the slope immediates/screen base were self-modifying.
; ABI: same 8-push prologue as face - so .sk (shared exit) is reachable.
.draw_2:
        mov     ebx, [p3_y_1]
        cmp     [p3_y_2], ebx
        jne     .no_2
        mov     eax, [p3_x_3]
        sub     eax, [p3_x_2]
        shl     eax, 16
        cdq
        idiv    dword [p3_dy_2]
        mov     [p3_dx_1], eax
.no_2:
        cmp     ebx, y2_min*320
        jl      .go_2
        movsx   edi, word [p3_x_s+2]
        movsx   ebp, word [p3_x_1+2]
        cmp     edi, x2_max
        jge     .go_2
        cmp     ebp, x2_min
        jl      .go_2
        mov     edx, dword [p3_p_1]
        mov     ecx, dword [p3_m_1]
        cmp     edi, x2_min
        jge     .no_c1
.add_1:
        ; virtual scan: step texture while the left edge is off-screen left
        add     edx, [p3_f_pstep]
        add     ecx, [p3_f_estep]
        inc     edi
        cmp     edi, x2_min
        jl      .add_1
.no_c1:
        cmp     ebp, x2_max-1
        jl      .no_c2
        mov     ebp, x2_max-1
.no_c2:
        sub     ebp, edi
        jl      .go_2
        add     edi, [p3_y_1]
        inc     ebp
.fo_2:
        ; fo_2 (P3.ASM:1168): same sample order as fo_1 -
        ; al = lgmap[edx>>16] (es/r14), ah = map[ecx>>16] (fs/r13), sum -> screen.
        mov     bl, dh
        shld    ebx, edx, 8
        movzx   ebx, bx
        movzx   r8d, byte [r14 + rbx]    ; lgmap (es) sampled by p (edx)
        mov     bl, ch
        shld    ebx, ecx, 8
        movzx   ebx, bx
        movzx   eax, byte [r13 + rbx]    ; map (fs) sampled by m (ecx)
        add     al, r8b
        mov     r10, rdi
        mov     byte [r9 + r10], al
        inc     edi
        add     edx, [p3_f_pstep]
        add     ecx, [p3_f_estep]
        dec     ebp
        jnz     .fo_2
.go_2:
        mov     eax, [p3_dx_1]
        add     [p3_x_1], eax
        mov     eax, [p3_dx_2]
        add     [p3_x_s], eax
        mov     ax, word [p3_pd_2]
        add     word [p3_p_1], ax
        mov     ax, word [p3_pd_1]
        add     word [p3_p_1+2], ax
        mov     ax, word [p3_md_2]
        add     word [p3_m_1], ax
        mov     ax, word [p3_md_1]
        add     word [p3_m_1+2], ax
        add     dword [p3_y_1], 320
        dec     dword [p3_dy_3]
        jne     .draw_2
        jmp     .sk
.sk:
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
; p3_slope: compute f_pstep/f_estep from mem vs p_2/m_2 (ebx = span diff)
p3_slope:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r9
        sub     rsp, 0x20
        ; the original packs (first_slope<<16) | second_slope here; the port
        ; had an extra `shl esi,16` + `or esi,edi` that dropped the first
        ; slope and ORed a stale face offset into the sub-pixel step.
        VK_SCANLINE_PACKED_UV_STEP_V1 \
            word [p3_mem], word [p3_mem+2], \
            word [p3_p_2], word [p3_p_2+2], ebx, si, esi
        mov     [p3_f_pstep], esi
        ; same packing fix as f_pstep above.
        VK_SCANLINE_PACKED_UV_STEP_V1 \
            word [p3_mem+4], word [p3_mem+6], \
            word [p3_m_2], word [p3_m_2+2], ebx, bp, ebp
        mov     [p3_f_estep], ebp
        add     rsp, 0x20
        pop     r9
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

