// progress.cpp - centralized demo-run progress reporting.
//
// Drives the window title and a structured console log from the actual demo
// timeline (ModPos, as maintained by the audio subsystem and read back from the
// ASM core's GetModPos). Updated once per VBL frame from waitVbl(), so it is
// synchronized with whatever part/scene is currently rendering.
//
// Only emits when the active scene (part/scene/effect) actually changes, so
// logging stays sparse and correlates cleanly with what is on screen.

#include "platform_abi.h"
#include "timeline_api.h"
#include "scene_catalog.h"
#include "engine_window_title.h"
#include "window_title.h"
#include <cstdio>
#include <cstdarg>

#if defined(VOODKA_ASSEMBLY_PLATFORM)
extern "C" int asm_log_vformat(char*, unsigned, const char*, const char*);
#endif

namespace vk {

namespace {

struct Scene {
    uint32_t modpos;     // first ModPos at which this scene is active
    SceneId  id;         // canonical scene identity
    const char* effect;  // major effect within the scene (may be element)
};

// One cue stream drives the exact bridge and this reference implementation.
const Scene kScenes[] = {
#define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label)
#define VK_CUE(scene, position, effect, label) {position, SceneId::scene, effect},
#include "scene_catalog.def"
#undef VK_CUE
#undef VK_SCENE
};
const int kSceneCount = static_cast<int>(sizeof(kScenes) / sizeof(kScenes[0]));

void* g_windowHandle = nullptr;
int  g_lastScene = -1;      // index of the last scene emitted (-1 = none yet)
long g_transitionCount = 0; // running scene index (monotonic transition id)
#if defined(VOODKA_REFERENCE_BUILD)
uint32_t g_frameModPos = 0;  // last ModPos sampled at the VBL progress boundary
#endif

#if defined(VOODKA_ASSEMBLY_PLATFORM)
void formatAssembly(char* out, unsigned capacity, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    (void)asm_log_vformat(out, capacity, fmt, ap);
    va_end(ap);
}
#endif

void formatElapsed(char* out, size_t n, double sec) {
    int mm = (int)(sec / 60.0);
    int ss = (int)sec % 60;
    int tt = (int)(sec * 10.0) % 10;
#if defined(VOODKA_ASSEMBLY_PLATFORM)
    formatAssembly(out, static_cast<unsigned>(n), "%02d:%02d.%d", mm, ss, tt);
#else
    snprintf(out, n, "%02d:%02d.%d", mm, ss, tt);
#endif
}

} // namespace

void progressInit(void* hwnd) {
    g_windowHandle = hwnd;
    g_lastScene = -1;
    g_transitionCount = 0;
#if defined(VOODKA_REFERENCE_BUILD)
    g_frameModPos = 0;
#endif
}

void progressUpdate() {
    uint32_t mp = getModPos();
#if defined(VOODKA_REFERENCE_BUILD)
    g_frameModPos = mp;
#endif
    timelineFrame(getFrameCounter(), getQpcUs(), mp);

    // find the active scene: the last boundary <= current ModPos
    int idx = 0;
    for (int i = 0; i < kSceneCount; i++) {
        if (mp >= kScenes[i].modpos) idx = i;
        else break;
    }

    if (idx == g_lastScene) return;      // no meaningful transition
    g_lastScene = idx;
    g_transitionCount++;

    const Scene& s = kScenes[idx];
    char tbuf[32];
    formatElapsed(tbuf, sizeof tbuf, audioElapsedSec());

#if defined(VOODKA_DEBUG_TITLE)
    char title[256];
#if defined(VOODKA_ASSEMBLY_PLATFORM)
    formatAssembly(title, sizeof title,
                   "VOODKA (Absence) - Scene %d/%d  %s  [%s]  t=%s  scene#%ld",
                   scenePart(s.id), static_cast<int>(kSceneCatalogCount),
                   sceneName(s.id), s.effect, tbuf, g_transitionCount);
#else
    snprintf(title, sizeof title,
             "VOODKA (Absence) - Scene %d/%d  %s  [%s]  t=%s  scene#%ld",
             scenePart(s.id), static_cast<int>(kSceneCatalogCount),
             sceneName(s.id), s.effect, tbuf, g_transitionCount);
#endif
    if (g_windowHandle)
        vk_engine_win32_set_window_title_ansi_v1(g_windowHandle, title);
#else
    if (g_windowHandle)
        vk_engine_win32_set_window_title_utf16_v1(
            g_windowHandle, kProductionWindowTitle);
#endif

    logPrint("[scene] part=%d/%d scene=\"%s\" effect=\"%s\" elapsed=%s "
             "modpos=0x%x scene_index=%ld\n",
             scenePart(s.id), static_cast<int>(kSceneCatalogCount),
             sceneName(s.id), s.effect, tbuf, mp,
             g_transitionCount);
}

#if defined(VOODKA_REFERENCE_BUILD)
uint32_t currentFrameModPos() { return g_frameModPos; }
#endif

} // namespace vk
