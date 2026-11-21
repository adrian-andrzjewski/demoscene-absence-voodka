; ABI leaf probes compile the production ripple recurrence with each scene's
; exact field stride and damping shift. RCX is the neighbor center and RDX is
; the old-value/next-write center on entry; R8 holds that destination because
; the production arithmetic uses DX as a 16-bit temporary.
BITS 64
DEFAULT REL

%include "water_ripple_step.inc"

section .text

global vk_water_ripple_step_p2
vk_water_ripple_step_p2:
        mov     r8, rdx
        VK_WATER_RIPPLE_STEP_I16_V1 rcx, r8, 320*2, 6
        ret

global vk_water_ripple_step_p5
vk_water_ripple_step_p5:
        mov     r8, rdx
        VK_WATER_RIPPLE_STEP_I16_V1 rcx, r8, 128*2, 6
        ret

global vk_water_ripple_step_p7
vk_water_ripple_step_p7:
        mov     r8, rdx
        VK_WATER_RIPPLE_STEP_I16_V1 rcx, r8, 160*2, 4
        ret
