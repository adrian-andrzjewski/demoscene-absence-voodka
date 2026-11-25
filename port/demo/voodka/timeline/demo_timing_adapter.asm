; demo_timing_adapter.asm - Demo timing, pause, and diagnostics adapter.
;
; Engine owns QPC state, 70 Hz pacing, and the absolute frame counter. This
; adapter preserves the legacy vk_timer_* entry points and keeps Demo-owned
; input/pause response, profiler boundaries, progress updates, and shutdown.

BITS 64
DEFAULT REL

%include "win64_abi.inc"
%include "engine_timer_abi.inc"

extern vk_engine_win32_timer_init_v1
extern vk_engine_win32_timer_get_qpc_us_v1
extern vk_engine_win32_timer_get_frame_counter_v1
extern vk_engine_win32_timer_reset_phase_v1
extern vk_engine_win32_timer_wait_v1
extern Sleep
extern vk_platform_update_input
extern vk_audio_is_paused
extern vk_platform_quit_requested
extern vk_app_shutdown_and_exit
extern vk_app_shutdown_all
extern vk_perf_init
extern vk_perf_stamp_begin
extern vk_perf_stamp_end
extern vk_perf_frame_close
extern vk_progress_update
extern vk_log_printf
extern ExitProcess

global vk_timer_init
global vk_timer_get_qpc_us
global vk_timer_get_frame_counter
global vk_timer_wait_vbl

section .rdata
timer_failure_format: db "[timer] Engine timer service failed (status=%u)", 10, 0

section .text

; uint32_t vk_timer_init(void) - root checks initialization before continuing.
vk_timer_init:
        sub     rsp, 0x28
        call    vk_engine_win32_timer_init_v1
        test    eax, eax
        jnz     .init_done
        ; Profiling is Demo-owned and starts after Engine has a valid QPC epoch.
        call    vk_perf_init
        xor     eax, eax
.init_done:
        add     rsp, 0x28
        ret

; uint64_t vk_timer_get_qpc_us(void)
vk_timer_get_qpc_us:
        sub     rsp, 0x28
        lea     rcx, [rsp + 0x20]
        call    vk_engine_win32_timer_get_qpc_us_v1
        test    eax, eax
        jnz     .qpc_failed
        mov     rax, [rsp + 0x20]
        add     rsp, 0x28
        ret
.qpc_failed:
        add     rsp, 0x28
        jmp     timer_service_failure

; uint64_t vk_timer_get_frame_counter(void)
vk_timer_get_frame_counter:
        sub     rsp, 0x28
        lea     rcx, [rsp + 0x20]
        call    vk_engine_win32_timer_get_frame_counter_v1
        test    eax, eax
        jnz     .frame_failed
        mov     rax, [rsp + 0x20]
        add     rsp, 0x28
        ret
.frame_failed:
        add     rsp, 0x28
        jmp     timer_service_failure

; int timer_maybe_shutdown(void) - Demo owns the response to Engine cancellation.
timer_maybe_shutdown:
        sub     rsp, 0x28
        call    vk_platform_quit_requested
        test    eax, eax
        jz      .not_requested
        call    vk_app_shutdown_and_exit
        mov     eax, 1
        add     rsp, 0x28
        ret
.not_requested:
        xor     eax, eax
        add     rsp, 0x28
        ret

; void vk::waitVbl(void)
vk_timer_wait_vbl:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x80                    ; RSP%16 == 0 at CALL

        call    vk_platform_update_input
        call    timer_maybe_shutdown
        test    eax, eax
        jnz     .wait_done
        call    vk_audio_is_paused
        test    al, al
        jz      .wait_pace

.wait_paused:
        call    vk_platform_update_input
        call    timer_maybe_shutdown
        test    eax, eax
        jnz     .wait_done
        call    vk_audio_is_paused
        test    al, al
        jz      .wait_pause_resumed
        mov     ecx, 5
        call    Sleep
        jmp     .wait_paused

.wait_pause_resumed:
        ; Preserve the absolute frame count while starting a fresh deadline.
        call    timer_maybe_shutdown
        test    eax, eax
        jnz     .wait_done
        call    vk_engine_win32_timer_reset_phase_v1
        test    eax, eax
        jnz     .wait_failure

.wait_pace:
        call    timer_maybe_shutdown
        test    eax, eax
        jnz     .wait_done
        ; Phase diagnostics begin after Demo input and pause handling, matching
        ; the old frame boundary and excluding time parked while paused.
        mov     ecx, 2                      ; PERF_SLOT_WAIT
        call    vk_perf_stamp_begin
        mov     ecx, ENGINE_TIMER_WAIT_PACED_V1
        call    vk_engine_win32_timer_wait_v1
        test    eax, eax
        jz      .wait_tick_ready
        cmp     eax, ENGINE_TIMER_STATUS_CANCELLED_V1
        je      .wait_cancelled
        jmp     .wait_failure

.wait_cancelled:
        call    timer_maybe_shutdown
        test    eax, eax
        jnz     .wait_done
        ; Cancellation is normally already visible through the Demo adapter;
        ; retain a safe response if a future Engine source adds another cause.
        call    vk_app_shutdown_and_exit
        jmp     .wait_done

.wait_tick_ready:
        mov     ecx, 2                      ; PERF_SLOT_WAIT
        mov     edx, 2                      ; PERF_STAGE_WAIT
        call    vk_perf_stamp_end
        call    vk_perf_frame_close
        call    vk_progress_update

.wait_done:
        add     rsp, 0x80
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

.wait_failure:
        ; Enter the noreturn helper with the ordinary Win64 function-entry
        ; alignment even though this branch is inside an aligned frame.
        sub     rsp, 8
        jmp     timer_service_failure

; Engine timer failures are fatal to timing/audio synchronization. Stop Demo
; before exiting; never let the assembly loop continue with a stale frame tick.
timer_service_failure:
        push    rbp
        mov     rbp, rsp
        push    r12
        sub     rsp, 0x28                    ; RSP%16 == 0 at CALL
        mov     r12d, eax
        lea     rcx, [rel timer_failure_format]
        mov     edx, r12d
        call    vk_log_printf
        call    vk_app_shutdown_all
        mov     ecx, 1
        call    ExitProcess
        int3

section .note.GNU-stack noalloc noexec nowrite progbits
