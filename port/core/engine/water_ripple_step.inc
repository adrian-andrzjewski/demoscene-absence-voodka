; Exact signed-16 four-neighbor ripple recurrence shared by P2/P5/P7.
; %1 = neighbor-page center pointer, %2 = previous-value/next-write pointer
; (must not overlap RAX or RDX, which hold arithmetic intermediates),
; %3 = vertical neighbor offset in bytes, %4 = arithmetic damping shift.
; Scene-owned page selection, bounds, traversal, and updates stay at call sites.
; This inline macro has no call or runtime configuration overhead.
%ifndef VK_WATER_RIPPLE_STEP_INC
%define VK_WATER_RIPPLE_STEP_INC

%macro VK_WATER_RIPPLE_STEP_I16_V1 4
        mov     ax, [%1 + %3]
        add     ax, [%1 - %3]
        add     ax, [%1 + 2]
        add     ax, [%1 - 2]
        sar     ax, 1
        sub     ax, [%2]
        mov     dx, ax
        sar     dx, %4
        sub     ax, dx
        mov     [%2], ax
%endmacro

%endif ; VK_WATER_RIPPLE_STEP_INC
