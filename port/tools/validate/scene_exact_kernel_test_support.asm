; Isolated production P3/P8 exact face kernels and a direct P8 test caller.
BITS 64
DEFAULT REL

%include "render_state.inc"
%include "shared_raster/scanline_setup.inc"

x2_min EQU 0
x2_max EQU VK_RENDER_WIDTH
y2_min EQU 0
y2_max EQU VK_RENDER_HEIGHT

%include "p3_exact_face_kernel.inc"
%include "p8_exact_face_kernel.inc"

section .text
extern p8_exact_face_kernel

; test_p8_exact_face_kernel_direct(worker, triangle, material)
; Prepare a separate worker's P8 state and enter the production face kernel.
global test_p8_exact_face_kernel_direct
test_p8_exact_face_kernel_direct:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x20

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
        call    p8_exact_face_kernel

        add     rsp, 0x20
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret
