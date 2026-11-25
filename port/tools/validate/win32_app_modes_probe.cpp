// win32_app_modes_probe.cpp - deterministic NASM app-mode witness.

#include <cstdint>
#include <cstddef>
#include <cstring>
#include "demo_entry.h"
#include "scene_catalog.h"
#include "demo_product_abi.h"
#include "engine_memory_abi.h"

extern "C" int asm_parse_command_line(const char* commandLine);
extern "C" int asm_voodka_apply_entry_seek(void);
extern "C" int asm_voodka_run_mode(
    void* arenaBase, uint64_t arenaSize, VoodkaDemoEntryFn demoEntry);
extern "C" int asm_voodka_arg_cpu_renderer(void);

namespace {

struct State {
    int seekKind = 0;
    int32_t seekValue = 0;
    uint32_t seekPart = 0;
    uint32_t seekModPos = 0;
    int noEntrySeek = 0;
    int selftestLog = 0;
    int selftestPattern = 0;
    int presentCalls = 0;
    int audioLogSeconds = 0;
    int audioCheckSeconds = 0;
    int crashFilter = 0;
    int cpuRendererLog = 99;
    int cpuRendererRequest = 99;
    uint64_t demoArena = 0;
    uint64_t demoSize = 0;
};

State g;

void resetState() {
    g = {};
}

bool parse(const char* commandLine) {
    return asm_parse_command_line(commandLine) != 0;
}

}  // namespace

extern "C" void vk_app_seek_modpos(uint32_t requested) {
    g.seekKind = 1;
    g.seekValue = static_cast<int32_t>(requested);
}

extern "C" void vk_app_seek_ms(int ms) {
    g.seekKind = 2;
    g.seekValue = ms;
}

extern "C" void vk_app_seek_order(int order) {
    g.seekKind = 3;
    g.seekValue = order;
}

extern "C" void vk_app_seek_part(uint32_t part, uint32_t modpos) {
    g.seekKind = 4;
    g.seekPart = part;
    g.seekModPos = modpos;
}

extern "C" void vk_app_seek_scene(uint32_t part, uint32_t modpos) {
    g.seekKind = 5;
    g.seekPart = part;
    g.seekModPos = modpos;
}

extern "C" int vk_scene_part_from_name(const char* token) {
    return vk::scenePartFromToken(token);
}

extern "C" void vk_app_no_entry_seek() {
    g.noEntrySeek = 1;
}

extern "C" void vk_app_log_selftest() {
    g.selftestLog++;
}

extern "C" void vk_app_selftest_pattern() {
    g.selftestPattern++;
}

extern "C" int vk_app_diag_readback_enabled() {
    return g.presentCalls < 3 ? 1 : 0;
}

extern "C" void vk_app_present_frame() {
    g.presentCalls++;
}

extern "C" void vk_app_log_audio_check(int seconds) {
    g.audioLogSeconds = seconds;
}

extern "C" int vk_app_audio_self_check(int seconds) {
    g.audioCheckSeconds = seconds;
    return 900 + seconds;
}

extern "C" void vk_app_log_demo_start(uint64_t arenaBase) {
    g.demoArena = arenaBase;
}

extern "C" void vk_app_log_cpu_renderer_impl(int selectedOrError,
                                               int requestedMode) {
    g.cpuRendererLog = selectedOrError;
    g.cpuRendererRequest = requestedMode;
}

extern "C" int32_t vk_demo_install_crash_filter_v1() {
    g.crashFilter++;
    return 1;
}

extern "C" int DemoStart32(uint8_t* arenaBase, uint64_t arenaSize) {
    g.demoArena = reinterpret_cast<uint64_t>(arenaBase);
    g.demoSize = arenaSize;
    return 73;
}

int main() {
    if (!parse("--modpos 4660 --ms 7 --order 2 --part 5")) return 1;
    resetState();
    if (asm_voodka_apply_entry_seek() != 1 || g.seekKind != 1 ||
        g.seekValue != 4660) return 2;

    if (!parse("--ms 77 --order 2 --part 3")) return 3;
    resetState();
    if (asm_voodka_apply_entry_seek() != 1 || g.seekKind != 2 ||
        g.seekValue != 77) return 4;

    if (!parse("--order 5 --part 2")) return 5;
    resetState();
    if (asm_voodka_apply_entry_seek() != 1 || g.seekKind != 3 ||
        g.seekValue != 5) return 6;

    if (!parse("--part 5")) return 7;
    resetState();
    if (asm_voodka_apply_entry_seek() != 1 || g.seekKind != 4 ||
        g.seekPart != 5 || g.seekModPos != 0x1400) return 8;

    if (!parse("--scene torus-ustep-village")) return 21;
    resetState();
    if (asm_voodka_apply_entry_seek() != 1 || g.seekKind != 5 ||
        g.seekPart != 5 || g.seekModPos != 0x1400) return 22;

    const struct {
        const char* commandLine;
        const char* token;
        const char* display;
        const char* entry;
        uint32_t part;
        uint32_t modpos;
        uint32_t endModPos;
    } namedScenes[] = {
        { "--scene oko-szklo", "oko-szklo", "oko + szklo", "scene_oko_szklo", 1, 0x0000, 0x0400 },
        { "--scene swiatynia-city", "swiatynia-city", "swiatynia city", "scene_swiatynia_city", 2, 0x0400, 0x0B40 },
        { "--scene tunel-wygibasy", "tunel-wygibasy", "tunel + wygibasy", "scene_tunel_wygibasy", 3, 0x0B40, 0x0D40 },
        { "--scene processorek-nevosolek", "processorek-nevosolek", "processorek Nevosolek", "scene_processorek_nevosolek", 4, 0x0D40, 0x1400 },
        { "--scene torus-ustep-village", "torus-ustep-village", "torus ustep village", "scene_torus_ustep_village", 5, 0x1400, 0x1B40 },
        { "--scene gratki", "gratki", "gratki", "scene_gratki", 6, 0x1B40, 0x1C40 },
        { "--scene gratki-woda", "gratki-woda", "gratki + woda", "scene_gratki_woda", 7, 0x1C40, 0x2040 },
        { "--scene nad-czerwonym-lampa", "nad-czerwonym-lampa", "nad czerwonym lampa", "scene_nad_czerwonym_lampa", 8, 0x2040, 0x2708 },
    };
    if (vk::kSceneCatalogCount != sizeof(namedScenes) / sizeof(namedScenes[0]))
        return 35;
    for (std::size_t i = 0; i < sizeof(namedScenes) / sizeof(namedScenes[0]); ++i) {
        const auto& scene = namedScenes[i];
        const auto& definition = vk::kSceneCatalog[i];
        if (vk::scenePart(definition.id) != static_cast<int>(scene.part) ||
            std::strcmp(definition.token, scene.token) != 0 ||
            std::strcmp(definition.name, scene.display) != 0 ||
            std::strcmp(definition.entrySymbol, scene.entry) != 0 ||
            definition.startModPos != scene.modpos ||
            definition.endModPos != scene.endModPos ||
            vk::sceneStartModPos(definition.id) != scene.modpos ||
            vk::sceneEndModPos(definition.id) != scene.endModPos ||
            vk::scenePartFromToken(scene.token) != static_cast<int>(scene.part))
            return 36;

        if (!parse(scene.commandLine)) return 23;
        resetState();
        if (asm_voodka_apply_entry_seek() != 1 || g.seekKind != 5 ||
            g.seekPart != scene.part || g.seekModPos != scene.modpos) return 24;
    }

    if (!parse("--part 9")) return 9;
    resetState();
    if (asm_voodka_apply_entry_seek() != 0 || !g.noEntrySeek) return 10;

    if (!parse("")) return 11;
    resetState();
    if (asm_voodka_apply_entry_seek() != 0 || !g.noEntrySeek) return 12;

    if (!parse("--cpu-renderer=auto") || asm_voodka_arg_cpu_renderer() != 0) return 25;
    if (!parse("--cpu-renderer=scalar") || asm_voodka_arg_cpu_renderer() != 1) return 26;
    if (!parse("--cpu-renderer=avx2") || asm_voodka_arg_cpu_renderer() != 2) return 27;
    if (!parse("--cpu-renderer=bogus") || asm_voodka_arg_cpu_renderer() != 3) return 28;

    if (!parse("--selftest --audiocheck 7")) return 13;
    resetState();
    if (asm_voodka_run_mode(reinterpret_cast<void*>(0x1234), ENGINE_MEMORY_ARENA_SIZE_BYTES, nullptr) != 0 ||
        g.selftestLog != 1 || g.selftestPattern != 1 || g.presentCalls != 3 ||
        g.audioCheckSeconds != 0) return 14;

    if (!parse("--audiocheck 7")) return 15;
    resetState();
    if (asm_voodka_run_mode(nullptr, 0, nullptr) != 907 ||
        g.audioLogSeconds != 7 || g.audioCheckSeconds != 7) return 16;

    if (!parse("--audiocheck")) return 17;
    resetState();
    if (asm_voodka_run_mode(nullptr, 0, nullptr) != 920 ||
        g.audioLogSeconds != 20 || g.audioCheckSeconds != 20) return 18;

    if (!parse("")) return 19;
    resetState();
    if (asm_voodka_run_mode(reinterpret_cast<void*>(0x1234), ENGINE_MEMORY_ARENA_SIZE_BYTES, &DemoStart32) != 73 ||
        g.cpuRendererLog < 0 || g.crashFilter != 1 || g.demoArena != 0x1234 ||
        g.demoSize != ENGINE_MEMORY_ARENA_SIZE_BYTES || g.cpuRendererRequest != 0) return 20;

    if (!parse("--cpu-renderer=scalar")) return 31;
    resetState();
    if (asm_voodka_run_mode(reinterpret_cast<void*>(0x1234), ENGINE_MEMORY_ARENA_SIZE_BYTES, &DemoStart32) != 73 ||
        g.cpuRendererLog != 0 || g.cpuRendererRequest != 1 ||
        g.crashFilter != 1) return 32;

    if (!parse("--cpu-renderer=bogus")) return 29;
    resetState();
    if (asm_voodka_run_mode(reinterpret_cast<void*>(0x1234), ENGINE_MEMORY_ARENA_SIZE_BYTES, &DemoStart32) != 1 ||
        g.cpuRendererLog != -1 || g.crashFilter != 0 || g.demoSize != 0) return 30;

    if (!parse("")) return 33;
    resetState();
    if (asm_voodka_run_mode(reinterpret_cast<void*>(0x1234), ENGINE_MEMORY_ARENA_SIZE_BYTES, nullptr) != 1 ||
        g.crashFilter != 0 || g.demoSize != 0) return 34;
    return 0;
}
