// engine_file_writer_probe.cpp - Engine Win32 file-writer ABI witness.

#include "engine_file_writer.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {
struct State {
    int createCalls = 0;
    int writeCalls = 0;
    int flushCalls = 0;
    int closeCalls = 0;
    bool createFails = false;
    bool writeFails = false;
    bool shortWrite = false;
    bool flushFails = false;
    bool closeFails = false;
    uint32_t desiredAccess = 0;
    uint32_t shareMode = 0;
    uint32_t creationDisposition = 0;
    uint32_t flagsAndAttributes = 0;
    void* securityAttributes = nullptr;
    void* templateFile = nullptr;
    void* writeHandle = nullptr;
    const void* writeBytes = nullptr;
    uint32_t writeLength = 0;
    void* closeHandle = nullptr;
    EngineFileWriterHandle* closeSlot = nullptr;
    bool closeObservedClearedSlot = false;
    int token = 0;
    char path[128]{};
    uint16_t widePath[128]{};
};

State g;

void fail(const char* message) {
    std::fprintf(stderr, "engine file writer probe: %s\n", message);
}

bool require(bool condition, const char* message) {
    if (!condition) fail(message);
    return condition;
}

void* invalidHandle() {
    return reinterpret_cast<void*>(std::numeric_limits<uintptr_t>::max());
}
} // namespace

extern "C" void* CreateFileA(const char* path, uint32_t desiredAccess,
                              uint32_t shareMode, void* securityAttributes,
                              uint32_t creationDisposition,
                              uint32_t flagsAndAttributes, void* templateFile) {
    ++g.createCalls;
    std::strncpy(g.path, path ? path : "", sizeof(g.path) - 1);
    g.desiredAccess = desiredAccess;
    g.shareMode = shareMode;
    g.securityAttributes = securityAttributes;
    g.creationDisposition = creationDisposition;
    g.flagsAndAttributes = flagsAndAttributes;
    g.templateFile = templateFile;
    return g.createFails ? invalidHandle() : &g.token;
}

extern "C" void* CreateFileW(const uint16_t* path, uint32_t desiredAccess,
                              uint32_t shareMode, void* securityAttributes,
                              uint32_t creationDisposition,
                              uint32_t flagsAndAttributes, void* templateFile) {
    ++g.createCalls;
    if (path) {
        size_t i = 0;
        for (; i + 1 < sizeof(g.widePath) / sizeof(g.widePath[0]) && path[i]; ++i)
            g.widePath[i] = path[i];
        g.widePath[i] = 0;
    }
    g.desiredAccess = desiredAccess;
    g.shareMode = shareMode;
    g.securityAttributes = securityAttributes;
    g.creationDisposition = creationDisposition;
    g.flagsAndAttributes = flagsAndAttributes;
    g.templateFile = templateFile;
    return g.createFails ? invalidHandle() : &g.token;
}

extern "C" int32_t WriteFile(void* handle, const void* bytes,
                              uint32_t bytesToWrite, uint32_t* bytesWritten,
                              void* overlapped) {
    ++g.writeCalls;
    g.writeHandle = handle;
    g.writeBytes = bytes;
    g.writeLength = bytesToWrite;
    if (overlapped != nullptr || g.writeFails) {
        if (bytesWritten) *bytesWritten = 0;
        return 0;
    }
    if (bytesWritten) {
        *bytesWritten = g.shortWrite && bytesToWrite ? bytesToWrite - 1
                                                     : bytesToWrite;
    }
    return 1;
}

extern "C" int32_t FlushFileBuffers(void* handle) {
    ++g.flushCalls;
    return handle == &g.token && !g.flushFails;
}

extern "C" int32_t CloseHandle(void* handle) {
    ++g.closeCalls;
    g.closeHandle = handle;
    g.closeObservedClearedSlot =
        g.closeSlot != nullptr && *g.closeSlot == nullptr;
    return handle == &g.token && !g.closeFails;
}

int main() {
    EngineFileWriterHandle file = reinterpret_cast<void*>(1);
    g.createFails = true;
    if (!require(!vk_engine_win32_file_open_create_always_ansi_v1(
                     "failed.raw", &file) && file == nullptr &&
                     g.createCalls == 1,
                 "failed CreateFileA result must leave no handle")) return 1;
    g.createFails = false;

    if (!require(!vk_engine_win32_file_open_create_always_ansi_v1(nullptr,
                                                                   &file) &&
                     file == nullptr && g.createCalls == 1,
                 "null path must fail before calling CreateFileA")) return 2;
    if (!require(!vk_engine_win32_file_open_create_always_ansi_v1("", &file) &&
                     file == nullptr && g.createCalls == 1,
                 "empty path must fail before calling CreateFileA")) return 3;
    if (!require(!vk_engine_win32_file_open_create_always_ansi_v1("trace.raw",
                                                                   nullptr) &&
                     g.createCalls == 1,
                 "null output slot must fail before calling CreateFileA")) return 4;

    if (!require(vk_engine_win32_file_open_create_always_ansi_v1("trace.raw",
                                                                  &file) &&
                     file == &g.token && std::strcmp(g.path, "trace.raw") == 0 &&
                     g.desiredAccess == 0x40000000u &&
                     g.shareMode == 0x00000001u &&
                     g.securityAttributes == nullptr &&
                     g.creationDisposition == 2u &&
                     g.flagsAndAttributes == 0x00000080u &&
                     g.templateFile == nullptr,
                 "open must preserve the timeline file creation contract")) return 5;

    static constexpr char payload[] = "abc";
    if (!require(vk_engine_win32_file_write_all_v1(&file, payload, 3) &&
                     g.writeCalls == 1 && g.writeHandle == &g.token &&
                     g.writeBytes == payload && g.writeLength == 3,
                 "write must pass the exact borrowed byte range")) return 6;

    if (!require(!vk_engine_win32_file_write_all_v1(&file, nullptr, 1) &&
                     g.writeCalls == 1 && file == &g.token &&
                     vk_engine_win32_file_write_all_v1(&file, nullptr, 0) &&
                     g.writeCalls == 1,
                 "invalid byte ranges must not consume a valid handle")) return 7;

    if (!require(vk_engine_win32_file_flush_v1(file) && g.flushCalls == 1,
                 "flush must pass the opaque handle to Win32")) return 8;
    g.flushFails = true;
    if (!require(!vk_engine_win32_file_flush_v1(file) && g.flushCalls == 2,
                 "flush failures must be reported")) return 9;
    g.flushFails = false;

    g.closeSlot = &file;
    g.shortWrite = true;
    if (!require(!vk_engine_win32_file_write_all_v1(&file, payload, 3) &&
                     g.writeCalls == 2 && file == nullptr &&
                     g.closeCalls == 1 && g.closeObservedClearedSlot,
                 "short OS writes must close and clear the failed stream")) return 10;
    g.shortWrite = false;

    if (!require(vk_engine_win32_file_close_v1(&file) &&
                     g.closeCalls == 1,
                 "closing an already-null handle must be idempotent")) return 11;

    if (!require(vk_engine_win32_file_open_create_always_ansi_v1(
                     "write-error.raw", &file),
                 "reopen for failed-write cleanup must succeed")) return 12;
    g.writeFails = true;
    g.closeSlot = &file;
    if (!require(!vk_engine_win32_file_write_all_v1(&file, payload, 3) &&
                     g.writeCalls == 3 && file == nullptr &&
                     g.closeCalls == 2 && g.closeObservedClearedSlot,
                 "failed OS writes must close and clear the stream")) return 13;
    g.writeFails = false;

    if (!require(vk_engine_win32_file_open_create_always_ansi_v1("close.raw",
                                                                  &file),
                 "open for normal close must succeed")) return 14;
    g.closeFails = false;
    g.closeSlot = &file;
    if (!require(vk_engine_win32_file_close_v1(&file) && file == nullptr &&
                     g.closeCalls == 3 && g.closeHandle == &g.token &&
                     g.closeObservedClearedSlot,
                 "close must clear the caller slot before releasing the handle")) return 15;
    if (!require(vk_engine_win32_file_close_v1(&file) &&
                     g.closeCalls == 3,
                 "closing an already-null handle must be idempotent")) return 16;

    if (!require(vk_engine_win32_file_open_create_always_ansi_v1("close.raw",
                                                                  &file),
                 "second open for close-failure cleanup must succeed")) return 17;
    g.closeFails = true;
    g.closeSlot = &file;
    if (!require(!vk_engine_win32_file_close_v1(&file) && file == nullptr &&
                     g.closeCalls == 4 && g.closeObservedClearedSlot,
                 "failed CloseHandle must still consume the caller slot")) return 18;
    g.closeFails = false;

    EngineFileWriterHandle invalid = invalidHandle();
    if (!require(!vk_engine_win32_file_flush_v1(invalid) &&
                     !vk_engine_win32_file_close_v1(&invalid) &&
                     invalid == nullptr && g.flushCalls == 2 &&
                     g.closeCalls == 4,
                 "invalid handles must fail without reaching Win32")) return 19;

    static constexpr uint16_t widePath[] = {
        's', 'i', 'd', 'e', 'c', 'a', 'r', '.', 'l', 'o', 'g', 0
    };
    if (!require(vk_engine_win32_file_open_create_always_wide_v1(
                     widePath, &file) &&
                     g.createCalls == 6 &&
                     std::memcmp(g.widePath, widePath, sizeof(widePath)) == 0 &&
                     g.desiredAccess == 0x40000000u &&
                     g.shareMode == 0x00000001u &&
                     g.securityAttributes == nullptr &&
                     g.creationDisposition == 2u &&
                     g.flagsAndAttributes == 0x00000080u &&
                     g.templateFile == nullptr,
                 "wide open must preserve the UTF-16 sidecar path and flags")) return 20;
    if (!require(vk_engine_win32_file_close_v1(&file) && file == nullptr &&
                     g.closeCalls == 5,
                 "wide-open handles use the same clear-before-close contract")) return 21;
    return 0;
}
