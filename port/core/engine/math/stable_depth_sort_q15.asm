; Engine.Core stable painter ordering over signed low-16-bit depth keys.
; Depth input, output workspace, key shift, and direction are caller-owned.

BITS 64
DEFAULT REL

%include "engine_math_abi.inc"

section .text

; void vk_engine_stable_depth_sort_q15_v1(const int32_t* depths, int32_t count,
;                                          int32_t* order_out,
;                                          int32_t key_shift,
;                                          int32_t direction)
; Win64 fifth argument `direction` is at [rsp+28h].
global vk_engine_stable_depth_sort_q15_v1
vk_engine_stable_depth_sort_q15_v1:
        mov     r10d, [rsp + 0x28]
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r12, rcx                    ; depth input
        mov     r13, r8                     ; caller-owned order workspace
        mov     r14d, edx                   ; item count
        test    r14d, r14d
        jle     .done

        ; order[i] = i
        xor     ecx, ecx
.initialize:
        mov     [r13 + rcx*4], ecx
        inc     ecx
        cmp     ecx, r14d
        jne     .initialize

        ; Stable insertion sort by key=(uint16)((int16)low16(depth)>>shift).
        mov     r15, 1
.outer:
        cmp     r15, r14
        jae     .done
        mov     ebx, [r13 + r15*4]          ; original item index
        mov     edx, [r12 + rbx*4]
        movsx   edx, dx
        mov     cl, r9b
        sar     edx, cl
        and     edx, 0xffff
        mov     rsi, r15
        dec     rsi
.inner:
        cmp     rsi, 0
        jl      .place
        mov     eax, [r13 + rsi*4]
        mov     eax, [r12 + rax*4]
        movsx   eax, ax
        mov     cl, r9b
        sar     eax, cl
        and     eax, 0xffff
        cmp     eax, edx
        je      .place                       ; ties preserve source order
        test    r10d, r10d
        js      .ascending
        cmp     eax, edx
        ja      .place                       ; far-to-near
        jmp     .shift_prior
.ascending:
        cmp     eax, edx
        jb      .place                       ; near-to-far
.shift_prior:
        mov     eax, [r13 + rsi*4]
        mov     [r13 + rsi*4 + 4], eax
        dec     rsi
        jmp     .inner
.place:
        mov     [r13 + rsi*4 + 4], ebx
        inc     r15
        jmp     .outer
.done:
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
