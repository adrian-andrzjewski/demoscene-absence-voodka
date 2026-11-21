; world_profile.asm - immutable per-scene contracts for the shared VR world walk.

BITS 64
DEFAULT REL

%include "render_state.inc"

section .rdata align=8

; P2 and P5 share the 48-byte World schema and direct object/type table
; indexing. P5's original VIRSORT.PM shifts the signed depth key by four.
global vk_vr_world_profile_p2
vk_vr_world_profile_p2:
        dd VK_VR_WORLD_PROFILE_V1_SIZE
        dd VK_VR_WORLD_PROFILE_VERSION_1
        dd 48, 0, 4, 8, 12, 16, 44
        dd 1, 0, VK_VR_WORLD_SORT_FAR_TO_NEAR
        dd 4, 0, 4
        dd 2, 0, 10
        dd 256, 20

global vk_vr_world_profile_p5
vk_vr_world_profile_p5:
        dd VK_VR_WORLD_PROFILE_V1_SIZE
        dd VK_VR_WORLD_PROFILE_VERSION_1
        dd 48, 0, 4, 8, 12, 16, 44
        dd 1, 4, VK_VR_WORLD_SORT_FAR_TO_NEAR
        dd 4, 0, 4
        dd 2, 0, 10
        dd 256, 20
