; Demo audio compatibility/query adapter.
;
; Runtime state and transport queries belong to Engine.Audio. This adapter
; keeps the legacy vk_* entry points and retains application pause, input,
; quit, logging, and self-check policy in Demo.

BITS 64
DEFAULT REL

%include "engine_audio_runtime_abi.inc"
%include "engine_audio_wasapi_abi.inc"

extern Sleep
extern engine_audio_runtime_query
extern engine_audio_runtime_set_paused
extern vk_audio_is_paused
extern vk_timer_get_qpc_us
extern vk_platform_update_input
extern vk_platform_quit_requested
extern vk_app_shutdown_and_exit
extern vk_log_printf

global vk_audio_backend_modpos
global vk_audio_backend_mod_length
global vk_audio_backend_elapsed_seconds
global vk_audio_backend_pump
global vk_audio_backend_self_check

section .data
audio_self_check_format:
        db "[audio-asm] self-check: %.2fs device_frames=%u "
        db "underruns=%u markers=%u worker_exit=%u", 10, 0

section .text

; Initialize the private stack record used for one snapshot call.
%macro DEMO_AUDIO_INFO_INIT 1
        mov     qword [%1 + 0], 0
        mov     qword [%1 + 8], 0
        mov     qword [%1 + 16], 0
        mov     qword [%1 + 24], 0
        mov     qword [%1 + 32], 0
        mov     qword [%1 + 40], 0
        mov     qword [%1 + 48], 0
        mov     dword [%1 + ENGINE_AUDIO_RUNTIME_INFO_STRUCT_SIZE], ENGINE_AUDIO_RUNTIME_INFO_SIZE
        mov     dword [%1 + ENGINE_AUDIO_RUNTIME_INFO_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
%endmacro

; uint32_t vk::audioAsmModPos(void)
vk_audio_backend_modpos:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x60                    ; aligned call + 56-byte snapshot
        DEMO_AUDIO_INFO_INIT rsp + 0x20
        lea     rcx, [rsp + 0x20]
        call    engine_audio_runtime_query
        mov     eax, dword [rsp + 0x20 + ENGINE_AUDIO_RUNTIME_INFO_MODPOS]
        add     rsp, 0x60
        pop     rbp
        ret

; uint32_t vk::audioAsmModLength(void)
vk_audio_backend_mod_length:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x60
        DEMO_AUDIO_INFO_INIT rsp + 0x20
        lea     rcx, [rsp + 0x20]
        call    engine_audio_runtime_query
        mov     eax, dword [rsp + 0x20 + ENGINE_AUDIO_RUNTIME_INFO_ORDER_COUNT]
        add     rsp, 0x60
        pop     rbp
        ret

; double vk::audioAsmElapsedSec(void)
vk_audio_backend_elapsed_seconds:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x60
        DEMO_AUDIO_INFO_INIT rsp + 0x20
        lea     rcx, [rsp + 0x20]
        call    engine_audio_runtime_query
        movsd   xmm0, qword [rsp + 0x20 + ENGINE_AUDIO_RUNTIME_INFO_ELAPSED_SECONDS]
        add     rsp, 0x60
        pop     rbp
        ret

; void vk::audioAsmPump(void)
; Translate the app's pause state to the Engine transport command.
vk_audio_backend_pump:
        push    rbp
        mov     rbp, rsp
        push    r12
        sub     rsp, 0x68                    ; aligned call + local snapshot

        DEMO_AUDIO_INFO_INIT rsp + 0x20
        lea     rcx, [rsp + 0x20]
        call    engine_audio_runtime_query
        test    eax, eax
        jnz     .pump_done
        mov     eax, dword [rsp + 0x20 + ENGINE_AUDIO_RUNTIME_INFO_FLAGS]
        test    eax, ENGINE_AUDIO_RUNTIME_SHUTTING_DOWN
        jnz     .pump_done
        xor     r12d, r12d                    ; desired state: running
        test    eax, ENGINE_AUDIO_RUNTIME_PLAYING
        jz      .pump_pause
        call    vk_audio_is_paused
        test    al, al
        jz      .pump_send
.pump_pause:
        mov     r12d, 1                      ; app stopped or paused
.pump_send:
        mov     ecx, r12d
        call    engine_audio_runtime_set_paused
.pump_done:
        add     rsp, 0x68
        pop     r12
        pop     rbp
        ret

; int vk::audioAsmSelfCheck(int seconds)
; Run the app message/input pump while reporting the Engine transport snapshot.
vk_audio_backend_self_check:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x70                    ; aligned calls, varargs, snapshot

        mov     r12d, ecx                    ; query call may clobber RCX
        DEMO_AUDIO_INFO_INIT rsp + 0x30
        lea     rcx, [rsp + 0x30]
        call    engine_audio_runtime_query
        test    eax, eax
        jnz     .selfcheck_not_initialized

        test    r12d, r12d
        jg      .selfcheck_seconds_ready
        mov     r12d, 20
.selfcheck_seconds_ready:
        movsxd  r13, r12d
        imul    r13, 1000000
        call    vk_timer_get_qpc_us
        add     r13, rax                    ; deadline in microseconds

.selfcheck_loop:
        call    vk_timer_get_qpc_us
        cmp     rax, r13
        jae     .selfcheck_report
        call    vk_platform_update_input
        call    vk_platform_quit_requested
        test    al, al
        jz      .selfcheck_no_quit
        call    vk_app_shutdown_and_exit
.selfcheck_no_quit:
        call    vk_audio_backend_pump
        mov     ecx, 10
        call    Sleep
        jmp     .selfcheck_loop

.selfcheck_report:
        ; Refresh after the run so counters cover the full requested interval.
        lea     rcx, [rsp + 0x30]
        call    engine_audio_runtime_query
        test    eax, eax
        jnz     .selfcheck_failed
        mov     rdx, qword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_ELAPSED_SECONDS]
        mov     r8d, dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_DEVICE_FRAMES]
        mov     r9d, dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_UNDERRUN_EVENTS]
        mov     eax, dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_SNAPSHOT_UPDATES]
        mov     dword [rsp + 0x20], eax
        mov     eax, dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_PROVIDER_STATUS]
        mov     dword [rsp + 0x28], eax
        lea     rcx, [rel audio_self_check_format]
        call    vk_log_printf

        cmp     dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_UNDERRUN_EVENTS], 0
        jne     .selfcheck_failed
        mov     eax, dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_PROVIDER_STATUS]
        cmp     eax, ENGINE_AUDIO_WASAPI_OK
        je      .selfcheck_success
        cmp     eax, ENGINE_AUDIO_WASAPI_RUNNING
        jne     .selfcheck_failed
.selfcheck_success:
        xor     eax, eax
        jmp     .selfcheck_done
.selfcheck_not_initialized:
.selfcheck_failed:
        mov     eax, 1
.selfcheck_done:
        add     rsp, 0x70
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

%unmacro DEMO_AUDIO_INFO_INIT 1

section .note.GNU-stack noalloc noexec nowrite progbits
