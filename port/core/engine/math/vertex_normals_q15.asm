; Engine.Core bounded-view implementation of the original face-normal pass.
; No Demo globals, arena base, allocator, or process-wide scratch is read.

BITS 64
DEFAULT REL

%include "vertex_normals_abi.inc"

section .text

extern vk_engine_sqrt3_u32_v1

; uint32_t vk_engine_vertex_normals_q15_v1(
;     const VkEngineVertexNormalsViewV1* view)
;
; The caller owns every buffer and supplies exact byte lengths. All structural,
; length, alignment, index and alias checks complete before output is mutated.
global vk_engine_vertex_normals_q15_v1
vk_engine_vertex_normals_q15_v1:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x88               ; 32-byte shadow + aligned locals
        mov     r15, rcx                ; immutable view

        test    r15, r15
        jz      .invalid
        cmp     dword [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_STRUCT_SIZE], VK_ENGINE_VERTEX_NORMALS_VIEW_V1_SIZE
        jb      .invalid
        cmp     dword [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERSION], VK_ENGINE_VERTEX_NORMALS_ABI_VERSION
        jne     .invalid
        cmp     dword [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMAL_SCALE], 0
        jle     .invalid
        cmp     dword [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACE_INDEX_SHIFT], 15
        ja      .invalid

        mov     eax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERTEX_COUNT]
        mov     [rsp + 0x28], eax
        mov     eax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACE_COUNT]
        mov     [rsp + 0x2c], eax
        mov     eax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMAL_SCALE]
        mov     [rsp + 0x60], eax
        mov     eax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACE_INDEX_SHIFT]
        mov     [rsp + 0x24], eax

        ; Compute the required spans in 64-bit arithmetic.
        mov     eax, [rsp + 0x28]
        imul    rax, rax, 6
        mov     [rsp + 0x70], rax       ; vertex bytes
        cmp     qword [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERTICES_LENGTH], rax
        jb      .invalid
        cmp     qword [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMALS_LENGTH], rax
        jb      .invalid
        mov     eax, [rsp + 0x28]
        imul    rax, rax, 2
        mov     [rsp + 0x78], rax       ; incidence bytes
        cmp     qword [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_COUNTS_LENGTH], rax
        jb      .invalid
        mov     eax, [rsp + 0x2c]
        imul    rax, rax, 6
        mov     [rsp + 0x68], rax       ; face bytes
        cmp     qword [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACES_LENGTH], rax
        jb      .invalid

        ; Null and word-alignment checks are count-sensitive so empty views
        ; remain valid without requiring dummy storage.
        cmp     dword [rsp + 0x28], 0
        je      .vertex_storage_checked
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERTICES]
        test    rax, rax
        jz      .invalid
        test    al, 1
        jnz     .invalid
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMALS]
        test    rax, rax
        jz      .invalid
        test    al, 1
        jnz     .invalid
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_COUNTS]
        test    rax, rax
        jz      .invalid
        test    al, 1
        jnz     .invalid
.vertex_storage_checked:
        cmp     dword [rsp + 0x2c], 0
        je      .face_storage_checked
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACES]
        test    rax, rax
        jz      .invalid
        test    al, 1
        jnz     .invalid
.face_storage_checked:

        ; Reject pointer-end overflow and input/output or output/output overlap.
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERTICES]
        add     rax, [rsp + 0x70]
        jc      .invalid
        mov     [rsp + 0x30], rax       ; vertices end
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACES]
        add     rax, [rsp + 0x68]
        jc      .invalid
        mov     [rsp + 0x38], rax       ; faces end
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMALS]
        add     rax, [rsp + 0x70]
        jc      .invalid
        mov     [rsp + 0x40], rax       ; normals end
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_COUNTS]
        add     rax, [rsp + 0x78]
        jc      .invalid
        mov     [rsp + 0x48], rax       ; counts end

        ; Read-only input ranges may alias one another. Neither may overlap a
        ; mutable output range.
        mov     eax, [rsp + 0x28]
        test    eax, eax
        jz      .skip_vertex_overlaps
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERTICES]
        cmp     rax, [rsp + 0x40]
        jae     .skip_vertex_normals_overlap
        mov     rdx, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMALS]
        cmp     rdx, [rsp + 0x30]
        jb      .invalid
.skip_vertex_normals_overlap:
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERTICES]
        cmp     rax, [rsp + 0x48]
        jae     .skip_vertex_counts_overlap
        mov     rdx, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_COUNTS]
        cmp     rdx, [rsp + 0x30]
        jb      .invalid
.skip_vertex_counts_overlap:
        mov     eax, [rsp + 0x2c]
        test    eax, eax
        jz      .skip_vertex_overlaps
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACES]
        cmp     rax, [rsp + 0x40]
        jae     .skip_face_normals_overlap
        mov     rdx, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMALS]
        cmp     rdx, [rsp + 0x38]
        jb      .invalid
.skip_face_normals_overlap:
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACES]
        cmp     rax, [rsp + 0x48]
        jae     .skip_vertex_overlaps
        mov     rdx, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_COUNTS]
        cmp     rdx, [rsp + 0x38]
        jb      .invalid
.skip_vertex_overlaps:
        mov     eax, [rsp + 0x28]
        test    eax, eax
        jz      .validate_faces
        mov     rax, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMALS]
        cmp     rax, [rsp + 0x48]
        jae     .validate_faces
        mov     rdx, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_COUNTS]
        cmp     rdx, [rsp + 0x40]
        jb      .invalid

        ; Preflight all encoded indices before clearing incidence or changing
        ; normals. The legacy prepare step stores each vertex index doubled.
.validate_faces:
        mov     ebx, [rsp + 0x2c]
        test    ebx, ebx
        jz      .compute
        mov     rsi, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACES]
        mov     ecx, [rsp + 0x24]
        xor     r9d, r9d
        test    ecx, ecx
        jz      .index_mask_ready
        mov     r9d, 1
        shl     r9d, cl
        dec     r9d
.index_mask_ready:
.validate_face_loop:
        movzx   eax, word [rsi]
        test    eax, r9d
        jnz     .invalid
        mov     ecx, [rsp + 0x24]
        shr     eax, cl
        cmp     eax, [rsp + 0x28]
        jae     .invalid
        mov     [rsp + 0x50], eax
        movzx   eax, word [rsi + 2]
        test    eax, r9d
        jnz     .invalid
        mov     ecx, [rsp + 0x24]
        shr     eax, cl
        cmp     eax, [rsp + 0x28]
        jae     .invalid
        mov     [rsp + 0x54], eax
        movzx   eax, word [rsi + 4]
        test    eax, r9d
        jnz     .invalid
        mov     ecx, [rsp + 0x24]
        shr     eax, cl
        cmp     eax, [rsp + 0x28]
        jae     .invalid
        add     rsi, 6
        dec     ebx
        jnz     .validate_face_loop

.compute:
        ; incidences = 0; normal sums remain an in/out buffer as in n_calc.
        mov     rdi, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_COUNTS]
        mov     ecx, [rsp + 0x28]
        xor     eax, eax
        rep stosw

        cmp     dword [rsp + 0x2c], 0
        jz      .finalize
        mov     rsi, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_FACES]
        mov     r14, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_VERTICES]
        mov     r12, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMALS]
        mov     rdi, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_COUNTS]
.face_loop:
        mov     ecx, [rsp + 0x24]
        movzx   eax, word [rsi]
        shr     eax, cl
        mov     [rsp + 0x50], eax
        movzx   eax, word [rsi + 2]
        shr     eax, cl
        mov     [rsp + 0x54], eax
        movzx   eax, word [rsi + 4]
        shr     eax, cl
        mov     [rsp + 0x58], eax

        ; Load all three Q4 positions and shift to legacy integer coordinates.
        mov     eax, [rsp + 0x50]
        lea     rdx, [rax + rax*2]
        lea     rbx, [r14 + rdx*2]
        movsx   eax, word [rbx]
        sar     eax, 4
        mov     [rsp + 0x30], eax
        movsx   eax, word [rbx + 2]
        sar     eax, 4
        mov     [rsp + 0x34], eax
        movsx   eax, word [rbx + 4]
        sar     eax, 4
        mov     [rsp + 0x38], eax

        mov     eax, [rsp + 0x54]
        lea     rdx, [rax + rax*2]
        lea     rbx, [r14 + rdx*2]
        movsx   eax, word [rbx]
        sar     eax, 4
        mov     [rsp + 0x3c], eax
        movsx   eax, word [rbx + 2]
        sar     eax, 4
        mov     [rsp + 0x40], eax
        movsx   eax, word [rbx + 4]
        sar     eax, 4
        mov     [rsp + 0x44], eax

        mov     eax, [rsp + 0x58]
        lea     rdx, [rax + rax*2]
        lea     rbx, [r14 + rdx*2]
        movsx   eax, word [rbx]
        sar     eax, 4
        mov     [rsp + 0x48], eax
        movsx   eax, word [rbx + 2]
        sar     eax, 4
        mov     [rsp + 0x4c], eax
        movsx   eax, word [rbx + 4]
        sar     eax, 4
        mov     [rsp + 0x5c], eax

        ; Cross product with low-32-bit products/subtractions, exactly as the
        ; source kernel did before its three-step normalization.
        mov     eax, [rsp + 0x40]
        sub     eax, [rsp + 0x34]
        mov     ecx, [rsp + 0x5c]
        sub     ecx, [rsp + 0x38]
        imul    eax, ecx
        mov     edx, eax
        mov     eax, [rsp + 0x4c]
        sub     eax, [rsp + 0x34]
        mov     ecx, [rsp + 0x44]
        sub     ecx, [rsp + 0x38]
        imul    eax, ecx
        sub     edx, eax
        neg     edx
        mov     [rsp + 0x50], edx       ; nx

        mov     eax, [rsp + 0x3c]
        sub     eax, [rsp + 0x30]
        mov     ecx, [rsp + 0x5c]
        sub     ecx, [rsp + 0x38]
        imul    eax, ecx
        mov     edx, eax
        mov     eax, [rsp + 0x48]
        sub     eax, [rsp + 0x30]
        mov     ecx, [rsp + 0x44]
        sub     ecx, [rsp + 0x38]
        imul    eax, ecx
        sub     edx, eax
        mov     [rsp + 0x54], edx       ; ny

        mov     eax, [rsp + 0x40]
        sub     eax, [rsp + 0x34]
        mov     ecx, [rsp + 0x48]
        sub     ecx, [rsp + 0x30]
        imul    eax, ecx
        mov     edx, eax
        mov     eax, [rsp + 0x4c]
        sub     eax, [rsp + 0x34]
        mov     ecx, [rsp + 0x3c]
        sub     ecx, [rsp + 0x30]
        imul    eax, ecx
        sub     edx, eax
        neg     edx
        mov     [rsp + 0x58], edx       ; nz

        ; Normalize. A degenerate face uses the positive scale as denominator.
        mov     eax, [rsp + 0x50]
        imul    eax, eax
        mov     ebx, [rsp + 0x54]
        imul    ebx, ebx
        mov     ecx, [rsp + 0x58]
        imul    ecx, ecx
        add     eax, ebx
        add     eax, ecx
        jz      .zero_length
        mov     ecx, eax
        call    vk_engine_sqrt3_u32_v1
        mov     ecx, eax
        jmp     .normalize_components
.zero_length:
        mov     ecx, [rsp + 0x60]
.normalize_components:
        mov     ebx, [rsp + 0x60]
        mov     eax, [rsp + 0x50]
        imul    ebx
        idiv    ecx
        mov     [rsp + 0x50], ax
        mov     eax, [rsp + 0x54]
        imul    ebx
        idiv    ecx
        mov     [rsp + 0x54], ax
        mov     eax, [rsp + 0x58]
        imul    ebx
        idiv    ecx
        mov     [rsp + 0x58], ax

        ; Add each normalized signed word to its caller-owned accumulator and
        ; increment the corresponding uint16 incidence count with wraparound.
        movzx   r8d, word [rsp + 0x50]
        movzx   r9d, word [rsp + 0x54]
        movzx   r10d, word [rsp + 0x58]
        mov     ecx, [rsp + 0x24]
        movzx   eax, word [rsi]
        shr     eax, cl
        mov     edx, eax
        lea     rbx, [rax + rax*2]
        lea     rbx, [r12 + rbx*2]
        inc     word [rdi + rdx*2]
        add     word [rbx], r8w
        add     word [rbx + 2], r9w
        add     word [rbx + 4], r10w
        movzx   eax, word [rsi + 2]
        shr     eax, cl
        mov     edx, eax
        lea     rbx, [rax + rax*2]
        lea     rbx, [r12 + rbx*2]
        inc     word [rdi + rdx*2]
        add     word [rbx], r8w
        add     word [rbx + 2], r9w
        add     word [rbx + 4], r10w
        movzx   eax, word [rsi + 4]
        shr     eax, cl
        mov     edx, eax
        lea     rbx, [rax + rax*2]
        lea     rbx, [r12 + rbx*2]
        inc     word [rdi + rdx*2]
        add     word [rbx], r8w
        add     word [rbx + 2], r9w
        add     word [rbx + 4], r10w

        add     rsi, 6
        dec     dword [rsp + 0x2c]
        jnz     .face_loop

.finalize:
        mov     ecx, [rsp + 0x28]
        mov     rdi, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_COUNTS]
        mov     r12, [r15 + VK_ENGINE_VERTEX_NORMALS_VIEW_NORMALS]
.finalize_loop:
        test    ecx, ecx
        jz      .success
        mov     bx, [rdi]
        test    bx, bx
        jz      .next_vertex
        mov     ax, [r12]
        cwd
        idiv    bx
        mov     [r12], ax
        mov     ax, [r12 + 2]
        cwd
        idiv    bx
        mov     [r12 + 2], ax
        mov     ax, [r12 + 4]
        cwd
        idiv    bx
        mov     [r12 + 4], ax
.next_vertex:
        add     rdi, 2
        add     r12, 6
        dec     ecx
        jmp     .finalize_loop

.success:
        xor     eax, eax
        jmp     .return
.invalid:
        mov     eax, VK_ENGINE_VERTEX_NORMALS_STATUS_INVALID_VIEW
.return:
        add     rsp, 0x88
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
