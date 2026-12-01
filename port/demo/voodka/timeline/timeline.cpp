// timeline.cpp - optional per-frame A/V synchronization witness.
//
// This is intentionally a diagnostics-only path.  It records the same
// ModPos value consumed by the assembly scene code at the same 70 Hz choke
// point used for visual pacing.  The production renderer/audio behavior is
// unchanged when --timeline is not supplied.

#include "platform_abi.h"
#include "timeline_api.h"
#if defined(VOODKA_ASSEMBLY_PLATFORM)
#include "engine_file_writer.h"
#endif

#include <cstdio>
#include <cstdarg>
#include <cstdint>
#if defined(VOODKA_REFERENCE_BUILD)
#include <algorithm>
#include <cstring>
#include <vector>
#endif

#if defined(VOODKA_ASSEMBLY_PLATFORM)
extern "C" int asm_log_vformat(char*, unsigned, const char*, const char*);
#endif

namespace vk {

#if defined(VOODKA_ASSEMBLY_PLATFORM)
namespace {
EngineFileWriterHandle g_timelineFile = nullptr;
}
#endif

#if !defined(VOODKA_ASSEMBLY_PLATFORM)
namespace {
FILE* g_file = nullptr;
#if defined(VOODKA_REFERENCE_BUILD)
std::vector<uint32_t> g_replayModPos;
bool g_replayActive = false;
bool g_replayFast = false;
enum class ModPosReadTraceMode : uint8_t { Disabled, Capture, Replay };
constexpr size_t kMaximumModPosReadEvents = 1000000;
std::vector<uint32_t> g_modPosReadEvents;
FILE* g_modPosReadTraceFile = nullptr;
size_t g_modPosReadCursor = 0;
size_t g_modPosReadOverruns = 0;
bool g_modPosReadCaptureOverflow = false;
ModPosReadTraceMode g_modPosReadTraceMode =
    ModPosReadTraceMode::Disabled;
#endif
}
#endif

#if defined(VOODKA_ASSEMBLY_PLATFORM)
namespace {
int timelineFormat(char* out, unsigned capacity, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const int length = asm_log_vformat(out, capacity, fmt, ap);
    va_end(ap);
    return length;
}
}
#endif

void timelineInit(const char* path) {
    if (!path || !path[0]) return;
#if defined(VOODKA_ASSEMBLY_PLATFORM)
    if (!vk_engine_win32_file_open_create_always_ansi_v1(
            path, &g_timelineFile)) {
        logPrint("[timeline] cannot open '%s'\n", path);
        return;
    }
    static constexpr char header[] =
        "# frame qpc_us modpos audio_elapsed_us\n";
    vk_engine_win32_file_write_all_v1(
        &g_timelineFile, header,
        static_cast<uint32_t>(sizeof(header) - 1));
    vk_engine_win32_file_flush_v1(g_timelineFile);
#else
    FILE* openedFile = nullptr;
    if (fopen_s(&openedFile, path, "wb") == 0) g_file = openedFile;
    else g_file = nullptr;
    if (!g_file) {
        logPrint("[timeline] cannot open '%s'\n", path);
        return;
    }
    std::fprintf(g_file,
                 "# frame qpc_us modpos audio_elapsed_us\n");
    std::fflush(g_file);
#endif
    logPrint("[timeline] writing '%s'\n", path);
}

void timelineFrame(uint64_t frame, uint64_t qpcUs, uint32_t modpos) {
#if !defined(VOODKA_ASSEMBLY_PLATFORM)
    if (!g_file) return;
#endif
    const uint64_t audioUs =
        static_cast<uint64_t>(audioElapsedSec() * 1000000.0);
#if defined(VOODKA_ASSEMBLY_PLATFORM)
    char line[128];
    const int length = timelineFormat(
        line, sizeof line, "%llu %llu %u %llu\n",
        static_cast<unsigned long long>(frame),
        static_cast<unsigned long long>(qpcUs), modpos,
        static_cast<unsigned long long>(audioUs));
    if (length >= 0) {
        vk_engine_win32_file_write_all_v1(
            &g_timelineFile, line, static_cast<uint32_t>(length));
    }
#else
    std::fprintf(g_file, "%llu %llu %u %llu\n",
                 static_cast<unsigned long long>(frame),
                 static_cast<unsigned long long>(qpcUs), modpos,
                 static_cast<unsigned long long>(audioUs));
#endif
}

void timelineClose() {
#if defined(VOODKA_ASSEMBLY_PLATFORM)
    vk_engine_win32_file_flush_v1(g_timelineFile);
    vk_engine_win32_file_close_v1(&g_timelineFile);
#else
    if (g_file) {
        std::fflush(g_file);
        std::fclose(g_file);
        g_file = nullptr;
    }
#if defined(VOODKA_REFERENCE_BUILD)
    (void)timelineModPosReadTraceClose();
#endif
#endif
}

#if defined(VOODKA_REFERENCE_BUILD)
bool timelineModPosReadTraceInit(const char* capturePath,
                                 const char* replayPath) {
    if ((capturePath && capturePath[0]) &&
        (replayPath && replayPath[0]))
        return false;
    if (g_modPosReadTraceMode != ModPosReadTraceMode::Disabled ||
        g_modPosReadTraceFile)
        return false;

    g_modPosReadEvents.clear();
    g_modPosReadCursor = 0;
    g_modPosReadOverruns = 0;
    g_modPosReadCaptureOverflow = false;
    if (capturePath && capturePath[0]) {
        FILE* file = nullptr;
        if (fopen_s(&file, capturePath, "wb") != 0 || !file) {
            logPrint("[timeline] cannot open ModPos read trace '%s'\n",
                     capturePath);
            return false;
        }
        if (std::fprintf(file,
                         "# Voodka ModPos read trace v1\n"
                         "# read_index modpos\n") < 0 ||
            std::fflush(file) != 0) {
            std::fclose(file);
            logPrint("[timeline] cannot write ModPos read trace header '%s'\n",
                     capturePath);
            return false;
        }
        try {
            g_modPosReadEvents.reserve(kMaximumModPosReadEvents);
        } catch (...) {
            std::fclose(file);
            logPrint("[timeline] cannot reserve bounded ModPos read trace storage\n");
            return false;
        }
        g_modPosReadTraceFile = file;
        g_modPosReadTraceMode = ModPosReadTraceMode::Capture;
        logPrint("[timeline] recording ModPos reads to '%s' (limit=%llu)\n",
                 capturePath,
                 static_cast<unsigned long long>(kMaximumModPosReadEvents));
        return true;
    }

    if (replayPath && replayPath[0]) {
        FILE* file = nullptr;
        if (fopen_s(&file, replayPath, "rb") != 0 || !file) {
            logPrint("[timeline] cannot open ModPos read replay '%s'\n",
                     replayPath);
            return false;
        }
        try {
            g_modPosReadEvents.reserve(kMaximumModPosReadEvents);
        } catch (...) {
            std::fclose(file);
            logPrint("[timeline] cannot reserve bounded ModPos replay storage\n");
            return false;
        }
        char line[256];
        uint64_t expectedIndex = 1;
        bool sawVersion = false;
        bool sawColumns = false;
        bool valid = true;
        while (std::fgets(line, sizeof(line), file)) {
            line[std::strcspn(line, "\r\n")] = '\0';
            if (line[0] == '#') {
                if (std::strcmp(line, "# Voodka ModPos read trace v1") == 0)
                    sawVersion = true;
                else if (std::strcmp(line, "# read_index modpos") == 0)
                    sawColumns = true;
                continue;
            }
            if (line[0] == '\0') continue;
            unsigned long long readIndex = 0;
            unsigned modpos = 0;
            char trailing = 0;
            if (!sawVersion || !sawColumns ||
                sscanf_s(line, "%llu %u %c", &readIndex, &modpos,
                         &trailing, 1) != 2 ||
                readIndex != expectedIndex || modpos > 0xffffu ||
                expectedIndex > kMaximumModPosReadEvents) {
                valid = false;
                break;
            }
            g_modPosReadEvents.push_back(static_cast<uint32_t>(modpos));
            ++expectedIndex;
        }
        std::fclose(file);
        if (!valid || !sawVersion || !sawColumns ||
            g_modPosReadEvents.empty()) {
            g_modPosReadEvents.clear();
            logPrint("[timeline] invalid ModPos read replay '%s'\n",
                     replayPath);
            return false;
        }
        g_modPosReadTraceMode = ModPosReadTraceMode::Replay;
        logPrint("[timeline] replaying %llu ModPos read events from '%s'\n",
                 static_cast<unsigned long long>(g_modPosReadEvents.size()),
                 replayPath);
        return true;
    }

    return true;
}

uint32_t timelineModPosReadLive(uint32_t modpos) {
    if (g_modPosReadTraceMode == ModPosReadTraceMode::Capture) {
        if (g_modPosReadEvents.size() < kMaximumModPosReadEvents) {
            g_modPosReadEvents.push_back(modpos);
        } else {
            g_modPosReadCaptureOverflow = true;
        }
    }
    return modpos;
}

bool timelineReplayModPosRead(uint32_t* modpos) {
    if (!modpos || g_modPosReadTraceMode != ModPosReadTraceMode::Replay)
        return false;
    if (g_modPosReadCursor < g_modPosReadEvents.size()) {
        *modpos = g_modPosReadEvents[g_modPosReadCursor++];
    } else {
        ++g_modPosReadOverruns;
        *modpos = g_modPosReadEvents.back();
    }
    return true;
}

bool timelineModPosReadTraceClose() {
    bool valid = true;
    if (g_modPosReadTraceMode == ModPosReadTraceMode::Capture) {
        if (!g_modPosReadTraceFile) {
            valid = false;
        } else {
            for (size_t index = 0; index < g_modPosReadEvents.size(); ++index) {
                if (std::fprintf(g_modPosReadTraceFile, "%llu %u\n",
                                 static_cast<unsigned long long>(index + 1),
                                 g_modPosReadEvents[index]) < 0) {
                    valid = false;
                    break;
                }
            }
            if (std::fflush(g_modPosReadTraceFile) != 0)
                valid = false;
            if (std::fclose(g_modPosReadTraceFile) != 0)
                valid = false;
            g_modPosReadTraceFile = nullptr;
        }
        if (g_modPosReadCaptureOverflow)
            valid = false;
        logPrint("[timeline] ModPos read trace recorded=%llu overflow=%u valid=%u\n",
                 static_cast<unsigned long long>(g_modPosReadEvents.size()),
                 g_modPosReadCaptureOverflow ? 1u : 0u,
                 valid ? 1u : 0u);
    } else if (g_modPosReadTraceMode == ModPosReadTraceMode::Replay) {
        valid = g_modPosReadCursor == g_modPosReadEvents.size() &&
                g_modPosReadOverruns == 0;
        logPrint("[timeline] ModPos read replay consumed=%llu expected=%llu overruns=%llu valid=%u\n",
                 static_cast<unsigned long long>(g_modPosReadCursor),
                 static_cast<unsigned long long>(g_modPosReadEvents.size()),
                 static_cast<unsigned long long>(g_modPosReadOverruns),
                 valid ? 1u : 0u);
    }
    g_modPosReadTraceMode = ModPosReadTraceMode::Disabled;
    g_modPosReadEvents.clear();
    g_modPosReadCursor = 0;
    g_modPosReadOverruns = 0;
    g_modPosReadCaptureOverflow = false;
    return valid;
}

bool timelineReplayInit(const char* path, bool fast) {
    g_replayActive = false;
    g_replayFast = false;
    g_replayModPos.clear();
    if (!path || !path[0]) return false;

    FILE* file = nullptr;
    if (fopen_s(&file, path, "rb") != 0 || !file) {
        logPrint("[timeline] cannot open replay '%s'\n", path);
        return false;
    }

    constexpr uint64_t kMaximumReplayFrames = 1000000;
    char line[256];
    uint64_t expectedFrame = 1;
    bool valid = true;
    while (std::fgets(line, sizeof line, file)) {
        if (line[0] == '#' || line[0] == '\r' || line[0] == '\n') continue;
        unsigned long long frame = 0;
        unsigned long long qpcUs = 0;
        unsigned modpos = 0;
        unsigned long long audioUs = 0;
        if (sscanf_s(line, "%llu %llu %u %llu",
                     &frame, &qpcUs, &modpos, &audioUs) != 4 ||
            frame != expectedFrame || modpos > 0xffffu ||
            expectedFrame > kMaximumReplayFrames) {
            valid = false;
            break;
        }
        (void)qpcUs;
        (void)audioUs;
        g_replayModPos.push_back(static_cast<uint32_t>(modpos));
        ++expectedFrame;
    }
    std::fclose(file);
    if (!valid || g_replayModPos.empty()) {
        g_replayModPos.clear();
        logPrint("[timeline] invalid replay '%s' (expected contiguous frame rows)\n",
                 path);
        return false;
    }

    g_replayActive = true;
    g_replayFast = fast;
    logPrint("[timeline] replaying %llu ModPos frames from '%s'\n",
             static_cast<unsigned long long>(g_replayModPos.size()), path);
    if (fast) logPrint("[timeline] replay is unpaced\n");
    return true;
}

bool timelineReplayModPos(uint64_t frame, uint32_t* modpos) {
    if (!g_replayActive || !modpos || frame == 0) return false;
    const uint64_t index = std::min<uint64_t>(frame - 1,
                                               g_replayModPos.size() - 1);
    *modpos = g_replayModPos[static_cast<size_t>(index)];
    return true;
}

bool timelineReplayFast() { return g_replayActive && g_replayFast; }
#endif

} // namespace vk
