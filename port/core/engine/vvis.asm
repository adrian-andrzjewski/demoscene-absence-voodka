; vvis.asm - native x64 port of CalculateVisiblating + VirSort (painter sort).
;
;   vk_calc_visibility(const int32_t* worldXYZ, int count,   [rcx, edx]
;                      int32_t* zetOut, uint8_t* visOut)     [r8, r9]
;     camera-space z = (x-camX)*m13 + (y-camY)*m23 + (z-camZ)*m33 (each shrd15)
;     -> zetOut; visOut = zet >= 1. Camera pos + matrix from unit 2 globals.
;
;   vk_virsort(const int32_t* zet, int count, int32_t* orderOut) [rcx, edx, r8]
;     Legacy stable painter sort of low16(zet), descending far-to-near.
;   vk_virsort_profiled(zet, count, orderOut, shift, direction)
;     Profile-selected stable painter sort, with direction -1=near-to-far,
;     +1=far-to-near. Both use key=(uint16)((int16)low16(zet) >> shift).
;     The compatibility entry still reads virsort_shift; scene adapters pass
;     the P2 (0) or P5 (4) shift from their immutable world profile.
;
; The VR camera looks down +z (zet>=1 visible, larger zet = farther), so the
; legacy descending order draws far-to-near and matches VirSort's original
; radix bucket gather 15->0 (INC/VIRSORT.PM, P5/VIRSORT.PM).

BITS 64
DEFAULT REL

%include "render_state.inc"

section .data align=4
global virsort_shift
virsort_shift: dd 0             ; sort-key shift: 0 = swiatynia city (P2) (INC/VIRSORT.PM), 4 = torus ustep village (P5)

section .text
extern cam_cameraX
extern cam_cameraY
extern cam_cameraZ
extern cam_matrix
extern vk_simd_visibility_enabled

global vk_calc_visibility
vk_calc_visibility:
        cmp     dword [rel vk_simd_visibility_enabled], 0
        je      vk_calc_visibility_scalar
        cmp     edx, 4
        jb      vk_calc_visibility_scalar
        jmp     vk_calc_visibility_avx2

global vk_calc_visibility_scalar
vk_calc_visibility_scalar:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        mov     rsi, rcx            ; worldXYZ
        mov     ecx, edx            ; count
        mov     rdi, r8             ; zetOut
        mov     r12, r9             ; visOut
        lea     r13, [rel cam_matrix]
        mov     r14d, [cam_cameraX]
        mov     r15d, [cam_cameraY]
        mov     ebx, [cam_cameraZ]
        test    ecx, ecx
        jle     .done
.next:
        mov     eax, [rsi]
        sub     eax, r14d
        imul    dword [r13 + 8]     ; m13
        shrd    eax, edx, 15
        mov     ebp, eax
        mov     eax, [rsi + 4]
        sub     eax, r15d
        imul    dword [r13 + 24]    ; m23
        shrd    eax, edx, 15
        add     ebp, eax
        mov     eax, [rsi + 8]
        sub     eax, ebx
        imul    dword [r13 + 40]    ; m33
        shrd    eax, edx, 15
        add     ebp, eax
        mov     [rdi], ebp
        xor     eax, eax
        cmp     ebp, 1
        setge   al
        mov     [r12], al
        add     rsi, 12
        add     rdi, 4
        inc     r12
        dec     ecx
        jnz     .next
.done:
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; Four camera-space depth values are accumulated as signed 64-bit products.
; Duplicated gather lanes place one vertex in every even dword lane consumed
; by VPMULDQ. The low dwords match the legacy SHRD/add wrap exactly. Only
; YMM0-YMM5 are used because Windows x64 preserves XMM6-XMM15.
global vk_calc_visibility_avx2
vk_calc_visibility_avx2:
        test    edx, edx
        jle     .empty
        mov     r10, rcx
        mov     r11d, edx
        vmovdqa ymm5, [rel visibility_xyz_indices]
.block:
        cmp     r11d, 4
        jb      .tail

        vpcmpeqd ymm4, ymm4, ymm4
        vpgatherdd ymm0, [r10 + ymm5*4], ymm4
        vpbroadcastd ymm4, [rel cam_cameraX]
        vpsubd  ymm0, ymm0, ymm4
        vpbroadcastd ymm4, [rel cam_matrix + 8]
        vpmuldq ymm3, ymm0, ymm4
        ; The low dword of a logical qword shift is the same bits 15..46 as
        ; SHRD; higher sign-fill bits are discarded by the painter depth add.
        vpsrlq  ymm3, ymm3, 15

        vpaddd  ymm5, ymm5, [rel visibility_index_one]
        vpcmpeqd ymm4, ymm4, ymm4
        vpgatherdd ymm1, [r10 + ymm5*4], ymm4
        vpbroadcastd ymm4, [rel cam_cameraY]
        vpsubd  ymm1, ymm1, ymm4
        vpbroadcastd ymm4, [rel cam_matrix + 24]
        vpmuldq ymm4, ymm1, ymm4
        vpsrlq  ymm4, ymm4, 15
        vpaddq  ymm3, ymm3, ymm4

        vpaddd  ymm5, ymm5, [rel visibility_index_one]
        vpcmpeqd ymm4, ymm4, ymm4
        vpgatherdd ymm2, [r10 + ymm5*4], ymm4
        vpbroadcastd ymm4, [rel cam_cameraZ]
        vpsubd  ymm2, ymm2, ymm4
        vpbroadcastd ymm4, [rel cam_matrix + 40]
        vpmuldq ymm4, ymm2, ymm4
        vpsrlq  ymm4, ymm4, 15
        vpaddq  ymm3, ymm3, ymm4

        vmovdqa ymm5, [rel visibility_low_dwords]
        vpermd  ymm4, ymm5, ymm3
        vmovdqu [r8], xmm4
        vpxor   ymm0, ymm0, ymm0
        vpcmpgtd ymm0, ymm4, ymm0
        vpsrld  ymm0, ymm0, 31
        vpackssdw ymm0, ymm0, ymm0
        vpackuswb ymm0, ymm0, ymm0
        vmovd   eax, xmm0
        mov     [r9], eax

        add     r10, 48
        add     r8, 16
        add     r9, 4
        sub     r11d, 4
        vmovdqa ymm5, [rel visibility_xyz_indices]
        jmp     .block
.tail:
        vzeroupper
        test    r11d, r11d
        jz      .return
        mov     rcx, r10
        mov     edx, r11d
        jmp     vk_calc_visibility_scalar
.empty:
        vzeroupper
.return:
        ret

section .rdata align=32
visibility_xyz_indices: dd 0, 0, 3, 3, 6, 6, 9, 9
visibility_index_one:   dd 1, 1, 1, 1, 1, 1, 1, 1
visibility_low_dwords:  dd 0, 2, 4, 6, 0, 0, 0, 0

section .text

global vk_virsort
vk_virsort:
        movzx   r9d, byte [rel virsort_shift] ; legacy callers retain the old selector
        mov     r10d, VK_RENDER_SORT_DIRECTION_FAR_TO_NEAR
        jmp     vk_virsort_impl

global vk_virsort_profiled
vk_virsort_profiled:
        mov     r10d, [rsp + 0x28]   ; 5th Win64 argument: sort direction
        jmp     vk_virsort_impl

vk_virsort_impl:
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r12, rcx            ; zet
        mov     r13, r8             ; caller-owned output is also the sort workspace
        mov     r14d, edx           ; n
        test    r14d, r14d
        jz      .done
        ; order[i] = i
        xor     ecx, ecx
.init:
        mov     [r13 + rcx*4], ecx
        inc     ecx
        cmp     ecx, edx
        jne     .init
        ; stable insertion sort by key=(uint16)((int16)low16(zet)>>shift),
        ; DESCENDING (far->near, like VirSort's 15->0 bucket gather)
        mov     r15, 1              ; i (64-bit)
.outer:
        cmp     r15, r14
        jae     .done
        mov     ebx, [r13 + r15*4]      ; key = order[i]
        mov     edx, [r12 + rbx*4]
        movsx   edx, dx
        mov     cl, r9b
        sar     edx, cl
        and     edx, 0xFFFF             ; key zet
        mov     rsi, r15
        dec     rsi                     ; j = i-1  (signed 64-bit)
.inner:
        cmp     rsi, 0
        jl      .place                  ; j<0 -> insert at front
        mov     eax, [r13 + rsi*4]      ; order[j]
        mov     eax, [r12 + rax*4]
        movsx   eax, ax
        mov     cl, r9b
        sar     eax, cl
        and     eax, 0xFFFF
        cmp     eax, edx
        je      .place                  ; equal keys retain source order
        test    r10d, r10d
        js      .ascending
        cmp     eax, edx
        ja      .place                  ; descending: prior key is farther
        jmp     .shift_prior
.ascending:
        cmp     eax, edx
        jb      .place                  ; ascending: prior key is nearer
.shift_prior:
        mov     eax, [r13 + rsi*4]
        mov     [r13 + rsi*4 + 4], eax  ; order[j+1] = order[j]
        dec     rsi
        jmp     .inner
.place:
        mov     [r13 + rsi*4 + 4], ebx  ; order[j+1] = key (rsi=-1 wraps to 0)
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
