; window_title.asm - Engine.Platform.Win32 window-title service.
;
; The Demo supplies formatted title text and a borrowed opaque HWND. These
; leaf adapters preserve the Win32 return value and keep user32 imports out of
; Demo timeline objects.

BITS 64
DEFAULT REL

extern SetWindowTextA
extern SetWindowTextW

global vk_engine_win32_set_window_title_ansi_v1
global vk_engine_win32_set_window_title_utf16_v1

section .text

; int32_t vk_engine_win32_set_window_title_ansi_v1(void*, const char*)
vk_engine_win32_set_window_title_ansi_v1:
        jmp     SetWindowTextA

; int32_t vk_engine_win32_set_window_title_utf16_v1(void*, const wchar_t*)
vk_engine_win32_set_window_title_utf16_v1:
        jmp     SetWindowTextW

section .note.GNU-stack noalloc noexec nowrite progbits
