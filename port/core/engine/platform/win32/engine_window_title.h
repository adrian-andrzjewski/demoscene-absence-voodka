// engine_window_title.h - opaque Win32 window-title services.
#ifndef VOODKA_ENGINE_WINDOW_TITLE_H
#define VOODKA_ENGINE_WINDOW_TITLE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Set a title synchronously on a borrowed HWND. The strings remain caller
// owned and are consumed before the call returns. The ANSI form preserves the
// Win32 ANSI-code-page behavior; the UTF-16 form accepts a null-terminated
// Windows wide string. Return value matches SetWindowText's nonzero success.
int32_t vk_engine_win32_set_window_title_ansi_v1(
    void* window_handle, const char* title);
int32_t vk_engine_win32_set_window_title_utf16_v1(
    void* window_handle, const wchar_t* title);

#ifdef __cplusplus
}
static_assert(sizeof(wchar_t) == 2,
              "Engine.Platform.Win32 title ABI requires UTF-16 wchar_t");
#endif

#endif // VOODKA_ENGINE_WINDOW_TITLE_H
