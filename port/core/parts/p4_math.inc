; Exact unsigned 16-bit face byte-offset / 6.
;
; For every u in [0, 65535], floor((u * 0xAAAB) / 2^18) == floor(u / 6).
; The product fits in 32 bits, so the low 32 bits from IMUL are sufficient.
; Callers must zero-extend the source word before applying this macro.
%macro VK_P4_FACE_INDEX_FROM_OFFSET_V1 1
        imul    %1, %1, 0xaaab
        shr     %1, 18
%endmacro

; Exact P4 integer screen projection. Input operands are camera-space x/y/z;
; the destination is the 16-bit pair written to rcalc by the original routine.
%macro VK_P4_PROJECT_XY_V1 4
        mov     ebp, %3
        add     ebp, 7600
        mov     eax, 192
        imul    %1
        idiv    ebp
        add     ax, 160
        mov     [%4], ax
        mov     eax, 160
        imul    %2
        idiv    ebp
        add     ax, 100
        mov     [%4 + 2], ax
%endmacro
