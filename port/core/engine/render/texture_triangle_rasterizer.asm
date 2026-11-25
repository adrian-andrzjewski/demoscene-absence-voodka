; Texture-mapped indexed triangle rasterizer, ported from CODE/INC/TXTR.ASM.
;
; Translation notes:
;   - Original is flat 32-bit (no selectors); math kept 32-bit operand width.
;   - The scene adapter resolves legacy selectors into borrowed texture bases
;     before submission; this Engine routine has no selector-table dependency.
;   - Raster walk uses the same signed 16-bit fixed-point math and clipping
;     as the original; nothing is re-factored.
;   - Callee-saved regs: rbx/rsi/rdi (used) + r14/r15 (bases) are pushed.

BITS 64
DEFAULT REL

%include "render_state.inc"

x_min EQU 0
y_min EQU 0

section .text

; vk_tm_face(worker, triangle, material)
; Triangle and material inputs are immutable; all scan-conversion state lives
; in this worker's RWS_TXTR scratch slice.
global vk_tm_face
vk_tm_face:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x20

        mov     r12, rcx
        add     r12, RW_SCRATCH + RWS_TXTR
        mov     r13, rdx
        mov     rbx, r8
        mov     rax, [rcx + RW_FRAME]
        mov     r15, [rax + RF_BACKBUFFER]
        mov     r14, [rbx + RM_TEXTURE0]
        mov     r8d, [rax + RF_WIDTH]
        test    r8d, r8d
        jz      .sk
        cmp     r8d, 0x7fff
        ja      .sk
        mov     r9d, [rax + RF_HEIGHT]
        test    r9d, r9d
        jz      .sk
        cmp     r9d, 0x7fff
        ja      .sk
        mov     r10d, [rax + RF_PITCH]
        test    r10d, r10d
        js      .sk
        cmp     r10d, r8d
        jb      .sk
        mov     r11d, r8d
        dec     r11d                            ; inclusive right edge
        dec     r9d                             ; legacy inclusive bottom bound
        mov     eax, r9d
        imul    rax, r10
        cmp     rax, 0x7fffffff
        ja      .sk

        ; Copy the submitted triangle into private mutable scan state.
        mov     eax, [r13 + RT_XY + 0]
        mov     [r12 + TX_X1], eax
        mov     eax, [r13 + RT_XY + 4]
        mov     [r12 + TX_Y1], eax
        mov     eax, [r13 + RT_ATTR0 + 0]
        mov     [r12 + TX_P1], eax
        mov     eax, [r13 + RT_XY + 8]
        mov     [r12 + TX_X2], eax
        mov     eax, [r13 + RT_XY + 12]
        mov     [r12 + TX_Y2], eax
        mov     eax, [r13 + RT_ATTR0 + 4]
        mov     [r12 + TX_P2], eax
        mov     eax, [r13 + RT_XY + 16]
        mov     [r12 + TX_X3], eax
        mov     eax, [r13 + RT_XY + 20]
        mov     [r12 + TX_Y3], eax
        mov     eax, [r13 + RT_ATTR0 + 8]
        mov     [r12 + TX_P3], eax

        ; the original kept EDI/ESI high words zero across the raster (caller
        ; zero-extended them); reproduce that so partial-word fills are safe.
        xor     edi, edi
        xor     esi, esi
        xor     ebx, ebx

        mov     word [r12 + TX_POM], 0

        mov     eax, [r12 + TX_Y1]
        cmp     eax, [r12 + TX_Y2]
        jle     .pr_1

        mov     eax, [r12 + TX_X1]
        xchg    [r12 + TX_X2], eax
        mov     [r12 + TX_X1], eax
        mov     eax, [r12 + TX_Y1]
        xchg    [r12 + TX_Y2], eax
        mov     [r12 + TX_Y1], eax
        mov     eax, [r12 + TX_P1]
        xchg    [r12 + TX_P2], eax
        mov     [r12 + TX_P1], eax

.pr_1:  mov     eax, [r12 + TX_Y1]
        cmp     eax, [r12 + TX_Y3]
        jle     .pr_2

        mov     eax, [r12 + TX_X1]
        xchg    [r12 + TX_X3], eax
        mov     [r12 + TX_X1], eax
        mov     eax, [r12 + TX_Y1]
        xchg    [r12 + TX_Y3], eax
        mov     [r12 + TX_Y1], eax
        mov     eax, [r12 + TX_P1]
        xchg    [r12 + TX_P3], eax
        mov     [r12 + TX_P1], eax

.pr_2:  mov     eax, [r12 + TX_Y2]
        cmp     eax, [r12 + TX_Y3]
        jle     .pr_3

        mov     eax, [r12 + TX_X2]
        xchg    [r12 + TX_X3], eax
        mov     [r12 + TX_X2], eax
        mov     eax, [r12 + TX_Y2]
        xchg    [r12 + TX_Y3], eax
        mov     [r12 + TX_Y2], eax
        mov     eax, [r12 + TX_P2]
        xchg    [r12 + TX_P3], eax
        mov     [r12 + TX_P2], eax

.pr_3:  cmp     word [r12 + TX_Y1], r9w
        jge     .sk
        cmp     word [r12 + TX_Y3], y_min
        jl      .sk

        mov     eax, [r12 + TX_Y2]
        sub     eax, [r12 + TX_Y1]
        jne     .pr_4
        inc     eax
        mov     word [r12 + TX_POM], 1
.pr_4:  mov     [r12 + TX_DY1], eax

        mov     eax, [r12 + TX_Y3]
        sub     eax, [r12 + TX_Y2]
        jne     .pr_5
        inc     eax
.pr_5:  mov     [r12 + TX_DY2], eax

        mov     eax, [r12 + TX_Y3]
        sub     eax, [r12 + TX_Y1]
        jne     .pr_6
        inc     eax
.pr_6:  mov     [r12 + TX_DY3], eax

        mov     eax, [r12 + TX_X3]
        sub     eax, [r12 + TX_X1]
        shl     eax, 16
        cdq
        idiv    dword [r12 + TX_DY3]
        mov     [r12 + TX_DX2], eax

        movzx   ebx, word [r12 + TX_P1]
        movzx   eax, word [r12 + TX_P3]
        sub     eax, ebx
        cdq
        idiv    dword [r12 + TX_DY3]
        mov     [r12 + TX_PD1], ax

        movzx   ebx, word [r12 + TX_P1 + 2]
        movzx   eax, word [r12 + TX_P3 + 2]
        sub     eax, ebx
        cdq
        idiv    dword [r12 + TX_DY3]
        mov     [r12 + TX_PD2], ax

        cmp     word [r12 + TX_POM], 1
        jne     .no

        mov     eax, [r12 + TX_X1]
        mov     [r12 + TX_POM], ax
        shl     eax, 16
        mov     [r12 + TX_XS], eax
        mov     eax, [r12 + TX_X2]
        shl     eax, 16
        mov     [r12 + TX_X1], eax
        mov     eax, [r12 + TX_P1]
        mov     [r12 + TX_MEM], eax
        jmp     .go

.no:    mov     eax, [r12 + TX_X2]
        sub     eax, [r12 + TX_X1]
        shl     eax, 16
        cdq
        idiv    dword [r12 + TX_DY1]
        mov     [r12 + TX_DX1], eax

        mov     eax, [r12 + TX_DY1]
        imul    dword [r12 + TX_DX2]
        shr     eax, 16
        add     eax, [r12 + TX_X1]
        mov     [r12 + TX_POM], ax

        mov     eax, [r12 + TX_DY1]
        imul    dword [r12 + TX_PD1]
        add     ax, [r12 + TX_P1]
        mov     [r12 + TX_MEM], ax

        mov     eax, [r12 + TX_DY1]
        imul    dword [r12 + TX_PD2]
        add     ax, [r12 + TX_P1 + 2]
        mov     [r12 + TX_MEM + 2], ax

        mov     eax, [r12 + TX_X1]
        shl     eax, 16
        mov     [r12 + TX_X1], eax
        mov     [r12 + TX_XS], eax

.go:    mov     eax, [r12 + TX_Y1]
        imul    eax, r10d
        mov     [r12 + TX_Y1], eax
        mov     eax, [r12 + TX_Y2]
        imul    eax, r10d
        mov     [r12 + TX_Y2], eax

        mov     ax, [r12 + TX_P1]
        xchg    word [r12 + TX_P1 + 2], ax
        mov     [r12 + TX_P1], ax

        cmp     dword [r12 + TX_Y3], r9d
        jl      .no_da
        sub     dword [r12 + TX_Y3], r9d
        mov     eax, [r12 + TX_Y3]
        sub     [r12 + TX_DY3], eax

.no_da: xor     ebx, ebx

        mov     bx, [r12 + TX_X2]
        sub     bx, [r12 + TX_POM]
        jnz     .okay
        inc     bx
.okay:  jg      .norm
        neg     bx

        movzx   ecx, word [r12 + TX_MEM]
        movzx   eax, word [r12 + TX_P2]
        sub     eax, ecx
        cdq
        idiv    ebx
        mov     si, ax

        shl     esi, 16

        movzx   ecx, word [r12 + TX_MEM + 2]
        movzx   eax, word [r12 + TX_P2 + 2]
        sub     eax, ecx
        cdq
        idiv    ebx
        mov     si, ax

.draw_1:mov     ebx, [r12 + TX_Y1]
        cmp     [r12 + TX_Y2], ebx
        jne     .no_1

        mov     eax, [r12 + TX_X3]
        sub     eax, [r12 + TX_X2]
        shl     eax, 16
        cdq
        idiv    dword [r12 + TX_DY2]
        mov     [r12 + TX_DX1], eax

.no_1:  test    ebx, ebx
        jl      .go_1

        mov     di, [r12 + TX_X1 + 2]
        mov     cx, [r12 + TX_XS + 2]

        cmp     di, r8w
        jge     .go_1
        cmp     cx, x_min
        jl      .go_1

        mov     edx, [r12 + TX_P1]

        cmp     cx, r11w
        jl      .no_c3

.add_2: add     edx, esi
        dec     cx
        cmp     cx, r11w
        jg      .add_2

.no_c3: cmp     di, x_min
        jge     .no_c4
        mov     di, x_min

.no_c4: sub     cx, di
        jl      .go_1

        add     di, cx
        add     di, [r12 + TX_Y1]
        inc     cx

.fo_1:  mov     bl, dh
        shld    ebx, edx, 8
        movzx   eax, bx                           ; fs:[bx] texture sample (16-bit)
        movzx   eax, byte [r14 + rax]            ; fs:[bx] texture sample (16-bit)
        mov     [r15 + rdi], al                ; gs:[di] screen write
        dec     di
        add     edx, esi
        dec     cx
        jnz     .fo_1

.go_1:  mov     eax, [r12 + TX_DX1]
        add     [r12 + TX_X1], eax
        mov     eax, [r12 + TX_DX2]
        add     [r12 + TX_XS], eax
        mov     ax, [r12 + TX_PD2]
        add     [r12 + TX_P1], ax
        mov     ax, [r12 + TX_PD1]
        add     [r12 + TX_P1 + 2], ax
        add     dword [r12 + TX_Y1], r10d

        dec     dword [r12 + TX_DY3]
        jne     .draw_1
        jmp     .sk

.norm:  movzx   ecx, word [r12 + TX_MEM]
        movzx   eax, word [r12 + TX_P2]
        sub     eax, ecx
        cdq
        idiv    ebx
        mov     si, ax

        shl     esi, 16

        movzx   ecx, word [r12 + TX_MEM + 2]
        movzx   eax, word [r12 + TX_P2 + 2]
        sub     eax, ecx
        cdq
        idiv    ebx
        mov     si, ax

.draw_2:mov     ebx, [r12 + TX_Y1]
        cmp     [r12 + TX_Y2], ebx
        jne     .no_2

        mov     eax, [r12 + TX_X3]
        sub     eax, [r12 + TX_X2]
        shl     eax, 16
        cdq
        idiv    dword [r12 + TX_DY2]
        mov     [r12 + TX_DX1], eax

.no_2:  test    ebx, ebx
        jl      .go_2

        mov     di, [r12 + TX_XS + 2]
        mov     cx, [r12 + TX_X1 + 2]

        cmp     di, r8w
        jge     .go_2
        cmp     cx, x_min
        jl      .go_2

        mov     edx, [r12 + TX_P1]

        cmp     di, x_min
        jge     .no_c1

.add_1: add     edx, esi
        inc     di
        jl      .add_1

.no_c1: cmp     cx, r11w
        jl      .no_c2
        mov     cx, r11w

.no_c2: sub     cx, di
        jl      .go_2

        add     di, [r12 + TX_Y1]
        inc     cx

.fo_2:  mov     bl, dh
        shld    ebx, edx, 8
        movzx   eax, bx                           ; fs:[bx] texture sample (16-bit)
        movzx   eax, byte [r14 + rax]            ; fs:[bx] texture sample (16-bit)
        mov     [r15 + rdi], al                ; gs:[di] screen write
        inc     di
        add     edx, esi
        dec     cx
        jnz     .fo_2

.go_2:  mov     eax, [r12 + TX_DX1]
        add     [r12 + TX_X1], eax
        mov     eax, [r12 + TX_DX2]
        add     [r12 + TX_XS], eax
        mov     ax, [r12 + TX_PD2]
        add     [r12 + TX_P1], ax
        mov     ax, [r12 + TX_PD1]
        add     [r12 + TX_P1 + 2], ax
        add     dword [r12 + TX_Y1], r10d

        dec     dword [r12 + TX_DY3]
        jne     .draw_2

.sk:    add     rsp, 0x20
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret
