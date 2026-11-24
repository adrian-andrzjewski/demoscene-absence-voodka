// bridge.cpp - C ABI adapters for the C++ reference host and platform layer.
//
// These are the only C symbols the assembly core may reference. They wrap
// the namespace-vk platform layer so NASM never needs C++ name mangling.
//
#include "platform_abi.h"
#include "timeline_api.h"
#include "scene_catalog.h"
#include "p4_raster_reference.h"
#include <cstdint>
#include <cstdio>
#include <cstdarg>

using std::uint32_t;
using std::uint64_t;

#if defined(VOODKA_ASSEMBLY_PLATFORM)
extern "C" int asm_log_vformat(char*, unsigned, const char*, const char*);
extern "C" void asm_log_write(const char*, unsigned);
extern "C" void asm_shutdown_all(void);
extern "C" void asm_shutdown_and_exit(void);
extern "C" const char* asm_voodka_resolve_music_path(const char*, const char*);
#endif

extern "C" {
#if !defined(VOODKA_ASSEMBLY_PLATFORM)
uint64_t vk_arena_get(void)             { return (uint64_t)(uintptr_t)vk::arena(); }
uint64_t vk_arena_size(void)            { return vk::arenaSize(); }
#endif

// Production app-mode adapters. The NASM dispatcher owns selector precedence,
// scene-start data, self-test looping, and result propagation; these functions
// keep the remaining namespace-vk service calls behind explicit C symbols.
void vk_set_entry_scene(int scenePart);
void vk_app_seek_modpos(uint32_t requested) {
    const uint32_t reached = vk::audioSeekRows(requested);
    vk::logPrint("[app] seek --modpos %ld -> reached ModPos %u\n",
                 static_cast<long>(requested), reached);
}
void vk_app_seek_ms(int ms) {
    const uint32_t reached = vk::audioSeekMs(ms);
    vk::logPrint("[app] seek --ms %ld -> reached ModPos %u\n",
                 static_cast<long>(ms), reached);
}
void vk_app_seek_order(int order) {
    const uint32_t reached = vk::audioSeekOrder(order);
    vk::logPrint("[app] seek --order %ld -> reached ModPos %u\n",
                 static_cast<long>(order), reached);
}
void vk_app_seek_part(uint32_t part, uint32_t modpos) {
    const uint32_t reached = vk::audioSeekRows(modpos);
    vk::SceneId id = static_cast<vk::SceneId>(part);
    vk::logPrint("[app] seek --part %ld (%s) -> ModPos 0x%x reached %u\n",
                 static_cast<long>(part), vk::sceneName(id), modpos, reached);
    vk_set_entry_scene(static_cast<int>(part));
}
void vk_app_seek_scene(uint32_t part, uint32_t modpos) {
    const uint32_t reached = vk::audioSeekRows(modpos);
    vk::SceneId id = static_cast<vk::SceneId>(part);
    vk::logPrint("[app] seek --scene %s -> ModPos 0x%x reached %u\n",
                 vk::sceneName(id), modpos, reached);
    vk_set_entry_scene(static_cast<int>(part));
}
int vk_scene_part_from_name(const char* token) {
    return vk::scenePartFromToken(token);
}
void vk_app_no_entry_seek() {
    vk::logPrint("[app] no entry seek (module starts at beginning)\n");
}

void vk_app_log_selftest() {
    vk::logPrint("[app] SELF-TEST: rendering known pattern\n");
}
void vk_app_selftest_pattern() {
    vk::selfTestPattern();
}
int vk_app_diag_readback_enabled() {
    return vk::diagReadbackEnabled() ? 1 : 0;
}
void vk_app_present_frame() {
    vk::presentFrame();
}
void vk_app_log_audio_check(int seconds) {
    vk::logPrint("[app] AUDIO CHECK: running %d s\n", seconds);
}
int vk_app_audio_self_check(int seconds) {
    return vk::audioSelfCheck(seconds);
}
void vk_app_log_demo_start(uint64_t arenaBase) {
    vk::logPrint("[app] arena=%p starting demo core\n",
                 reinterpret_cast<void*>(arenaBase));
}

// Production startup coordinator adapters.  The service order, checkpoints,
// and ordinary failure branches live in win32_app_startup.asm; each wrapper
// keeps one existing platform operation behind an explicit C ABI boundary.
void vk_app_progress_init(void* hwnd) { vk::progressInit(hwnd); }
int vk_app_input_init(void* hwnd) { return vk::inputInit(hwnd) ? 1 : 0; }
int vk_app_platform_init(uint32_t reservedPrefixBytes) {
    return vk::platformInit(reservedPrefixBytes) ? 1 : 0;
}
int vk_app_quit_requested() { return vk::quitRequested() ? 1 : 0; }
void vk_app_shutdown_all() { vk::shutdownAll(); }
void vk_app_shutdown_and_exit() { vk::shutdownAndExit(); }
void vk_app_timer_init() { vk::timerInit(); }
void vk_app_timeline_init(const char* path) { vk::timelineInit(path); }
void vk_app_rec_init(const char* dir) { vk::recInit(dir); }
void vk_app_log_music(const char* path) {
    vk::logPrint("[app] music module: '%s'\n",
                 path && path[0] ? path : "(none)");
}
void vk_app_audio_set_mode(int enabled) {
    vk::audioSetAssemblyMode(enabled != 0);
}
int vk_app_audio_init(const char* path, int sampleRate) {
    return vk::audioInit(path ? path : "", sampleRate);
}
void vk_app_log_input_failure() {
    vk::logPrint("[app] input watcher init failed\n");
}
void vk_app_log_arena_failure() {
    vk::logPrint("[app] arena init failed\n");
}
void vk_app_log_audio_failure(int referenceAudio) {
    vk::logPrint(referenceAudio
                     ? "[app] reference audio initialization failed\n"
                     : "[app] assembly audio initialization failed\n");
}
void vk_app_set_assembly_presenter(int enabled) {
    vk::setAssemblyPresenter(enabled != 0);
}
int vk_app_present_init(void* hwnd, int width, int height) {
    return vk::initPresent(hwnd, width, height) ? 1 : 0;
}
void vk_app_diag_init(const char* dir) { vk::diagReadbackInit(dir); }
void vk_app_log_present_failure() {
    vk::logPrint("[app] D3D11 init failed\n");
}
void vk_app_log_automation_failure() {
    vk::logPrint("[app] lifecycle automation initialization failed\n");
}
void vk_app_log_automation(int32_t pauseMs, int32_t closeMs) {
    vk::logPrint("[app] lifecycle automation: pause=%s close=%s\n",
                 pauseMs >= 0 ? "enabled" : "off",
                 closeMs >= 0 ? "enabled" : "off");
}
const char* vk_app_resolve_music_path(const char* overridePath) {
#if defined(VOODKA_ASSEMBLY_PLATFORM)
    return asm_voodka_resolve_music_path(overridePath, VOODKA_REPO_ROOT);
#else
    (void)overridePath;
    return nullptr;
#endif
}

// entry-scene selector: 0 = run the full sequence (default), 1..catalog count
// runs only that scene. Numeric --part remains a historical selector.
static int g_entry_scene = 0;
void vk_set_entry_scene(int scenePart) { g_entry_scene = scenePart; }
int  vk_get_entry_scene()              { return g_entry_scene; }

// Native x64 production WndProc wrappers. The reference executable keeps
// app.cpp's C++ callback for differential validation; VOODKA's callback calls
// these fixed C ABI names from win32_app_wndproc.asm.
void vk_key_down(uint32_t scancode) {
    vk::keyDown(static_cast<uint8_t>(scancode));
}
void vk_key_up(uint32_t scancode) {
    vk::keyUp(static_cast<uint8_t>(scancode));
}
void vk_pause_toggle() {
    vk::pauseToggle();
}
void vk_request_quit() {
    vk::requestQuit();
}
void vk_platform_update_input() {
    vk::updateInput();
}
int vk_platform_quit_requested() {
    return vk::quitRequested() ? 1 : 0;
}
int32_t vk_audio_is_paused() {
    return vk::isPaused() ? 1 : 0;
}
uint64_t vk_timer_get_qpc_us() {
    return vk::getQpcUs();
}

#if !defined(VOODKA_ASSEMBLY_PLATFORM)
// Production shutdown coordinator ABI. The order is owned by
// win32_shutdown.asm; these wrappers keep each existing subsystem teardown
// implementation unchanged and independently testable.
void vk_shutdown_input()       { vk::inputShutdown(); }
void vk_shutdown_audio()       { vk::audioShutdown(); }
void vk_shutdown_recording()   { vk::recClose(); }
void vk_shutdown_diagnostics() { vk::diagReadbackShutdown(); }
void vk_shutdown_timeline()    { vk::timelineClose(); }
void vk_shutdown_present()     { vk::shutdownPresent(); }
void vk_shutdown_selectors()   { vk::resetSelectors(); }
void vk_shutdown_platform()    { vk::platformShutdown(); }
void vk_shutdown_log_flush()   { vk::logFlush(); }
void vk_shutdown_log_shutdown() { vk::logShutdown(); }
#endif

// trace hook from NASM (simple %s/%x/%d formatting via platform logger)
#if !defined(VOODKA_ASSEMBLY_PLATFORM)
void vk_log_printf(const char* fmt, ...) {
#if defined(VOODKA_ASSEMBLY_PLATFORM)
    char buf[512];
    va_list ap; va_start(ap, fmt);
    const int length = asm_log_vformat(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (length >= 0) asm_log_write(buf, static_cast<unsigned>(length));
#else
    char buf[512];
    va_list ap; va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    vk::logPrint("%s", buf);
#endif
}
#endif

#if !defined(VOODKA_ASSEMBLY_PLATFORM)
// Keep the non-shipped reference executable on the original DOS fixed-point
// raster contract. The NASM production implementation is checked against the
// same integer model by p4_raster_probe.
void vk_processorek_nevosolek_draw_triangle(const ProcessorekNevosolekDrawArgs* a) {
    p4_raster_reference::drawTriangle(a);
}
#endif

} // extern "C"

namespace vk {
#if defined(VOODKA_ASSEMBLY_PLATFORM)
void shutdownAll() { asm_shutdown_all(); }
void shutdownAndExit() { asm_shutdown_and_exit(); }
#endif
} // namespace vk
