; bridge_progress.asm - production vk::progress namespace ABI.
;
; This is the shipped scene-boundary state machine. It preserves the C++
; progress contract while keeping scene tables, elapsed formatting, title
; updates, timeline emission, and transition logging in native x64 assembly.

BITS 64
DEFAULT REL

%include "win64_abi.inc"
%include "window_title.inc"

; Make scene IDs available to the cue rows emitted below.
%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) symbol equ id
%define VK_CUE(scene, position, effect, label)
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE

extern vk_audio_get_modpos_impl
extern vk_timer_get_frame_counter
extern vk_timer_get_qpc_us
extern vk_timeline_frame
extern vk_audio_elapsed_seconds_impl
extern asm_log_vformat
extern vk_log_printf
extern vk_engine_win32_set_window_title_ansi_v1
extern vk_engine_win32_set_window_title_utf16_v1

global vk_progress_init
global vk_progress_update

%define PROG_TBUF       0x40
%define PROG_TITLE      0x80
%define PROG_SCENE_PTR  0x1A0
%define PROG_EFFECT_PTR 0x1A8
%define PROG_SCENE_ID   0x1B0
%define PROG_MM         0x1B4
%define PROG_SS         0x1B8
%define PROG_TT         0x1BC
%define PROG_ELAPSED_VA 0x1C0
%define PROG_TITLE_VA   0x1E0

section .bss
align 8
progress_hwnd:              resq 1
progress_last_scene:        resd 1
progress_transition_count:  resd 1

section .rdata
align 8
progress_sixty: dq 60.0
progress_ten:   dq 10.0

progress_elapsed_format: db "%02d:%02d.%d", 0
progress_production_title:
        VOODKA_EMIT_WINDOW_TITLE_W
%if VOODKA_DEBUG_TITLE
progress_title_format: db 'VOODKA (Absence) - Scene %d/%d  %s  [%s]  t=%s  scene#%ld', 0
%endif
progress_log_format: db '[scene] part=%d/%d scene="%s" effect="%s" elapsed=%s modpos=0x%x scene_index=%ld', 10, 0

scene_modpos:
%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label)
%define VK_CUE(scene, position, effect, label) dd position
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE
scene_modpos_end:
scene_cue_count equ (scene_modpos_end - scene_modpos) / 4

scene_ids:
%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label)
%define VK_CUE(scene, position, effect, label) db scene
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE

align 8
scene_names:
        dq 0
%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) dq display_label
%define VK_CUE(scene, position, effect, label)
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE
scene_names_end:
scene_count equ (scene_names_end - scene_names) / 8 - 1

align 8
scene_effects:
%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label)
%define VK_CUE(scene, position, effect, label) dq label
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE

%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) token_label: db token, 0
%define VK_CUE(scene, position, effect, label) label: db effect, 0
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE

%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) display_label: db display, 0
%define VK_CUE(scene, position, effect, label)
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE

section .text

; void vk::progressInit(void* hwnd)
vk_progress_init:
        mov     [rel progress_hwnd], rcx
        mov     dword [rel progress_last_scene], -1
        mov     dword [rel progress_transition_count], 0
%if !VOODKA_DEBUG_TITLE
        test    rcx, rcx
        jz      .init_done
        sub     rsp, 0x28
        lea     rdx, [rel progress_production_title]
        call    vk_engine_win32_set_window_title_utf16_v1
        add     rsp, 0x28
.init_done:
%endif
        ret

; void vk::progressUpdate(void)
vk_progress_update:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x2A0                   ; aligned before every CALL

        call    vk_audio_get_modpos_impl
        mov     r12d, eax                    ; ModPos
        call    vk_timer_get_frame_counter
        mov     r13, rax                     ; frame
        call    vk_timer_get_qpc_us
        mov     r14, rax                     ; QPC microseconds

        mov     rcx, r13
        mov     rdx, r14
        mov     r8d, r12d
        call    vk_timeline_frame

        ; Find the last scene boundary <= ModPos. The C++ table starts at
        ; index zero and advances only across already-reached boundaries.
        xor     r15d, r15d
        mov     r10d, 1
.find_scene:
        cmp     r10d, scene_cue_count
        jae     .scene_found
        lea     r11, [rel scene_modpos]
        cmp     r12d, [r11 + r10 * 4]
        jb      .scene_found
        mov     r15d, r10d
        inc     r10d
        jmp     .find_scene

.scene_found:
        cmp     r15d, [rel progress_last_scene]
        je      .done
        mov     [rel progress_last_scene], r15d
        inc     dword [rel progress_transition_count]

        lea     r10, [rel scene_ids]
        movzx   eax, byte [r10 + r15]
        mov     [rsp + PROG_SCENE_ID], eax
        lea     r10, [rel scene_names]
        mov     rax, [r10 + rax * 8]
        mov     [rsp + PROG_SCENE_PTR], rax
        lea     r10, [rel scene_effects]
        mov     rax, [r10 + r15 * 8]
        mov     [rsp + PROG_EFFECT_PTR], rax

        call    vk_audio_elapsed_seconds_impl
        movapd  xmm1, xmm0
        divsd   xmm1, [rel progress_sixty]
        cvttsd2si eax, xmm1
        mov     [rsp + PROG_MM], eax

        cvttsd2si eax, xmm0
        cdq
        mov     ecx, 60
        idiv    ecx
        mov     [rsp + PROG_SS], edx

        mulsd   xmm0, [rel progress_ten]
        cvttsd2si eax, xmm0
        cdq
        mov     ecx, 10
        idiv    ecx
        mov     [rsp + PROG_TT], edx

        mov     eax, [rsp + PROG_MM]
        mov     [rsp + PROG_ELAPSED_VA], rax
        mov     eax, [rsp + PROG_SS]
        mov     [rsp + PROG_ELAPSED_VA + 8], rax
        mov     eax, [rsp + PROG_TT]
        mov     [rsp + PROG_ELAPSED_VA + 16], rax
        mov     byte [rsp + PROG_TBUF], 0
        lea     rcx, [rsp + PROG_TBUF]
        mov     edx, 32
        lea     r8, [rel progress_elapsed_format]
        lea     r9, [rsp + PROG_ELAPSED_VA]
        call    asm_log_vformat

%if VOODKA_DEBUG_TITLE
        mov     eax, [rsp + PROG_SCENE_ID]
        mov     [rsp + PROG_TITLE_VA], rax
        mov     qword [rsp + PROG_TITLE_VA + 8], scene_count
        mov     rax, [rsp + PROG_SCENE_PTR]
        mov     [rsp + PROG_TITLE_VA + 16], rax
        mov     rax, [rsp + PROG_EFFECT_PTR]
        mov     [rsp + PROG_TITLE_VA + 24], rax
        lea     rax, [rsp + PROG_TBUF]
        mov     [rsp + PROG_TITLE_VA + 32], rax
        mov     eax, [rel progress_transition_count]
        mov     [rsp + PROG_TITLE_VA + 40], rax
        lea     rcx, [rsp + PROG_TITLE]
        mov     edx, 256
        lea     r8, [rel progress_title_format]
        lea     r9, [rsp + PROG_TITLE_VA]
        call    asm_log_vformat

        mov     rcx, [rel progress_hwnd]
        test    rcx, rcx
        jz      .no_title
        lea     rdx, [rsp + PROG_TITLE]
        call    vk_engine_win32_set_window_title_ansi_v1
.no_title:
%endif
        ; Seven log arguments: the first four use registers and the final
        ; three use the caller's Win64 stack slots.
        lea     rcx, [rel progress_log_format]
        mov     eax, [rsp + PROG_SCENE_ID]
        mov     edx, eax
        mov     r8d, scene_count
        mov     r9, [rsp + PROG_SCENE_PTR]
        mov     rax, [rsp + PROG_EFFECT_PTR]
        mov     [rsp + 0x20], rax
        lea     rax, [rsp + PROG_TBUF]
        mov     [rsp + 0x28], rax
        mov     eax, r12d
        mov     [rsp + 0x30], rax
        mov     eax, [rel progress_transition_count]
        mov     [rsp + 0x38], rax
        call    vk_log_printf

.done:
        add     rsp, 0x2A0
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
