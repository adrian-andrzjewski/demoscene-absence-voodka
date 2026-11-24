; Demo audio compatibility/lifecycle adapter.
;
; Engine.Audio owns runtime storage, worker lifetime, synchronization,
; transport controls, and rollback. Demo retains payload ownership, the
; environment failure hook, log policy, and the existing vk_* ABI.

BITS 64
DEFAULT REL

%include "engine_audio_abi.inc"
%include "engine_audio_runtime_abi.inc"

extern GetEnvironmentVariableA
extern Sleep
extern engine_audio_runtime_init
extern engine_audio_runtime_shutdown
extern engine_audio_runtime_play
extern engine_audio_runtime_stop
extern engine_audio_runtime_query
extern voodka_embedded_module_decoded
extern voodka_embedded_module_size
extern vk_log_printf

global vk_audio_backend_init
global vk_audio_backend_shutdown
global vk_audio_backend_play
global vk_audio_backend_stop

section .data
audio_fail_environment:
        db "VOODKA_ASM_AUDIO_FAIL_DEVICE", 0
audio_forced_failure_message:
        db "[audio-asm] forced device failure injection", 10, 0
audio_storage_failure_format:
        db "[audio-asm] native module/storage preparation failed "
        db "status=%u", 10, 0
audio_ring_failure_message:
        db "[audio-asm] ring initialization failed", 10, 0
audio_prebuffer_failure_format:
        db "[audio-asm] producer prebuffer failed failed=%ld done=%ld "
        db "error=%ld write=%u read=%u", 10, 0
audio_worker_creation_failure_message:
        db "[audio-asm] worker controller creation failed", 10, 0
audio_worker_exit_failure_message:
        db "[audio-asm] assembly WASAPI worker exited during startup", 10, 0
audio_active_format:
        db "[audio-asm] dedicated player active, orders=%u, 44100Hz stereo", 10, 0
audio_stopped_format:
        db "[audio-asm] stopped: device_frames=%u underruns=%u markers=%u", 10, 0

section .rdata align=4
audio_module_profile:
        dd ENGINE_AUDIO_CONFIG_SIZE
        dd ENGINE_AUDIO_ABI_VERSION
        dd ENGINE_AUDIO_PROFILE_FT2_14CH_44100_S16_STEREO
        dd 0

section .text

; int vk::audioAsmInit(const char* modPath, int sampleRate)
; The legacy arguments remain accepted; the shipped runtime selects the
; embedded module and its single supported 44.1 kHz stereo profile.
vk_audio_backend_init:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x120                   ; aligned calls and local ABI records

        mov     r15, rcx                    ; legacy non-null path gate
        mov     dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_STRUCT_SIZE], ENGINE_AUDIO_RUNTIME_INFO_SIZE
        mov     dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        lea     rcx, [rsp + 0x30]
        call    engine_audio_runtime_query
        test    eax, eax
        jnz     .init_check_hook
        test    dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_FLAGS], ENGINE_AUDIO_RUNTIME_INITIALIZED
        jnz     .init_success

.init_check_hook:
        lea     rcx, [rel audio_fail_environment]
        lea     rdx, [rsp + 0xD0]
        mov     r8d, 4
        call    GetEnvironmentVariableA
        test    eax, eax
        jz      .init_no_forced_failure
        lea     rcx, [rel audio_forced_failure_message]
        call    vk_log_printf
        xor     eax, eax
        jmp     .init_done

.init_no_forced_failure:
        test    r15, r15
        jz      .init_invalid_argument

        ; Build the borrowed view from Demo-owned embedded payload bytes.
        mov     dword [rsp + 0x70 + ENGINE_AUDIO_MODULE_VIEW_BYTES], ENGINE_AUDIO_MODULE_VIEW_SIZE
        mov     dword [rsp + 0x70 + ENGINE_AUDIO_MODULE_VIEW_ABI_VERSION], ENGINE_AUDIO_ABI_VERSION
        lea     rax, [rel voodka_embedded_module_decoded]
        mov     qword [rsp + 0x70 + ENGINE_AUDIO_MODULE_VIEW_DATA], rax
        mov     eax, dword [rel voodka_embedded_module_size]
        mov     dword [rsp + 0x70 + ENGINE_AUDIO_MODULE_VIEW_BYTE_SIZE], eax
        mov     dword [rsp + 0x70 + ENGINE_AUDIO_MODULE_VIEW_FLAGS], 0

        ; Initialize the versioned failure record before entering Engine.
        mov     dword [rsp + 0x90 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STRUCT_SIZE], ENGINE_AUDIO_RUNTIME_INIT_RESULT_SIZE
        mov     dword [rsp + 0x90 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        mov     qword [rsp + 0x90 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STATUS], 0
        mov     qword [rsp + 0x98 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_DETAIL], 0
        mov     qword [rsp + 0xA0 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PRODUCER_ERROR], 0
        mov     qword [rsp + 0xA8 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PROVIDER_STATUS], 0

        lea     rcx, [rsp + 0x70]
        lea     rdx, [rel audio_module_profile]
        lea     r8, [rsp + 0x90]
        call    engine_audio_runtime_init
        test    eax, eax
        jz      .init_started

        mov     r12d, eax
        mov     eax, dword [rsp + 0x90 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_STAGE]
        cmp     eax, ENGINE_AUDIO_RUNTIME_INIT_STAGE_STORAGE
        je      .init_storage_failure
        cmp     eax, ENGINE_AUDIO_RUNTIME_INIT_STAGE_RING
        je      .init_ring_failure
        cmp     eax, ENGINE_AUDIO_RUNTIME_INIT_STAGE_PRODUCER
        je      .init_prebuffer_failure
        cmp     eax, ENGINE_AUDIO_RUNTIME_INIT_STAGE_OUTPUT_START
        je      .init_worker_creation_failure
        cmp     eax, ENGINE_AUDIO_RUNTIME_INIT_STAGE_OUTPUT_EXIT
        je      .init_worker_exit_failure
        mov     eax, r12d
        jmp     .init_failure_return

.init_storage_failure:
        lea     rcx, [rel audio_storage_failure_format]
        mov     edx, dword [rsp + 0x90 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_DETAIL]
        call    vk_log_printf
        jmp     .init_failure_return
.init_ring_failure:
        lea     rcx, [rel audio_ring_failure_message]
        call    vk_log_printf
        jmp     .init_failure_return
.init_prebuffer_failure:
        lea     rcx, [rel audio_prebuffer_failure_format]
        mov     edx, dword [rsp + 0x90 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PRODUCER_FAILED]
        mov     r8d, dword [rsp + 0x90 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PRODUCER_DONE]
        mov     r9d, dword [rsp + 0x90 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_PRODUCER_ERROR]
        mov     eax, dword [rsp + 0x90 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_RING_WRITE]
        mov     dword [rsp + 0x20], eax
        mov     eax, dword [rsp + 0x90 + ENGINE_AUDIO_RUNTIME_INIT_RESULT_RING_READ]
        mov     dword [rsp + 0x28], eax
        call    vk_log_printf
        jmp     .init_failure_return
.init_worker_creation_failure:
        lea     rcx, [rel audio_worker_creation_failure_message]
        call    vk_log_printf
        jmp     .init_failure_return
.init_worker_exit_failure:
        lea     rcx, [rel audio_worker_exit_failure_message]
        call    vk_log_printf
.init_failure_return:
        xor     eax, eax
        jmp     .init_done

.init_started:
        mov     dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_STRUCT_SIZE], ENGINE_AUDIO_RUNTIME_INFO_SIZE
        mov     dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        lea     rcx, [rsp + 0x30]
        call    engine_audio_runtime_query
        lea     rcx, [rel audio_active_format]
        mov     edx, dword [rsp + 0x30 + ENGINE_AUDIO_RUNTIME_INFO_ORDER_COUNT]
        call    vk_log_printf
.init_success:
        mov     eax, 1
        jmp     .init_done
.init_invalid_argument:
        xor     eax, eax
.init_done:
        add     rsp, 0x120
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

; void vk::audioAsmShutdown(void)
; Retry transient Engine BUSY results so legacy process shutdown still joins
; both workers before the Demo logs and returns.
vk_audio_backend_shutdown:
        push    rbp
        mov     rbp, rsp
        push    r12
        sub     rsp, 0x60                    ; aligned call + final snapshot
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_RUNTIME_INFO_STRUCT_SIZE], ENGINE_AUDIO_RUNTIME_INFO_SIZE
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_RUNTIME_INFO_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
.shutdown_retry:
        lea     rcx, [rsp + 0x20]
        call    engine_audio_runtime_shutdown
        cmp     eax, ENGINE_AUDIO_RUNTIME_BUSY
        jne     .shutdown_ready
        mov     ecx, 1
        call    Sleep
        jmp     .shutdown_retry
.shutdown_ready:
        mov     r12d, eax
        lea     rcx, [rel audio_stopped_format]
        mov     edx, dword [rsp + 0x20 + ENGINE_AUDIO_RUNTIME_INFO_DEVICE_FRAMES]
        mov     r8d, dword [rsp + 0x20 + ENGINE_AUDIO_RUNTIME_INFO_UNDERRUN_EVENTS]
        mov     r9d, dword [rsp + 0x20 + ENGINE_AUDIO_RUNTIME_INFO_SNAPSHOT_UPDATES]
        call    vk_log_printf
        mov     eax, r12d
        add     rsp, 0x60
        pop     r12
        pop     rbp
        ret

; int vk::audioAsmPlay(void)
vk_audio_backend_play:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x28
.play_retry:
        call    engine_audio_runtime_play
        cmp     eax, ENGINE_AUDIO_RUNTIME_BUSY
        jne     .play_legacy_success
        mov     ecx, 1
        call    Sleep
        jmp     .play_retry
.play_legacy_success:
        mov     eax, 1
        add     rsp, 0x28
        pop     rbp
        ret

; int vk::audioAsmStop(void)
vk_audio_backend_stop:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x28
.stop_retry:
        call    engine_audio_runtime_stop
        cmp     eax, ENGINE_AUDIO_RUNTIME_BUSY
        jne     .stop_legacy_success
        mov     ecx, 1
        call    Sleep
        jmp     .stop_retry
.stop_legacy_success:
        mov     eax, 1
        add     rsp, 0x28
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
