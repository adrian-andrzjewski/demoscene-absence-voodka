; Compile the shared inline setup macros in a minimal ABI wrapper so the unit
; test can compare single- and dual-UV setup against an independent model.
BITS 64
DEFAULT REL

%include "shared_raster/scanline_setup.inc"

%define PROBE_X1       0
%define PROBE_Y1       4
%define PROBE_UV0_1    8
%define PROBE_UV1_1    12
%define PROBE_X2       16
%define PROBE_Y2       20
%define PROBE_UV0_2    24
%define PROBE_UV1_2    28
%define PROBE_X3       32
%define PROBE_Y3       36
%define PROBE_UV0_3    40
%define PROBE_UV1_3    44
%define PROBE_DY1      48
%define PROBE_DY2      52
%define PROBE_DY3      56
%define PROBE_DX1      60
%define PROBE_DX2      64
%define PROBE_UV0_DU   68
%define PROBE_UV0_DV   72
%define PROBE_UV1_DU   76
%define PROBE_UV1_DV   80
%define PROBE_POM      84
%define PROBE_LONG_X   88
%define PROBE_MID_UV0  92
%define PROBE_MID_UV1  96

section .text

%macro VK_SCANLINE_SETUP_PROBE 2
global %1
%1:
        push    rbx
        VK_SCANLINE_SORT3_Y_V1 %2, \
            [rcx + PROBE_X1], [rcx + PROBE_Y1], \
            [rcx + PROBE_UV0_1], [rcx + PROBE_UV1_1], \
            [rcx + PROBE_X2], [rcx + PROBE_Y2], \
            [rcx + PROBE_UV0_2], [rcx + PROBE_UV1_2], \
            [rcx + PROBE_X3], [rcx + PROBE_Y3], \
            [rcx + PROBE_UV0_3], [rcx + PROBE_UV1_3]
        VK_SCANLINE_EDGE_SETUP_V1 %2, \
            rcx + PROBE_X1, rcx + PROBE_Y1, \
            rcx + PROBE_UV0_1, rcx + PROBE_UV1_1, \
            rcx + PROBE_X2, rcx + PROBE_Y2, \
            rcx + PROBE_UV0_2, rcx + PROBE_UV1_2, \
            rcx + PROBE_X3, rcx + PROBE_Y3, \
            rcx + PROBE_UV0_3, rcx + PROBE_UV1_3, \
            rcx + PROBE_DY1, rcx + PROBE_DY2, rcx + PROBE_DY3, \
            rcx + PROBE_DX1, rcx + PROBE_DX2, \
            rcx + PROBE_UV0_DU, rcx + PROBE_UV0_DV, \
            rcx + PROBE_UV1_DU, rcx + PROBE_UV1_DV, \
            rcx + PROBE_POM, rcx + PROBE_LONG_X, \
            rcx + PROBE_MID_UV0, rcx + PROBE_MID_UV1
        pop     rbx
        ret
%endmacro

VK_SCANLINE_SETUP_PROBE vk_scanline_setup_probe_single, 1
VK_SCANLINE_SETUP_PROBE vk_scanline_setup_probe_dual, 2

%define STEP_PROBE_START  0
%define STEP_PROBE_END    4
%define STEP_PROBE_WIDTH  8
%define STEP_PROBE_OUTPUT 12

global vk_scanline_packed_uv_step_probe
vk_scanline_packed_uv_step_probe:
        push    rbx
        push    rsi
        mov     r10, rcx
        mov     ebx, [r10 + STEP_PROBE_WIDTH]
        VK_SCANLINE_PACKED_UV_STEP_V1 \
            word [r10 + STEP_PROBE_START], word [r10 + STEP_PROBE_START + 2], \
            word [r10 + STEP_PROBE_END], word [r10 + STEP_PROBE_END + 2], \
            ebx, si, esi
        mov     [r10 + STEP_PROBE_OUTPUT], esi
        pop     rsi
        pop     rbx
        ret
