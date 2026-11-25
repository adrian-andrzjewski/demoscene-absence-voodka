; demo_input_state.asm - DOS key-map and input compatibility adapters.

BITS 64
DEFAULT REL

%include "win64_abi.inc"
%include "engine_input_abi.inc"
%include "engine_window_abi.inc"

%define VK_ESCAPE 0x1B
%define ESCAPE_SCANCODE 1
%define INPUT_POLL_INTERVAL_MS 8

extern vk_engine_win32_input_start_v1
extern vk_engine_win32_input_stop_v1
extern vk_engine_win32_input_request_cancel_v1
extern vk_engine_win32_input_cancel_requested_v1
extern vk_engine_win32_window_dispatch_v1

global demo_input_key_map
global demo_input_key_down
global demo_input_key_up
global demo_input_key_reset
global demo_input_key_is_down
global demo_input_clear_escape
global demo_input_escape_queued
global vk_input_init_impl
global vk_input_shutdown_impl
global vk_input_is_key_down_impl
global vk_input_update_impl
global vk_input_key_down_impl
global vk_input_key_up_impl
global vk_input_key_reset_impl
global vk_input_raw_key_map_impl
global vk_input_clear_escape_queue_impl
global vk_input_escape_queued_impl
global vk_input_request_quit_impl
global vk_input_quit_requested_impl

section .bss
align 8
demo_input_window:       resq 1
demo_key_map_state:      resb 128
demo_escape_queued_flag: resb 1

section .text

; uint8_t* demo_input_key_map(void)
demo_input_key_map:
        lea     rax, [rel demo_key_map_state]
        ret

; void demo_input_key_down(uint32_t scancode)
demo_input_key_down:
        cmp     ecx, 128
        jae     .done
        lea     rax, [rel demo_key_map_state]
        mov     byte [rax + rcx], 1
        cmp     ecx, ESCAPE_SCANCODE
        jne     .done
        mov     byte [rel demo_escape_queued_flag], 1
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        call    vk_engine_win32_input_request_cancel_v1
        mov     rsp, rbp
        pop     rbp
.done:
        ret

; void demo_input_key_up(uint32_t scancode)
demo_input_key_up:
        cmp     ecx, 128
        jae     .done
        lea     rax, [rel demo_key_map_state]
        mov     byte [rax + rcx], 0
.done:
        ret

; void demo_input_key_reset(void)
demo_input_key_reset:
        lea     rax, [rel demo_key_map_state]
        xor     ecx, ecx
.reset_loop:
        mov     byte [rax + rcx], 0
        inc     ecx
        cmp     ecx, 128
        jb      .reset_loop
        ret

; int demo_input_key_is_down(int32_t scancode)
demo_input_key_is_down:
        test    ecx, ecx
        js      .not_down
        cmp     ecx, 128
        jae     .not_down
        lea     rax, [rel demo_key_map_state]
        movzx   eax, byte [rax + rcx]
        ret
.not_down:
        xor     eax, eax
        ret

; void demo_input_clear_escape(void)
demo_input_clear_escape:
        mov     byte [rel demo_escape_queued_flag], 0
        ret

; int demo_input_escape_queued(void)
demo_input_escape_queued:
        movzx   eax, byte [rel demo_escape_queued_flag]
        ret

; bool vk::inputInit(void* window)
vk_input_init_impl:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x30
        mov     [rsp + 0x20], rcx
        mov     edx, VK_ESCAPE
        mov     r8d, INPUT_POLL_INTERVAL_MS
        call    vk_engine_win32_input_start_v1
        test    eax, eax
        jnz     .init_failed
        mov     rcx, [rsp + 0x20]
        mov     [rel demo_input_window], rcx
        mov     eax, 1
        jmp     .init_done
.init_failed:
        xor     eax, eax
.init_done:
        add     rsp, 0x30
        pop     rbp
        ret

; uint32_t vk::inputShutdown(void) - preserve Engine status and window on error.
vk_input_shutdown_impl:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        call    vk_engine_win32_input_stop_v1
        test    eax, eax
        jnz     .shutdown_done
        mov     qword [rel demo_input_window], 0
.shutdown_done:
        add     rsp, 0x20
        pop     rbp
        ret

; int vk::isKeyDown(int32_t scancode)
vk_input_is_key_down_impl:
        jmp     demo_input_key_is_down

; void vk::updateInput(void)
vk_input_update_impl:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x30
        mov     dword [rsp + 0x20], ENGINE_WINDOW_PUMP_STATUS_NONE_V1
        mov     rcx, [rel demo_input_window]
        lea     rdx, [rsp + 0x20]
        call    vk_engine_win32_window_dispatch_v1
        test    eax, eax
        jz      .cancel
        test    dword [rsp + 0x20], ENGINE_WINDOW_PUMP_STATUS_QUIT_V1
        jz      .update_done
.cancel:
        call    vk_engine_win32_input_request_cancel_v1
.update_done:
        add     rsp, 0x30
        pop     rbp
        ret

; void vk::keyDown(uint8_t scancode)
vk_input_key_down_impl:
        movzx   ecx, cl
        jmp     demo_input_key_down

; void vk::keyUp(uint8_t scancode)
vk_input_key_up_impl:
        movzx   ecx, cl
        jmp     demo_input_key_up

; void vk::keyReset(void)
vk_input_key_reset_impl:
        jmp     demo_input_key_reset

; uint8_t* vk::rawKeyMap(void)
vk_input_raw_key_map_impl:
        jmp     demo_input_key_map

; void vk::clearEscapeQueue(void)
vk_input_clear_escape_queue_impl:
        jmp     demo_input_clear_escape

; bool vk::escapeQueued(void)
vk_input_escape_queued_impl:
        jmp     demo_input_escape_queued

; void vk::requestQuit(void)
vk_input_request_quit_impl:
        jmp     vk_engine_win32_input_request_cancel_v1

; bool vk::quitRequested(void)
vk_input_quit_requested_impl:
        jmp     vk_engine_win32_input_cancel_requested_v1

section .note.GNU-stack noalloc noexec nowrite progbits
