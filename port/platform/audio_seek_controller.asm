; Demo legacy seek adapter over the versioned Engine.Audio seek API.
;
; The old vk_* ABI returns a ModPos scalar and uses zero for every failure.
; Engine preserves the richer committed-paused / reached-zero distinction.

BITS 64
DEFAULT REL

%include "engine_audio_runtime_abi.inc"

extern engine_audio_runtime_seek_rows
extern engine_audio_runtime_seek_ms
extern engine_audio_runtime_seek_order

global vk_audio_backend_seek_rows
global vk_audio_backend_seek_ms
global vk_audio_backend_seek_order

section .text

; int vk::audioAsmSeekRows(uint32_t modpos)
vk_audio_backend_seek_rows:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x40                    ; aligned call + result record
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_STRUCT_SIZE], ENGINE_AUDIO_SEEK_RESULT_SIZE
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_STATUS], ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_TRANSACTION_STATUS], ENGINE_AUDIO_SEEK_NOT_COMMITTED
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_REACHED_MODPOS], 0
        mov     r8d, ecx
        mov     rcx, r8
        lea     rdx, [rsp + 0x20]
        call    engine_audio_runtime_seek_rows
        test    eax, eax
        jnz     .rows_zero
        mov     eax, dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_REACHED_MODPOS]
        jmp     .rows_done
.rows_zero:
        xor     eax, eax
.rows_done:
        add     rsp, 0x40
        pop     rbp
        ret

; int vk::audioAsmSeekMs(int32_t milliseconds)
vk_audio_backend_seek_ms:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x40
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_STRUCT_SIZE], ENGINE_AUDIO_SEEK_RESULT_SIZE
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_STATUS], ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_TRANSACTION_STATUS], ENGINE_AUDIO_SEEK_NOT_COMMITTED
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_REACHED_MODPOS], 0
        mov     r8d, ecx
        mov     rcx, r8
        lea     rdx, [rsp + 0x20]
        call    engine_audio_runtime_seek_ms
        test    eax, eax
        jnz     .ms_zero
        mov     eax, dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_REACHED_MODPOS]
        jmp     .ms_done
.ms_zero:
        xor     eax, eax
.ms_done:
        add     rsp, 0x40
        pop     rbp
        ret

; int vk::audioAsmSeekOrder(int32_t order)
vk_audio_backend_seek_order:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x40
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_STRUCT_SIZE], ENGINE_AUDIO_SEEK_RESULT_SIZE
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_ABI_VERSION], ENGINE_AUDIO_RUNTIME_ABI_VERSION
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_STATUS], ENGINE_AUDIO_RUNTIME_INVALID_ARGUMENT
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_TRANSACTION_STATUS], ENGINE_AUDIO_SEEK_NOT_COMMITTED
        mov     dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_REACHED_MODPOS], 0
        mov     r8d, ecx
        mov     rcx, r8
        lea     rdx, [rsp + 0x20]
        call    engine_audio_runtime_seek_order
        test    eax, eax
        jnz     .order_zero
        mov     eax, dword [rsp + 0x20 + ENGINE_AUDIO_SEEK_RESULT_REACHED_MODPOS]
        jmp     .order_done
.order_zero:
        xor     eax, eax
.order_done:
        add     rsp, 0x40
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
