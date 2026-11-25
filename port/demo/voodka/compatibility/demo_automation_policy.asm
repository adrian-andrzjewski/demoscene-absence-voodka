; demo_automation_policy.asm - adapt Demo thresholds to Engine automation.

BITS 64
DEFAULT REL

%include "win64_abi.inc"
%include "engine_input_abi.inc"

%define VK_SPACE 0x20
%define SPACE_SCANCODE 0x39

extern vk_engine_win32_automation_start_v1
extern vk_engine_win32_automation_stop_v1

global demo_automation_start
global demo_automation_stop

section .text

; int demo_automation_start(HWND, int32_t pauseMs, int32_t closeMs)
demo_automation_start:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x40                    ; shadow space + V1 config
        mov     dword [rsp + 0x20], ENGINE_INPUT_AUTOMATION_SIZE
        mov     dword [rsp + 0x24], VK_SPACE
        mov     dword [rsp + 0x28], SPACE_SCANCODE
        mov     dword [rsp + 0x2c], edx
        mov     dword [rsp + 0x30], r8d
        mov     dword [rsp + 0x34], 0
        mov     qword [rsp + 0x38], rcx
        lea     rcx, [rsp + 0x20]
        call    vk_engine_win32_automation_start_v1
        test    eax, eax
        setz    al
        movzx   eax, al
        add     rsp, 0x40
        pop     rbp
        ret

; uint32_t demo_automation_stop(void) - preserves Engine stop status.
demo_automation_stop:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        call    vk_engine_win32_automation_stop_v1
        add     rsp, 0x20
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
