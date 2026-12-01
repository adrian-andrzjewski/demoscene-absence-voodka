; Alternate names for the production exact kernels used by renderer-level
; nonuniform-palette replay tests. The regular self-test stubs can dispatch to
; these only while exercising the late-palette replay path.
BITS 64
DEFAULT REL

%include "render_state.inc"
%include "shared_raster/scanline_setup.inc"

x2_min EQU 0
x2_max EQU VK_RENDER_WIDTH
y2_min EQU 0
y2_max EQU VK_RENDER_HEIGHT

%define vk_tm_face test_vk_tm_face
%include "texture_triangle_rasterizer.asm"
%undef vk_tm_face

%define p3_exact_face_kernel test_p3_exact_face_kernel
%include "p3_exact_face_kernel.inc"
%undef p3_exact_face_kernel

%define vk_processorek_nevosolek_draw_triangle \
    test_vk_processorek_nevosolek_draw_triangle
%define vk_processorek_nevosolek_draw_triangle_asm \
    test_vk_processorek_nevosolek_draw_triangle_asm
%include "textured_triangle_rasterizer.asm"
%undef vk_processorek_nevosolek_draw_triangle
%undef vk_processorek_nevosolek_draw_triangle_asm

%define p8_exact_face_kernel test_p8_exact_face_kernel
%include "p8_exact_face_kernel.inc"
%undef p8_exact_face_kernel

section .text

; test_p8_exact_draw_triangle(worker, triangle, material)
; P8's production kernel consumes its worker-owned P8 scratch record.
global test_p8_exact_draw_triangle
test_p8_exact_draw_triangle:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x28

        mov     r12, rcx
        mov     r13, rdx
        mov     r14, r8
        lea     rdi, [r12 + RW_SCRATCH + RWS_P8 + P8_TRIANGLE]
        mov     rsi, r13
        mov     ecx, RT_SIZE / 8
        rep movsq
        lea     rdi, [r12 + RW_SCRATCH + RWS_P8 + P8_MATERIAL]
        mov     rsi, r14
        mov     ecx, RM_SIZE / 8
        rep movsq
        mov     rax, [r12 + RW_FRAME]
        mov     [r12 + RW_SCRATCH + RWS_P8 + P8_FRAME], rax
        mov     [r12 + RW_SCRATCH + RWS_P8 + P8_WORKER], r12
        lea     rbp, [r12 + RW_SCRATCH + RWS_P8]
        call    test_p8_exact_face_kernel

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
