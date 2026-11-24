; Demo adapter for the legacy register/global n_calc entry point.
; Engine.Core receives only explicit spans; this file translates arena offsets,
; points/faces, the scene normal scale, and the prepared face-index encoding.

BITS 64
DEFAULT REL

%include "vertex_normals_abi.inc"

extern Code32_addr
extern shape_addr
extern n_addr
extern inc_addr
extern con_addr
extern points
extern faces
extern len
extern vk_engine_vertex_normals_q15_v1

section .text

; Legacy Demo entry retained for P1/P3/P4/P8 callers.
global n_calc
n_calc:
        push    rbp
        mov     rbp, rsp
        and     rsp, -16                 ; legacy callers need not align C calls
        sub     rsp, 0x80               ; aligned call + shadow + 88-byte view
        lea     r10, [rsp + 0x20]

        mov     dword [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_STRUCT_SIZE], \
                VK_ENGINE_VERTEX_NORMALS_VIEW_V1_SIZE
        mov     dword [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERSION], \
                VK_ENGINE_VERTEX_NORMALS_ABI_VERSION

        mov     eax, [rel shape_addr]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERTICES], rax
        mov     eax, [rel points]
        imul    rax, rax, 6
        mov     [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERTICES_LENGTH], rax

        mov     eax, [rel con_addr]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACES], rax
        mov     eax, [rel faces]
        imul    rax, rax, 6
        mov     [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACES_LENGTH], rax

        mov     eax, [rel n_addr]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMALS], rax
        mov     eax, [rel points]
        imul    rax, rax, 6
        mov     [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMALS_LENGTH], rax

        mov     eax, [rel inc_addr]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_COUNTS], rax
        mov     eax, [rel points]
        imul    rax, rax, 2
        mov     [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_COUNTS_LENGTH], rax

        mov     eax, [rel points]
        mov     [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERTEX_COUNT], eax
        mov     eax, [rel faces]
        mov     [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACE_COUNT], eax
        mov     eax, [rel len]
        mov     [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMAL_SCALE], eax
        mov     dword [r10 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACE_INDEX_SHIFT], 1

        mov     rcx, r10
        call    vk_engine_vertex_normals_q15_v1

        mov     rsp, rbp
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
