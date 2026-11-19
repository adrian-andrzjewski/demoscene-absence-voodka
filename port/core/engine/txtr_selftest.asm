; txtr_selftest.asm - test-only C ABI shim for the explicit-state tm_face API.

BITS 64
DEFAULT REL

%include "eos.inc"
%include "render_state.inc"

extern vk_tm_face

section .data
global asmScr
asmScr: times 320*200 db 0

section .bss align=64
ts_frame:    resb RF_SIZE
align 64
ts_worker:   resb RW_SCRATCH + VK_RENDER_WORKER_SCRATCH_BYTES
ts_material: resb RM_SIZE
ts_triangle: resb RT_SIZE

section .text

; ts_txtr_set_bases(tex, scr)
global ts_txtr_set_bases
ts_txtr_set_bases:
        lea     rax, [rel ts_frame]
        mov     [rax + RF_BACKBUFFER], rdx
        lea     rdx, [rel ts_worker]
        mov     [rdx + RW_FRAME], rax
        lea     rax, [rel ts_material]
        mov     [rax + RM_TEXTURE0], rcx
        mov     dword [rax + RM_KIND], 1
        ret

; ts_txtr_set_face(x1,y1,p1, x2,y2,p2, x3,y3,p3)
global ts_txtr_set_face
ts_txtr_set_face:
        lea     r10, [rel ts_triangle]
        mov     [r10 + RT_XY + 0], ecx
        mov     [r10 + RT_XY + 4], edx
        mov     [r10 + RT_ATTR0 + 0], r8d
        mov     [r10 + RT_XY + 8], r9d
        ; remaining 5 args on stack: y2 @[rsp+40], p2 @[rsp+48],
        ; x3 @[rsp+56], y3 @[rsp+64], p3 @[rsp+72]
        mov     eax, [rsp+40]
        mov     [r10 + RT_XY + 12], eax
        mov     eax, [rsp+48]
        mov     [r10 + RT_ATTR0 + 4], eax
        mov     eax, [rsp+56]
        mov     [r10 + RT_XY + 16], eax
        mov     eax, [rsp+64]
        mov     [r10 + RT_XY + 20], eax
        mov     eax, [rsp+72]
        mov     [r10 + RT_ATTR0 + 8], eax
        ret

global ts_txtr_face
ts_txtr_face:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        lea     rcx, [rel ts_worker]
        lea     rdx, [rel ts_triangle]
        lea     r8, [rel ts_material]
        call    vk_tm_face
        mov     rsp, rbp
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
