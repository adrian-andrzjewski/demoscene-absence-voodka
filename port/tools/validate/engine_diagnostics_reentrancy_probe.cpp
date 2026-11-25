// engine_diagnostics_reentrancy_probe.cpp - prove crash logging never blocks
// on the sink lock held by the faulting write.

#include "engine_diagnostics_win32.h"
#include "engine_file_writer.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {
uint32_t g_file_write_calls = 0;
uint32_t g_file_flush_calls = 0;
uint32_t g_file_close_calls = 0;
bool g_trigger_filter = false;
void* g_file_token = reinterpret_cast<void*>(0x1234);
int32_t g_filter_result = 0;
LPTOP_LEVEL_EXCEPTION_FILTER g_engine_filter = nullptr;

LONG WINAPI placeholder_filter(EXCEPTION_POINTERS*) {
    return EXCEPTION_CONTINUE_SEARCH;
}

struct FilterRestore {
    LPTOP_LEVEL_EXCEPTION_FILTER previous = nullptr;

    FilterRestore() {
        previous = SetUnhandledExceptionFilter(nullptr);
        SetUnhandledExceptionFilter(previous);
    }

    ~FilterRestore() { SetUnhandledExceptionFilter(previous); }
};

struct CallbackState {
    void* exception_pointers = nullptr;
    void* context = nullptr;
    int32_t nested_write_result = -1;
    bool called = false;
};

void fail(const char* message) {
    std::fprintf(stderr, "engine diagnostics reentrancy probe: %s\n", message);
}

bool require(bool value, const char* message) {
    if (!value) fail(message);
    return value;
}

int32_t crash_callback(void* exception_pointers, void* opaque_context) {
    auto* state = static_cast<CallbackState*>(opaque_context);
    state->exception_pointers = exception_pointers;
    state->context = opaque_context;
    state->called = true;
    static constexpr char nested[] = "crash report\n";
    state->nested_write_result =
        vk_engine_win32_log_write_v1(nested, sizeof(nested) - 1);
    return 0x1357;
}
} // namespace

extern "C" int32_t vk_engine_win32_file_open_create_always_wide_v1(
    const uint16_t* path, EngineFileWriterHandle* file_handle) {
    if (!path || !file_handle) return 0;
    *file_handle = g_file_token;
    return 1;
}

extern "C" int32_t vk_engine_win32_file_write_all_v1(
    EngineFileWriterHandle* file_handle, const void*, uint32_t) {
    if (!file_handle || *file_handle != g_file_token) return 0;
    ++g_file_write_calls;
    if (g_trigger_filter) {
        g_trigger_filter = false;
        if (!g_engine_filter) return 0;
        g_filter_result = g_engine_filter(
            reinterpret_cast<EXCEPTION_POINTERS*>(0xBEEF));
    }
    return 1;
}

extern "C" int32_t vk_engine_win32_file_flush_v1(EngineFileWriterHandle handle) {
    if (handle != g_file_token) return 0;
    ++g_file_flush_calls;
    return 1;
}

extern "C" int32_t vk_engine_win32_file_close_v1(
    EngineFileWriterHandle* file_handle) {
    if (!file_handle) return 0;
    if (!*file_handle) return 1;
    if (*file_handle != g_file_token) return 0;
    *file_handle = nullptr;
    ++g_file_close_calls;
    return 1;
}

int main() {
    FilterRestore restore_filter;
    static constexpr uint16_t basename[] = {
        'c', 'r', 'a', 's', 'h', '.', 'l', 'o', 'g', 0
    };
    if (!require(vk_engine_win32_log_open_executable_sidecar_v1(basename),
                 "sidecar logger initialization failed")) return 1;

    CallbackState callback{};
    if (!require(vk_engine_win32_crash_filter_install_v1(
                     &crash_callback, &callback),
                 "generic filter installation failed")) return 2;
    g_engine_filter = SetUnhandledExceptionFilter(&placeholder_filter);
    SetUnhandledExceptionFilter(g_engine_filter);
    if (!require(g_engine_filter != nullptr,
                 "generic filter was not registered with Windows")) return 2;

    static constexpr char outer[] = "outer write\n";
    g_trigger_filter = true;
    if (!require(vk_engine_win32_log_write_v1(outer, sizeof(outer) - 1),
                 "the in-flight write should finish after callback dispatch")) return 3;

    if (!require(callback.called, "crash callback was not invoked")) return 4;
    if (!require(callback.exception_pointers ==
                     reinterpret_cast<void*>(0xBEEF) &&
                     callback.context == &callback,
                 "crash callback data was not preserved")) return 4;
    if (callback.nested_write_result != 0) {
        std::fprintf(stderr, "nested write result=%d writes=%u flushes=%u filter=%d\n",
                     callback.nested_write_result, g_file_write_calls,
                     g_file_flush_calls, g_filter_result);
        if (!require(false,
                     "nested crash report write should skip the owned sink lock")) return 4;
    }
    if (!require(g_filter_result == 0x1357,
                 "filter disposition was not preserved")) return 4;
    if (!require(g_file_flush_calls == 0,
                 "callback write and crash flush must skip a held sink lock")) return 5;

    static constexpr char after[] = "after crash callback\n";
    if (!require(vk_engine_win32_log_write_v1(after, sizeof(after) - 1) &&
                     g_file_write_calls == 2 &&
                     g_file_flush_calls == 0,
                 "normal serialized writes must resume after callback return")) return 6;
    if (!require(vk_engine_win32_log_close_v1(),
                 "sink close must release its handle and lock") ||
        !require(g_file_close_calls == 1,
                 "sink close must consume its file handle exactly once")) return 7;
    return 0;
}
