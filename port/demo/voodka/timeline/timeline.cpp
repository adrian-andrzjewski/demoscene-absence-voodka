// timeline.cpp - optional per-frame A/V synchronization witness.
//
// This is intentionally a diagnostics-only path.  It records the same
// ModPos value consumed by the assembly scene code at the same 70 Hz choke
// point used for visual pacing.  The production renderer/audio behavior is
// unchanged when --timeline is not supplied.

#include "platform_abi.h"
#include "timeline_api.h"

#include <cstdio>
#include <cstdarg>
#include <cstdint>
#if defined(VOODKA_REFERENCE_BUILD)
#include <algorithm>
#include <vector>
#endif

#if defined(VOODKA_ASSEMBLY_PLATFORM)
extern "C" int asm_log_vformat(char*, unsigned, const char*, const char*);
extern "C" int asm_timeline_open(const char*);
extern "C" int asm_timeline_write(const char*, unsigned);
extern "C" void asm_timeline_flush(void);
extern "C" void asm_timeline_close(void);
#endif

namespace vk {

#if !defined(VOODKA_ASSEMBLY_PLATFORM)
namespace {
FILE* g_file = nullptr;
#if defined(VOODKA_REFERENCE_BUILD)
std::vector<uint32_t> g_replayModPos;
bool g_replayActive = false;
bool g_replayFast = false;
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
    if (!asm_timeline_open(path)) {
        logPrint("[timeline] cannot open '%s'\n", path);
        return;
    }
    static constexpr char header[] =
        "# frame qpc_us modpos audio_elapsed_us\n";
    asm_timeline_write(header, static_cast<unsigned>(sizeof(header) - 1));
    asm_timeline_flush();
#else
    g_file = std::fopen(path, "wb");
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
    if (length >= 0) asm_timeline_write(line, static_cast<unsigned>(length));
#else
    std::fprintf(g_file, "%llu %llu %u %llu\n",
                 static_cast<unsigned long long>(frame),
                 static_cast<unsigned long long>(qpcUs), modpos,
                 static_cast<unsigned long long>(audioUs));
#endif
}

void timelineClose() {
#if defined(VOODKA_ASSEMBLY_PLATFORM)
    asm_timeline_flush();
    asm_timeline_close();
#else
    if (!g_file) return;
    std::fflush(g_file);
    std::fclose(g_file);
    g_file = nullptr;
#endif
}

#if defined(VOODKA_REFERENCE_BUILD)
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
