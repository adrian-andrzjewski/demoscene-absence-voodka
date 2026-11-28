; audio_runtime_storage.asm - Engine.Audio fixed storage preparation.
;
; Builds bounded tracker and timeline tables from a borrowed immutable module
; view. Storage is Engine-owned and remains valid until its runtime shuts down.

BITS 64
DEFAULT REL

%include "engine_audio_abi.inc"
%include "engine_audio_service_abi.inc"

extern engine_audio_module_validate
extern asm_audio_trace_rows
extern asm_audio_trace_tick_states

global engine_audio_storage_prepare

section .text
; uint32_t engine_audio_storage_prepare(const EngineAudioModuleView* module,
;                                       const EngineAudioConfig* config,
;                                       AudioAssemblyStorage* storage)
; Prepare bounded tracker/timeline tables from caller-owned immutable bytes.
; The module pointer is borrowed for the lifetime of the audio service.
engine_audio_storage_prepare:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x48

        mov     r12, rcx                    ; borrowed module view
        mov     r14, rdx                    ; supported playback profile
        mov     r13, r8                     ; output descriptor
        test    r13, r13
        jz      .storage_invalid_argument

        mov     rdi, r13
        xor     eax, eax
        mov     ecx, 14                     ; 112-byte descriptor
        rep     stosq

        mov     rcx, r12
        mov     rdx, r14
        lea     r8, [rel audio_storage_module_info]
        call    engine_audio_module_validate
        test    eax, eax
        jnz     .storage_return

        mov     ebx, dword [r12 + ENGINE_AUDIO_MODULE_VIEW_BYTE_SIZE]
        mov     r12, qword [r12 + ENGINE_AUDIO_MODULE_VIEW_DATA]
        cmp     dword [rel audio_storage_module_info + ENGINE_AUDIO_MODULE_INFO_STRUCT_SIZE], ENGINE_AUDIO_MODULE_INFO_SIZE
        jne     .storage_fail_parse
        cmp     dword [rel audio_storage_module_info + ENGINE_AUDIO_MODULE_INFO_ABI_VERSION], ENGINE_AUDIO_ABI_VERSION
        jne     .storage_fail_parse
        cmp     dword [rel audio_storage_module_info + ENGINE_AUDIO_MODULE_INFO_CHANNEL_COUNT], CHANNEL_COUNT
        jne     .storage_fail_parse
        mov     eax, dword [rel audio_storage_module_info + ENGINE_AUDIO_MODULE_INFO_ROWS_PER_LOOP]
        test    eax, eax
        jz      .storage_fail_parse
        cmp     eax, AUDIO_TRACE_CAPACITY
        ja      .storage_fail_parse
        mov     dword [r13 + STORAGE_ROWS_PER_LOOP], eax

        mov     rcx, r12
        mov     edx, ebx
        lea     r8, [rel audio_storage_states]
        mov     r9d, AUDIO_STATE_CAPACITY
        call    asm_audio_trace_tick_states
        test    eax, eax
        jz      .storage_fail_states
        cmp     eax, AUDIO_STATE_CAPACITY
        ja      .storage_fail_states
        mov     dword [r13 + STORAGE_STATE_FRAMES], eax
        mov     dword [r13 + STORAGE_MODULE_SIZE], ebx

        ; Build cumulative output-frame starts and the maximum tick size.
        xor     ebx, ebx                    ; total frames
        xor     r15d, r15d                  ; max tick frames
        xor     ecx, ecx                    ; state frame index
.storage_timing_loop:
        cmp     ecx, dword [r13 + STORAGE_STATE_FRAMES]
        jae     .storage_timing_done
        mov     eax, ecx
        imul    eax, TICK_STATE_BYTES
        lea     rsi, [rel audio_storage_states]
        mov     edx, dword [rsi + rax + 36]
        test    edx, edx
        jz      .storage_fail
        lea     rsi, [rel audio_storage_tick_starts]
        mov     dword [rsi + rcx * 4], ebx
        add     ebx, edx
        jc      .storage_fail
        cmp     edx, r15d
        jbe     .storage_timing_next
        mov     r15d, edx
.storage_timing_next:
        inc     ecx
        jmp     .storage_timing_loop

.storage_timing_done:
        lea     rsi, [rel audio_storage_tick_starts]
        mov     eax, dword [r13 + STORAGE_STATE_FRAMES]
        mov     dword [rsi + rax * 4], ebx
        test    ebx, ebx
        jz      .storage_fail
        mov     dword [r13 + STORAGE_TOTAL_FRAMES], ebx
        mov     dword [r13 + STORAGE_MAX_TICK_FRAMES], r15d
        imul    r15d, TICK_CHUNK
        jo      .storage_fail
        test    r15d, r15d
        jz      .storage_fail
        cmp     r15d, AUDIO_SCRATCH_FRAMES
        ja      .storage_fail
        mov     dword [r13 + STORAGE_SCRATCH_FRAMES], r15d

        mov     rcx, r12
        mov     edx, dword [r13 + STORAGE_MODULE_SIZE]
        lea     r8, [rel audio_storage_rows]
        mov     r9d, AUDIO_TRACE_CAPACITY
        call    asm_audio_trace_rows
        cmp     eax, dword [r13 + STORAGE_ROWS_PER_LOOP]
        jne     .storage_fail_rows

        ; Expand the compact row trace into per-tick ModPos/time tables.
        xor     ebx, ebx                    ; current row index
        xor     ecx, ecx                    ; state frame index
.storage_timeline_loop:
        cmp     ecx, dword [r13 + STORAGE_STATE_FRAMES]
        jae     .storage_descriptor
.storage_row_advance:
        mov     eax, ebx
        inc     eax
        cmp     eax, dword [r13 + STORAGE_ROWS_PER_LOOP]
        jae     .storage_row_ready
        imul    eax, TRACE_ENTRY_BYTES
        lea     rsi, [rel audio_storage_rows]
        cmp     dword [rsi + rax + TRACE_FRAME], ecx
        ja      .storage_row_ready
        inc     ebx
        jmp     .storage_row_advance
.storage_row_ready:
        mov     eax, ebx
        imul    eax, TRACE_ENTRY_BYTES
        lea     rsi, [rel audio_storage_rows]
        mov     edx, dword [rsi + rax + TRACE_POSITION]
        shl     edx, 8
        or      edx, dword [rsi + rax + TRACE_ROW]
        lea     rdi, [rel audio_storage_modpos]
        mov     dword [rdi + rcx * 4], edx
        mov     edx, dword [rsi + rax + TRACE_TIME_MS]
        lea     rdi, [rel audio_storage_tick_times]
        mov     dword [rdi + rcx * 4], edx
        inc     ecx
        jmp     .storage_timeline_loop

.storage_descriptor:
        mov     rax, r12
        mov     [r13 + STORAGE_MODULE], rax
        lea     rax, [rel audio_storage_tick_starts]
        mov     [r13 + STORAGE_TICK_STARTS], rax
        lea     rax, [rel audio_storage_modpos]
        mov     [r13 + STORAGE_MODPOS_BY_TICK], rax
        lea     rax, [rel audio_storage_tick_times]
        mov     [r13 + STORAGE_TICK_TIMES_MS], rax
        lea     rax, [rel audio_storage_states]
        mov     [r13 + STORAGE_STATES], rax
        lea     rax, [rel audio_storage_ring_samples]
        mov     [r13 + STORAGE_RING_SAMPLES], rax
        lea     rax, [rel audio_storage_ring_markers]
        mov     [r13 + STORAGE_RING_MARKERS], rax
        lea     rax, [rel audio_storage_producer_states]
        mov     [r13 + STORAGE_PRODUCER_STATES], rax
        lea     rax, [rel audio_storage_producer_pcm]
        mov     [r13 + STORAGE_PRODUCER_PCM], rax
        lea     rax, [rel audio_storage_history]
        mov     [r13 + STORAGE_PRODUCER_HISTORY], rax
        mov     eax, dword [rel audio_storage_module_info + ENGINE_AUDIO_MODULE_INFO_ORDER_COUNT]
        mov     dword [r13 + STORAGE_ORDER_COUNT], eax
        xor     eax, eax
        jmp     .storage_return

.storage_fail_parse:
        mov     eax, ENGINE_AUDIO_STATUS_INVALID_MODULE
        jmp     .storage_return
.storage_invalid_argument:
        mov     eax, ENGINE_AUDIO_STATUS_INVALID_ARGUMENT
        jmp     .storage_return
.storage_fail_states:
        mov     eax, ENGINE_AUDIO_STORAGE_STATUS_STATE_CAPACITY
        jmp     .storage_return
.storage_fail_rows:
        mov     eax, ENGINE_AUDIO_STORAGE_STATUS_TRACE_CAPACITY
        jmp     .storage_return
.storage_fail:
        mov     eax, ENGINE_AUDIO_STORAGE_STATUS_TIMING_STATE
.storage_return:
        add     rsp, 0x48
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret
section .bss align=16
audio_storage_states:          resb (AUDIO_STATE_CAPACITY * TICK_STATE_BYTES)
audio_storage_tick_starts:     resd (AUDIO_STATE_CAPACITY + 1)
audio_storage_modpos:          resd AUDIO_STATE_CAPACITY
audio_storage_tick_times:      resd AUDIO_STATE_CAPACITY
audio_storage_ring_samples:    resw (AUDIO_RING_CAPACITY * 2)
audio_storage_ring_markers:    resb (AUDIO_MARKER_CAPACITY * 8)
audio_storage_producer_states: resb (TICK_CHUNK * TICK_STATE_BYTES)
audio_storage_producer_pcm:    resw (AUDIO_SCRATCH_FRAMES * 2)
audio_storage_history:         resb 224
audio_storage_module_info:     resb ENGINE_AUDIO_MODULE_INFO_SIZE
audio_storage_rows:            resb (AUDIO_TRACE_CAPACITY * TRACE_ENTRY_BYTES)


section .note.GNU-stack noalloc noexec nowrite progbits
