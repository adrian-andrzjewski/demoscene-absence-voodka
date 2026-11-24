; module_validate.asm - bounded Engine.Audio module/profile validation.
;
; The caller lends immutable module bytes for the full playback lifetime.
; This Engine API validates the view and supported profile before invoking
; the parser. Detailed parser inventories remain private to Toolset probes.

BITS 64
DEFAULT REL

%include "engine_audio_abi.inc"

global engine_audio_module_validate
extern asm_audio_parse_mod

section .text

; uint32_t engine_audio_module_validate(const EngineAudioModuleView* module,
;                                       const EngineAudioConfig* config,
;                                       EngineAudioModuleInfo* info)
engine_audio_module_validate:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x4D8                 ; home area plus 1,204-byte parse record

        mov     r12, rcx                   ; borrowed module view
        mov     r13, rdx                   ; selected configuration
        mov     r14, r8                    ; compact runtime info output
        test    r14, r14
        jz      .invalid_argument_no_output

        mov     rdi, r14
        xor     eax, eax
        mov     ecx, ENGINE_AUDIO_MODULE_INFO_SIZE / 8
        cld
        rep     stosq

        test    r12, r12
        jz      .invalid_argument
        test    r13, r13
        jz      .invalid_argument

        cmp     dword [r12 + ENGINE_AUDIO_MODULE_VIEW_BYTES], ENGINE_AUDIO_MODULE_VIEW_SIZE
        jne     .invalid_view
        cmp     dword [r12 + ENGINE_AUDIO_MODULE_VIEW_ABI_VERSION], ENGINE_AUDIO_ABI_VERSION
        jne     .invalid_view
        cmp     dword [r12 + ENGINE_AUDIO_MODULE_VIEW_FLAGS], 0
        jne     .invalid_view
        cmp     qword [r12 + ENGINE_AUDIO_MODULE_VIEW_DATA], 0
        je      .invalid_view
        cmp     dword [r12 + ENGINE_AUDIO_MODULE_VIEW_BYTE_SIZE], 0
        je      .invalid_view
        cmp     dword [r12 + ENGINE_AUDIO_MODULE_VIEW_BYTE_SIZE], ENGINE_AUDIO_MODULE_MAX_BYTES
        ja      .module_too_large

        cmp     dword [r13 + ENGINE_AUDIO_CONFIG_STRUCT_SIZE], ENGINE_AUDIO_CONFIG_SIZE
        jne     .unsupported_config
        cmp     dword [r13 + ENGINE_AUDIO_CONFIG_ABI_VERSION], ENGINE_AUDIO_ABI_VERSION
        jne     .unsupported_config
        cmp     dword [r13 + ENGINE_AUDIO_CONFIG_RESERVED], 0
        jne     .unsupported_config
        cmp     dword [r13 + ENGINE_AUDIO_CONFIG_PROFILE_ID], ENGINE_AUDIO_PROFILE_FT2_14CH_44100_S16_STEREO
        jne     .unsupported_profile

        lea     r15, [rsp + 0x20]
        mov     rcx, qword [r12 + ENGINE_AUDIO_MODULE_VIEW_DATA]
        mov     edx, dword [r12 + ENGINE_AUDIO_MODULE_VIEW_BYTE_SIZE]
        mov     r8, r15
        call    asm_audio_parse_mod
        test    eax, eax
        jnz     .invalid_module
        cmp     dword [r15 + AUDIO_SUMMARY_STATUS], 0
        jne     .invalid_module
        cmp     dword [r15 + AUDIO_SUMMARY_CHANNEL_COUNT], 14
        jne     .invalid_module

        mov     dword [r14 + ENGINE_AUDIO_MODULE_INFO_STRUCT_SIZE], ENGINE_AUDIO_MODULE_INFO_SIZE
        mov     dword [r14 + ENGINE_AUDIO_MODULE_INFO_ABI_VERSION], ENGINE_AUDIO_ABI_VERSION
        mov     eax, dword [r15 + AUDIO_SUMMARY_MODULE_BYTES]
        mov     dword [r14 + ENGINE_AUDIO_MODULE_INFO_MODULE_BYTES], eax
        mov     eax, dword [r15 + AUDIO_SUMMARY_ROWS_PER_LOOP]
        mov     dword [r14 + ENGINE_AUDIO_MODULE_INFO_ROWS_PER_LOOP], eax
        mov     eax, dword [r15 + AUDIO_SUMMARY_ORDER_COUNT]
        mov     dword [r14 + ENGINE_AUDIO_MODULE_INFO_ORDER_COUNT], eax
        mov     eax, dword [r15 + AUDIO_SUMMARY_CHANNEL_COUNT]
        mov     dword [r14 + ENGINE_AUDIO_MODULE_INFO_CHANNEL_COUNT], eax
        xor     eax, eax
        jmp     .return

.invalid_argument:
        mov     eax, ENGINE_AUDIO_STATUS_INVALID_ARGUMENT
        jmp     .clear_failure
.invalid_view:
        mov     eax, ENGINE_AUDIO_STATUS_INVALID_VIEW
        jmp     .clear_failure
.unsupported_config:
        mov     eax, ENGINE_AUDIO_STATUS_UNSUPPORTED_CONFIG
        jmp     .clear_failure
.unsupported_profile:
        mov     eax, ENGINE_AUDIO_STATUS_UNSUPPORTED_PROFILE
        jmp     .clear_failure
.module_too_large:
        mov     eax, ENGINE_AUDIO_STATUS_MODULE_TOO_LARGE
        jmp     .clear_failure
.invalid_module:
        mov     eax, ENGINE_AUDIO_STATUS_INVALID_MODULE
.clear_failure:
        mov     ebx, eax
        mov     rdi, r14
        xor     eax, eax
        mov     ecx, ENGINE_AUDIO_MODULE_INFO_SIZE / 8
        cld
        rep     stosq
        mov     eax, ebx
        jmp     .return

.invalid_argument_no_output:
        mov     eax, ENGINE_AUDIO_STATUS_INVALID_ARGUMENT
.return:
        add     rsp, 0x4D8
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret
