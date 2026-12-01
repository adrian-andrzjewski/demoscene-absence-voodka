; Exact fallback adapters shared by the enhanced renderer and the classic Demo
; scene kernels. Keep these entrypoints in a small object so their C ABI and
; record-copy behavior can be tested independently of scene entrypoint imports.
BITS 64
DEFAULT REL

%include "render_state.inc"

section .text

extern vk_tm_face
extern p3_exact_face_kernel
extern vk_processorek_nevosolek_draw_triangle
extern p8_exact_face_kernel

global vk_p1_draw_triangle
vk_p1_draw_triangle:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        sub     rsp, 0x20
        mov     r12, rcx
        lea     rdi, [r12 + RW_SCRATCH + RWS_P1]
        mov     rsi, rdx
        mov     ecx, RT_SIZE / 8
        rep movsq
        lea     rdi, [r12 + RW_SCRATCH + RWS_P1 + P1_MATERIAL]
        mov     rsi, r8
        mov     ecx, RM_SIZE / 8
        rep movsq
        mov     rcx, r12
        lea     rdx, [r12 + RW_SCRATCH + RWS_P1]
        lea     r8, [r12 + RW_SCRATCH + RWS_P1 + P1_MATERIAL]
        call    vk_tm_face
        add     rsp, 0x20
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

global vk_p3_draw_triangle
vk_p3_draw_triangle:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        sub     rsp, 0x20
        mov     r12, rcx
        lea     rdi, [r12 + RW_SCRATCH + RWS_P3 + P3_TRIANGLE]
        mov     rsi, rdx
        mov     ecx, RT_SIZE / 8
        rep movsq
        lea     rdi, [r12 + RW_SCRATCH + RWS_P3 + P3_MATERIAL]
        mov     rsi, r8
        mov     ecx, RM_SIZE / 8
        rep movsq
        mov     rcx, r12
        lea     rdx, [r12 + RW_SCRATCH + RWS_P3 + P3_TRIANGLE]
        lea     r8, [r12 + RW_SCRATCH + RWS_P3 + P3_MATERIAL]
        call    p3_exact_face_kernel
        add     rsp, 0x20
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

global vk_p4_draw_triangle
vk_p4_draw_triangle:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        sub     rsp, 0x28
        mov     r13, rcx
        lea     r12, [r13 + RW_SCRATCH + RWS_P4]
        lea     rdi, [r12 + P4_DRAW_ARGS]
        mov     rsi, rdx
        mov     ecx, 6
        rep movsd
        mov     rsi, rdx
        add     rsi, RT_ATTR0
        mov     ecx, 3
        rep movsd
        mov     rax, r8
        mov     rax, [rax + RM_TEXTURE0]
        mov     [r12 + P4_DRAW_ARGS + 40], rax
        mov     rax, [r13 + RW_FRAME]
        mov     rax, [rax + RF_CURRENT_TARGET]
        mov     [r12 + P4_DRAW_ARGS + 48], rax
        mov     rax, r8
        mov     eax, [rax + RM_COLOR_OFFSET]
        mov     [r12 + P4_DRAW_ARGS + 56], eax
        lea     rcx, [r12 + P4_DRAW_ARGS]
        call    vk_processorek_nevosolek_draw_triangle
        add     rsp, 0x28
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

global vk_p8_draw_triangle
vk_p8_draw_triangle:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r14
        push    r15
        sub     rsp, 0x20
        mov     r12, rcx
        lea     rdi, [r12 + RW_SCRATCH + RWS_P8 + P8_TRIANGLE]
        mov     rsi, rdx
        mov     ecx, RT_SIZE / 8
        rep movsq
        lea     rdi, [r12 + RW_SCRATCH + RWS_P8 + P8_MATERIAL]
        mov     rsi, r8
        mov     ecx, RM_SIZE / 8
        rep movsq
        mov     rax, [r12 + RW_FRAME]
        mov     [r12 + RW_SCRATCH + RWS_P8 + P8_FRAME], rax
        mov     [r12 + RW_SCRATCH + RWS_P8 + P8_WORKER], r12
        lea     rbp, [r12 + RW_SCRATCH + RWS_P8]
        mov     rcx, r12
        lea     rdx, [r12 + RW_SCRATCH + RWS_P8 + P8_TRIANGLE]
        lea     r8, [r12 + RW_SCRATCH + RWS_P8 + P8_MATERIAL]
        call    p8_exact_face_kernel
        add     rsp, 0x20
        pop     r15
        pop     r14
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret
