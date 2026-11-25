// engine_file_writer.h - opaque synchronous Win32 file-writer services.
#ifndef VOODKA_ENGINE_FILE_WRITER_H
#define VOODKA_ENGINE_FILE_WRITER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void* EngineFileWriterHandle;

// Opens an ANSI path with CREATE_ALWAYS and FILE_SHARE_READ. On failure,
// *file_handle is null. The path is borrowed and consumed before return.
int32_t vk_engine_win32_file_open_create_always_ansi_v1(
    const char* path, EngineFileWriterHandle* file_handle);

// Opens a UTF-16 path with CREATE_ALWAYS and FILE_SHARE_READ. The path is
// borrowed and consumed before return. Use this for executable-sidecar paths
// so non-ASCII Windows directory names remain intact.
int32_t vk_engine_win32_file_open_create_always_wide_v1(
    const uint16_t* path, EngineFileWriterHandle* file_handle);

// Writes the complete byte range synchronously. An OS error or short write
// consumes and closes the handle, clearing *file_handle; invalid arguments do
// not consume it.
int32_t vk_engine_win32_file_write_all_v1(
    EngineFileWriterHandle* file_handle, const void* bytes,
    uint32_t byte_count);

// Flushes the file's buffered data to the underlying device.
int32_t vk_engine_win32_file_flush_v1(EngineFileWriterHandle file_handle);

// Consumes the handle and clears *file_handle, including when CloseHandle
// reports failure. Closing an already-null handle is an idempotent success.
int32_t vk_engine_win32_file_close_v1(
    EngineFileWriterHandle* file_handle);

#ifdef __cplusplus
}
#endif

#endif // VOODKA_ENGINE_FILE_WRITER_H
