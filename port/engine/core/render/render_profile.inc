; Low-frequency optional markers for scene geometry stages. The fast path
; preserves flags and touches no general or SIMD registers. The enabled path
; preserves Win64 volatile state and dynamically aligns the C ABI stack.
extern vk_enhanced_profile_enabled
extern vk_enhanced_profile_stage_v1

VK_ENHANCED_PROFILE_STAGE_TRANSFORM equ 1
VK_ENHANCED_PROFILE_STAGE_SORT equ 2
VK_ENHANCED_PROFILE_STAGE_PROJECTION equ 3
VK_ENHANCED_PROFILE_STAGE_TRANSFORM_PROJECT equ 4
VK_ENHANCED_PROFILE_STAGE_P4_SCENE_SUBMIT equ 5
VK_ENHANCED_PROFILE_STAGE_P3_INITIALIZATION equ 6
VK_ENHANCED_PROFILE_STAGE_P3_FIRST_PRESENT equ 7
VK_ENHANCED_PROFILE_STAGE_P3_ASSET_LOAD equ 8
VK_ENHANCED_PROFILE_STAGE_P3_TEXTURE_ADJUST equ 9
VK_ENHANCED_PROFILE_STAGE_P3_GEOMETRY_PREP equ 10

%macro VK_PROFILE_STAGE 2
        pushfq
        cmp     dword [rel vk_enhanced_profile_enabled], 0
        je      %%disabled
        push    rax
        push    rcx
        push    rdx
        push    r8
        push    r9
        push    r10
        push    r11
        push    r12
        mov     r12, rsp
        and     rsp, -16
        sub     rsp, 0x80
        movdqu  [rsp + 0x20], xmm0
        movdqu  [rsp + 0x30], xmm1
        movdqu  [rsp + 0x40], xmm2
        movdqu  [rsp + 0x50], xmm3
        movdqu  [rsp + 0x60], xmm4
        movdqu  [rsp + 0x70], xmm5
        mov     ecx, %1
        mov     edx, %2
        call    vk_enhanced_profile_stage_v1
        movdqu  xmm0, [rsp + 0x20]
        movdqu  xmm1, [rsp + 0x30]
        movdqu  xmm2, [rsp + 0x40]
        movdqu  xmm3, [rsp + 0x50]
        movdqu  xmm4, [rsp + 0x60]
        movdqu  xmm5, [rsp + 0x70]
        mov     rsp, r12
        pop     r12
        pop     r11
        pop     r10
        pop     r9
        pop     r8
        pop     rdx
        pop     rcx
        pop     rax
%%disabled:
        popfq
%endmacro

%macro VK_PROFILE_STAGE_BEGIN 1
        VK_PROFILE_STAGE %1, 1
%endmacro

%macro VK_PROFILE_STAGE_END 1
        VK_PROFILE_STAGE %1, 0
%endmacro
