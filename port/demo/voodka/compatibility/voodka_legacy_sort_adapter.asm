; Preserve the legacy sort symbol while translating Demo state into an Engine view.

BITS 64
DEFAULT REL

%include "stable_radix_sort_u32_abi.inc"
%include "voodka_legacy_sort_scratch.inc"

extern Code32_addr
extern sort_addr
extern sort_mem
extern faces
extern vk_engine_stable_radix_sort_u32_v1

section .text
global sort
sort:
        cmp     dword [rel faces], 0
        je      .done
        push    rbp
        mov     rbp, rsp
        and     rsp, -16
        sub     rsp, 0x60                    ; shadow space + 64-byte view

        mov     dword [rsp + 0x20 + VK_ENGINE_RADIX_SORT_VIEW_STRUCT_SIZE], \
                VK_ENGINE_STABLE_RADIX_SORT_U32_VIEW_V1_SIZE
        mov     dword [rsp + 0x20 + VK_ENGINE_RADIX_SORT_VIEW_VERSION], \
                VK_ENGINE_STABLE_RADIX_SORT_U32_ABI_VERSION

        mov     eax, [rel sort_addr]
        add     rax, qword [rel Code32_addr]
        jc      .adapter_done
        mov     [rsp + 0x20 + VK_ENGINE_RADIX_SORT_VIEW_INPUT], rax
        mov     [rsp + 0x20 + VK_ENGINE_RADIX_SORT_VIEW_OUTPUT], rax

        mov     eax, [rel faces]
        mov     [rsp + 0x20 + VK_ENGINE_RADIX_SORT_VIEW_ELEMENT_COUNT], eax
        imul    rax, rax, 4
        mov     [rsp + 0x20 + VK_ENGINE_RADIX_SORT_VIEW_INPUT_LENGTH], rax
        mov     [rsp + 0x20 + VK_ENGINE_RADIX_SORT_VIEW_OUTPUT_LENGTH], rax

        mov     eax, [rel sort_mem]
        add     rax, qword [rel Code32_addr]
        jc      .adapter_done
        mov     [rsp + 0x20 + VK_ENGINE_RADIX_SORT_VIEW_SCRATCH], rax
        mov     qword [rsp + 0x20 + VK_ENGINE_RADIX_SORT_VIEW_SCRATCH_LENGTH], \
                VOODKA_SORT_SCRATCH_BYTES
        mov     dword [rsp + 0x20 + VK_ENGINE_RADIX_SORT_VIEW_RESERVED], 0

        lea     rcx, [rsp + 0x20]
        call    vk_engine_stable_radix_sort_u32_v1
.adapter_done:
        mov     rsp, rbp
        pop     rbp
.done:
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
