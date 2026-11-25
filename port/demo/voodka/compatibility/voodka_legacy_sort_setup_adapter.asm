; VOODKA legacy painter-sort scratch allocation and bucket setup.
;
; The historical prep_sort symbol is imported directly by the scene code.
; EOS allocation, arena offsets, and the P2/P5 bucket-table layout are Demo
; policy. The generic stable uint32 sorter receives a bounded view separately.

BITS 64
DEFAULT REL

%include "eos.inc"
%include "voodka_legacy_sort_scratch.inc"

extern Code32_addr
extern eos_dispatch
extern sort_mem
extern addr_tab

section .text
global prep_sort
prep_sort:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rdi
        sub     rsp, 0x20
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, VOODKA_SORT_SCRATCH_BYTES
        call    eos_dispatch
        mov     [rel sort_mem], edx
        ; Build Demo's P2/P5 bucket pointers in the allocated scratch block.
        lea     rdi, [rel addr_tab]
        mov     eax, [rel sort_mem]
        add     rax, qword [rel Code32_addr]
        mov     ecx, VOODKA_SORT_BUCKET_COUNT
.make_addr:
        mov     [rdi], rax
        add     rdi, 8
        add     rax, VOODKA_SORT_BUCKET_BYTES
        dec     ecx
        jnz     .make_addr
        add     rsp, 0x20
        pop     rdi
        pop     rbx
        pop     rbp
        ret
