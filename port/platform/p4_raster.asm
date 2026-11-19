; p4_raster.asm - exact, bounded x64 scan conversion for processorek Nevosolek (P4).
;
; This ports CODE/P4/P4.ASM:face's 16.16 edge walk and packed 8.8 UV
; increments. Arithmetic intentionally keeps the source's 32-bit wrap,
; 16-bit attribute updates, signed IDIV truncation, pixel coverage, and
; byte-wrapped palette-index writes. The 64-byte draw record remains unchanged.

BITS 64
DEFAULT REL

; ProcessorekNevosolekDrawArgs
%define ARG_XY       0
%define ARG_UV       24
%define ARG_TEXTURE  40
%define ARG_SCREEN   48
%define ARG_COLOR    56

; Locals are below the seven saved nonvolatile registers (rbp-0x38).
%define X1           -0x40
%define Y1           -0x44
%define X2           -0x48
%define Y2           -0x4c
%define X3           -0x50
%define Y3           -0x54
%define P1           -0x58
%define P2           -0x5c
%define P3           -0x60
%define DY1          -0x64
%define DY2          -0x68
%define DY3          -0x6c
%define DX1          -0x70
%define DX2          -0x74
%define PD1          -0x78
%define PD2          -0x7c
%define POM          -0x80
%define XS           -0x84
%define MEM           -0x88
%define STEP          -0x8c
%define ROW           -0x90
%define MIDROW        -0x94
%define SCREEN        -0xa0

global vk_processorek_nevosolek_draw_triangle
global vk_processorek_nevosolek_draw_triangle_asm

section .text

vk_processorek_nevosolek_draw_triangle:
vk_processorek_nevosolek_draw_triangle_asm:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x80

        ; Resolve the selector-era resources once at the triangle boundary.
        mov     r12, [rcx + ARG_TEXTURE]
        mov     rax, [rcx + ARG_SCREEN]
        mov     [rbp + SCREEN], rax
        mov     r8d, [rcx + ARG_COLOR]

        mov     eax, [rcx + 0]
        mov     [rbp + X1], eax
        mov     eax, [rcx + 4]
        mov     [rbp + Y1], eax
        mov     eax, [rcx + 8]
        mov     [rbp + X2], eax
        mov     eax, [rcx + 12]
        mov     [rbp + Y2], eax
        mov     eax, [rcx + 16]
        mov     [rbp + X3], eax
        mov     eax, [rcx + 20]
        mov     [rbp + Y3], eax
        mov     eax, [rcx + ARG_UV + 0]
        mov     [rbp + P1], eax
        mov     eax, [rcx + ARG_UV + 4]
        mov     [rbp + P2], eax
        mov     eax, [rcx + ARG_UV + 8]
        mov     [rbp + P3], eax

        ; Original stable Y ordering: y1 <= y2 <= y3.
        mov     eax, [rbp + Y1]
        cmp     dword [rbp + Y2], eax
        jge     .sort_13
        %macro SWAP_P4 2
                mov     eax, [rbp + %1]
                mov     edx, [rbp + %2]
                mov     [rbp + %1], edx
                mov     [rbp + %2], eax
        %endmacro
        SWAP_P4 X1, X2
        SWAP_P4 Y1, Y2
        SWAP_P4 P1, P2
.sort_13:
        mov     eax, [rbp + Y1]
        cmp     dword [rbp + Y3], eax
        jge     .sort_23
        SWAP_P4 X1, X3
        SWAP_P4 Y1, Y3
        SWAP_P4 P1, P3
.sort_23:
        mov     eax, [rbp + Y2]
        cmp     dword [rbp + Y3], eax
        jge     .sorted
        SWAP_P4 X2, X3
        SWAP_P4 Y2, Y3
        SWAP_P4 P2, P3
.sorted:
        ; CODE/P4/P4.ASM uses signed words for these viewport rejects.
        cmp     word [rbp + Y1], 199
        jge     .done
        cmp     word [rbp + Y3], 0
        jl      .done

        ; dy1/dy2/dy3 use the original zero-span fallback. pom selects the
        ; flat-top setup; horizontal attributes remain packed 16-bit deltas.
        mov     dword [rbp + POM], 0
        mov     eax, [rbp + Y2]
        sub     eax, [rbp + Y1]
        jnz     .dy1_ready
        mov     eax, 1
        mov     dword [rbp + POM], 1
.dy1_ready:
        mov     [rbp + DY1], eax
        mov     eax, [rbp + Y3]
        sub     eax, [rbp + Y2]
        jnz     .dy2_ready
        mov     eax, 1
.dy2_ready:
        mov     [rbp + DY2], eax
        mov     eax, [rbp + Y3]
        sub     eax, [rbp + Y1]
        jnz     .dy3_ready
        mov     eax, 1
.dy3_ready:
        mov     [rbp + DY3], eax

        ; Long-edge 16.16 slope and two signed, truncated 16-bit UV steps.
        mov     eax, [rbp + X3]
        sub     eax, [rbp + X1]
        shl     eax, 16
        cdq
        idiv    dword [rbp + DY3]
        mov     [rbp + DX2], eax

        movzx   ebx, word [rbp + P1]
        movzx   eax, word [rbp + P3]
        sub     eax, ebx
        cdq
        idiv    dword [rbp + DY3]
        movzx   eax, ax
        mov     [rbp + PD1], eax

        movzx   ebx, word [rbp + P1 + 2]
        movzx   eax, word [rbp + P3 + 2]
        sub     eax, ebx
        cdq
        idiv    dword [rbp + DY3]
        movzx   eax, ax
        mov     [rbp + PD2], eax

        cmp     dword [rbp + POM], 1
        jne     .non_flat_top
        mov     ax, word [rbp + X1]
        mov     word [rbp + POM], ax
        mov     eax, [rbp + X1]
        shl     eax, 16
        mov     [rbp + XS], eax
        mov     eax, [rbp + X2]
        shl     eax, 16
        mov     [rbp + X1], eax
        mov     eax, [rbp + P1]
        mov     [rbp + MEM], eax
        jmp     .edges_ready

.non_flat_top:
        mov     eax, [rbp + X2]
        sub     eax, [rbp + X1]
        shl     eax, 16
        cdq
        idiv    dword [rbp + DY1]
        mov     [rbp + DX1], eax

        mov     eax, [rbp + DY1]
        imul    dword [rbp + DX2]
        shr     eax, 16
        add     eax, [rbp + X1]
        mov     word [rbp + POM], ax

        mov     eax, [rbp + DY1]
        imul    dword [rbp + PD1]
        add     ax, word [rbp + P1]
        mov     word [rbp + MEM], ax
        mov     eax, [rbp + DY1]
        imul    dword [rbp + PD2]
        add     ax, word [rbp + P1 + 2]
        mov     word [rbp + MEM + 2], ax

        mov     eax, [rbp + X1]
        shl     eax, 16
        mov     [rbp + X1], eax
        mov     [rbp + XS], eax
.edges_ready:
        ; Keep the old linear row offsets for its middle-edge transition.
        mov     eax, [rbp + Y1]
        imul    eax, eax, 320
        mov     [rbp + ROW], eax
        mov     eax, [rbp + Y2]
        imul    eax, eax, 320
        mov     [rbp + MIDROW], eax

        ; The original bottom is exclusive and clamps to row 199.
        cmp     dword [rbp + Y3], 199
        jl      .bottom_ready
        sub     dword [rbp + Y3], 199
        mov     eax, [rbp + Y3]
        sub     dword [rbp + DY3], eax
.bottom_ready:
        cmp     dword [rbp + DY3], 0
        jle     .done

        ; Swap packed UV words as the original mapper does before scanning.
        mov     eax, [rbp + P1]
        rol     eax, 16
        mov     [rbp + P1], eax

        ; Horizontal packed-UV delta is computed once from the source's middle
        ; edge width. Zero is changed to one; negative width selects right-left.
        movzx   ebx, word [rbp + X2]
        sub     bx, word [rbp + POM]
        xor     r14d, r14d
        test    bx, bx
        jnz     .width_nonzero
        inc     bx
.width_nonzero:
        test    bx, 0x8000
        jz      .width_positive
        mov     r14d, 1
        neg     bx
.width_positive:
        movzx   ebx, bx
        xor     esi, esi
        movzx   ecx, word [rbp + MEM]
        movzx   eax, word [rbp + P2]
        sub     eax, ecx
        cdq
        idiv    ebx
        mov     si, ax
        shl     esi, 16
        movzx   ecx, word [rbp + MEM + 2]
        movzx   eax, word [rbp + P2 + 2]
        sub     eax, ecx
        cdq
        idiv    ebx
        mov     si, ax
        mov     [rbp + STEP], esi

        ; Advance invisible negative rows in closed form. The middle slope
        ; changes before row y2's increment, so split the jump at that row.
        mov     eax, [rbp + ROW]
        test    eax, eax
        jns     .visible_start
        mov     eax, [rbp + Y1]
        neg     eax
        cmp     eax, [rbp + DY3]
        jae     .done
        mov     r15d, eax
        mov     eax, [rbp + Y2]
        sub     eax, [rbp + Y1]
        cmp     r15d, eax
        jbe     .skip_upper_only

        ; First reach y2 with the upper slope.
        mov     ecx, eax
        mov     eax, [rbp + DX1]
        imul    eax, ecx
        add     dword [rbp + X1], eax

        ; Then apply the lower slope for each skipped row at/after y2.
        mov     eax, [rbp + X3]
        sub     eax, [rbp + X2]
        shl     eax, 16
        cdq
        idiv    dword [rbp + DY2]
        mov     [rbp + DX1], eax
        mov     ecx, r15d
        sub     ecx, [rbp + Y2]
        add     ecx, [rbp + Y1]
        mov     eax, [rbp + DX1]
        imul    eax, ecx
        add     dword [rbp + X1], eax
        jmp     .skip_common

.skip_upper_only:
        mov     eax, [rbp + DX1]
        imul    eax, r15d
        add     dword [rbp + X1], eax
.skip_common:
        mov     eax, [rbp + DX2]
        imul    eax, r15d
        add     dword [rbp + XS], eax
        mov     eax, [rbp + PD2]
        imul    eax, r15d
        add     word [rbp + P1], ax
        mov     eax, [rbp + PD1]
        imul    eax, r15d
        add     word [rbp + P1 + 2], ax
        sub     dword [rbp + DY3], r15d
        xor     eax, eax
        mov     [rbp + ROW], eax
        cmp     dword [rbp + DY3], 0
        jle     .done

.visible_start:
        mov     rax, [rbp + SCREEN]
        mov     ecx, [rbp + ROW]
        add     rax, rcx
        mov     r13, rax                 ; current framebuffer row base
        mov     r15d, [rbp + DY3]

.row_loop:
        ; At y2 the source switches the short edge to the lower segment.
        mov     eax, [rbp + ROW]
        cmp     eax, [rbp + MIDROW]
        jne     .row_slope_ready
        mov     eax, [rbp + X3]
        sub     eax, [rbp + X2]
        shl     eax, 16
        cdq
        idiv    dword [rbp + DY2]
        mov     [rbp + DX1], eax
.row_slope_ready:
        test    r14d, r14d
        jnz     .draw_right_to_left

        ; Draw left-to-right: x_s is the left edge, x1 the right edge.
        movsx   r10d, word [rbp + XS + 2]
        movsx   r11d, word [rbp + X1 + 2]
        cmp     r10d, 320
        jge     .row_done
        cmp     r11d, 0
        jl      .row_done
        mov     edx, [rbp + P1]
        cmp     r10d, 0
        jge     .left_inside
        mov     ecx, r10d
        neg     ecx
        mov     eax, esi
        imul    eax, ecx
        add     edx, eax
        xor     r10d, r10d
.left_inside:
        cmp     r11d, 319
        jl      .right_inside
        mov     r11d, 319
.right_inside:
        mov     ecx, r11d
        sub     ecx, r10d
        jl      .row_done
        inc     ecx                     ; inclusive right endpoint
        lea     rdi, [r13 + r10]
.pixel_ltr:
        mov     eax, edx
        and     eax, 0x0000ff00          ; V integer -> address high byte
        mov     ebx, edx
        shr     ebx, 24                 ; U integer -> address low byte
        or      eax, ebx
        movzx   eax, byte [r12 + rax]
        add     al, r8b
        mov     [rdi], al
        add     edx, esi                ; packed 32-bit wrap is intentional
        inc     rdi
        dec     ecx
        jnz     .pixel_ltr
        jmp     .row_done

.draw_right_to_left:
        ; Draw right-to-left: x1 is the left edge, x_s the right edge.
        movsx   r10d, word [rbp + X1 + 2]
        movsx   r11d, word [rbp + XS + 2]
        cmp     r10d, 320
        jge     .row_done
        cmp     r11d, 0
        jl      .row_done
        mov     edx, [rbp + P1]
        cmp     r11d, 319
        jl      .right_start_inside
        mov     ecx, r11d
        sub     ecx, 319
        jnz     .right_start_steps
        inc     ecx                     ; source advances once at x=319
.right_start_steps:
        mov     eax, esi
        imul    eax, ecx
        add     edx, eax
        sub     r11d, ecx
.right_start_inside:
        cmp     r10d, 0
        jge     .left_start_inside
        xor     r10d, r10d
.left_start_inside:
        mov     ecx, r11d
        sub     ecx, r10d
        jl      .row_done
        inc     ecx                     ; inclusive left endpoint
        lea     rdi, [r13 + r11]
.pixel_rtl:
        mov     eax, edx
        and     eax, 0x0000ff00
        mov     ebx, edx
        shr     ebx, 24
        or      eax, ebx
        movzx   eax, byte [r12 + rax]
        add     al, r8b
        mov     [rdi], al
        add     edx, esi
        dec     rdi
        dec     ecx
        jnz     .pixel_rtl

.row_done:
        mov     eax, [rbp + DX1]
        add     dword [rbp + X1], eax
        mov     eax, [rbp + DX2]
        add     dword [rbp + XS], eax
        mov     ax, word [rbp + PD2]
        add     word [rbp + P1], ax
        mov     ax, word [rbp + PD1]
        add     word [rbp + P1 + 2], ax
        add     dword [rbp + ROW], 320
        add     r13, 320
        dec     r15d
        jnz     .row_loop

.done:
        add     rsp, 0x80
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
