; VOODKA legacy geometry and painter-sort compatibility routines.
; Derived from CODE/INC/ENGINE.ASM. Demo owns the mutable arena-offset state;
; reusable transforms and math move to Engine.Core behind explicit views.
;
; Pointer model: the original stored "linear" addresses in 32-bit globals
; (shape_addr, srot_addr, n_addr, nrot_addr, inc_addr, con_addr) and added
; Code32_addr when dereferencing. Here those globals hold arena offsets and
; the routines add the qword Code32_addr base before use.
;
; ABI: callee-saved rbx,rsi,rdi,r12-r15,rbp preserved; all routines are
; called from NASM only (no C) so register use is per the original where
; practical. Legacy allocation/setup is kept in Demo compatibility.

BITS 64
DEFAULT REL

%include "sort_contract.inc"

extern Code32_addr

section .bss align=16
; exports (mirror the original PUBLIC surface)
global shape_addr
global srot_addr
global n_addr
global nrot_addr
global inc_addr
global con_addr
global sort_addr
global points
global faces

shape_addr:  resd 1
srot_addr:   resd 1
n_addr:      resd 1
nrot_addr:   resd 1
inc_addr:    resd 1
con_addr:    resd 1
sort_addr:   resd 1
points:      resd 1
faces:       resd 1
sort_mem: resd 1
global addr_tab
global sort_mem
addr_tab: resq 16           ; 64-bit pointers into the sort scratch
tab_len:  resd 16

section .text

; ========================================================= sort

; sort - radix sort of `faces` values at sort_addr using 4 passes of 4 bits.
; Each pass is emitted as a macro so its local labels are unique per pass.
%macro SORT_PASS 1          ; %1 = bit shift
        ; clear tab_len
        lea     rdi, [rel tab_len]
        xor     eax, eax
        mov     ecx, ENGINE_SORT_BUCKET_COUNT
        rep stosd
        ; first pass: count + scatter
        ; (tab_len/addr_tab are .bss data - use register bases, not [sym+index],
        ;  to avoid ADDR32 relocations to high VA .bss)
        lea     r14, [rel tab_len]
        lea     r15, [rel addr_tab]
        mov     eax, [rel sort_addr]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     ecx, [rel faces]
%%main_sort_loop:
        lodsd
        mov     ebx, eax
        shr     ebx, %1
        and     ebx, 0x0f
        mov     edx, [r14 + rbx*4]
        inc     dword [r14 + rbx*4]
        mov     rdi, [r15 + rbx*8]
        mov     [rdi + rdx*4], eax
        dec     ecx
        jnz     %%main_sort_loop
        ; distribute back
        lea     rbx, [rel tab_len]
        mov     eax, [rel sort_mem]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     eax, [rel sort_addr]
        add     rax, qword [rel Code32_addr]
        mov     rdi, rax
        mov     bp, ENGINE_SORT_BUCKET_COUNT
%%norm:
        push    rsi
        mov     ecx, [rbx]
        or      cx, cx
        jz      %%skip
        rep movsd
%%skip:
        pop     rsi
        add     rbx, 4
        add     rsi, ENGINE_SORT_BUCKET_DRAWER_BYTES
        dec     bp
        jnz     %%norm
%endmacro

global sort
sort:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r14
        push    r15
        sub     rsp, 0x30
        SORT_PASS 0
        SORT_PASS 4
        SORT_PASS 8
        SORT_PASS 12
        add     rsp, 0x30
        pop     r15
        pop     r14
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

