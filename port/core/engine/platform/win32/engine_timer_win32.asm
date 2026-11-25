; engine_timer_win32.asm - reusable Win32 QPC epoch and frame pacing.
;
; Demo owns pause/input response, progress, profiling, and EOS delta policy.
; This provider owns only the QPC clock, 70 Hz deadline, frame counter, and
; cancellation-aware wait. The one process timer is initialized by its root.

BITS 64
DEFAULT REL

%include "engine_timer_abi.inc"

extern QueryPerformanceFrequency
extern QueryPerformanceCounter
extern Sleep
extern vk_engine_win32_input_cancel_requested_v1

global vk_engine_win32_timer_init_v1
global vk_engine_win32_timer_get_qpc_us_v1
global vk_engine_win32_timer_get_frame_counter_v1
global vk_engine_win32_timer_reset_phase_v1
global vk_engine_win32_timer_wait_v1

section .bss
align 8
timer_qpc_frequency:       resq 1
timer_start_count:         resq 1
timer_next_tick:           resq 1
timer_period_counts:       resq 1
timer_sleep_threshold:     resq 1
timer_frame_counter:       resq 1
timer_initialized:         resd 1

section .rdata
align 8
timer_one_million:         dq 1000000.0
timer_one_thousand:        dq 1000.0
timer_hertz:               dq 70.0
timer_twelve_hundred_us:   dq 1200.0

section .text

; uint32_t vk_engine_win32_timer_init_v1(void)
vk_engine_win32_timer_init_v1:
        sub     rsp, 0x28
        mov     dword [rel timer_initialized], 0
        lea     rcx, [rel timer_qpc_frequency]
        call    QueryPerformanceFrequency
        test    eax, eax
        jz      .init_failed
        cmp     qword [rel timer_qpc_frequency], 0
        jle     .init_failed

        lea     rcx, [rel timer_start_count]
        call    QueryPerformanceCounter
        test    eax, eax
        jz      .init_failed

        cvtsi2sd xmm0, qword [rel timer_qpc_frequency]
        divsd   xmm0, [rel timer_hertz]
        cvttsd2si rax, xmm0
        test    rax, rax
        jle     .init_failed
        mov     [rel timer_period_counts], rax

        cvtsi2sd xmm0, qword [rel timer_qpc_frequency]
        mulsd   xmm0, [rel timer_twelve_hundred_us]
        divsd   xmm0, [rel timer_one_million]
        cvttsd2si rax, xmm0
        mov     [rel timer_sleep_threshold], rax

        lea     rcx, [rel timer_next_tick]
        call    QueryPerformanceCounter
        test    eax, eax
        jz      .init_failed

        mov     qword [rel timer_frame_counter], 0
        mov     dword [rel timer_initialized], 1
        xor     eax, eax
        add     rsp, 0x28
        ret
.init_failed:
        mov     eax, ENGINE_TIMER_STATUS_PLATFORM_FAILURE_V1
        add     rsp, 0x28
        ret

; uint32_t vk_engine_win32_timer_get_qpc_us_v1(uint64_t* out_qpc_us)
vk_engine_win32_timer_get_qpc_us_v1:
        test    rcx, rcx
        jz      .qpc_invalid
        cmp     dword [rel timer_initialized], 1
        jne     .qpc_not_initialized
        sub     rsp, 0x38
        mov     [rsp + 0x20], rcx
        lea     rcx, [rsp + 0x28]
        call    QueryPerformanceCounter
        test    eax, eax
        jz      .qpc_platform_failure

        mov     rax, [rsp + 0x28]
        sub     rax, [rel timer_start_count]
        cvtsi2sd xmm0, rax
        mulsd   xmm0, [rel timer_one_million]
        cvtsi2sd xmm1, qword [rel timer_qpc_frequency]
        divsd   xmm0, xmm1
        cvttsd2si rax, xmm0
        mov     rcx, [rsp + 0x20]
        mov     [rcx], rax
        xor     eax, eax
        add     rsp, 0x38
        ret
.qpc_invalid:
        mov     eax, ENGINE_TIMER_STATUS_INVALID_ARGUMENT_V1
        ret
.qpc_not_initialized:
        mov     eax, ENGINE_TIMER_STATUS_NOT_INITIALIZED_V1
        ret
.qpc_platform_failure:
        mov     eax, ENGINE_TIMER_STATUS_PLATFORM_FAILURE_V1
        add     rsp, 0x38
        ret

; uint32_t vk_engine_win32_timer_get_frame_counter_v1(uint64_t* out_frames)
vk_engine_win32_timer_get_frame_counter_v1:
        test    rcx, rcx
        jz      .frame_invalid
        cmp     dword [rel timer_initialized], 1
        jne     .frame_not_initialized
        mov     rax, [rel timer_frame_counter]
        mov     [rcx], rax
        xor     eax, eax
        ret
.frame_invalid:
        mov     eax, ENGINE_TIMER_STATUS_INVALID_ARGUMENT_V1
        ret
.frame_not_initialized:
        mov     eax, ENGINE_TIMER_STATUS_NOT_INITIALIZED_V1
        ret

; uint32_t vk_engine_win32_timer_reset_phase_v1(void)
vk_engine_win32_timer_reset_phase_v1:
        cmp     dword [rel timer_initialized], 1
        jne     .reset_not_initialized
        sub     rsp, 0x28
        lea     rcx, [rel timer_next_tick]
        call    QueryPerformanceCounter
        test    eax, eax
        jz      .reset_platform_failure
        xor     eax, eax
        add     rsp, 0x28
        ret
.reset_not_initialized:
        mov     eax, ENGINE_TIMER_STATUS_NOT_INITIALIZED_V1
        ret
.reset_platform_failure:
        mov     eax, ENGINE_TIMER_STATUS_PLATFORM_FAILURE_V1
        add     rsp, 0x28
        ret

; uint32_t vk_engine_win32_timer_wait_v1(uint32_t flags)
vk_engine_win32_timer_wait_v1:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x80                    ; RSP%16 == 0 at CALL
        mov     r14d, ecx

        cmp     dword [rel timer_initialized], 1
        jne     .wait_not_initialized
        cmp     r14d, ENGINE_TIMER_WAIT_PACED_V1
        ja      .wait_invalid
        call    timer_check_cancel
        test    eax, eax
        jnz     .wait_cancelled

        mov     rax, [rel timer_next_tick]
        add     rax, [rel timer_period_counts]
        mov     r13, rax                       ; next deadline
        test    r14d, r14d
        jz      .wait_tick_ready

.wait_pace:
        call    timer_check_cancel
        test    eax, eax
        jnz     .wait_cancelled
        lea     rcx, [rsp + 0x20]
        call    QueryPerformanceCounter
        test    eax, eax
        jz      .wait_platform_failure
        mov     rax, [rsp + 0x20]
        mov     r12, r13
        sub     r12, rax                       ; signed delta
        jle     .wait_tick_ready
        cmp     r12, [rel timer_sleep_threshold]
        jle     .wait_spin

        cvtsi2sd xmm0, r12
        mulsd   xmm0, [rel timer_one_thousand]
        cvtsi2sd xmm1, qword [rel timer_qpc_frequency]
        divsd   xmm0, xmm1
        cvttsd2si rax, xmm0
        cmp     rax, 1
        jle     .wait_pace
        dec     eax
        mov     ecx, eax
        call    Sleep
        jmp     .wait_pace

.wait_spin:
        call    timer_check_cancel
        test    eax, eax
        jnz     .wait_cancelled
        lea     rcx, [rsp + 0x20]
        call    QueryPerformanceCounter
        test    eax, eax
        jz      .wait_platform_failure
        mov     rax, [rsp + 0x20]
        cmp     rax, r13
        jae     .wait_tick_ready
        jmp     .wait_spin

.wait_tick_ready:
        mov     [rel timer_next_tick], r13
        lock    inc qword [rel timer_frame_counter]
        xor     eax, eax
        jmp     .wait_done
.wait_cancelled:
        mov     eax, ENGINE_TIMER_STATUS_CANCELLED_V1
        jmp     .wait_done
.wait_invalid:
        mov     eax, ENGINE_TIMER_STATUS_INVALID_ARGUMENT_V1
        jmp     .wait_done
.wait_not_initialized:
        mov     eax, ENGINE_TIMER_STATUS_NOT_INITIALIZED_V1
        jmp     .wait_done
.wait_platform_failure:
        mov     eax, ENGINE_TIMER_STATUS_PLATFORM_FAILURE_V1
.wait_done:
        add     rsp, 0x80
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

timer_check_cancel:
        sub     rsp, 0x28
        call    vk_engine_win32_input_cancel_requested_v1
        add     rsp, 0x28
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
