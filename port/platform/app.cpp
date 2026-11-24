// app.cpp - application lifecycle: window, arena, audio, main loop.
//
// Flow:
//   WinMain -> create window -> init arena + archive -> init present ----
//   -> init audio -> call the product-bound Demo callback on the main thread.
//   The Demo loop drives waitVbl/presentFrame; the host winds down after it
//   returns.

#include "platform_abi.h"
#include "demo_memory_contract.h"
#include "timeline_api.h"
#include "demo_entry.h"
#include "scene_catalog.h"
#include "window_title.h"
#if defined(VOODKA_REFERENCE_BUILD)
#include "enhanced_renderer.h"
#endif
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>

#if defined(VOODKA_REFERENCE_BUILD)
// Very small crash logger: print exception address + register state then let
// the OS terminate. Gives the exact faulting RIP without a debugger attached.
// The shipped target uses the equivalent formatter in win32_crash.asm; this
// C++ body remains the differential oracle.
extern "C" LONG WINAPI vk_crash_report(EXCEPTION_POINTERS* ep) {
    EXCEPTION_RECORD* er = ep->ExceptionRecord;
    CONTEXT* cx = ep->ContextRecord;
    vk::logPrint("[CRASH] code=0x%08x at %p\n", er->ExceptionCode, er->ExceptionAddress);
    vk::logPrint("[CRASH] rax=%p rbx=%p rcx=%p rdx=%p\n",
                 (void*)cx->Rax, (void*)cx->Rbx, (void*)cx->Rcx, (void*)cx->Rdx);
    vk::logPrint("[CRASH] rsi=%p rdi=%p rbp=%p rsp=%p rip=%p\n",
                 (void*)cx->Rsi, (void*)cx->Rdi, (void*)cx->Rbp, (void*)cx->Rsp, (void*)cx->Rip);
    vk::logFlush();
    return EXCEPTION_CONTINUE_SEARCH;
}
#endif
#if defined(VOODKA_REFERENCE_BUILD)
#include <string>
#include <vector>
#endif

// bridge symbols (extern "C"): select which scene the assembly core runs
extern "C" LRESULT CALLBACK asm_voodka_wndproc(HWND, UINT, WPARAM, LPARAM);
extern "C" HWND asm_create_voodka_window(HINSTANCE);
extern "C" void asm_destroy_voodka_window(HWND, HINSTANCE);
extern "C" int vk_voodka_host_main(HINSTANCE, LPSTR, int);
extern "C" int asm_voodka_winmain(HINSTANCE, HINSTANCE, LPSTR, int);
extern "C" const char* asm_voodka_resolve_music_path(const char*, const char*);
extern "C" uint32_t asm_voodka_arg_libxmp(void);
extern "C" const char* asm_voodka_arg_record(void);
extern "C" const char* asm_voodka_arg_diag(void);
extern "C" const char* asm_voodka_arg_music(void);
extern "C" const char* asm_voodka_arg_timeline(void);
extern "C" int32_t asm_voodka_arg_auto_pause(void);
extern "C" int32_t asm_voodka_arg_auto_close(void);
#if !defined(VOODKA_REFERENCE_BUILD)
extern "C" int asm_voodka_apply_entry_seek(void);
extern "C" int asm_voodka_run_mode(uint8_t*, uint64_t, VoodkaDemoEntryFn);
extern "C" int asm_lifecycle_start(void* hwnd, int32_t pauseMs, int32_t closeMs);
extern "C" void asm_shutdown_set_window(HWND, HINSTANCE);
#endif

namespace {
constexpr const wchar_t* kWinClass = L"VOODKA";
// 1280x800 = 320x200 logic upscaled exactly 4x; the presenter point-samples
// (nearest-neighbour, no filtering), so each source texel is a clean 4x4 block.
constexpr int kWinW = 1280;
constexpr int kWinH = 800;
constexpr int kFullscreenTargetW = 1920;
constexpr int kFullscreenTargetH = 1080;
#if defined(VOODKA_REFERENCE_BUILD)
HWND g_hwnd = nullptr;
HINSTANCE g_hInst = nullptr;
volatile LONG g_shutdownStarted = 0;
#endif

// Opt-in lifecycle automation used by the runtime gates.  It injects the
// same window messages a user would generate, so pause/resume and close are
// exercised through the real Win32 path instead of a private test shortcut.
#if defined(VOODKA_REFERENCE_BUILD)
struct AutomationState {
    HWND hwnd = nullptr;
    HANDLE stop = nullptr;
    HANDLE thread = nullptr;
    DWORD pauseAtMs = INFINITE;
    DWORD closeAtMs = INFINITE;
};
AutomationState g_automation;

void postSpace(HWND hwnd) {
    constexpr LPARAM kSpaceDown = static_cast<LPARAM>(0x00390000);
    constexpr LPARAM kSpaceUp = static_cast<LPARAM>(0xC0390000);
    PostMessageW(hwnd, WM_KEYDOWN, VK_SPACE, kSpaceDown);
    PostMessageW(hwnd, WM_KEYUP, VK_SPACE, kSpaceUp);
}

DWORD WINAPI automationThreadProc(void* opaque) {
    auto* state = static_cast<AutomationState*>(opaque);
    const ULONGLONG start = GetTickCount64();
    bool paused = false;
    bool resumed = false;
    for (;;) {
        if (WaitForSingleObject(state->stop, 5) == WAIT_OBJECT_0)
            return 0;
        const ULONGLONG elapsed = GetTickCount64() - start;
        if (!paused && state->pauseAtMs != INFINITE &&
            elapsed >= state->pauseAtMs) {
            postSpace(state->hwnd);
            paused = true;
        }
        if (paused && !resumed &&
            elapsed >= static_cast<ULONGLONG>(state->pauseAtMs) + 1000) {
            postSpace(state->hwnd);
            resumed = true;
        }
        if (state->closeAtMs != INFINITE && elapsed >= state->closeAtMs) {
            PostMessageW(state->hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
    }
}

bool startAutomation(HWND hwnd, long pauseAtMs, long closeAtMs) {
    if (pauseAtMs < 0 && closeAtMs < 0) return true;
    g_automation = {};
    g_automation.hwnd = hwnd;
    g_automation.pauseAtMs = pauseAtMs >= 0 ? static_cast<DWORD>(pauseAtMs)
                                            : INFINITE;
    g_automation.closeAtMs = closeAtMs >= 0 ? static_cast<DWORD>(closeAtMs)
                                            : INFINITE;
    g_automation.stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_automation.stop) return false;
    g_automation.thread = CreateThread(nullptr, 0, automationThreadProc,
                                       &g_automation, 0, nullptr);
    if (!g_automation.thread) {
        CloseHandle(g_automation.stop);
        g_automation.stop = nullptr;
        return false;
    }
    vk::logPrint("[app] lifecycle automation: pause=%s close=%s\n",
                 pauseAtMs >= 0 ? "enabled" : "off",
                 closeAtMs >= 0 ? "enabled" : "off");
    return true;
}

void stopAutomation() {
    if (!g_automation.stop) return;
    SetEvent(g_automation.stop);
    if (g_automation.thread) {
        WaitForSingleObject(g_automation.thread, INFINITE);
        CloseHandle(g_automation.thread);
    }
    CloseHandle(g_automation.stop);
    g_automation = {};
}
#else
bool startAutomation(HWND hwnd, long pauseAtMs, long closeAtMs) {
    if (!asm_lifecycle_start(hwnd, static_cast<int32_t>(pauseAtMs),
                             static_cast<int32_t>(closeAtMs)))
        return false;
    vk::logPrint("[app] lifecycle automation: pause=%s close=%s\n",
                 pauseAtMs >= 0 ? "enabled" : "off",
                 closeAtMs >= 0 ? "enabled" : "off");
    return true;
}

#endif
}

// ---- music module path resolution ------------------------------------------
// Order: --music <path> override, then next to the exe (music\amnezja2.mod,
// amnezja2.mod), then the dev-tree copy under VOODKA_REPO_ROOT. Missing file
// is tolerated by the reference C++ path; the default assembly path reports
// initialization failure so a release build cannot silently lose the soundtrack.
#if defined(VOODKA_REFERENCE_BUILD)
static std::string resolveMusicPath(const char* overridePath) {
    if (overridePath && overridePath[0]) return overridePath;
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::wstring dir(exePath);
    auto slash = dir.find_last_of(L"\\/");
    if (slash != std::wstring::npos) dir = dir.substr(0, slash + 1);
    auto exists = [](const std::wstring& p) {
        DWORD a = GetFileAttributesW(p.c_str());
        return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
    };
    std::vector<std::wstring> cands = {
        dir + L"music\\amnezja2.mod",
        dir + L"amnezja2.mod",
    };
    // dev-tree fallback (configure-time repo root; ASCII-safe widening)
    std::wstring dev;
    for (const char* p = VOODKA_REPO_ROOT; *p; ++p) {
        dev.push_back(static_cast<wchar_t>(static_cast<unsigned char>(*p)));
    }
    cands.push_back(dev + L"/music/amnezja2.mod");
    for (auto& c : cands) {
        if (exists(c)) {
            // the module filename is ASCII, so narrowing is lossless here
            std::string result;
            result.reserve(c.size());
            for (wchar_t ch : c) result.push_back(static_cast<char>(ch));
            return result;
        }
    }
    return std::string();
}
#endif

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_KEYDOWN: {
        // translate virtual key to PC scancode (keyboard layout independent)
        UINT sc = (UINT)((l >> 16) & 0xFF);
        if (l & 0x01000000) sc |= 0x80;             // extended
        vk::keyDown((uint8_t)(sc & 0x7F));
        if (sc == 0x39 && !(l & 0x40000000))  // Space scancode, ignore auto-repeat
            vk::pauseToggle();
        vk::keyUp((uint8_t)(sc & 0x7F));
        // re-press semantics: report held while down via timer in EOS; for
        // the port we mirror held state each WM_KEYDOWN.
        return 0;
    }
    case WM_KEYUP: {
        UINT sc = (UINT)((l >> 16) & 0xFF);
        vk::keyUp((uint8_t)(sc & 0x7F));
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps);
        return 0;
    }
    case WM_ACTIVATE:
        // Stay topmost for the whole lifetime: the window must always float
        // over other apps during development/testing/debugging.
        if (w != WA_INACTIVE)
            SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        break;
    case WM_CLOSE:
        // Explicitly close on the titlebar X (DefWindowProc's default path
        // also destroys, but spelling it out keeps the intent clear): the
        // window goes away immediately and WM_DESTROY -> PostQuitMessage
        // posts the WM_QUIT that the demo loop turns into a full shutdown.
        vk::requestQuit();
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        // PostQuitMessage(0) posts WM_QUIT to the thread's queue. updateInput()
        // (per frame) picks it up and flags the pending quit; waitVbl /
        // presentFrame then run the teardown and terminate the process.
        vk::requestQuit();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

extern "C" int vk_voodka_host_main(HINSTANCE hInst, LPSTR lpCmd, int) {
#if defined(VOODKA_REFERENCE_BUILD)
    g_hInst = hInst;
#else
    (void)lpCmd;
#endif
    vk::logInit();
    vk::logPrint("[app] VOODKA x64 port starting\n");

#if defined(VOODKA_REFERENCE_BUILD)
    const char* commandLine = lpCmd;
#endif

    // Per-monitor DPI awareness: window geometry is expressed in physical
    // pixels, so centering stays consistent across DPI-scaled desktops.
#if defined(VOODKA_REFERENCE_BUILD)
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
#endif

    // optional: --record <dir>  (deterministic frame+palette capture)
    //       and  --diag <dir>   (GPU readback diagnostics)
    const char* recDir = nullptr;
    const char* profileDir = nullptr;
    const char* diagDir = nullptr;
    const char* musicOverride = nullptr;
    const char* timelinePath = nullptr;
    const char* replayTimelinePath = nullptr;
    uint32_t recordModPosFirst = 0;
    uint32_t recordModPosLast = 0xffffu;
    bool recordModPosWindow = false;
    bool recordStopAfterLast = false;
    bool replayTimelineFast = false;
    // The shipped target contains only the assembly presenter.  The separate
    // reference executable keeps the C++ presenter as its default oracle.
#if defined(VOODKA_REFERENCE_BUILD)
    bool asmPresenter = false;
#else
    bool asmPresenter = true;
#endif
    // The dedicated x64 assembly player is now the production default. Keep
    // an explicit libxmp escape hatch for oracle comparisons and diagnostics.
    bool asmAudio = true;
    bool referenceAudio = false;
    long autoPauseMs = -1;
    long autoCloseMs = -1;
#if defined(VOODKA_REFERENCE_BUILD)
    bool fullscreen = false;
    auto argDirOf = [](const std::string& cmd, const char* flag) -> const char* {
        std::string f = "--" + std::string(flag);
        auto p = cmd.find(f);
        while (p != std::string::npos) {
            const bool tokenStart = p == 0 || cmd[p - 1] == ' ' || cmd[p - 1] == '\t';
            const size_t end = p + f.size();
            const bool tokenEnd = end == cmd.size() || cmd[end] == ' ' ||
                                  cmd[end] == '\t' || cmd[end] == '=' ||
                                  cmd[end] == '"';
            if (tokenStart && tokenEnd) break;
            p = cmd.find(f, p + 1);
        }
        if (p == std::string::npos) return nullptr;
        std::string rest = cmd.substr(p + f.size());
        size_t st = rest.find_first_not_of(" \t\"");
        if (st == std::string::npos) return nullptr;
        size_t sp = rest.find_first_of(" \t", st + 1);
        std::string dir = rest.substr(st, sp == std::string::npos ? std::string::npos : sp - st);
        while (!dir.empty() && dir.back() == '"') dir.pop_back();
        return dir.empty() ? nullptr : _strdup(dir.c_str());
    };
#endif
    {
#if !defined(VOODKA_REFERENCE_BUILD)
        const uint32_t assemblyArgFlags = asm_voodka_arg_libxmp();
        recDir = asm_voodka_arg_record();
        diagDir = asm_voodka_arg_diag();
        musicOverride = asm_voodka_arg_music();
        timelinePath = asm_voodka_arg_timeline();
        referenceAudio = (assemblyArgFlags & 0x00000001u) != 0;
        asmAudio = !referenceAudio;
        autoPauseMs = asm_voodka_arg_auto_pause();
        autoCloseMs = asm_voodka_arg_auto_close();
#else
        std::string cmd = commandLine ? commandLine : "";
        recDir = argDirOf(cmd, "record");
        profileDir = argDirOf(cmd, "profile");
        diagDir = argDirOf(cmd, "diag");
        musicOverride = argDirOf(cmd, "music");
        timelinePath = argDirOf(cmd, "timeline");
        replayTimelinePath = argDirOf(cmd, "timeline-replay");
        replayTimelineFast = cmd.find("--timeline-replay-fast") != std::string::npos;
        fullscreen = cmd.find("--fullscreen-1920x1080") != std::string::npos;
        const bool explicitAsmPresenter =
            cmd.find("--asm-present") != std::string::npos;
#if defined(VOODKA_REFERENCE_BUILD)
        asmPresenter = explicitAsmPresenter;
#else
        (void)explicitAsmPresenter; // reference-only presenter comparison selector.
#endif
        const bool explicitAsmAudio =
            cmd.find("--asm-audio") != std::string::npos;
        referenceAudio = !explicitAsmAudio &&
            cmd.find("--libxmp-audio") != std::string::npos;
        asmAudio = !referenceAudio;
        auto parseMs = [&](const char* flag) -> long {
            auto p = cmd.find(flag);
            if (p == std::string::npos) return -1;
            std::string rest = cmd.substr(p + std::strlen(flag));
            size_t st = rest.find_first_not_of(" \t\"=");
            if (st == std::string::npos) return -1;
            char* end = nullptr;
            unsigned long value = strtoul(rest.c_str() + st, &end, 0);
            if (end == rest.c_str() + st || value > 0x7fffffffUL)
                return -1;
            return static_cast<long>(value);
        };
        autoPauseMs = parseMs("--auto-pause-ms");
        autoCloseMs = parseMs("--auto-close-ms");

        // The tiled path is the reference executable default. Its explicit
        // exact route and projected scene-input compatibility route remain
        // available for parity comparisons; production stays assembly-exact.
        auto optionValue = [&](const char* flag) -> std::string {
            auto p = cmd.find(flag);
            while (p != std::string::npos) {
                const bool tokenStart = p == 0 || cmd[p - 1] == ' ' || cmd[p - 1] == '\t';
                const size_t end = p + std::strlen(flag);
                const bool tokenEnd = end == cmd.size() || cmd[end] == ' ' ||
                                      cmd[end] == '\t' || cmd[end] == '=' ||
                                      cmd[end] == '"';
                if (tokenStart && tokenEnd) break;
                p = cmd.find(flag, p + 1);
            }
            if (p == std::string::npos) return {};
            const std::string rest = cmd.substr(p + std::strlen(flag));
            const size_t start = rest.find_first_not_of(" \t\"=");
            if (start == std::string::npos) return {};
            const size_t end = rest.find_first_of(" \t\"", start);
            return rest.substr(start, end == std::string::npos
                                        ? std::string::npos : end - start);
        };
        auto parseRendererNumber = [&](const char* flag, uint32_t fallback,
                                       uint32_t maximum, uint32_t& value) {
            const std::string token = optionValue(flag);
            if (token.empty()) {
                value = fallback;
                return true;
            }
            char* end = nullptr;
            const unsigned long parsed = std::strtoul(token.c_str(), &end, 0);
            if (end == token.c_str() || *end != '\0' || parsed > maximum)
                return false;
            value = static_cast<uint32_t>(parsed);
            return true;
        };
        const std::string recordFromToken = optionValue("--record-from-modpos");
        const std::string recordThroughToken = optionValue("--record-through-modpos");
        if (!recordFromToken.empty() || !recordThroughToken.empty()) {
            recordModPosWindow =
                parseRendererNumber("--record-from-modpos", 0, 0xffffu,
                                    recordModPosFirst) &&
                parseRendererNumber("--record-through-modpos", 0xffffu, 0xffffu,
                                    recordModPosLast) &&
                recordModPosFirst <= recordModPosLast;
            if (!recordModPosWindow)
                vk::logPrint("[rec] invalid ModPos window; recording all frames\n");
            recordStopAfterLast = recordModPosWindow &&
                cmd.find("--record-exit-through-modpos") != std::string::npos;
        }
        if (replayTimelinePath) {
            vk::logPrint("[timeline] replay input '%s'\n", replayTimelinePath);
            if (replayTimelineFast)
                vk::logPrint("[timeline] unpaced replay enabled\n");
        }
        const std::string renderer = optionValue("--renderer");
        const std::string enhancedOutput = optionValue("--enhanced-output");
        const std::string enhancedInput = optionValue("--enhanced-input");
        const std::string enhancedTransform =
            optionValue("--enhanced-transform");
        const std::string enhancedAa = optionValue("--aa");
        const std::string postAa = optionValue("--post-aa");
        if (renderer == "exact") {
            vk::logPrint("[app] renderer=exact\n");
            if (!enhancedOutput.empty() && enhancedOutput != "indexed")
                vk::logPrint("[app] --enhanced-output requires --renderer enhanced; using indexed output\n");
            if (!postAa.empty() && postAa != "none")
                vk::logPrint("[app] --post-aa requires --renderer enhanced; ignoring post filter\n");
        } else if (renderer.empty() || renderer == "enhanced") {
            VoodkaEnhancedRendererOptions options{
                VK_ENHANCED_RENDERER_TILED, 2, 1,
                VK_ENHANCED_FILTER_BILINEAR, 0,
                VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};
            VoodkaEnhancedAAConfigV1 aaConfig{
                sizeof(VoodkaEnhancedAAConfigV1),
                VK_ENHANCED_AA_CONFIG_VERSION_1,
                VK_ENHANCED_AA_NONE,
                VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
                    VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
                0, 0};
            VoodkaEnhancedPostFilterConfigV1 postFilterConfig{
                sizeof(VoodkaEnhancedPostFilterConfigV1),
                VK_ENHANCED_POST_FILTER_CONFIG_VERSION_1,
                VK_ENHANCED_POST_FILTER_NONE, 0};
            uint32_t outputMode = VK_ENHANCED_OUTPUT_INDEXED;
            bool valid = true;
            uint32_t sceneInputMode =
                VK_ENHANCED_SCENE_INPUT_MODE_CAMERA;
            uint32_t sceneTransformMode =
                VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING;
            if (enhancedInput == "camera")
                sceneInputMode = VK_ENHANCED_SCENE_INPUT_MODE_CAMERA;
            else if (!enhancedInput.empty() && enhancedInput != "projected")
                valid = false;
            if (enhancedTransform == "legacy")
                sceneTransformMode =
                    VK_ENHANCED_SCENE_TRANSFORM_MODE_LEGACY;
            else if (!enhancedTransform.empty() &&
                     enhancedTransform != "floating")
                valid = false;
            const std::string depth = optionValue("--enhanced-depth");
            const std::string filter = optionValue("--enhanced-filter");
            const std::string colorSpace = optionValue("--enhanced-color-space");
            uint32_t geometryTileSize = 0;
            valid = valid &&
                parseRendererNumber("--enhanced-scale", 2,
                                    VK_ENHANCED_MAX_SCALE, options.scale) &&
                parseRendererNumber("--enhanced-workers", 0,
                                    VK_ENHANCED_MAX_WORKERS, options.workers) &&
                parseRendererNumber("--geometry-tile-size", 0, 32,
                                    geometryTileSize);
            if (geometryTileSize != 0 && geometryTileSize != 8 &&
                geometryTileSize != 16 && geometryTileSize != 32)
                valid = false;
            const bool coarseTileReject =
                cmd.find("--geometry-coarse-tile-reject") !=
                std::string::npos;
            const bool disableCoarseTileReject =
                cmd.find("--geometry-no-coarse-tile-reject") !=
                std::string::npos;
            const bool coarseTilePolicySpecified =
                coarseTileReject || disableCoarseTileReject;
            if (coarseTileReject && disableCoarseTileReject) valid = false;
            const bool geometryTileProfile =
                cmd.find("--geometry-tile-profile") != std::string::npos;
            if (valid &&
                (!vk_enhanced_set_tile_size_for_benchmark(geometryTileSize) ||
                 !vk_enhanced_set_tile_work_profile_for_benchmark(
                     geometryTileProfile ? 1 : 0)))
                valid = false;
            if (valid && coarseTilePolicySpecified &&
                !vk_enhanced_set_coarse_tile_rejection_for_benchmark(
                    coarseTileReject ? 1 : 0))
                valid = false;
            const bool adaptiveBudgetSpecified =
                !optionValue("--aa-budget").empty();
            if (!parseRendererNumber("--aa-budget", 262144u, 16777216u,
                                     aaConfig.refinement_budget))
                valid = false;
            const bool enhancedScaleSpecified =
                cmd.find("--enhanced-scale") != std::string::npos;
            if (enhancedAa == "none") {
                if (enhancedScaleSpecified && options.scale != 1)
                    valid = false;
                options.scale = 1;
            } else if (enhancedAa == "coverage4") {
                if (enhancedScaleSpecified && options.scale != 1)
                    valid = false;
                options.scale = 1;
                aaConfig.mode = VK_ENHANCED_AA_COVERAGE4;
            } else if (enhancedAa == "adaptive") {
                if (enhancedScaleSpecified && options.scale != 1)
                    valid = false;
                options.scale = 1;
                aaConfig.mode = VK_ENHANCED_AA_ADAPTIVE;
            } else if (enhancedAa == "ssaa2") {
                if (enhancedScaleSpecified && options.scale != 2)
                    valid = false;
                options.scale = 2;
            } else if (enhancedAa == "ssaa4") {
                if (enhancedScaleSpecified && options.scale != 4)
                    valid = false;
                options.scale = 4;
            } else if (!enhancedAa.empty()) {
                valid = false;
            }
            if (enhancedAa != "adaptive" && adaptiveBudgetSpecified)
                valid = false;
            if (enhancedAa != "adaptive")
                aaConfig.refinement_budget = 0;
            if (!depth.empty()) {
                if (depth == "on") options.zbuffer = 1;
                else if (depth == "off") options.zbuffer = 0;
                else valid = false;
            }
            if (!filter.empty()) {
                if (filter == "nearest") options.filter = VK_ENHANCED_FILTER_NEAREST;
                else if (filter == "bilinear") options.filter = VK_ENHANCED_FILTER_BILINEAR;
                else valid = false;
            }
            if (!colorSpace.empty()) {
                if (colorSpace == "compatibility")
                    options.color_space = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
                else if (colorSpace == "display")
                    options.color_space = VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB;
                else if (colorSpace == "linear")
                    options.color_space = VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT;
                else
                    valid = false;
            }
            if (!enhancedOutput.empty()) {
                if (enhancedOutput == "indexed")
                    outputMode = VK_ENHANCED_OUTPUT_INDEXED;
                else if (enhancedOutput == "ordered-dither")
                    outputMode = VK_ENHANCED_OUTPUT_ORDERED_DITHER;
                else if (enhancedOutput == "rgba")
                    outputMode = VK_ENHANCED_OUTPUT_RGBA8;
                else
                    valid = false;
            }
            if (postAa.empty() || postAa == "none") {
                postFilterConfig.mode = VK_ENHANCED_POST_FILTER_NONE;
            } else if (postAa == "fxaa") {
                if (!enhancedOutput.empty() && enhancedOutput != "rgba")
                    valid = false;
                postFilterConfig.mode = VK_ENHANCED_POST_FILTER_FXAA;
                outputMode = VK_ENHANCED_OUTPUT_RGBA8;
            } else {
                valid = false;
            }
            if (outputMode != VK_ENHANCED_OUTPUT_INDEXED && asmPresenter) {
                vk::logPrint("[app] enhanced color output requires the C++ presenter\n");
                valid = false;
            }
            if (valid && vk_enhanced_configure_aa_v1(&aaConfig) &&
                vk_enhanced_configure(&options) &&
                vk_enhanced_set_scene_input_mode_v1(sceneInputMode) &&
                vk_enhanced_set_scene_transform_mode_v1(
                    sceneTransformMode) &&
                vk_enhanced_set_output_mode(outputMode) &&
                vk_enhanced_configure_post_filter_v1(&postFilterConfig)) {
                const char* colorSpaceName =
                    options.color_space == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY
                        ? "compatibility"
                        : options.color_space == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT
                            ? "linear" : "display";
                const char* outputName =
                    outputMode == VK_ENHANCED_OUTPUT_ORDERED_DITHER
                        ? "ordered-dither"
                        : outputMode == VK_ENHANCED_OUTPUT_RGBA8
                            ? "rgba" : "indexed";
                const char* aaName = !enhancedAa.empty()
                    ? enhancedAa.c_str()
                    : options.scale == 1 ? "none"
                    : options.scale == 2 ? "ssaa2"
                    : options.scale == 3 ? "ssaa3" : "ssaa4";
                vk::logPrint("[app] renderer=enhanced%s input=%s transform=%s aa=%s post-aa=%s scale=%u depth=%s filter=%s color-space=%s output=%s workers=%u aa-budget=%u\n",
                             renderer.empty() ? " (default)" : "",
                             sceneInputMode == VK_ENHANCED_SCENE_INPUT_MODE_CAMERA
                                 ? "camera" : "projected",
                             sceneTransformMode ==
                                     VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING
                                 ? "floating" : "legacy",
                             aaName,
                             postFilterConfig.mode == VK_ENHANCED_POST_FILTER_FXAA
                                 ? "fxaa" : "none",
                             options.scale,
                             options.zbuffer ? "on" : "off",
                             options.filter == VK_ENHANCED_FILTER_BILINEAR
                                 ? "bilinear" : "nearest",
                             colorSpaceName, outputName,
                             options.workers,
                             aaConfig.mode == VK_ENHANCED_AA_ADAPTIVE
                                 ? aaConfig.refinement_budget : 0);
                if (geometryTileSize != 0 || coarseTilePolicySpecified ||
                    geometryTileProfile)
                    vk::logPrint("[app] geometry benchmark tile-size=%u coarse-reject=%s tile-profile=%u\n",
                                 geometryTileSize,
                                 !coarseTilePolicySpecified ? "scene-default"
                                   : (coarseTileReject ? "on" : "off"),
                                 geometryTileProfile ? 1u : 0u);
                vk::logPrint("[app] enhanced mesh geometry: P1/P2/P3/P4/P5/P8; indexed effects: P6/P7\n");
            } else {
                vk::logPrint("[app] invalid or unavailable enhanced renderer options; using exact renderer\n");
            }
        } else {
            vk::logPrint("[app] unknown --renderer value '%s'; using exact renderer\n",
                         renderer.c_str());
        }
#endif
        if (recDir) vk::logPrint("[app] recording to '%s'\n", recDir);
        else vk::logPrint("[app] no --record\n");
        if (profileDir) vk::logPrint("[app] stage profiling to '%s'\n", profileDir);
        if (diagDir) vk::logPrint("[app] readback diag to '%s'\n", diagDir);
        if (timelinePath) vk::logPrint("[app] A/V timeline to '%s'\n", timelinePath);
#if defined(VOODKA_REFERENCE_BUILD)
        if (fullscreen)
            vk::logPrint("[app] borderless fullscreen profile requested (%dx%d)\n",
                         kFullscreenTargetW, kFullscreenTargetH);
#endif
        if (asmPresenter)
            vk::logPrint("[app] native x64 assembly presenter selected%s\n",
#if defined(VOODKA_REFERENCE_BUILD)
                         explicitAsmPresenter ? " (--asm-present)" : ""
#else
                         " (production default)"
#endif
            );
        else
            vk::logPrint("[app] C++ reference presenter selected\n");
        if (referenceAudio)
            vk::logPrint("[app] --libxmp-audio reference path selected\n");
        else
            vk::logPrint("[app] dedicated assembly audio selected (default)\n");
        if (autoPauseMs >= 0)
            vk::logPrint("[app] auto-pause after %ld ms (resume after 1 s)\n",
                         autoPauseMs);
        if (autoCloseMs >= 0)
            vk::logPrint("[app] auto-close after %ld ms\n", autoCloseMs);
    }

    // ---- register/create window -------------------------------------------
#if defined(VOODKA_REFERENCE_BUILD)
    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = kWinClass;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    if (!RegisterClassW(&wc)) {
        vk::logPrint("[app] RegisterClassW failed\n");
        vk::shutdownAll();
        return 1;
    }
    DWORD windowStyle = WS_OVERLAPPEDWINDOW;
    RECT rc{0, 0, kWinW, kWinH};
    int winW = kWinW;
    int winH = kWinH;

    POINT origin{0, 0};
    HMONITOR mon = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    const bool haveMonitor = mon && GetMonitorInfoW(mon, &mi) != FALSE;

    if (fullscreen) {
        // Borderless mode covers the complete primary monitor, including the
        // taskbar area. The output size is taken from the monitor so the D3D11
        // surface and the black bars cover the actual display.
        windowStyle = WS_POPUP;
        if (haveMonitor) {
            rc = mi.rcMonitor;
        } else {
            rc.left = 0;
            rc.top = 0;
            rc.right = GetSystemMetrics(SM_CXSCREEN);
            rc.bottom = GetSystemMetrics(SM_CYSCREEN);
        }
        winW = rc.right - rc.left;
        winH = rc.bottom - rc.top;
        vk::logPrint("[app] borderless fullscreen output %dx%d at %d,%d\n",
                     winW, winH, rc.left, rc.top);
    } else {
        AdjustWindowRectEx(&rc, windowStyle, FALSE, WS_EX_TOPMOST);
        winW = rc.right - rc.left;
        winH = rc.bottom - rc.top;

        // Center the window on the primary display's work area. The taskbar
        // remains visible in the normal windowed mode.
        RECT wa{};
        if (haveMonitor) {
            wa = mi.rcWork;
        } else {
            wa.left = 0;
            wa.top = 0;
            wa.right = GetSystemMetrics(SM_CXSCREEN);
            wa.bottom = GetSystemMetrics(SM_CYSCREEN);
        }
        int x = wa.left + (wa.right - wa.left - winW) / 2;
        int y = wa.top + (wa.bottom - wa.top - winH) / 2;
        if (x < wa.left) x = wa.left;
        if (y < wa.top) y = wa.top;
        vk::logPrint("[app] primary work area %dx%d at %d,%d; window %dx%d at %d,%d\n",
                     wa.right - wa.left, wa.bottom - wa.top, wa.left, wa.top,
                     winW, winH, x, y);
        rc.left = x;
        rc.top = y;
        rc.right = x + winW;
        rc.bottom = y + winH;
    }

    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST, kWinClass,
#if defined(VOODKA_DEBUG_TITLE)
                                vk::kDebugWindowTitle,
#else
                                vk::kProductionWindowTitle,
#endif
                                windowStyle,
                                rc.left, rc.top, winW, winH,
                                nullptr, nullptr, hInst, nullptr);
    if (!hwnd) {
        vk::logPrint("[app] CreateWindowW failed\n");
        vk::shutdownAll();
        return 1;
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetForegroundWindow(hwnd);
    SetActiveWindow(hwnd);
    SetFocus(hwnd);
#else
    // Production window class, geometry, creation, show, focus, and topmost
    // handoff are owned by the native x64 adapter. The C++ host receives only
    // the resulting HWND and continues with the existing subsystem order.
    HWND hwnd = asm_create_voodka_window(hInst);
    if (!hwnd) {
        vk::logPrint("[app] assembly window bootstrap failed\n");
        vk::shutdownAll();
        return 1;
    }
#endif
#if defined(VOODKA_REFERENCE_BUILD)
    g_hwnd = hwnd;
#else
    asm_shutdown_set_window(hwnd, hInst);
#endif
#if defined(VOODKA_REFERENCE_BUILD)
    vk::progressInit(hwnd);

    // Start before any archive/module/scene loading. The assembly core can
    // spend time in those paths without dispatching the window queue, so ESC
    // must not depend on a particular effect reaching its next frame.
    if (!vk::inputInit(hwnd)) {
        vk::logPrint("[app] input watcher init failed\n");
        vk::shutdownAll();
        return 1;
    }

    // ---- init subsystems ---------------------------------------------------
    if (!vk::platformInit(voodka::demo::memory::kArenaReservedPrefixBytes)) {
        vk::logPrint("[app] arena init failed\n");
        vk::shutdownAll();
        return 1;
    }
    if (vk::quitRequested()) vk::shutdownAndExit();
    vk::timerInit();
#if defined(VOODKA_REFERENCE_BUILD)
    if (replayTimelinePath &&
        !vk::timelineReplayInit(replayTimelinePath, replayTimelineFast)) {
        vk::logPrint("[app] timeline replay initialization failed\n");
        vk::shutdownAll();
        return 1;
    }
#endif
    vk::timelineInit(timelinePath);
    vk::recInit(recDir);
#if defined(VOODKA_REFERENCE_BUILD)
    vk::profileInit(profileDir);
    vk::recSetModPosWindow(recordModPosWindow ? 1u : 0u,
                           recordModPosFirst, recordModPosLast,
                           recordStopAfterLast ? 1u : 0u);
#endif
#if defined(VOODKA_REFERENCE_BUILD)
    const std::string musicPath = resolveMusicPath(musicOverride);
    const char* musicPathValue = musicPath.c_str();
#else
    const char* musicPathValue =
        asm_voodka_resolve_music_path(musicOverride, VOODKA_REPO_ROOT);
#endif
    vk::logPrint("[app] music module: '%s'\n",
                 musicPathValue && musicPathValue[0] ? musicPathValue : "(none)");
    vk::audioSetAssemblyMode(asmAudio);
    const int audioOk = vk::audioInit(musicPathValue ? musicPathValue : "", 44100);
    if ((asmAudio || referenceAudio) && !audioOk) {
        vk::logPrint(referenceAudio
                         ? "[app] reference audio initialization failed\n"
                         : "[app] assembly audio initialization failed\n");
        vk::shutdownAll();
        return 1;
    }
    if (vk::quitRequested()) vk::shutdownAndExit();
    vk::setAssemblyPresenter(asmPresenter);
    if (!vk::initPresent(hwnd, kWinW, kWinH)) {
        vk::logPrint("[app] D3D11 init failed\n");
        vk::shutdownAll();
        return 1;
    }
    vk::diagReadbackInit(diagDir);
    if (vk::quitRequested()) vk::shutdownAndExit();
    if (!startAutomation(hwnd, autoPauseMs, autoCloseMs)) {
        vk::logPrint("[app] lifecycle automation initialization failed\n");
        vk::shutdownAll();
        return 1;
    }
#else
    const char* musicPathValue =
        asm_voodka_resolve_music_path(musicOverride, VOODKA_REPO_ROOT);
    const vk::AppStartupConfig startup = {
        hwnd,
        recDir,
        diagDir,
        timelinePath,
        musicPathValue,
        asmAudio ? 1 : 0,
        referenceAudio ? 1 : 0,
        asmPresenter ? 1 : 0,
        static_cast<int32_t>(autoPauseMs),
        static_cast<int32_t>(autoCloseMs),
        voodka::demo::memory::kArenaReservedPrefixBytes,
    };
    if (!asm_voodka_initialize_subsystems(&startup))
        return 1; // the assembly coordinator already logged and shut down
#endif

    // ---- entry-point seeking -----------------------------------------------
    // The demo may begin from a scene in the middle of the timeline; the music
    // must start at the matching song position. Units:
    //   --modpos N  absolute ModPos ((order<<8)|row; the demo's timeline)
    //   --ms N      milliseconds from the start of the module
    //   --order N   order-list index (pattern start, row 0)
    //   --scene NAME canonical scene slug (for example torus-ustep-village)
    //   --part N    historical numeric scene selector (maps to a ModPos)
    // At most one seek selector is honored; the first present wins.
    {
#if !defined(VOODKA_REFERENCE_BUILD)
        (void)asm_voodka_apply_entry_seek();
#else
#if defined(VOODKA_REFERENCE_BUILD)
        std::string cmd = commandLine ? commandLine : "";
        auto numAfter = [&](const char* flag) -> long {
            auto p = cmd.find(flag);
            if (p == std::string::npos) return -1;
            std::string rest = cmd.substr(p + std::strlen(flag));
            size_t st = rest.find_first_not_of(" \t\"=");
            if (st == std::string::npos) return -1;
            return (long)strtoul(rest.c_str() + st, nullptr, 0);
        };
        auto tokenAfter = [&](const char* flag) -> std::string {
            auto p = cmd.find(flag);
            if (p == std::string::npos) return std::string();
            std::string rest = cmd.substr(p + std::strlen(flag));
            size_t st = rest.find_first_not_of(" \t\"=");
            if (st == std::string::npos) return std::string();
            size_t end = rest.find_first_of(" \t\"", st);
            return rest.substr(st, end == std::string::npos ? std::string::npos : end - st);
        };
        long v;
        if ((v = numAfter("--modpos")) >= 0) {
            uint32_t reached = vk::audioSeekRows((uint32_t)v);
            vk::logPrint("[app] seek --modpos %ld -> reached ModPos %u\n", v, reached);
        } else if ((v = numAfter("--ms")) >= 0) {
            uint32_t reached = vk::audioSeekMs((int)v);
            vk::logPrint("[app] seek --ms %ld -> reached ModPos %u\n", v, reached);
        } else if ((v = numAfter("--order")) >= 0) {
            uint32_t reached = vk::audioSeekOrder((int)v);
            vk::logPrint("[app] seek --order %ld -> reached ModPos %u\n", v, reached);
        } else if (cmd.find("--scene") != std::string::npos) {
            std::string token = tokenAfter("--scene");
            int scenePart = vk::scenePartFromToken(token.c_str());
            if (scenePart >= 1 &&
                scenePart <= static_cast<int>(vk::kSceneCatalogCount)) {
                vk::SceneId id = static_cast<vk::SceneId>(scenePart);
                uint32_t start = vk::sceneStartModPos(id);
                uint32_t reached = vk::audioSeekRows(start);
                vk::logPrint("[app] seek --scene %s (%s) -> ModPos 0x%x reached %u\n",
                             token.c_str(), vk::sceneName(id), start, reached);
                vk_set_entry_scene(scenePart);
            } else {
                vk::logPrint("[app] invalid --scene selector '%s'\n", token.c_str());
            }
        } else if ((v = numAfter("--part")) >= 1 &&
                   v <= static_cast<long>(vk::kSceneCatalogCount)) {
            vk::SceneId id = static_cast<vk::SceneId>(v);
            uint32_t start = vk::sceneStartModPos(id);
            uint32_t reached = vk::audioSeekRows(start);
            vk::logPrint("[app] seek --part %ld (%s) -> ModPos 0x%x reached %u\n", v,
                         vk::sceneName(id), start, reached);
            vk_set_entry_scene((int)v);
        } else {
            vk::logPrint("[app] no entry seek (module starts at beginning)\n");
        }
#endif
#endif
    }

    // ---- self-test or run the demo core (assembly) --------------------------
    uint8_t* ab = vk::arena();
    const uint64_t arenaBytes = vk::arenaSize();
    int rcode = 0;
#if !defined(VOODKA_REFERENCE_BUILD)
    rcode = asm_voodka_run_mode(ab, arenaBytes, &DemoStart32);
#else
#if defined(VOODKA_REFERENCE_BUILD)
    std::string cmdline = commandLine ? commandLine : "";
    bool selftest = cmdline.find("--selftest") != std::string::npos;
#endif
    if (selftest) {
        // present the built-in pattern a few times so the readback can be
        // compared 1:1; bypasses the demo entirely
        vk::logPrint("[app] SELF-TEST: rendering known pattern\n");
        vk::selfTestPattern();
        for (int i = 0; i < 60 && vk::diagReadbackEnabled(); i++) {
            vk::presentFrame();
            Sleep(16);
        }
        rcode = 0;
    } else if (cmdline.find("--audiocheck") != std::string::npos) {
        // run the audio subsystem self-check; no demo rendering.
        int secs = 20;
        std::string flag = "--audiocheck";
        auto p = cmdline.find(flag);
        std::string rest = cmdline.substr(p + flag.size());
        size_t st = rest.find_first_not_of(" \t\"=");
        if (st != std::string::npos) {
            std::string tok = rest.substr(st);
            size_t sp = tok.find_first_of(" \t");
            tok = tok.substr(0, sp == std::string::npos ? std::string::npos : sp);
            long v = strtol(tok.c_str(), nullptr, 0);
            if (v > 0) secs = (int)v;
        }
        vk::logPrint("[app] AUDIO CHECK: running %d s\n", secs);
        rcode = vk::audioSelfCheck(secs);
    } else {
        vk::logPrint("[app] arena=%p starting demo core\n", (void*)ab);
        SetUnhandledExceptionFilter(&vk_crash_report);
        const VoodkaDemoEntryFn demoEntry = &DemoStart32;
        rcode = demoEntry(ab, arenaBytes);
    }
#endif

    vk::shutdownAll();
    return rcode;
}

// Keep the CRT-owned external entry until the C++ host is gone. The shipped
// target transfers immediately into the NASM handoff; the reference target
// calls the host directly so its C++ lifecycle remains the differential oracle.
#if defined(VOODKA_REFERENCE_BUILD)
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR lpCmd, int nCmdShow) {
    return vk_voodka_host_main(hInst, lpCmd, nCmdShow);
}
#else
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nCmdShow) {
    return asm_voodka_winmain(hInst, hPrev, lpCmd, nCmdShow);
}
#endif

namespace vk {

// Full deterministic wind-down; the single teardown sequence shared by the
// normal end-of-demo path and the ESC/window-close exit path. The shipped
// target routes the coordinator through win32_shutdown.asm; the reference
// target retains this C++ implementation as the differential oracle.
void shutdownAll() {
#if !defined(VOODKA_REFERENCE_BUILD)
    asm_shutdown_all();
    return;
#else
    if (InterlockedExchange(&g_shutdownStarted, 1) != 0)
        return;

    vk::logPrint("[app] shutting down all subsystems\n");
    ::stopAutomation();
    vk::inputShutdown();
    vk::audioShutdown();
    vk::recClose();
    vk::diagReadbackShutdown();
    vk::timelineClose();
    vk::shutdownPresent();
    vk::resetSelectors();
    vk::platformShutdown();

    if (g_hwnd) {
        HWND h = g_hwnd;
        g_hwnd = nullptr;
#if defined(VOODKA_REFERENCE_BUILD)
        if (IsWindow(h)) DestroyWindow(h);
#else
        asm_destroy_voodka_window(h, g_hInst);
#endif
    }
    if (g_hInst) {
#if defined(VOODKA_REFERENCE_BUILD)
        UnregisterClassW(kWinClass, g_hInst);
#endif
        g_hInst = nullptr;
    }
    vk::logFlush();
    vk::logShutdown();
#endif
}

// Window closed mid-demo: called from the per-frame choke points (waitVbl /
// presentFrame) while the demo core is still on the stack. Runs the same
// teardown as the end-of-demo path, then terminates the process so no demo
// loop, audio thread or other background activity outlives the closed window.
void shutdownAndExit() {
#if !defined(VOODKA_REFERENCE_BUILD)
    asm_shutdown_and_exit();
#else
    vk::logPrint("[app] quit requested (ESC/window close) - shutting down\n");
    vk::shutdownAll();
    ExitProcess(0);
#endif
}

}  // namespace vk
