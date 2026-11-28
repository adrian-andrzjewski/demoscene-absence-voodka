; bridge_timing_audio.asm - production timing/audio C ABI adapters.
;
; These are the second bridge slice.  They preserve the existing C ABI used by
; demo/voodka/compatibility/eos_dispatch.asm while forwarding directly to the already assembly-owned
; QPC/timer and dedicated-player namespace ABI. The reference host's thin
; native audio adapter forwards into the same dedicated-player services.

BITS 64
DEFAULT REL

extern vk_timer_wait_vbl
extern vk_timer_get_frame_counter
extern vk_audio_pump_impl
extern vk_audio_get_modpos_impl
extern vk_audio_elapsed_seconds_impl
extern vk_audio_play_impl
extern vk_audio_stop_impl
extern vk_audio_seek_rows_impl
extern vk_audio_seek_ms_impl
extern vk_audio_seek_order_impl

global vk_wait_vbl
global vk_get_modpos
global vk_get_modpos_snapshot
global vk_audio_elapsed_us
global vk_audio_play
global vk_audio_stop
global vk_audio_clear
global vk_audio_set_pattern
global vk_audio_seek_rows
global vk_audio_seek_ms
global vk_audio_seek_order

section .bss align=8
bridge_wait_vbl_previous: resq 1
bridge_last_modpos:      resd 1

section .rodata align=8
bridge_one_million: dq 1000000.0

section .text

; uint64_t vk_wait_vbl(void)
;
; The EOS service returns the delta since the preceding call, not the
; absolute frame counter.  The first call therefore returns the current
; counter because the C++ static previous value was zero-initialized.
vk_wait_vbl:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20                    ; RSP%16 == 0 at every CALL
        call    vk_timer_wait_vbl
        call    vk_timer_get_frame_counter
        mov     rcx, [rel bridge_wait_vbl_previous]
        mov     [rel bridge_wait_vbl_previous], rax
        sub     rax, rcx
        add     rsp, 0x20
        pop     rbp
        ret

; uint32_t vk_get_modpos(void)
vk_get_modpos:
        sub     rsp, 0x28
        call    vk_audio_pump_impl
        call    vk_audio_get_modpos_impl
        mov     [rel bridge_last_modpos], eax
        add     rsp, 0x28
        ret

; uint32_t vk_get_modpos_snapshot(void)
;
; The production recorder reads the last ModPos requested by the scene core.
; This avoids an extra audio-clock poll after raster work has completed.
vk_get_modpos_snapshot:
        mov     eax, [rel bridge_last_modpos]
        ret

; uint64_t vk_audio_elapsed_us(void)
vk_audio_elapsed_us:
        sub     rsp, 0x28
        call    vk_audio_elapsed_seconds_impl
        mulsd   xmm0, [rel bridge_one_million]
        cvttsd2si rax, xmm0
        add     rsp, 0x28
        ret

; int vk_audio_play(void)
vk_audio_play:
        jmp     vk_audio_play_impl

; int vk_audio_stop(void)
vk_audio_stop:
        jmp     vk_audio_stop_impl

; void vk_audio_clear(void)
vk_audio_clear:
        ret

; void vk_audio_set_pattern(int pos)
vk_audio_set_pattern:
        ret

; uint32_t vk_audio_seek_rows(uint32_t modpos)
vk_audio_seek_rows:
        jmp     vk_audio_seek_rows_impl

; uint32_t vk_audio_seek_ms(int milliseconds)
vk_audio_seek_ms:
        jmp     vk_audio_seek_ms_impl

; uint32_t vk_audio_seek_order(int order)
vk_audio_seek_order:
        jmp     vk_audio_seek_order_impl

section .note.GNU-stack noalloc noexec nowrite progbits
