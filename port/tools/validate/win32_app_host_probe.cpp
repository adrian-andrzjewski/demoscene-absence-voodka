// win32_app_host_probe.cpp - deterministic NASM production-host witness.

#include "platform_abi.h"
#include "demo_entry.h"
#include "demo_memory_contract.h"
#include "engine_memory_abi.h"
#include "engine_window.h"
#include <cstdint>
#include <cstring>

extern "C" int asm_parse_command_line(const char* commandLine);
extern "C" int asm_voodka_arg_fullscreen(void);
extern "C" int asm_voodka_host_main(
    void* hInst, const char*, int, VoodkaDemoEntryFn demoEntry);

namespace {

struct State {
    char sequence[96]{};
    int length = 0;
    int windowResult = 1;
    int startupResult = 1;
    int runResult = 73;
    int logCalls = 0;
    void* window = reinterpret_cast<void*>(0x1234);
    EngineWindowCreateInfoV1 windowConfig{};
    vk::AppStartupConfig startup{};
    uint64_t runBase = 0;
    uint64_t runSize = 0;
    VoodkaDemoEntryFn runEntry = nullptr;
};

State g;

void reset() {
    g = {};
    g.windowResult = 1;
    g.startupResult = 1;
    g.runResult = 73;
    g.window = reinterpret_cast<void*>(0x1234);
}

void mark(char c) {
    if (g.length < static_cast<int>(sizeof(g.sequence) - 1))
        g.sequence[g.length++] = c;
    g.sequence[g.length] = '\0';
}

bool seq(const char* expected) { return std::strcmp(g.sequence, expected) == 0; }

} // namespace

extern "C" void vk_log_init() { mark('J'); mark('L'); g.logCalls++; }
extern "C" void vk_log_printf(const char*, ...) { mark('L'); g.logCalls++; }
extern "C" const char* vk_app_resolve_music_path(const char* overridePath) {
    mark('M');
    static const char resolved[] = "resolved.mod";
    return overridePath && overridePath[0] ? overridePath : resolved;
}
extern "C" int32_t vk_engine_win32_window_create_configured_v1(
    const EngineWindowCreateInfoV1* createInfo,
    EngineWindowHandle* outWindow,
    EngineWindowGeometryV1*,
    uint32_t* outError) {
    mark('W');
    if (!createInfo || !outWindow) return 0;
    g.windowConfig = *createInfo;
    *outWindow = g.windowResult ? g.window : nullptr;
    if (outError) {
        *outError = g.windowResult
                        ? ENGINE_WINDOW_CREATE_ERROR_NONE_V1
                        : ENGINE_WINDOW_CREATE_ERROR_CREATE_WINDOW_V1;
    }
    return g.windowResult;
}
extern "C" void demo_window_event_v1(uint32_t, uint32_t, uint32_t, void*) {}
extern "C" void asm_shutdown_set_window(void*) { mark('H'); }
extern "C" void asm_shutdown_all() { mark('S'); }
extern "C" int asm_voodka_initialize_subsystems(
    const vk::AppStartupConfig* config) {
    mark('I');
    g.startup = *config;
    return g.startupResult;
}
extern "C" int asm_voodka_apply_entry_seek() { mark('K'); return 1; }
extern "C" uint64_t vk_arena_get() { mark('A'); return 0x10000000ull; }
extern "C" uint64_t vk_arena_size() { mark('Z'); return ENGINE_MEMORY_ARENA_SIZE_BYTES; }
extern "C" int asm_voodka_run_mode(
    uint8_t* base, uint64_t size, VoodkaDemoEntryFn demoEntry) {
    mark('R');
    g.runBase = reinterpret_cast<uint64_t>(base);
    g.runSize = size;
    g.runEntry = demoEntry;
    return g.runResult;
}

extern "C" int probe_demo_entry(uint8_t*, uint64_t) { return 0; }

int main() {
    if (!asm_parse_command_line(
            "--record capture --diag readback --timeline av.raw "
            "--music override.mod --auto-pause-ms 125 "
            "--auto-close-ms 900 --fullscreen-1920x1080")) return 1;
    if (asm_voodka_arg_fullscreen() == 0) return 9;
    reset();
    if (asm_voodka_host_main(reinterpret_cast<void*>(0xBEEF), nullptr, 0,
                             &probe_demo_entry) != 73 ||
        !seq("JLLLLLLLLLMWHIKAZRS") ||
        g.windowConfig.struct_size != sizeof(EngineWindowCreateInfoV1) ||
        g.windowConfig.layout != ENGINE_WINDOW_LAYOUT_PRIMARY_MONITOR_V1 ||
        g.windowConfig.client_width != 1280 ||
        g.windowConfig.client_height != 800 ||
        g.windowConfig.class_style != 3u ||
        g.windowConfig.window_style != 0x80000000u ||
        g.windowConfig.extended_style != 8u ||
        g.windowConfig.flags != 7u || !g.windowConfig.event_callback ||
        g.startup.hwnd != g.window ||
        std::strcmp(g.startup.recDir, "capture") != 0 ||
        std::strcmp(g.startup.diagDir, "readback") != 0 ||
        std::strcmp(g.startup.timelinePath, "av.raw") != 0 ||
        std::strcmp(g.startup.musicPath, "override.mod") != 0 ||
        g.startup.audioPolicyReserved != 0 || g.startup.audioReserved != 0 ||
        g.startup.asmPresenter != 1 || g.startup.autoPauseMs != 125 ||
        g.startup.autoCloseMs != 900 ||
        g.startup.arenaReservedPrefixBytes !=
            voodka::demo::memory::kArenaReservedPrefixBytes ||
        g.runBase != 0x10000000ull ||
        g.runSize != ENGINE_MEMORY_ARENA_SIZE_BYTES ||
        g.runEntry != &probe_demo_entry) return 2;

    if (!asm_parse_command_line("")) return 3;
    if (asm_voodka_arg_fullscreen() != 0) return 10;
    reset();
    if (asm_voodka_host_main(reinterpret_cast<void*>(0xBEEF), nullptr, 0,
                             &probe_demo_entry) != 73 ||
        !seq("JLLLLLMWHIKAZRS") ||
        g.windowConfig.layout != ENGINE_WINDOW_LAYOUT_CENTERED_WORK_AREA_V1 ||
        g.windowConfig.window_style != 0x00CF0000u ||
        g.startup.audioPolicyReserved != 0 || g.startup.audioReserved != 0 ||
        g.startup.recDir != nullptr || g.startup.diagDir != nullptr ||
        g.startup.timelinePath != nullptr ||
        std::strcmp(g.startup.musicPath, "resolved.mod") != 0) return 4;

    if (!asm_parse_command_line("--record capture")) return 5;
    reset();
    g.windowResult = 0;
    if (asm_voodka_host_main(reinterpret_cast<void*>(0xBEEF), nullptr, 0,
                             &probe_demo_entry) != 1 ||
        !seq("JLLLLLMWLS")) return 6;

    if (!asm_parse_command_line("--record capture")) return 7;
    reset();
    g.startupResult = 0;
    if (asm_voodka_host_main(reinterpret_cast<void*>(0xBEEF), nullptr, 0,
                             &probe_demo_entry) != 0 ||
        !seq("JLLLLLMWHI")) return 8;

    return 0;
}
