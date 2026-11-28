; audio_dispatch.asm - production namespace-vk audio ABI.
;
; The dedicated player orchestration is native assembly. This file keeps the
; exact MSVC-decorated namespace ABI and disabled-mode behavior. The reference
; executable has its own audio.cpp ABI and never links this file.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

extern vk_audio_backend_init
extern vk_audio_backend_shutdown
extern vk_audio_backend_play
extern vk_audio_backend_stop
extern vk_audio_backend_modpos
extern vk_audio_backend_mod_length
extern vk_audio_backend_elapsed_seconds
extern vk_audio_backend_pump
extern vk_audio_backend_seek_rows
extern vk_audio_backend_seek_ms
extern vk_audio_backend_seek_order
extern vk_audio_backend_self_check
global vk_audio_init_impl
global vk_audio_shutdown_impl
global vk_audio_play_impl
global vk_audio_stop_impl
global vk_audio_get_modpos_impl
global vk_audio_get_mod_length_impl
global vk_audio_elapsed_seconds_impl
global vk_audio_pump_impl
global vk_audio_seek_rows_impl
global vk_audio_seek_ms_impl
global vk_audio_seek_order_impl
global vk_audio_self_check_impl

section .text

; int vk::audioInit(const char* modPath, int sampleRate)
vk_audio_init_impl:
        jmp     vk_audio_backend_init

; void vk::audioShutdown(void)
vk_audio_shutdown_impl:
        jmp     vk_audio_backend_shutdown

; int vk::audioPlay(void)
vk_audio_play_impl:
        jmp     vk_audio_backend_play

; int vk::audioStop(void)
vk_audio_stop_impl:
        jmp     vk_audio_backend_stop

; uint32_t vk::getModPos(void)
vk_audio_get_modpos_impl:
        jmp     vk_audio_backend_modpos

; uint32_t vk::getModLength(void)
vk_audio_get_mod_length_impl:
        jmp     vk_audio_backend_mod_length

; double vk::audioElapsedSec(void)
vk_audio_elapsed_seconds_impl:
        jmp     vk_audio_backend_elapsed_seconds

; void vk::audioPump(void)
vk_audio_pump_impl:
        jmp     vk_audio_backend_pump

; uint32_t vk::audioSeekRows(uint32_t modpos)
vk_audio_seek_rows_impl:
        jmp     vk_audio_backend_seek_rows

; uint32_t vk::audioSeekMs(int ms)
vk_audio_seek_ms_impl:
        jmp     vk_audio_backend_seek_ms

; uint32_t vk::audioSeekOrder(int order)
vk_audio_seek_order_impl:
        jmp     vk_audio_backend_seek_order

; int vk::audioSelfCheck(int seconds)
vk_audio_self_check_impl:
        jmp     vk_audio_backend_self_check

section .note.GNU-stack noalloc noexec nowrite progbits
