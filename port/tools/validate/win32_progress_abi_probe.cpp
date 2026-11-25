// win32_progress_abi_probe.cpp - decorated vk:: progress ABI witness.

#include "demo_timeline_abi.h"
#include "engine_window_title.h"
#include "platform_abi.h"
#include "timeline_api.h"
#include "window_title.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>

namespace {
enum class TitleEncoding { None, Ansi, Utf16 };
struct TitleCapture {
    void* window = nullptr;
    TitleEncoding encoding = TitleEncoding::None;
    char ansi[256] = {};
    wchar_t utf16[256] = {};
};

uint32_t g_modpos = 0;
uint64_t g_frame = 17;
uint64_t g_qpc = 123456;
double g_elapsed = 12.5;
int g_timeline_calls = 0;
uint64_t g_last_frame = 0;
uint64_t g_last_qpc = 0;
uint32_t g_last_modpos = 0;
int g_log_calls = 0;
char g_log[512] = {};
int g_reference_timeline_calls = 0;
uint64_t g_reference_frame = 0;
uint64_t g_reference_qpc = 0;
uint32_t g_reference_modpos = 0;
int g_reference_log_calls = 0;
char g_reference_log[512] = {};
uint32_t g_ansi_title_calls = 0;
uint32_t g_utf16_title_calls = 0;
TitleCapture g_last_title;
}

extern "C" int32_t SetWindowTextA(void* window, const char* title) {
    ++g_ansi_title_calls;
    g_last_title = {};
    g_last_title.window = window;
    g_last_title.encoding = TitleEncoding::Ansi;
    if (title) std::snprintf(g_last_title.ansi, sizeof g_last_title.ansi,
                             "%s", title);
    return window && title ? 1 : 0;
}

extern "C" int32_t SetWindowTextW(void* window, const wchar_t* title) {
    ++g_utf16_title_calls;
    g_last_title = {};
    g_last_title.window = window;
    g_last_title.encoding = TitleEncoding::Utf16;
    if (title) std::wcsncpy(g_last_title.utf16, title,
                            (sizeof g_last_title.utf16 / sizeof(wchar_t)) - 1);
    return window && title ? 1 : 0;
}

extern "C" uint32_t vk_audio_get_modpos_impl() { return g_modpos; }
extern "C" uint64_t vk_timer_get_frame_counter() { return g_frame; }
extern "C" void vk_timeline_frame(uint64_t frame, uint64_t qpcUs,
                                  uint32_t modpos) {
    ++g_timeline_calls;
    g_last_frame = frame;
    g_last_qpc = qpcUs;
    g_last_modpos = modpos;
}
extern "C" double vk_audio_elapsed_seconds_impl() { return g_elapsed; }

extern "C" uint64_t vk_timer_get_qpc_us() { return g_qpc; }

extern "C" void vk_log_printf(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(g_log, sizeof g_log, fmt, ap);
    va_end(ap);
    ++g_log_calls;
}

namespace vk {
uint64_t getFrameCounter() { return g_frame; }
uint64_t getQpcUs() { return g_qpc; }
uint32_t getModPos() { return g_modpos; }
double audioElapsedSec() { return g_elapsed; }
void timelineFrame(uint64_t frame, uint64_t qpcUs, uint32_t modpos) {
    ++g_reference_timeline_calls;
    g_reference_frame = frame;
    g_reference_qpc = qpcUs;
    g_reference_modpos = modpos;
}
void logPrint(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(g_reference_log, sizeof g_reference_log, fmt, ap);
    va_end(ap);
    ++g_reference_log_calls;
}
} // namespace vk

int main() {
    const struct {
        uint32_t modpos;
        int part;
        const char* scene;
        const char* effect;
    } cues[] = {
        {0x0000, 1, "oko + szklo", "Znik fade-in"},
        {0x0100, 1, "oko + szklo", "Texture-mapped head"},
        {0x0200, 1, "oko + szklo", "Logo overlay"},
        {0x0300, 1, "oko + szklo", "Palette fade"},
        {0x0400, 2, "swiatynia city", "Camera fly-through"},
        {0x0730, 2, "swiatynia city", "Reflective water"},
        {0x0B40, 3, "tunel + wygibasy", "Twisted landscape"},
        {0x0D40, 4, "processorek Nevosolek", "Multi-object 3D viewer"},
        {0x1200, 4, "processorek Nevosolek", "Tull picture outro"},
        {0x1400, 5, "torus ustep village", "Torus over water"},
        {0x1B40, 6, "gratki", "2D bump mapping"},
        {0x1C40, 7, "gratki + woda", "7-phase water"},
        {0x2040, 8, "nad czerwonym lampa", "Rotating object view"},
    };

    void* const window = reinterpret_cast<void*>(uintptr_t{0x1234});
    vk_progress_init(window);
    const TitleCapture exactStartupTitle = g_last_title;
    const uint32_t exactStartupAnsiCalls = g_ansi_title_calls;
    const uint32_t exactStartupUtf16Calls = g_utf16_title_calls;
    vk::progressInit(window);
#if defined(VOODKA_DEBUG_TITLE)
    if (exactStartupAnsiCalls != 0 || exactStartupUtf16Calls != 0 ||
        g_ansi_title_calls != exactStartupAnsiCalls ||
        g_utf16_title_calls != exactStartupUtf16Calls) {
        std::fprintf(stderr, "debug title was set during progress initialization\n");
        return 4;
    }
#else
    if (exactStartupAnsiCalls != 0 || exactStartupUtf16Calls != 1 ||
        exactStartupTitle.window != window ||
        exactStartupTitle.encoding != TitleEncoding::Utf16 ||
        std::wcscmp(exactStartupTitle.utf16, vk::kProductionWindowTitle) != 0 ||
        g_ansi_title_calls != exactStartupAnsiCalls ||
        g_utf16_title_calls != exactStartupUtf16Calls) {
        std::fprintf(stderr, "production title initialization changed\n");
        return 4;
    }
#endif

    unsigned sampleCount = 0;
    char previousExpected[512] = {};
    for (unsigned i = 0; i < sizeof cues / sizeof cues[0]; ++i) {
        if (i != 0) {
            const uint32_t titleAnsiBefore = g_ansi_title_calls;
            const uint32_t titleUtf16Before = g_utf16_title_calls;
            g_modpos = cues[i].modpos - 1;
            g_frame = 17 + sampleCount;
            g_qpc = 123456 + sampleCount;
            ++sampleCount;
            vk_progress_update();
            vk::progressUpdate();
            if (g_timeline_calls != static_cast<int>(sampleCount) ||
                g_reference_timeline_calls != static_cast<int>(sampleCount) ||
                g_last_frame != g_frame || g_reference_frame != g_frame ||
                g_last_qpc != g_qpc || g_reference_qpc != g_qpc ||
                g_last_modpos != g_modpos || g_reference_modpos != g_modpos ||
                g_log_calls != static_cast<int>(i) ||
                g_reference_log_calls != static_cast<int>(i) ||
                std::strcmp(g_log, previousExpected) != 0 ||
                std::strcmp(g_reference_log, previousExpected) != 0 ||
                g_ansi_title_calls != titleAnsiBefore ||
                g_utf16_title_calls != titleUtf16Before) {
                std::fprintf(stderr,
                    "pre-cue boundary %u changed progress early: modpos=0x%x logs=%d/%d previous=%s exact=%s reference=%s\n",
                    i, g_modpos, g_log_calls, g_reference_log_calls,
                    previousExpected, g_log, g_reference_log);
                return 1;
            }
        }

        g_modpos = cues[i].modpos;
        g_frame = 17 + sampleCount;
        g_qpc = 123456 + sampleCount;
        ++sampleCount;
        g_elapsed = 12.5;
        const uint32_t titleAnsiBefore = g_ansi_title_calls;
        const uint32_t titleUtf16Before = g_utf16_title_calls;
        vk_progress_update();
        const TitleCapture exactTitle = g_last_title;
        const uint32_t titleAnsiAfterExact = g_ansi_title_calls;
        const uint32_t titleUtf16AfterExact = g_utf16_title_calls;
        vk::progressUpdate();
        const TitleCapture referenceTitle = g_last_title;

#if defined(VOODKA_DEBUG_TITLE)
        char expectedTitle[256];
        std::snprintf(expectedTitle, sizeof expectedTitle,
            "VOODKA (Absence) - Scene %d/%d  %s  [%s]  t=00:12.5  scene#%u",
            cues[i].part, 8, cues[i].scene, cues[i].effect, i + 1);
        const bool titlesMatch =
            exactTitle.window == window && referenceTitle.window == window &&
            exactTitle.encoding == TitleEncoding::Ansi &&
            referenceTitle.encoding == TitleEncoding::Ansi &&
            std::strcmp(exactTitle.ansi, expectedTitle) == 0 &&
            std::strcmp(referenceTitle.ansi, expectedTitle) == 0;
        const bool titleCallCountsMatch =
            titleAnsiAfterExact == titleAnsiBefore + 1 &&
            g_ansi_title_calls == titleAnsiAfterExact + 1 &&
            titleUtf16AfterExact == titleUtf16Before &&
            g_utf16_title_calls == titleUtf16AfterExact;
#else
        const bool titlesMatch =
            exactTitle.window == window && referenceTitle.window == window &&
            exactTitle.encoding == TitleEncoding::Utf16 &&
            referenceTitle.encoding == TitleEncoding::Utf16 &&
            std::wcscmp(exactTitle.utf16, vk::kProductionWindowTitle) == 0 &&
            std::wcscmp(referenceTitle.utf16, vk::kProductionWindowTitle) == 0;
        // The exact production path sets this fixed title during init and
        // leaves it alone at scene cues. The reference path repeats the same
        // fixed text at transitions; retain both existing call orders.
        const bool titleCallCountsMatch =
            titleAnsiAfterExact == titleAnsiBefore &&
            g_ansi_title_calls == titleAnsiAfterExact &&
            titleUtf16AfterExact == titleUtf16Before &&
            g_utf16_title_calls == titleUtf16AfterExact + 1;
#endif
        if (!titlesMatch || !titleCallCountsMatch) {
            std::fprintf(stderr,
                "title update mismatch at cue %u (encoding=%u/%u window=%p/%p)\n",
                i, static_cast<unsigned>(exactTitle.encoding),
                static_cast<unsigned>(referenceTitle.encoding),
                exactTitle.window, referenceTitle.window);
            return 5;
        }

        char expected[512];
        std::snprintf(expected, sizeof expected,
            "[scene] part=%d/8 scene=\"%s\" effect=\"%s\" "
            "elapsed=00:12.5 modpos=0x%x scene_index=%u\n",
            cues[i].part, cues[i].scene, cues[i].effect,
            cues[i].modpos, i + 1);
        if (g_timeline_calls != static_cast<int>(sampleCount) ||
            g_last_frame != g_frame || g_last_qpc != g_qpc ||
            g_last_modpos != cues[i].modpos ||
            g_log_calls != static_cast<int>(i + 1) ||
            std::strcmp(g_log, expected) != 0) {
            std::fprintf(stderr, "exact cue %u mismatch: calls=%d/%d frame=%llu/%llu qpc=%llu/%llu modpos=0x%x/0x%x log=%s expected=%s\n",
                i, g_timeline_calls, g_log_calls,
                static_cast<unsigned long long>(g_last_frame),
                static_cast<unsigned long long>(g_frame),
                static_cast<unsigned long long>(g_last_qpc),
                static_cast<unsigned long long>(g_qpc),
                g_last_modpos, cues[i].modpos, g_log, expected);
            return 1;
        }
        if (g_reference_timeline_calls != static_cast<int>(sampleCount) ||
            g_reference_frame != g_frame || g_reference_qpc != g_qpc ||
            g_reference_modpos != cues[i].modpos ||
            g_reference_log_calls != static_cast<int>(i + 1) ||
            std::strcmp(g_reference_log, expected) != 0 ||
            std::strcmp(g_log, g_reference_log) != 0) {
            std::fprintf(stderr, "reference cue %u mismatch: calls=%d/%d frame=%llu/%llu qpc=%llu/%llu modpos=0x%x/0x%x exact=%s reference=%s expected=%s\n",
                i, g_reference_timeline_calls, g_reference_log_calls,
                static_cast<unsigned long long>(g_reference_frame),
                static_cast<unsigned long long>(g_frame),
                static_cast<unsigned long long>(g_reference_qpc),
                static_cast<unsigned long long>(g_qpc),
                g_reference_modpos, cues[i].modpos, g_log,
                g_reference_log, expected);
            return 2;
        }
        std::snprintf(previousExpected, sizeof previousExpected, "%s", expected);
    }

    // Timeline emission is per frame, but cue logging is transition-only.
    g_frame = 17 + sampleCount;
    g_qpc = 123456 + sampleCount;
    ++sampleCount;
    g_modpos = 0x2708; // catalog terminal marker is not a progress cue
    const uint32_t titleAnsiBeforeTerminal = g_ansi_title_calls;
    const uint32_t titleUtf16BeforeTerminal = g_utf16_title_calls;
    vk_progress_update();
    vk::progressUpdate();
    if (g_timeline_calls != static_cast<int>(sampleCount) ||
        g_reference_timeline_calls != static_cast<int>(sampleCount) ||
        g_log_calls != 13 || g_reference_log_calls != 13 ||
        g_last_modpos != g_modpos || g_reference_modpos != g_modpos ||
        g_ansi_title_calls != titleAnsiBeforeTerminal ||
        g_utf16_title_calls != titleUtf16BeforeTerminal) {
        return 3;
    }
    return 0;
}
