; engine_sort.asm - Demo's legacy scratch allocation adapter for Engine sort.
;
; The historical prep_sort symbol is imported directly by the scene code.
; Keep that ABI here, where EOS allocation and arena offsets are translated,
; while the radix-sort state and algorithm remain with Engine.

BITS 64
DEFAULT REL

%include "eos.inc"
%include "sort_contract.inc"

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
        mov     edx, ENGINE_SORT_SCRATCH_BYTES
        call    eos_dispatch
        mov     [rel sort_mem], edx
        ; build addr_tab: each entry is one bucket in the shared scratch block
        lea     rdi, [rel addr_tab]
        mov     eax, [rel sort_mem]
        add     rax, qword [rel Code32_addr]
        mov     ecx, ENGINE_SORT_BUCKET_COUNT
.make_addr:
        mov     [rdi], rax
        add     rdi, 8
        add     rax, ENGINE_SORT_BUCKET_DRAWER_BYTES
        dec     ecx
        jnz     .make_addr
        add     rsp, 0x20
        pop     rdi
        pop     rbx
        pop     rbp
        ret
