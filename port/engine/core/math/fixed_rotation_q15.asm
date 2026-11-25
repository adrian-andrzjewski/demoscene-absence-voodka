; Bounded implementation of the legacy signed-word VOODKA Euler transform.
; The implementation is Engine-owned and reads only Engine's immutable sine
; table. It does not access Demo angles, arena offsets, counts, or scratch.

BITS 64
DEFAULT REL

%include "fixed_rotation_abi.inc"

section .text
extern sinus

%macro ROTATE_I16_ROW 2
        movsx   eax, word [rsi]
        imul    dword [r12 + %1]
        sar     eax, 15
        mov     r10d, eax
        movsx   eax, word [rsi + 2]
        imul    dword [r12 + %1 + 4]
        sar     eax, 15
        add     r10d, eax
        movsx   eax, word [rsi + 4]
        imul    dword [r12 + %1 + 8]
        sar     eax, 15
        add     r10d, eax
        mov     [rdi + %2], r10w
%endmacro

; uint32_t vk_engine_fixed_rotation_matrix_q15_v1(
;     const VkEngineFixedRotationBuildViewV1* view)
global vk_engine_fixed_rotation_matrix_q15_v1
vk_engine_fixed_rotation_matrix_q15_v1:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x58                    ; aligned locals; no nested calls
        mov     r15, rcx

        test    r15, r15
        jz      .matrix_invalid
        cmp     dword [r15 + VK_ENGINE_FIXED_ROTATION_BUILD_STRUCT_SIZE], \
                VK_ENGINE_FIXED_ROTATION_BUILD_VIEW_V1_SIZE
        jb      .matrix_invalid
        cmp     dword [r15 + VK_ENGINE_FIXED_ROTATION_BUILD_VERSION], \
                VK_ENGINE_FIXED_ROTATION_ABI_VERSION
        jne     .matrix_invalid

        mov     r14, [r15 + VK_ENGINE_FIXED_ROTATION_BUILD_ANGLES]
        mov     rdi, [r15 + VK_ENGINE_FIXED_ROTATION_BUILD_MATRIX]
        cmp     qword [r15 + VK_ENGINE_FIXED_ROTATION_BUILD_ANGLES_LENGTH], 6
        jb      .matrix_invalid
        cmp     qword [r15 + VK_ENGINE_FIXED_ROTATION_BUILD_MATRIX_LENGTH], 36
        jb      .matrix_invalid
        test    r14, r14
        jz      .matrix_invalid
        test    rdi, rdi
        jz      .matrix_invalid
        test    r14b, 1
        jnz     .matrix_invalid
        test    dil, 3
        jnz     .matrix_invalid

        mov     rax, r14
        add     rax, 6
        jc      .matrix_invalid
        mov     [rsp + 0x20], rax           ; angle end
        mov     rax, rdi
        add     rax, 36
        jc      .matrix_invalid
        mov     [rsp + 0x28], rax           ; matrix end
        cmp     r14, [rsp + 0x28]
        jae     .matrix_no_overlap
        cmp     rdi, [rsp + 0x20]
        jb      .matrix_invalid
.matrix_no_overlap:

        lea     rsi, [rel sinus]
        movsx   eax, word [r14]
        and     eax, 0x3ff
        movsx   ebx, word [rsi + rax*2]
        mov     [rsp + 0x30], ebx           ; sin x
        movsx   ebx, word [rsi + rax*2 + 512]
        mov     [rsp + 0x34], ebx           ; cos x

        movsx   eax, word [r14 + 2]
        and     eax, 0x3ff
        movsx   ebx, word [rsi + rax*2]
        mov     [rsp + 0x38], ebx           ; sin y
        movsx   ebx, word [rsi + rax*2 + 512]
        mov     [rsp + 0x3c], ebx           ; cos y

        movsx   eax, word [r14 + 4]
        and     eax, 0x3ff
        movsx   ebx, word [rsi + rax*2]
        mov     [rsp + 0x40], ebx           ; sin z
        movsx   ebx, word [rsi + rax*2 + 512]
        mov     [rsp + 0x44], ebx           ; cos z

        ; Each IMUL keeps EAX's low 32 bits; SAR and the interleaved
        ; 32-bit add/subtract order mirror the original signed-word path.
        mov     eax, [rsp + 0x3c]           ; ob1 = cy*cz >> 15
        imul    dword [rsp + 0x44]
        sar     eax, 15
        mov     [rdi + 0], eax

        mov     eax, [rsp + 0x34]           ; ob2 = (cx*sz - sx*sy*cz)>>15
        imul    dword [rsp + 0x40]
        mov     ebx, [rsp + 0x30]
        imul    ebx, dword [rsp + 0x38]
        sar     ebx, 15
        imul    ebx, dword [rsp + 0x44]
        sub     ebx, eax
        sar     ebx, 15
        mov     [rdi + 4], ebx

        mov     eax, [rsp + 0x30]           ; ob3 = (sx*sz + cx*sy*cz)>>15
        imul    dword [rsp + 0x40]
        mov     ebx, [rsp + 0x34]
        imul    ebx, dword [rsp + 0x38]
        sar     ebx, 15
        imul    ebx, dword [rsp + 0x44]
        add     ebx, eax
        sar     ebx, 15
        mov     [rdi + 8], ebx

        mov     eax, [rsp + 0x3c]           ; ob4 = cy*sz >> 15
        imul    dword [rsp + 0x40]
        sar     eax, 15
        mov     [rdi + 12], eax

        mov     eax, [rsp + 0x34]           ; ob5 = (cx*cz + sx*sy*sz)>>15
        imul    dword [rsp + 0x44]
        mov     ebx, [rsp + 0x30]
        imul    ebx, dword [rsp + 0x38]
        sar     ebx, 15
        imul    ebx, dword [rsp + 0x40]
        add     ebx, eax
        sar     ebx, 15
        mov     [rdi + 16], ebx

        mov     eax, [rsp + 0x30]           ; ob6 = (cx*sy*sz - sx*cz)>>15
        imul    dword [rsp + 0x44]
        mov     ebx, [rsp + 0x34]
        imul    ebx, dword [rsp + 0x38]
        sar     ebx, 15
        imul    ebx, dword [rsp + 0x40]
        sub     ebx, eax
        sar     ebx, 15
        mov     [rdi + 20], ebx

        mov     eax, [rsp + 0x38]           ; ob7 = -sy
        neg     eax
        mov     [rdi + 24], eax

        mov     eax, [rsp + 0x30]           ; ob8 = sx*cy >> 15
        imul    dword [rsp + 0x3c]
        sar     eax, 15
        mov     [rdi + 28], eax

        mov     eax, [rsp + 0x34]           ; ob9 = cx*cy >> 15
        imul    dword [rsp + 0x3c]
        sar     eax, 15
        mov     [rdi + 32], eax

        mov     eax, VK_ENGINE_FIXED_ROTATION_STATUS_OK
        jmp     .matrix_done
.matrix_invalid:
        mov     eax, VK_ENGINE_FIXED_ROTATION_STATUS_INVALID_VIEW
.matrix_done:
        add     rsp, 0x58
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; Both application functions share validation and record stepping. R8D is the
; output stride (6 for XYZ, 4 for XY normals); R9D is the number of matrix rows.
global vk_engine_rotate_i16_xyz_q15_v1
vk_engine_rotate_i16_xyz_q15_v1:
        mov     r8d, 6
        mov     r9d, 3
        jmp     rotation_apply_records

global vk_engine_rotate_i16_normals_xy_q15_v1
vk_engine_rotate_i16_normals_xy_q15_v1:
        mov     r8d, 4
        mov     r9d, 2

rotation_apply_records:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x48                    ; aligned range endpoints
        mov     r15, rcx
        mov     r13d, r8d                    ; output stride
        mov     ebx, r9d                     ; output row count

        test    r15, r15
        jz      .apply_invalid
        cmp     dword [r15 + VK_ENGINE_FIXED_ROTATION_APPLY_STRUCT_SIZE], \
                VK_ENGINE_FIXED_ROTATION_APPLY_VIEW_V1_SIZE
        jb      .apply_invalid
        cmp     dword [r15 + VK_ENGINE_FIXED_ROTATION_APPLY_VERSION], \
                VK_ENGINE_FIXED_ROTATION_ABI_VERSION
        jne     .apply_invalid
        cmp     dword [r15 + VK_ENGINE_FIXED_ROTATION_APPLY_RESERVED], 0
        jne     .apply_invalid

        mov     r14d, [r15 + VK_ENGINE_FIXED_ROTATION_APPLY_RECORD_COUNT]
        test    r14d, r14d
        jz      .apply_success               ; empty spans require no storage

        mov     rsi, [r15 + VK_ENGINE_FIXED_ROTATION_APPLY_INPUT]
        mov     rdi, [r15 + VK_ENGINE_FIXED_ROTATION_APPLY_OUTPUT]
        mov     r12, [r15 + VK_ENGINE_FIXED_ROTATION_APPLY_MATRIX]
        test    rsi, rsi
        jz      .apply_invalid
        test    rdi, rdi
        jz      .apply_invalid
        test    r12, r12
        jz      .apply_invalid
        test    sil, 1
        jnz     .apply_invalid
        test    dil, 1
        jnz     .apply_invalid
        test    r12b, 3
        jnz     .apply_invalid

        mov     eax, r14d
        imul    rax, rax, 6
        cmp     qword [r15 + VK_ENGINE_FIXED_ROTATION_APPLY_INPUT_LENGTH], rax
        jb      .apply_invalid
        mov     [rsp + 0x40], rax           ; required input bytes
        mov     eax, r14d
        imul    rax, r13
        cmp     qword [r15 + VK_ENGINE_FIXED_ROTATION_APPLY_OUTPUT_LENGTH], rax
        jb      .apply_invalid
        mov     [rsp + 0x38], rax           ; required output bytes
        cmp     qword [r15 + VK_ENGINE_FIXED_ROTATION_APPLY_MATRIX_LENGTH], 36
        jb      .apply_invalid

        mov     rax, rsi
        add     rax, [rsp + 0x40]
        jc      .apply_invalid
        mov     [rsp + 0x20], rax           ; input end
        mov     rax, rdi
        add     rax, [rsp + 0x38]
        jc      .apply_invalid
        mov     [rsp + 0x28], rax           ; output end
        mov     rax, r12
        add     rax, 36
        jc      .apply_invalid
        mov     [rsp + 0x30], rax           ; matrix end

        ; Input is read-only, but rejecting all overlap keeps writes from
        ; changing source records or matrix coefficients mid-transform.
        cmp     rsi, [rsp + 0x28]
        jae     .input_output_disjoint
        cmp     rdi, [rsp + 0x20]
        jb      .apply_invalid
.input_output_disjoint:
        cmp     rsi, [rsp + 0x30]
        jae     .input_matrix_disjoint
        cmp     r12, [rsp + 0x20]
        jb      .apply_invalid
.input_matrix_disjoint:
        cmp     rdi, [rsp + 0x30]
        jae     .apply_ranges_disjoint
        cmp     r12, [rsp + 0x28]
        jb      .apply_invalid
.apply_ranges_disjoint:

.apply_loop:
        ROTATE_I16_ROW 0, 0
        ROTATE_I16_ROW 12, 2
        cmp     ebx, 3
        jne     .apply_advance
        ROTATE_I16_ROW 24, 4
.apply_advance:
        add     rsi, 6
        add     rdi, r13
        dec     r14d
        jnz     .apply_loop

.apply_success:
        mov     eax, VK_ENGINE_FIXED_ROTATION_STATUS_OK
        jmp     .apply_done
.apply_invalid:
        mov     eax, VK_ENGINE_FIXED_ROTATION_STATUS_INVALID_VIEW
.apply_done:
        add     rsp, 0x48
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
