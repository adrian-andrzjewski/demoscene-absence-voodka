; bridge_shutdown.asm - production shutdown service adapters.
;
; win32_shutdown.asm owns the one-shot coordinator and ordering.  These
; narrow C ABI names now forward directly to the already native assembly
; owners, removing the last C++ wrapper bodies from that teardown path.

BITS 64
DEFAULT REL

extern vk_input_shutdown_impl
extern vk_audio_shutdown_impl
extern vk_recording_close_impl
extern vk_diagnostics_readback_shutdown_impl
extern vk_timeline_close
extern vk_renderer_shutdown_impl
extern vk_selector_reset_impl
extern asm_arena_platform_shutdown
extern vk_log_flush
extern vk_log_shutdown

global vk_shutdown_input
global vk_shutdown_audio
global vk_shutdown_recording
global vk_shutdown_diagnostics
global vk_shutdown_timeline
global vk_shutdown_present
global vk_shutdown_selectors
global vk_shutdown_platform
global vk_shutdown_log_flush
global vk_shutdown_log_shutdown

section .text

vk_shutdown_input:
        jmp     vk_input_shutdown_impl

vk_shutdown_audio:
        jmp     vk_audio_shutdown_impl

vk_shutdown_recording:
        jmp     vk_recording_close_impl

vk_shutdown_diagnostics:
        jmp     vk_diagnostics_readback_shutdown_impl

vk_shutdown_timeline:
        jmp     vk_timeline_close

vk_shutdown_present:
        jmp     vk_renderer_shutdown_impl

vk_shutdown_selectors:
        jmp     vk_selector_reset_impl

vk_shutdown_platform:
        jmp     asm_arena_platform_shutdown

vk_shutdown_log_flush:
        jmp     vk_log_flush

vk_shutdown_log_shutdown:
        jmp     vk_log_shutdown

section .note.GNU-stack noalloc noexec nowrite progbits
