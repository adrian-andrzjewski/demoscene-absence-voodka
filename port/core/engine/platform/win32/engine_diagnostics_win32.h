// engine_diagnostics_win32.h - Engine-owned Win32 log and crash services.
#ifndef VOODKA_ENGINE_DIAGNOSTICS_WIN32_H
#define VOODKA_ENGINE_DIAGNOSTICS_WIN32_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Opens one process-wide log file beside the current executable. The caller
// supplies a UTF-16 basename, not a path. The first successful open owns the
// sink until close; repeated opens while active are idempotent.
int32_t vk_engine_win32_log_open_executable_sidecar_v1(
    const uint16_t* basename);

// Writes one complete byte range under the Engine sink lock. A failed/short
// OS write consumes and clears the underlying file handle.
int32_t vk_engine_win32_log_write_v1(const void* bytes, uint32_t byte_count);

// Flushes or closes the process-wide sink. Flush on a closed sink and repeated
// close are successful no-ops.
int32_t vk_engine_win32_log_flush_v1(void);
int32_t vk_engine_win32_log_close_v1(void);

typedef int32_t (*EngineUnhandledExceptionCallbackV1)(
    void* exception_pointers, void* callback_context);

// Installs an Engine-owned unhandled-exception filter. The callback receives
// opaque exception data and returns the disposition that Windows should use.
// During the callback, log writes are best effort: they use a nonblocking lock
// only if no sink operation is active. Engine likewise skips the final flush
// while any sink operation is active or waiting, avoiding reentry into a
// faulting file operation.
int32_t vk_engine_win32_crash_filter_install_v1(
    EngineUnhandledExceptionCallbackV1 callback, void* callback_context);

#ifdef __cplusplus
}
#endif

#endif // VOODKA_ENGINE_DIAGNOSTICS_WIN32_H
