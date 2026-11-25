; demo_window_events.asm - Demo policy for generic Engine window events.

BITS 64
DEFAULT REL

%include "win64_abi.inc"
%include "engine_window_abi.inc"

extern vk_key_down
extern vk_key_up
extern vk_pause_toggle
extern vk_request_quit

global demo_window_event_v1

section .text

; void callback(uint32_t eventType, uint32_t value, uint32_t flags,
;               void* userContext)
;
; Engine translates Win32 messages into this small event contract. Demo keeps
; the legacy scan-code map, pause-on-Space behavior, and quit policy here.
demo_window_event_v1:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        sub     rsp, 0x20                    ; RSP%16 == 0 at every CALL
        mov     r12d, edx                    ; event value / scan code
        mov     r13d, r8d                    ; event flags

        cmp     ecx, ENGINE_WINDOW_EVENT_KEY_DOWN_V1
        je      .key_down
        cmp     ecx, ENGINE_WINDOW_EVENT_KEY_UP_V1
        je      .key_up
        cmp     ecx, ENGINE_WINDOW_EVENT_CLOSE_REQUESTED_V1
        je      .quit
        cmp     ecx, ENGINE_WINDOW_EVENT_DESTROYED_V1
        je      .quit
        jmp     .done

.key_down:
        mov     ecx, r12d
        call    vk_key_down
        cmp     r12d, 0x39                   ; Space make code
        jne     .key_down_release
        test    r13d, ENGINE_WINDOW_KEY_REPEAT_V1
        jnz     .key_down_release
        call    vk_pause_toggle
.key_down_release:
        mov     ecx, r12d
        call    vk_key_up                    ; preserve legacy re-press semantics
        jmp     .done

.key_up:
        mov     ecx, r12d
        call    vk_key_up
        jmp     .done

.quit:
        call    vk_request_quit

.done:
        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
