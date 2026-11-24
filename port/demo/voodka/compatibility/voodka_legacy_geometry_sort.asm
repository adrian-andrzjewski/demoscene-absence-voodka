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
extern sinus          ; 1024-entry word sine (generated sin8.asm)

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
global r_x
global r_y
global r_z

shape_addr:  resd 1
srot_addr:   resd 1
n_addr:      resd 1
nrot_addr:   resd 1
inc_addr:    resd 1
con_addr:    resd 1
sort_addr:   resd 1
points:      resd 1
faces:       resd 1
r_x:         resw 1
r_y:         resw 1
r_z:         resw 1

s_x: resd 1
c_x: resd 1
s_y: resd 1
c_y: resd 1
s_z: resd 1
c_z: resd 1
ob1: resd 1
ob2: resd 1
ob3: resd 1
ob4: resd 1
ob5: resd 1
ob6: resd 1
ob7: resd 1
ob8: resd 1
ob9: resd 1

sort_mem: resd 1
global addr_tab
global sort_mem
addr_tab: resq 16           ; 64-bit pointers into the sort scratch
tab_len:  resd 16

section .text

; ================================================================== rot-matrix
; Build the 3x3 rotation matrix in ob1..ob9 from r_x/r_y/r_z (16-bit angles,
; masked to 0..1023) using the word sine table. Mirrors the original exactly.
build_matrix:
        ; rsi = sinus
        lea     rsi, [rel sinus]

        movsx   ebx, word [rel r_x]
        and     ebx, 0x3ff
        movsx   eax, word [rsi + rbx*2]
        mov     [rel s_x], eax
        movsx   eax, word [rsi + 512 + rbx*2]
        mov     [rel c_x], eax

        movsx   ebx, word [rel r_y]
        and     ebx, 0x3ff
        movsx   eax, word [rsi + rbx*2]
        mov     [rel s_y], eax
        movsx   eax, word [rsi + 512 + rbx*2]
        mov     [rel c_y], eax

        movsx   ebx, word [rel r_z]
        and     ebx, 0x3ff
        movsx   eax, word [rsi + rbx*2]
        mov     [rel s_z], eax
        movsx   eax, word [rsi + 512 + rbx*2]
        mov     [rel c_z], eax

        ; ob1 = c_y * c_z >> 15
        mov     eax, [rel c_y]
        imul    dword [rel c_z]
        sar     eax, 15
        mov     [rel ob1], eax
        ; ob2 = (c_x*s_z - s_x*s_y*c_z) >> 15
        mov     eax, [rel c_x]
        imul    dword [rel s_z]
        mov     ebx, [rel s_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel c_z]
        sub     ebx, eax
        sar     ebx, 15
        mov     [rel ob2], ebx
        ; ob3 = (s_x*s_z + c_x*s_y*c_z) >> 15
        mov     eax, [rel s_x]
        imul    dword [rel s_z]
        mov     ebx, [rel c_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel c_z]
        add     ebx, eax
        sar     ebx, 15
        mov     [rel ob3], ebx
        ; ob4 = c_y * s_z >> 15
        mov     eax, [rel c_y]
        imul    dword [rel s_z]
        sar     eax, 15
        mov     [rel ob4], eax
        ; ob5 = (c_x*c_z + s_x*s_y*s_z) >> 15
        mov     eax, [rel c_x]
        imul    dword [rel c_z]
        mov     ebx, [rel s_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel s_z]
        add     ebx, eax
        sar     ebx, 15
        mov     [rel ob5], ebx
        ; ob6 = (c_x*s_y*s_z - s_x*c_z) >> 15
        mov     eax, [rel s_x]
        imul    dword [rel c_z]
        mov     ebx, [rel c_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel s_z]
        sub     ebx, eax
        sar     ebx, 15
        mov     [rel ob6], ebx
        ; ob7 = -s_y
        mov     eax, [rel s_y]
        neg     eax
        mov     [rel ob7], eax
        ; ob8 = s_x * c_y >> 15
        mov     eax, [rel s_x]
        imul    dword [rel c_y]
        sar     eax, 15
        mov     [rel ob8], eax
        ; ob9 = c_x * c_y >> 15
        mov     eax, [rel c_x]
        imul    dword [rel c_y]
        sar     eax, 15
        mov     [rel ob9], eax
        ret

; ============================================================== rotate_shape
; rotate_shape - rotate vertex table (6 bytes/vertex) -> srot_addr,
;               points vertices. Uses shape_addr/srot_addr/points.
global rotate_shape
rotate_shape:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        sub     rsp, 0x20
        call    build_matrix
        mov     eax, [rel shape_addr]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     eax, [rel srot_addr]
        add     rax, qword [rel Code32_addr]
        mov     rdi, rax
        mov     ecx, [rel points]
.ro_1:
        movsx   eax, word [rsi]
        imul    dword [rel ob1]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [rsi+2]
        imul    dword [rel ob2]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [rsi+4]
        imul    dword [rel ob3]
        sar     eax, 15
        add     ebp, eax
        mov     [rdi], bp

        movsx   eax, word [rsi]
        imul    dword [rel ob4]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [rsi+2]
        imul    dword [rel ob5]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [rsi+4]
        imul    dword [rel ob6]
        sar     eax, 15
        add     ebp, eax
        mov     [rdi+2], bp

        movsx   eax, word [rsi]
        imul    dword [rel ob7]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [rsi+2]
        imul    dword [rel ob8]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [rsi+4]
        imul    dword [rel ob9]
        sar     eax, 15
        add     ebp, eax
        mov     [rdi+4], bp

        add     rsi, 6
        add     rdi, 6
        dec     ecx
        jnz     .ro_1

        add     rsp, 0x20
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; =========================================================== rotate_normals
; rotate_normals - rotate normals (4 bytes/vertex) -> nrot_addr,
;                  using ob1..ob6. Uses n_addr/nrot_addr/points.
global rotate_normals
rotate_normals:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        sub     rsp, 0x20
        call    build_matrix
        mov     eax, [rel n_addr]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     eax, [rel nrot_addr]
        add     rax, qword [rel Code32_addr]
        mov     rdi, rax
        mov     ecx, [rel points]
.ro_2:
        movsx   eax, word [rsi]
        imul    dword [rel ob1]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [rsi+2]
        imul    dword [rel ob2]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [rsi+4]
        imul    dword [rel ob3]
        sar     eax, 15
        add     ebp, eax
        mov     [rdi], bp

        movsx   eax, word [rsi]
        imul    dword [rel ob4]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [rsi+2]
        imul    dword [rel ob5]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [rsi+4]
        imul    dword [rel ob6]
        sar     eax, 15
        add     ebp, eax
        mov     [rdi+2], bp

        add     rsi, 6
        add     rdi, 4
        dec     ecx
        jnz     .ro_2

        add     rsp, 0x20
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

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

