; Profile-keyed parity wrapper for the production signed-16 ripple oracle.
; RCX points to VoodkaWaterRippleOracleArgsV1; EAX returns 1 on success.

BITS 64
DEFAULT REL

%include "water_ripple_step.inc"
%include "water_types.inc"

section .text

global vk_water_ripple_step_oracle_v1
vk_water_ripple_step_oracle_v1:
        mov     ax, [rcx + WORA1_VERSION]
        cmp     ax, VK_WATER_TYPES_VERSION_1
        jne     .reject
        mov     ax, [rcx + WORA1_STRUCT_SIZE]
        cmp     ax, VK_WATER_ORACLE_ARGS_V1_SIZE
        jne     .reject

        movzx   edx, word [rcx + WORA1_PROFILE_ID]
        cmp     edx, VK_WATER_SCENE_P2
        je      .p2
        cmp     edx, VK_WATER_SCENE_P5
        je      .p5
        cmp     edx, VK_WATER_SCENE_P7
        je      .p7
        jmp     .reject

.p2:
        cmp     dword [rcx + WORA1_SOURCE_STRIDE_BYTES], 320*2
        jne     .reject
        cmp     word [rcx + WORA1_DAMPING_SHIFT], 6
        jne     .reject
        mov     r8, [rcx + WORA1_SOURCE_CENTER]
        mov     r9, [rcx + WORA1_DESTINATION]
        test    r8, r8
        jz      .reject
        test    r9, r9
        jz      .reject
        VK_WATER_RIPPLE_STEP_I16_V1 r8, r9, 320*2, 6
        jmp     .accept

.p5:
        cmp     dword [rcx + WORA1_SOURCE_STRIDE_BYTES], 128*2
        jne     .reject
        cmp     word [rcx + WORA1_DAMPING_SHIFT], 6
        jne     .reject
        mov     r8, [rcx + WORA1_SOURCE_CENTER]
        mov     r9, [rcx + WORA1_DESTINATION]
        test    r8, r8
        jz      .reject
        test    r9, r9
        jz      .reject
        VK_WATER_RIPPLE_STEP_I16_V1 r8, r9, 128*2, 6
        jmp     .accept

.p7:
        cmp     dword [rcx + WORA1_SOURCE_STRIDE_BYTES], 160*2
        jne     .reject
        cmp     word [rcx + WORA1_DAMPING_SHIFT], 4
        jne     .reject
        mov     r8, [rcx + WORA1_SOURCE_CENTER]
        mov     r9, [rcx + WORA1_DESTINATION]
        test    r8, r8
        jz      .reject
        test    r9, r9
        jz      .reject
        VK_WATER_RIPPLE_STEP_I16_V1 r8, r9, 160*2, 4

.accept:
        mov     eax, 1
        ret

.reject:
        xor     eax, eax
        ret
