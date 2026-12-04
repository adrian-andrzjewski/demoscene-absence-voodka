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
#include "demo_automation.h"
#include "scene_catalog.h"
#include "window_title.h"
#include "engine_window.h"
#include "startup_config_win32.h"
#include "../demo/voodka/content/embedded_audio_module.h"
#include "demo_crash_report.h"
#include "demo_logging_reference.h"
#if defined(VOODKA_REFERENCE_BUILD)
#include "enhanced_renderer.h"
#endif
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>

#if defined(VOODKA_REFERENCE_BUILD)
#include <cmath>
#include <limits>
#include <string>
#include <vector>
#endif

// bridge symbols (extern "C"): select which scene the assembly core runs
extern "C" int vk_voodka_host_main(HINSTANCE, LPSTR, int);
extern "C" int asm_voodka_winmain(HINSTANCE, HINSTANCE, LPSTR, int);
extern "C" const char* asm_voodka_resolve_music_path(const char*, const char*);
extern "C" const char* asm_voodka_arg_record(void);
extern "C" const char* asm_voodka_arg_diag(void);
extern "C" const char* asm_voodka_arg_music(void);
extern "C" const char* asm_voodka_arg_timeline(void);
extern "C" int32_t asm_voodka_arg_auto_pause(void);
extern "C" int32_t asm_voodka_arg_auto_close(void);
#if !defined(VOODKA_REFERENCE_BUILD)
extern "C" int asm_voodka_apply_entry_seek(void);
extern "C" int asm_voodka_run_mode(uint8_t*, uint64_t, VoodkaDemoEntryFn);
extern "C" void asm_shutdown_set_window(EngineWindowHandle);
#endif

namespace {
// 1280x800 = 320x200 logic upscaled exactly 4x; the presenter point-samples
// (nearest-neighbour, no filtering), so each source texel is a clean 4x4 block.
constexpr int kWinW = 1280;
constexpr int kWinH = 800;
constexpr int kFullscreenTargetW = 1920;
constexpr int kFullscreenTargetH = 1080;
#if defined(VOODKA_REFERENCE_BUILD)
constexpr uint64_t kAdaptiveQualityTargetFrameTimeNs =
    1'000'000'000ull / 60ull;
constexpr uint32_t kAdaptiveQualityWindowFrames = 16;
constexpr uint32_t kAdaptiveQualityOverloadWindows = 1;
constexpr uint32_t kAdaptiveQualityRecoveryWindows = 8;
constexpr uint32_t kAdaptiveQualityOverloadThresholdPpm = 1'100'000;
constexpr uint32_t kAdaptiveQualityRecoveryThresholdPpm = 800'000;
constexpr uint32_t kAdaptiveQualityRatioScalePpm = 1'000'000;
constexpr float kCameraSourceGtaoRadiusMeters = 0.25f;
constexpr float kGtaoBiasRadiusFraction = 0.5f;
constexpr float kCameraSourceGtaoIntensity = 1.0f;
constexpr float kCameraSourceGtaoBiasMeters = 0.02f;
constexpr float kCameraSourceGtaoDepthSigmaMeters = 0.1f;
constexpr float kCameraSourceGtaoNormalPower = 2.0f;
HWND g_hwnd = nullptr;
volatile LONG g_shutdownStarted = 0;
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

void reference_window_event(uint32_t event_type, uint32_t value,
                            uint32_t flags, void*) {
    switch (event_type) {
    case ENGINE_WINDOW_EVENT_KEY_DOWN_V1:
        vk::keyDown(static_cast<uint8_t>(value));
        if (value == 0x39 &&
            (flags & ENGINE_WINDOW_KEY_REPEAT_V1) == 0) {
            vk::pauseToggle();
        }
        vk::keyUp(static_cast<uint8_t>(value));
        break;
    case ENGINE_WINDOW_EVENT_KEY_UP_V1:
        vk::keyUp(static_cast<uint8_t>(value));
        break;
    case ENGINE_WINDOW_EVENT_CLOSE_REQUESTED_V1:
    case ENGINE_WINDOW_EVENT_DESTROYED_V1:
        vk::requestQuit();
        break;
    default:
        break;
    }
}

extern "C" int vk_voodka_host_main(HINSTANCE hInst, LPSTR lpCmd, int) {
#if !defined(VOODKA_REFERENCE_BUILD)
    (void)lpCmd;
#endif
    vk::demo::logInit();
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
#if defined(VOODKA_REFERENCE_BUILD)
    const char* modPosReadTracePath = nullptr;
    const char* replayModPosReadTracePath = nullptr;
#endif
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
    long autoPauseMs = -1;
    long autoCloseMs = -1;
#if defined(VOODKA_REFERENCE_BUILD)
    bool fullscreen = false;
    EngineWin32PlatformSettingsV1 startupPlatformSettings{};
    startupPlatformSettings.struct_size = sizeof(startupPlatformSettings);
    const bool hasStartupPlatformSettings =
        vk_engine_win32_platform_settings_get_v1(&startupPlatformSettings) &&
        (startupPlatformSettings.flags &
         ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1) != 0;
    int32_t requestedWindowWidth = kWinW;
    int32_t requestedWindowHeight = kWinH;
    if (hasStartupPlatformSettings) {
        requestedWindowWidth = static_cast<int32_t>(
            startupPlatformSettings.display_width);
        requestedWindowHeight = static_cast<int32_t>(
            startupPlatformSettings.display_height);
    }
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
        recDir = asm_voodka_arg_record();
        diagDir = asm_voodka_arg_diag();
        musicOverride = asm_voodka_arg_music();
        timelinePath = asm_voodka_arg_timeline();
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
        modPosReadTracePath = argDirOf(cmd, "timeline-modpos-reads");
        replayModPosReadTracePath =
            argDirOf(cmd, "timeline-replay-modpos-reads");
        replayTimelineFast = cmd.find("--timeline-replay-fast") != std::string::npos;
        const bool commandLineFullscreen =
            cmd.find("--fullscreen-1920x1080") != std::string::npos;
        fullscreen = commandLineFullscreen ||
            (hasStartupPlatformSettings &&
             startupPlatformSettings.display_mode ==
                 ENGINE_WIN32_DISPLAY_FULLSCREEN_V1);
        const bool explicitAsmPresenter =
            cmd.find("--asm-present") != std::string::npos;
#if defined(VOODKA_REFERENCE_BUILD)
        asmPresenter = explicitAsmPresenter;
#else
        (void)explicitAsmPresenter; // reference-only presenter comparison selector.
#endif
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
        auto parseRendererFloat = [&](const char* flag, float fallback,
                                      float minimum, float maximum,
                                      float& value) {
            const std::string token = optionValue(flag);
            if (token.empty()) {
                value = fallback;
                return true;
            }
            char* end = nullptr;
            const float parsed = std::strtof(token.c_str(), &end);
            if (end == token.c_str() || *end != '\0' ||
                !std::isfinite(parsed) || parsed < minimum ||
                parsed > maximum)
                return false;
            value = parsed;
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
        const std::string diagnosticPaletteTransitionToken =
            optionValue("--diag-nonuniform-palette-modpos");
        if (!diagnosticPaletteTransitionToken.empty()) {
            uint32_t diagnosticPaletteTransitionModPos = 0;
            if (!parseRendererNumber(
                    "--diag-nonuniform-palette-modpos", 0, 0xffffu,
                    diagnosticPaletteTransitionModPos)) {
                vk::logPrint("[app] invalid --diag-nonuniform-palette-modpos value\n");
                return 2;
            }
            vk::diagSetNonuniformPaletteTransition(
                diagnosticPaletteTransitionModPos);
        }
        const std::string diagnosticReadbackModPosToken =
            optionValue("--diag-readback-modpos");
        if (!diagnosticReadbackModPosToken.empty()) {
            uint32_t diagnosticReadbackModPos = 0;
            if (!parseRendererNumber(
                    "--diag-readback-modpos", 0, 0xffffu,
                    diagnosticReadbackModPos)) {
                vk::logPrint("[app] invalid --diag-readback-modpos value\n");
                return 2;
            }
            vk::diagSetPresentedReadbackModPos(diagnosticReadbackModPos);
        }
        const std::string diagnosticReadbackPresentIndexToken =
            optionValue("--diag-readback-present-index");
        if (!diagnosticReadbackPresentIndexToken.empty()) {
            uint32_t diagnosticReadbackPresentIndex = 0;
            if (!parseRendererNumber(
                    "--diag-readback-present-index", 0,
                    std::numeric_limits<uint32_t>::max(),
                    diagnosticReadbackPresentIndex)) {
                vk::logPrint("[app] invalid --diag-readback-present-index value\n");
                return 2;
            }
            vk::diagSetPresentedReadbackPresentIndex(
                diagnosticReadbackPresentIndex);
        }
        const std::string diagnosticReadbackPaletteHashToken =
            optionValue("--diag-readback-palette-hash");
        if (!diagnosticReadbackPaletteHashToken.empty()) {
            char* end = nullptr;
            const unsigned long long parsed = std::strtoull(
                diagnosticReadbackPaletteHashToken.c_str(), &end, 0);
            if (end == diagnosticReadbackPaletteHashToken.c_str() ||
                !end || *end != '\0') {
                vk::logPrint("[app] invalid --diag-readback-palette-hash value\n");
                return 2;
            }
            vk::diagSetPresentedReadbackPaletteHash(
                static_cast<uint64_t>(parsed));
        }
        const std::string diagnosticWhitePaletteReadbackToken =
            optionValue("--diag-readback-white-palette-modpos");
        if (!diagnosticWhitePaletteReadbackToken.empty()) {
            uint32_t diagnosticWhitePaletteReadbackModPos = 0;
            if (!parseRendererNumber(
                    "--diag-readback-white-palette-modpos", 0, 0xffffu,
                    diagnosticWhitePaletteReadbackModPos)) {
                vk::logPrint("[app] invalid --diag-readback-white-palette-modpos value\n");
                return 2;
            }
            vk::diagSetPresentedWhitePaletteReadback(
                diagnosticWhitePaletteReadbackModPos);
        }
        if (replayTimelinePath) {
            vk::logPrint("[timeline] replay input '%s'\n", replayTimelinePath);
            if (replayTimelineFast)
                vk::logPrint("[timeline] unpaced replay enabled\n");
        }
        const std::string rendererOption = optionValue("--renderer");
        const std::string renderer = rendererOption.empty()
            ? (vk_voodka_startup_renderer_v1() ==
                       VOODKA_STARTUP_RENDERER_ENHANCED_V1
                   ? "enhanced" : "exact")
            : rendererOption;
        const std::string enhancedOutput = optionValue("--enhanced-output");
        const std::string lightingProfileOption =
            optionValue("--lighting-profile");
        const std::string lightingGtaoOption =
            optionValue("--lighting-gtao");
        const std::string lightingGtaoRadiusOption =
            optionValue("--lighting-gtao-radius-meters");
        const std::string lightingPairModeOption =
            optionValue("--lighting-pair-mode");
        const std::string enhancedQualityOption =
            optionValue("--enhanced-quality");
        const std::string enhancedTileBatchOption =
            optionValue("--enhanced-tile-batch");
        const bool adaptiveQuality = enhancedQualityOption != "fixed";
        const bool explicitAdaptiveQuality =
            enhancedQualityOption == "adaptive";
        const bool enhancedQualityValid =
            enhancedQualityOption.empty() ||
            enhancedQualityOption == "adaptive" ||
            enhancedQualityOption == "fixed";
        const std::string enhancedInput = optionValue("--enhanced-input");
        const std::string enhancedTransform =
            optionValue("--enhanced-transform");
        const std::string enhancedAa = optionValue("--aa");
        const std::string postAa = optionValue("--post-aa");
        const std::string waterReflection = optionValue("--water-reflection");
        const std::string waterCaustics = optionValue("--water-caustics");
        const std::string waterUnderwater = optionValue("--water-underwater");
        const std::string waterFft = optionValue("--water-fft");
        VoodkaWaterRuntimeConfigV1 waterConfig{
            VK_WATER_RUNTIME_CONFIG_V1_SIZE,
            VK_WATER_RUNTIME_CONFIG_VERSION_1,
            VK_WATER_RUNTIME_REFLECTION | VK_WATER_RUNTIME_CAUSTICS, 0, 0};
        if (renderer == "exact") {
            vk::logPrint("[app] renderer=exact\n");
            if (!lightingProfileOption.empty())
                vk::logPrint("[lighting] --lighting-profile requires --renderer enhanced; exact output remains selected\n");
            if (!lightingGtaoOption.empty())
                vk::logPrint("[lighting] --lighting-gtao requires --renderer enhanced; exact output remains selected\n");
            if (!lightingGtaoRadiusOption.empty())
                vk::logPrint("[lighting] --lighting-gtao-radius-meters requires --renderer enhanced; exact output remains selected\n");
            if (!lightingPairModeOption.empty())
                vk::logPrint("[lighting] --lighting-pair-mode requires --renderer enhanced; exact output remains selected\n");
            if (!enhancedQualityOption.empty())
                vk::logPrint("[quality] --enhanced-quality requires --renderer enhanced; exact output remains selected\n");
            if (!enhancedOutput.empty() && enhancedOutput != "indexed")
                vk::logPrint("[app] --enhanced-output requires --renderer enhanced; using indexed output\n");
            if (!enhancedTileBatchOption.empty())
                vk::logPrint("[app] --enhanced-tile-batch requires --renderer enhanced; ignoring scheduler benchmark option\n");
            if (!postAa.empty() && postAa != "none")
                vk::logPrint("[app] --post-aa requires --renderer enhanced; ignoring post filter\n");
            if (!waterReflection.empty() || !waterCaustics.empty() ||
                !waterUnderwater.empty() || !waterFft.empty())
                vk::logPrint("[app] --water-* requires --renderer enhanced; ignored\n");
        } else if (renderer.empty() || renderer == "enhanced") {
            uint32_t requestedTileBatch = 0;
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
            const bool lightingGtaoValid =
                lightingGtaoOption.empty() || lightingGtaoOption == "off" ||
                lightingGtaoOption == "low" ||
                lightingGtaoOption == "high";
            const bool lightingGtaoEnabled =
                lightingGtaoOption == "low" ||
                lightingGtaoOption == "high";
            float lightingGtaoRadiusMeters =
                kCameraSourceGtaoRadiusMeters;
            bool valid = enhancedQualityValid && lightingGtaoValid;
            if (!lightingGtaoRadiusOption.empty() &&
                (!lightingGtaoEnabled ||
                 !parseRendererFloat(
                     "--lighting-gtao-radius-meters",
                     kCameraSourceGtaoRadiusMeters,
                     VK_ENHANCED_LIGHTING_GTAO_MIN_RADIUS_M,
                     VK_ENHANCED_LIGHTING_GTAO_MAX_RADIUS_M,
                     lightingGtaoRadiusMeters)))
                valid = false;
            if (!enhancedTileBatchOption.empty()) {
                uint32_t tileBatch = 0;
                const bool validTileBatch = parseRendererNumber(
                    "--enhanced-tile-batch", 1, 8, tileBatch) &&
                    (tileBatch == 1 || tileBatch == 2 || tileBatch == 4 ||
                     tileBatch == 8);
                valid = valid && validTileBatch;
                if (validTileBatch) requestedTileBatch = tileBatch;
            }
            uint32_t sceneLightingProfile =
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW;
            if (!lightingPairModeOption.empty() &&
                lightingPairModeOption != "paired" &&
                lightingPairModeOption != "scalar")
                valid = false;
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
            if (valid && !lightingPairModeOption.empty()) {
                const bool scalarLightingPairs =
                    lightingPairModeOption == "scalar";
                vk_enhanced_set_scalar_lighting_pairs_for_benchmark(
                    scalarLightingPairs ? 1 : 0);
                vk::logPrint("[lighting] pair_mode=%s\n",
                             scalarLightingPairs ? "scalar" : "paired");
            }
#else
            if (!lightingPairModeOption.empty()) valid = false;
#endif
            if (!lightingProfileOption.empty()) {
                if (lightingProfileOption == "disabled")
                    sceneLightingProfile =
                        VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED;
                else if (lightingProfileOption == "p2-daylight-preview")
                    sceneLightingProfile =
                        VK_ENHANCED_SCENE_LIGHTING_PROFILE_P2_DAYLIGHT_PREVIEW;
                else if (lightingProfileOption ==
                         "p5-camera-light-preview")
                    sceneLightingProfile =
                        VK_ENHANCED_SCENE_LIGHTING_PROFILE_P5_CAMERA_PREVIEW;
                else if (lightingProfileOption == "camera-source-preview")
                    sceneLightingProfile =
                        VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW;
                else if (lightingProfileOption ==
                         "camera-source-legacy-p1-preview")
                    sceneLightingProfile =
                        VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW;
                else if (lightingProfileOption ==
                         "camera-source-legacy-look-preview")
                    sceneLightingProfile =
                        VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW;
                else
                    valid = false;
            }
            uint32_t sceneInputMode =
                VK_ENHANCED_SCENE_INPUT_MODE_CAMERA;
            uint32_t sceneTransformMode =
                VK_ENHANCED_SCENE_TRANSFORM_MODE_SCENE_AWARE;
            if (enhancedInput == "camera")
                sceneInputMode = VK_ENHANCED_SCENE_INPUT_MODE_CAMERA;
            else if (enhancedInput == "projected")
                sceneInputMode = VK_ENHANCED_SCENE_INPUT_MODE_PROJECTED;
            else if (!enhancedInput.empty())
                valid = false;
            if (enhancedTransform == "floating")
                sceneTransformMode =
                    VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING;
            else if (enhancedTransform == "legacy")
                sceneTransformMode =
                    VK_ENHANCED_SCENE_TRANSFORM_MODE_LEGACY;
            else if (enhancedTransform == "scene-aware")
                sceneTransformMode =
                    VK_ENHANCED_SCENE_TRANSFORM_MODE_SCENE_AWARE;
            else if (!enhancedTransform.empty() &&
                     enhancedTransform != "floating")
                valid = false;
            if (enhancedTransform.empty() ||
                enhancedTransform == "scene-aware")
                vk::logPrint("[enhanced] scene-aware transform: P1/P8 legacy, P3/P4 floating, P2/P5 independent; override with --enhanced-transform=floating|legacy\n");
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
            if (lightingGtaoEnabled &&
                (options.scale != 1 || !options.zbuffer ||
                 aaConfig.mode != VK_ENHANCED_AA_NONE ||
                 enhancedQualityOption != "fixed"))
                valid = false;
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
            if (sceneLightingProfile ==
                    VK_ENHANCED_SCENE_LIGHTING_PROFILE_P2_DAYLIGHT_PREVIEW ||
                sceneLightingProfile ==
                    VK_ENHANCED_SCENE_LIGHTING_PROFILE_P5_CAMERA_PREVIEW ||
                sceneLightingProfile ==
                    VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW ||
                sceneLightingProfile ==
                    VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW ||
                sceneLightingProfile ==
                    VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW) {
                if ((!colorSpace.empty() && colorSpace != "linear") ||
                    (!enhancedOutput.empty() && enhancedOutput != "rgba") ||
                    ((sceneLightingProfile ==
                          VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW ||
                      sceneLightingProfile ==
                          VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW ||
                      sceneLightingProfile ==
                          VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW) &&
                     enhancedInput == "projected"))
                    valid = false;
                options.color_space = VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT;
                outputMode = VK_ENHANCED_OUTPUT_RGBA8;
            }
            if (lightingGtaoEnabled &&
                sceneLightingProfile ==
                    VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED)
                valid = false;
            if (outputMode != VK_ENHANCED_OUTPUT_INDEXED && asmPresenter) {
                vk::logPrint("[app] enhanced color output requires the C++ presenter\n");
                valid = false;
            }
            auto waterToggle = [&](const std::string& value, uint16_t flag) {
                if (value.empty()) return true;
                if (value == "on") waterConfig.flags |= flag;
                else if (value == "off") waterConfig.flags &= ~flag;
                else valid = false;
                return true;
            };
            valid = valid && waterToggle(waterReflection,
                                         VK_WATER_RUNTIME_REFLECTION) &&
                    waterToggle(waterCaustics, VK_WATER_RUNTIME_CAUSTICS) &&
                    waterToggle(waterUnderwater, VK_WATER_RUNTIME_UNDERWATER);
            if (!waterFft.empty()) {
                if (waterFft == "off") waterConfig.fft_resolution = 0;
                else if (waterFft == "64") waterConfig.fft_resolution = 64;
                else if (waterFft == "128") waterConfig.fft_resolution = 128;
                else valid = false;
            }
            VoodkaEnhancedLightingGtaoSettingsV1 gtaoSettings{
                sizeof(VoodkaEnhancedLightingGtaoSettingsV1),
                VK_ENHANCED_LIGHTING_GTAO_SETTINGS_VERSION_1,
                lightingGtaoEnabled ? 1u : 0u,
                lightingGtaoOption == "high"
                    ? VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_32
                    : lightingGtaoEnabled
                        ? VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_16 : 0u,
                lightingGtaoEnabled ? lightingGtaoRadiusMeters : 0.0f,
                lightingGtaoEnabled ? kCameraSourceGtaoIntensity : 0.0f,
                lightingGtaoEnabled
                    ? (kCameraSourceGtaoBiasMeters <
                               lightingGtaoRadiusMeters *
                                   kGtaoBiasRadiusFraction
                           ? kCameraSourceGtaoBiasMeters
                           : lightingGtaoRadiusMeters *
                                 kGtaoBiasRadiusFraction)
                    : 0.0f,
                lightingGtaoEnabled ? kCameraSourceGtaoDepthSigmaMeters : 0.0f,
                lightingGtaoEnabled ? kCameraSourceGtaoNormalPower : 0.0f,
                {0, 0, 0}};
            const uint32_t adaptiveQualityRasterScale =
                aaConfig.mode == VK_ENHANCED_AA_COVERAGE4 ||
                        aaConfig.mode == VK_ENHANCED_AA_ADAPTIVE
                    ? 2u : options.scale;
            bool p3HistoryPrewarmRequired = true;
            const uint32_t p3EndModPos =
                vk::sceneEndModPos(vk::SceneId::TunelWygibasy);
            uint32_t selectedModPos = 0;
            if (!optionValue("--modpos").empty()) {
                if (parseRendererNumber("--modpos", 0, 0xffffu,
                                        selectedModPos))
                    p3HistoryPrewarmRequired =
                        selectedModPos <= p3EndModPos;
            } else if (optionValue("--ms").empty() &&
                       optionValue("--order").empty()) {
                const std::string sceneToken = optionValue("--scene");
                if (!sceneToken.empty()) {
                    const int selectedScene =
                        vk::scenePartFromToken(sceneToken.c_str());
                    if (selectedScene >= 1 &&
                        selectedScene <=
                            static_cast<int>(vk::kSceneCatalogCount))
                        p3HistoryPrewarmRequired =
                            vk::sceneStartModPos(static_cast<vk::SceneId>(
                                selectedScene)) <= p3EndModPos;
                } else if (!optionValue("--part").empty()) {
                    uint32_t selectedPart = 0;
                    if (parseRendererNumber(
                            "--part", 0,
                            static_cast<uint32_t>(vk::kSceneCatalogCount),
                            selectedPart) && selectedPart != 0)
                        p3HistoryPrewarmRequired =
                            vk::sceneStartModPos(static_cast<vk::SceneId>(
                                selectedPart)) <= p3EndModPos;
                }
            }
            const bool adaptiveQualityHasActions =
                adaptiveQualityRasterScale > 1 ||
                explicitAdaptiveQuality;
            bool configured = valid &&
                vk_enhanced_configure_aa_v1(&aaConfig) &&
                vk_enhanced_configure(&options) &&
                vk_enhanced_set_scene_input_mode_v1(sceneInputMode) &&
                vk_enhanced_set_scene_transform_mode_v1(
                    sceneTransformMode) &&
                vk_enhanced_set_output_mode(outputMode) &&
                vk_enhanced_configure_post_filter_v1(&postFilterConfig) &&
                vk_enhanced_configure_water_v1(&waterConfig) &&
                vk_enhanced_configure_lighting_gtao_v1(&gtaoSettings) &&
                (sceneLightingProfile ==
                         VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED ||
                 vk_enhanced_set_scene_lighting_profile_v1(
                     sceneLightingProfile));
            if (configured && adaptiveQuality &&
                adaptiveQualityHasActions) {
                VoodkaEnhancedQualityControllerSettingsV1
                    adaptiveQualitySettings{
                        sizeof(VoodkaEnhancedQualityControllerSettingsV1),
                        VK_ENHANCED_QUALITY_CONTROLLER_SETTINGS_VERSION_1,
                        kAdaptiveQualityTargetFrameTimeNs,
                        kAdaptiveQualityWindowFrames,
                        kAdaptiveQualityOverloadWindows,
                        kAdaptiveQualityRecoveryWindows,
                        kAdaptiveQualityOverloadThresholdPpm,
                        std::min(kAdaptiveQualityRecoveryThresholdPpm,
                            kAdaptiveQualityRatioScalePpm /
                                (adaptiveQualityRasterScale *
                                 adaptiveQualityRasterScale)),
                        (explicitAdaptiveQuality
                             ? VK_ENHANCED_QUALITY_ACTION_LOWER_LIGHTING_RATE
                             : 0u) |
                            (adaptiveQualityRasterScale > 1
                                 ? VK_ENHANCED_QUALITY_ACTION_LOWER_RASTER_SCALE
                                 : 0u),
                        {0, 0}};
                configured =
                    vk_enhanced_configure_quality_controller_v1(
                        &adaptiveQualitySettings) != 0;
            }
            if (configured && requestedTileBatch != 0) {
                configured = vk_enhanced_set_tile_batch_for_benchmark(
                    requestedTileBatch) != 0;
                if (configured) {
                    vk::logPrint(
                        "[renderer-benchmark] tile-claim-batch=%u\n",
                        requestedTileBatch);
                }
            }
            if (configured && p3HistoryPrewarmRequired &&
                (sceneLightingProfile ==
                     VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW ||
                 sceneLightingProfile ==
                     VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW ||
                 sceneLightingProfile ==
                     VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW)) {
                if (vk_enhanced_prepare_scene_v1(VK_RENDER_SCENE_P3)) {
                    vk::logPrint(
                        "[lighting] P3 screen-roll history prewarmed before timeline playback\n");
                } else {
                    vk::logPrint(
                        "[lighting] P3 screen-roll history prewarm unavailable; optional history remains disabled\n");
                }
            }
            if (configured) {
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
                const char* qualityName = !adaptiveQuality
                    ? "fixed"
                    : adaptiveQualityHasActions
                        ? "adaptive" : "adaptive-no-lower-tier";
                vk::logPrint("[app] renderer=enhanced%s input=%s transform=%s aa=%s post-aa=%s scale=%u quality=%s depth=%s filter=%s color-space=%s output=%s workers=%u aa-budget=%u water-reflection=%s water-caustics=%s water-underwater=%s water-fft=%u\n",
                             rendererOption.empty() ? " (startup selection)" : "",
                             sceneInputMode == VK_ENHANCED_SCENE_INPUT_MODE_CAMERA
                                 ? "camera" : "projected",
                             sceneTransformMode ==
                                     VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING
                                 ? "floating"
                                 : sceneTransformMode ==
                                       VK_ENHANCED_SCENE_TRANSFORM_MODE_LEGACY
                                     ? "legacy" : "scene-aware",
                             aaName,
                             postFilterConfig.mode == VK_ENHANCED_POST_FILTER_FXAA
                                 ? "fxaa" : "none",
                             options.scale,
                             qualityName,
                             options.zbuffer ? "on" : "off",
                             options.filter == VK_ENHANCED_FILTER_BILINEAR
                                 ? "bilinear" : "nearest",
                             colorSpaceName, outputName,
                             options.workers,
                             aaConfig.mode == VK_ENHANCED_AA_ADAPTIVE
                                 ? aaConfig.refinement_budget : 0,
                             (waterConfig.flags & VK_WATER_RUNTIME_REFLECTION)
                                 ? "on" : "off",
                             (waterConfig.flags & VK_WATER_RUNTIME_CAUSTICS)
                                 ? "on" : "off",
                             (waterConfig.flags & VK_WATER_RUNTIME_UNDERWATER)
                                 ? "on" : "off",
                             waterConfig.fft_resolution);
                if (sceneLightingProfile ==
                    VK_ENHANCED_SCENE_LIGHTING_PROFILE_P2_DAYLIGHT_PREVIEW)
                    vk::logPrint("[lighting] profile=p2-daylight-preview scene=P2 light=camera-point output=rgba color-space=linear shadows=off-camera-coincident\n");
                else if (sceneLightingProfile ==
                         VK_ENHANCED_SCENE_LIGHTING_PROFILE_P5_CAMERA_PREVIEW)
                    vk::logPrint("[lighting] profile=p5-camera-light-preview scene=P5 light=camera-point output=rgba color-space=linear shadows=off-camera-coincident\n");
                else if (sceneLightingProfile ==
                         VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW)
                    vk::logPrint("[lighting] profile=camera-source-preview scenes=P1,P2,P3,P4,P5,P8 light=camera-point normal=flat-geometric(P1/P4/P8),smooth-vertex(P3) output=rgba color-space=linear shadows=off-camera-coincident units=scene-profiled\n");
                else if (sceneLightingProfile ==
                         VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW)
                    vk::logPrint("[lighting] profile=camera-source-legacy-p1-preview P1=legacy-palette P2/P3/P4/P5/P8=camera-source\n");
                else if (sceneLightingProfile ==
                         VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW)
                    vk::logPrint("[lighting] profile=camera-source-legacy-look-preview P1/P5=legacy-palette P2/P3/P4/P8=camera-source\n");
                if (lightingGtaoEnabled)
                    vk::logPrint("[lighting] gtao=%s samples=%u radius_m=%.3f intensity=%.3f opaque-mode=visibility-buffer\n",
                                 lightingGtaoOption.c_str(),
                                 gtaoSettings.sample_count,
                                 gtaoSettings.radius_m,
                                 gtaoSettings.intensity);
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
        vk::logPrint("[app] project-owned MOD tracker selected\n");
        if (autoPauseMs >= 0)
            vk::logPrint("[app] auto-pause after %ld ms (resume after 1 s)\n",
                         autoPauseMs);
        if (autoCloseMs >= 0)
            vk::logPrint("[app] auto-close after %ld ms\n", autoCloseMs);
    }

    // ---- create the Engine-owned Win32 window ------------------------------
    EngineWindowCreateInfoV1 windowConfig{};
    windowConfig.struct_size = sizeof(windowConfig);
    windowConfig.layout = fullscreen
                              ? ENGINE_WINDOW_LAYOUT_PRIMARY_MONITOR_V1
                              : ENGINE_WINDOW_LAYOUT_CENTERED_WORK_AREA_V1;
    windowConfig.instance = hInst;
#if defined(VOODKA_DEBUG_TITLE)
    windowConfig.title = vk::kDebugWindowTitle;
#else
    windowConfig.title = vk::kProductionWindowTitle;
#endif
    windowConfig.client_width =
#if defined(VOODKA_REFERENCE_BUILD)
        requestedWindowWidth;
#else
        kWinW;
#endif
    windowConfig.client_height =
#if defined(VOODKA_REFERENCE_BUILD)
        requestedWindowHeight;
#else
        kWinH;
#endif
    windowConfig.class_style = 0;
    windowConfig.window_style = fullscreen ? WS_POPUP : WS_OVERLAPPEDWINDOW;
    windowConfig.extended_style = WS_EX_TOPMOST;
    windowConfig.flags = ENGINE_WINDOW_CREATE_SHOW_V1 |
                         ENGINE_WINDOW_CREATE_FOCUS_V1 |
                         ENGINE_WINDOW_CREATE_POST_QUIT_ON_DESTROY_V1;
    windowConfig.event_callback = reference_window_event;
    windowConfig.event_context = nullptr;

    EngineWindowHandle windowHandle = nullptr;
    EngineWindowGeometryV1 geometry{};
    uint32_t createError = ENGINE_WINDOW_CREATE_ERROR_NONE_V1;
    if (!vk_engine_win32_window_create_configured_v1(
            &windowConfig, &windowHandle, &geometry, &createError)) {
        if (createError == ENGINE_WINDOW_CREATE_ERROR_REGISTER_CLASS_V1)
            vk::logPrint("[app] RegisterClassW failed\n");
        else if (createError == ENGINE_WINDOW_CREATE_ERROR_ADJUST_RECT_V1)
            vk::logPrint("[app] AdjustWindowRectEx failed\n");
        else
            vk::logPrint("[app] CreateWindowW failed\n");
        vk::shutdownAll();
        return 1;
    }
    if (fullscreen) {
        vk::logPrint("[app] borderless fullscreen output %dx%d at %d,%d\n",
                     geometry.width, geometry.height, geometry.x, geometry.y);
    } else {
        vk::logPrint("[app] primary work area %dx%d at %d,%d; window %dx%d at %d,%d\n",
                     geometry.work_area_width, geometry.work_area_height,
                     geometry.work_area_x, geometry.work_area_y,
                     geometry.width, geometry.height, geometry.x, geometry.y);
    }
    HWND hwnd = static_cast<HWND>(windowHandle);
#if defined(VOODKA_REFERENCE_BUILD)
    g_hwnd = hwnd;
#else
    asm_shutdown_set_window(windowHandle);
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
    if (!vk::timerInit()) {
        vk::logPrint("[app] timer initialization failed\n");
        vk::shutdownAll();
        return 1;
    }
#if defined(VOODKA_REFERENCE_BUILD)
    if (replayModPosReadTracePath && !replayTimelinePath) {
        vk::logPrint("[app] ModPos read replay requires --timeline-replay\n");
        vk::shutdownAll();
        return 1;
    }
    if (modPosReadTracePath && replayModPosReadTracePath) {
        vk::logPrint("[app] ModPos read capture and replay are mutually exclusive\n");
        vk::shutdownAll();
        return 1;
    }
    if (replayTimelinePath &&
        !vk::timelineReplayInit(replayTimelinePath, replayTimelineFast)) {
        vk::logPrint("[app] timeline replay initialization failed\n");
        vk::shutdownAll();
        return 1;
    }
    if (replayModPosReadTracePath &&
        !vk::timelineModPosReadTraceInit(nullptr,
                                         replayModPosReadTracePath)) {
        vk::logPrint("[app] ModPos read replay initialization failed\n");
        vk::shutdownAll();
        return 1;
    }
#endif
    vk::timelineInit(timelinePath);
#if defined(VOODKA_REFERENCE_BUILD)
    if (modPosReadTracePath &&
        !vk::timelineModPosReadTraceInit(modPosReadTracePath, nullptr)) {
        vk::logPrint("[app] ModPos read trace initialization failed\n");
        vk::shutdownAll();
        return 1;
    }
#endif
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
#if defined(VOODKA_REFERENCE_BUILD)
    const VoodkaVpk1Status moduleStatus =
        vk_demo_prepare_embedded_audio_module_v1();
    if (moduleStatus != VOODKA_VPK1_OK) {
        vk::logPrint("[app] embedded soundtrack preparation failed status=%u\n",
                     static_cast<unsigned>(moduleStatus));
        vk::shutdownAll();
        return 1;
    }
#endif
    const int audioOk = vk::audioInit(musicPathValue ? musicPathValue : "", 44100);
    if (!audioOk) {
        vk::logPrint("[app] project-owned audio initialization failed\n");
        vk::shutdownAll();
        return 1;
    }
    if (vk::quitRequested()) vk::shutdownAndExit();
    vk::setAssemblyPresenter(asmPresenter);
    RECT clientRect{};
    if (!GetClientRect(hwnd, &clientRect) ||
        clientRect.right <= clientRect.left ||
        clientRect.bottom <= clientRect.top) {
        vk::logPrint("[app] window client area is invalid\n");
        vk::shutdownAll();
        return 1;
    }
    const int32_t outputWidth = clientRect.right - clientRect.left;
    const int32_t outputHeight = clientRect.bottom - clientRect.top;
    if (!vk::initPresent(hwnd, outputWidth, outputHeight)) {
        vk::logPrint("[app] D3D11 init failed\n");
        vk::shutdownAll();
        return 1;
    }
    vk::diagReadbackInit(diagDir);
    if (vk::quitRequested()) vk::shutdownAndExit();
    if (!demo_automation_start(hwnd,
                               static_cast<int32_t>(autoPauseMs),
                               static_cast<int32_t>(autoCloseMs))) {
        vk::logPrint("[app] lifecycle automation initialization failed\n");
        vk::shutdownAll();
        return 1;
    }
    vk::logPrint("[app] lifecycle automation: pause=%s close=%s\n",
                 autoPauseMs >= 0 ? "enabled" : "off",
                 autoCloseMs >= 0 ? "enabled" : "off");
#else
    const char* musicPathValue =
        asm_voodka_resolve_music_path(musicOverride, VOODKA_REPO_ROOT);
    const vk::AppStartupConfig startup = {
        hwnd,
        recDir,
        diagDir,
        timelinePath,
        musicPathValue,
        0,
        0,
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
        vk_demo_install_crash_filter_v1();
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
    const int32_t startupResult = vk_voodka_startup_configure_v1(
        hInst, VOODKA_STARTUP_TARGET_REFERENCE_EXE_V1);
    if (startupResult == VOODKA_STARTUP_RESULT_CANCEL_V1 ||
        startupResult == VOODKA_STARTUP_RESULT_CHILD_STARTED_V1)
        return 0;
    if (startupResult != VOODKA_STARTUP_RESULT_RUN_V1)
        return 1;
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
// target routes the coordinator through demo_shutdown.asm; the reference
// target retains this C++ implementation as the differential oracle.
void shutdownAll() {
#if !defined(VOODKA_REFERENCE_BUILD)
    asm_shutdown_all();
    return;
#else
    if (InterlockedExchange(&g_shutdownStarted, 1) != 0)
        return;

    vk::logPrint("[app] shutting down all subsystems\n");
    uint32_t automation_status = demo_automation_stop();
    if (automation_status != 0)
        automation_status = demo_automation_stop();
    if (automation_status != 0) {
        vk::logPrint("[app] automation worker stop failed after retry; terminating\n");
        ExitProcess(1);
    }
    uint32_t input_status = vk::inputShutdown() ? 0u : 1u;
    if (input_status != 0)
        input_status = vk::inputShutdown() ? 0u : 1u;
    if (input_status != 0) {
        vk::logPrint("[app] input worker stop failed after retry; terminating\n");
        ExitProcess(1);
    }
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
        vk_engine_win32_window_destroy_v1(static_cast<EngineWindowHandle>(h));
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
