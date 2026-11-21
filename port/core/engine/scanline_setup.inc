; NASM building blocks for the source-identical parts of the P3/P4/P8
; scanline setup. These expand inline: scene selection and pixel shading stay
; outside the shared code, with no helper call or per-pixel dispatch.

%ifndef VOODKA_SCANLINE_SETUP_INC
%define VOODKA_SCANLINE_SETUP_INC 1

; Stable ascending-Y sort. A vertex is its X/Y pair and one or two packed
; 8.8 UV channels; the second channel is present in P3 and unused in P4/P8.
; Arguments are: channel_count, then X/Y/UV0/UV1 memory operands per vertex.
%macro VK_SCANLINE_SWAP_VERTEX_V1 9
        mov     eax, %1
        mov     edx, %5
        mov     %1, edx
        mov     %5, eax
        mov     eax, %2
        mov     edx, %6
        mov     %2, edx
        mov     %6, eax
        mov     eax, %3
        mov     edx, %7
        mov     %3, edx
        mov     %7, eax
%if %9 > 1
        mov     eax, %4
        mov     edx, %8
        mov     %4, edx
        mov     %8, eax
%endif
%endmacro

%macro VK_SCANLINE_SORT3_Y_V1 13
%if (%1 < 1) || (%1 > 2)
        %error "VK_SCANLINE_SORT3_Y_V1 channel_count must be 1 or 2"
%endif
        mov     eax, %3
        cmp     %7, eax
        jge     %%sort_13
        VK_SCANLINE_SWAP_VERTEX_V1 %2, %3, %4, %5, %6, %7, %8, %9, %1
%%sort_13:
        mov     eax, %3
        cmp     %11, eax
        jge     %%sort_23
        VK_SCANLINE_SWAP_VERTEX_V1 %2, %3, %4, %5, %10, %11, %12, %13, %1
%%sort_23:
        mov     eax, %7
        cmp     %11, eax
        jge     %%sorted
        VK_SCANLINE_SWAP_VERTEX_V1 %6, %7, %8, %9, %10, %11, %12, %13, %1
%%sorted:
%endmacro

; Initialize the source-identical upper/lower edge divisors, long edge,
; vertical 8.8 component steps, flat-top intercept, and middle-edge UVs.
; Edge clipping and the short-edge row transition remain scene-local because
; P4 uses a bounded top skip while P3/P8 preserve their row-walk behavior.
; Arguments: channel_count, then X/Y/UV0/UV1 addresses per vertex, followed
; by DY1/DY2/DY3, DX1/DX2, UV0-DU/UV0-DV, UV1-DU/UV1-DV, POM, XS,
; middle-edge UV0 and UV1 output addresses. UV1 fields are unused for P4/P8.
%macro VK_SCANLINE_EDGE_SETUP_V1 26
%if (%1 < 1) || (%1 > 2)
        %error "VK_SCANLINE_EDGE_SETUP_V1 channel_count must be 1 or 2"
%endif
        mov     dword [%23], 0
        mov     eax, [%7]
        sub     eax, [%3]
        jnz     %%dy1_ready
        mov     eax, 1
        mov     dword [%23], 1
%%dy1_ready:
        mov     [%14], eax
        mov     eax, [%11]
        sub     eax, [%7]
        jnz     %%dy2_ready
        mov     eax, 1
%%dy2_ready:
        mov     [%15], eax
        mov     eax, [%11]
        sub     eax, [%3]
        jnz     %%dy3_ready
        mov     eax, 1
%%dy3_ready:
        mov     [%16], eax

        mov     eax, [%10]
        sub     eax, [%2]
        shl     eax, 16
        cdq
        idiv    dword [%16]
        mov     [%18], eax

        movzx   ebx, word [%4]
        movzx   eax, word [%12]
        sub     eax, ebx
        cdq
        idiv    dword [%16]
        mov     word [%19], ax
        movzx   ebx, word [%4 + 2]
        movzx   eax, word [%12 + 2]
        sub     eax, ebx
        cdq
        idiv    dword [%16]
        mov     word [%20], ax
%if %1 > 1
        movzx   ebx, word [%5]
        movzx   eax, word [%13]
        sub     eax, ebx
        cdq
        idiv    dword [%16]
        mov     word [%21], ax
        movzx   ebx, word [%5 + 2]
        movzx   eax, word [%13 + 2]
        sub     eax, ebx
        cdq
        idiv    dword [%16]
        mov     word [%22], ax
%endif

        cmp     dword [%23], 1
        jne     %%non_flat_top
        mov     eax, [%2]
        mov     word [%23], ax
        shl     eax, 16
        mov     [%24], eax
        mov     eax, [%6]
        shl     eax, 16
        mov     [%2], eax
        mov     eax, [%4]
        mov     [%25], eax
%if %1 > 1
        mov     eax, [%5]
        mov     [%26], eax
%endif
        jmp     %%edges_ready

%%non_flat_top:
        mov     eax, [%6]
        sub     eax, [%2]
        shl     eax, 16
        cdq
        idiv    dword [%14]
        mov     [%17], eax

        mov     eax, [%14]
        imul    dword [%18]
        shr     eax, 16
        add     eax, [%2]
        mov     word [%23], ax

        mov     eax, [%14]
        imul    dword [%19]
        add     ax, word [%4]
        mov     word [%25], ax
        mov     eax, [%14]
        imul    dword [%20]
        add     ax, word [%4 + 2]
        mov     word [%25 + 2], ax
%if %1 > 1
        mov     eax, [%14]
        imul    dword [%21]
        add     ax, word [%5]
        mov     word [%26], ax
        mov     eax, [%14]
        imul    dword [%22]
        add     ax, word [%5 + 2]
        mov     word [%26 + 2], ax
%endif

        mov     eax, [%2]
        shl     eax, 16
        mov     [%2], eax
        mov     [%24], eax
%%edges_ready:
%endmacro

; Build a packed (U step in high 16, V step in low 16) horizontal gradient.
; Width must already be the positive source span divisor. Each UV component
; retains the source's unsigned word read, signed IDIV, low-word truncation,
; and 32-bit packed addition in the specialized pixel loop.
; Arguments: start U/V words, end U/V words, positive width register,
; output low-word register, output 32-bit register.
%macro VK_SCANLINE_PACKED_UV_STEP_V1 7
        movzx   ecx, %1
        movzx   eax, %3
        sub     eax, ecx
        cdq
        idiv    %5
        mov     %6, ax
        shl     %7, 16
        movzx   ecx, %2
        movzx   eax, %4
        sub     eax, ecx
        cdq
        idiv    %5
        mov     %6, ax
%endmacro

%endif
