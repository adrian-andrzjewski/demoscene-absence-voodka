// win32_platform_abi_probe.cpp - Demo Win32 logger/timeline adapter witness.

#include "demo_product_abi.h"
#include "demo_compatibility_abi.h"
#include "demo_timeline_abi.h"
#include "engine_diagnostics_win32.h"
#include "engine_file_writer.h"
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {
struct State {
    int logInitCalls = 0;
    int logFlushCalls = 0;
    int logShutdownCalls = 0;
    int timelineOpenCalls = 0;
    int timelineWriteCalls = 0;
    int timelineFlushCalls = 0;
    int timelineCloseCalls = 0;
    int audioClockCalls = 0;
    int formatCalls = 0;
    int logPrintfCalls = 0;
    bool timelineOpen = false;
    bool failTimelineOpen = false;
    char timelinePath[128]{};
    char timelineBytes[512]{};
    size_t timelineLength = 0;
    char timelineEvents[32]{};
    size_t timelineEventLength = 0;
    char logText[512]{};
    size_t logLength = 0;
    int timelineToken = 0;
};

State g;

void append(char* dst, size_t& length, size_t capacity,
            const char* bytes, size_t count) {
    if (length >= capacity) return;
    const size_t room = capacity - length;
    if (count > room) count = room;
    std::memcpy(dst + length, bytes, count);
    length += count;
}

void recordTimelineEvent(char event) {
    if (g.timelineEventLength < sizeof(g.timelineEvents)) {
        g.timelineEvents[g.timelineEventLength++] = event;
    }
}
} // namespace

extern "C" int32_t vk_engine_win32_log_open_executable_sidecar_v1(
    const uint16_t* basename) {
    static constexpr uint16_t expected[] = {
        'v', 'o', 'o', 'd', 'k', 'a', '.', 'l', 'o', 'g', 0
    };
    g.logInitCalls++;
    return basename && std::memcmp(basename, expected, sizeof(expected)) == 0;
}
extern "C" int32_t vk_engine_win32_log_flush_v1() {
    g.logFlushCalls++;
    return 1;
}
extern "C" int32_t vk_engine_win32_log_close_v1() {
    g.logShutdownCalls++;
    return 1;
}

extern "C" int32_t vk_engine_win32_file_open_create_always_ansi_v1(
    const char* path, EngineFileWriterHandle* fileHandle) {
    g.timelineOpenCalls++;
    if (!fileHandle) return 0;
    *fileHandle = nullptr;
    std::strncpy(g.timelinePath, path ? path : "", sizeof(g.timelinePath) - 1);
    if (!path || g.failTimelineOpen) return 0;
    *fileHandle = &g.timelineToken;
    g.timelineOpen = true;
    recordTimelineEvent('O');
    return 1;
}

extern "C" int32_t vk_engine_win32_file_write_all_v1(
    EngineFileWriterHandle* fileHandle, const void* bytes, uint32_t length) {
    g.timelineWriteCalls++;
    if (!fileHandle || *fileHandle != &g.timelineToken || !g.timelineOpen ||
        (!bytes && length != 0)) return 0;
    recordTimelineEvent('W');
    append(g.timelineBytes, g.timelineLength, sizeof(g.timelineBytes),
           static_cast<const char*>(bytes), length);
    return 1;
}

extern "C" int32_t vk_engine_win32_file_flush_v1(
    EngineFileWriterHandle fileHandle) {
    g.timelineFlushCalls++;
    if (fileHandle != &g.timelineToken || !g.timelineOpen) return 0;
    recordTimelineEvent('F');
    return 1;
}

extern "C" int32_t vk_engine_win32_file_close_v1(
    EngineFileWriterHandle* fileHandle) {
    g.timelineCloseCalls++;
    if (!fileHandle) return 0;
    if (!*fileHandle) return 1;
    if (*fileHandle != &g.timelineToken || !g.timelineOpen) return 0;
    recordTimelineEvent('C');
    *fileHandle = nullptr;
    g.timelineOpen = false;
    return 1;
}

extern "C" void vk_log_printf(const char* fmt, ...) {
    g.logPrintfCalls++;
    char line[256]{};
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    append(g.logText, g.logLength, sizeof(g.logText), line, std::strlen(line));
}

extern "C" uint64_t vk_audio_elapsed_us() {
    g.audioClockCalls++;
    return 987654;
}

extern "C" int asm_log_vformat(char* out, unsigned capacity, const char* fmt,
                                const char* vaListCursor) {
    g.formatCalls++;
    if (!fmt || std::strcmp(fmt, "%llu %llu %u %llu\n") != 0 ||
        !vaListCursor || capacity < 32) return -1;
    const uint64_t* args = reinterpret_cast<const uint64_t*>(vaListCursor);
    const int length = std::snprintf(out, capacity, "%llu %llu %u %llu\n",
                                     static_cast<unsigned long long>(args[0]),
                                     static_cast<unsigned long long>(args[1]),
                                     static_cast<unsigned>(args[2]),
                                     static_cast<unsigned long long>(args[3]));
    return length;
}

int main() {
    vk_log_init();
    vk_log_printf("probe %u\n", 7u);
    vk_log_flush();
    if (g.logInitCalls != 1 || g.logPrintfCalls != 2 ||
        g.logFlushCalls != 1 ||
        std::strstr(g.logText, "---- VOODKA x64 port session ----\n") == nullptr ||
        std::strstr(g.logText, "probe 7\n") == nullptr) return 1;

    vk_timeline_init("timeline.raw");
    vk_timeline_frame(42, 1000, 0x123);
    vk_timeline_close();
    const char expected[] =
        "# frame qpc_us modpos audio_elapsed_us\n"
        "42 1000 291 987654\n";
    if (g.timelineOpenCalls != 1 || g.timelineWriteCalls != 2 ||
        g.timelineFlushCalls != 2 || g.timelineCloseCalls != 1 ||
        g.audioClockCalls != 1 || g.formatCalls != 1 ||
        std::strcmp(g.timelinePath, "timeline.raw") != 0 ||
        g.timelineLength != sizeof(expected) - 1 ||
        std::memcmp(g.timelineBytes, expected, sizeof(expected) - 1) != 0 ||
        g.timelineEventLength != 6 ||
        std::memcmp(g.timelineEvents, "OWFWFC", 6) != 0 ||
        g.timelineOpen) return 2;

    g.failTimelineOpen = true;
    vk_timeline_init("missing.raw");
    vk_timeline_frame(43, 2000, 0x124);
    vk_timeline_close();
    if (g.timelineOpenCalls != 2 || g.timelineWriteCalls != 3 ||
        g.timelineFlushCalls != 3 || g.timelineCloseCalls != 2 ||
        g.audioClockCalls != 2 || g.formatCalls != 2 ||
        g.timelineEventLength != 6 || g.timelineOpen ||
        std::strstr(g.logText, "cannot open 'missing.raw'\n") == nullptr) return 3;

    vk_log_shutdown();
    if (g.logShutdownCalls != 1 || g.logFlushCalls != 2) return 4;
    return 0;
}
