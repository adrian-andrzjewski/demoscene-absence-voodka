// bridge_reference_services_probe.cpp - C++ Demo compatibility provider witness.

#include "demo_compatibility_abi.h"
#include "demo_memory_contract.h"
#include "platform_abi.h"

#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

std::array<uint8_t, 0x40000> g_arena{};
std::array<uint8_t, 768> g_palette{};
std::array<uint8_t, 128> g_keyMap{};
uint64_t g_frameCounter = 0;
uint64_t g_waitDelta = 0;
uint32_t g_modpos = 0;
uint32_t g_waitCalls = 0;
uint32_t g_audioPumpCalls = 0;
uint32_t g_presentCalls = 0;
uint32_t g_setPaletteCalls = 0;
uint32_t g_loadCalls = 0;
uint32_t g_logCalls = 0;
uint32_t g_allocatedBytes = 0;
uint32_t g_freedOffset = 0;
uint32_t g_seekRows = 0;
int32_t g_seekMs = 0;
int32_t g_seekOrder = 0;
const char* g_loadedName = nullptr;
uint8_t g_lastEvent = 0;
double g_elapsedSeconds = 0.0;

bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "reference bridge: %s\n", message);
    return condition;
}

}  // namespace

namespace vk {

uint8_t* arena() { return g_arena.data(); }
uint32_t arenaAlloc(uint32_t bytes) {
    g_allocatedBytes = bytes;
    return 0x1234;
}
void arenaFree(uint32_t offset) { g_freedOffset = offset; }

void waitVbl() {
    ++g_waitCalls;
    g_frameCounter += g_waitDelta;
}
uint64_t getFrameCounter() { return g_frameCounter; }

void audioPump() { ++g_audioPumpCalls; }
uint32_t getModPos() { return g_modpos; }
double audioElapsedSec() { return g_elapsedSeconds; }

uint32_t loadInternalFile(const char* name) {
    ++g_loadCalls;
    g_loadedName = name;
    if (name && (std::strcmp(name, "vodka.dat") == 0 ||
                 std::strcmp(name, "voodka.dat") == 0))
        return 0x00012340;
    logPrint("[arena] loadInternalFile: unknown internal file '%s'\n",
             name ? name : "(null)");
    return 0;
}

void setPalette(const uint8_t red[256], const uint8_t green[256],
                const uint8_t blue[256]) {
    ++g_setPaletteCalls;
    g_lastEvent = 1;
    for (uint32_t index = 0; index < 256; ++index) {
        g_palette[index * 3 + 0] = red[index];
        g_palette[index * 3 + 1] = green[index];
        g_palette[index * 3 + 2] = blue[index];
    }
}
void currentPalette(uint8_t out[768]) {
    std::memcpy(out, g_palette.data(), g_palette.size());
}
void presentFrame() {
    ++g_presentCalls;
    g_lastEvent = 2;
}

int audioPlay() { return -7; }
int audioStop() { return 13; }
uint32_t audioSeekRows(uint32_t modpos) {
    g_seekRows = modpos;
    return modpos + 0x100;
}
uint32_t audioSeekMs(int milliseconds) {
    g_seekMs = milliseconds;
    return static_cast<uint32_t>(milliseconds + 7);
}
uint32_t audioSeekOrder(int order) {
    g_seekOrder = order;
    return static_cast<uint32_t>(order + 2);
}

uint8_t* rawKeyMap() { return g_keyMap.data(); }

void logPrint(const char*, ...) { ++g_logCalls; }

}  // namespace vk

int main() {
    bool ok = true;

    ok &= check(vk_arena_alloc(123) == 0x1234 && g_allocatedBytes == 123,
                "legacy allocation forwards its size and offset");
    vk_arena_free(0x5678);
    ok &= check(g_freedOffset == 0x5678, "legacy free forwards its offset");

    const uint16_t first = vk_selector_alloc(0x11110000, 0xffff);
    const uint16_t second = vk_selector_alloc(0x22220000, 0xffff);
    ok &= check(first == 1 && second == 2 &&
                    vk_selector_base(first) == 0x11110000 &&
                    vk_selector_base(second) == 0x22220000,
                "selector allocation and base lookup");
    vk_selector_free(first);
    ok &= check(vk_selector_alloc(0x33330000, 0xffff) == first &&
                    vk_selector_base(0xffff) == 0,
                "selector reuse and invalid lookup");

    vk_selector_reset_impl();
    bool allSelectorsReset = true;
    for (uint32_t index = 0; index < 512; ++index)
        allSelectorsReset &= sel_base_table[index] == 0;
    ok &= check(allSelectorsReset, "legacy selector reset clears the table");
    for (uint32_t index = 1; index < 512; ++index)
        ok &= check(vk_selector_alloc(index, 0) == index,
                    "selector table preserves the 511 usable handles");
    ok &= check(vk_selector_alloc(0xfeed, 0) == 0xffff,
                "selector allocation reports exhaustion");
    vk::resetSelectors();
    for (uint32_t index = 0; index < 512; ++index)
        allSelectorsReset &= sel_base_table[index] == 0;
    ok &= check(allSelectorsReset, "platform selector reset reaches Demo state");

    uint8_t paletteInput[768];
    uint8_t paletteOutput[768]{};
    for (uint32_t index = 0; index < sizeof paletteInput; ++index)
        paletteInput[index] = static_cast<uint8_t>(index * 13);
    vk_set_palette(paletteInput);
    vk_get_palette(paletteOutput);
    ok &= check(std::memcmp(paletteInput, paletteOutput, sizeof paletteInput) == 0,
                "interleaved palette conversion round trips");

    uint8_t paletteRange[18];
    for (uint32_t index = 0; index < sizeof paletteRange; ++index)
        paletteRange[index] = static_cast<uint8_t>(0xa0 + index);
    uint8_t expectedPalette[768];
    std::memcpy(expectedPalette, paletteOutput, sizeof expectedPalette);
    std::memcpy(expectedPalette + 10 * 3, paletteRange, sizeof paletteRange);
    vk_set_palette_range(paletteRange, 10, 6);
    vk_get_palette(paletteOutput);
    ok &= check(std::memcmp(paletteOutput, expectedPalette,
                            sizeof expectedPalette) == 0,
                "palette range preserves entries outside the requested span");

    const uint32_t paletteCallsBeforeClamp = g_setPaletteCalls;
    vk_set_palette_range(paletteRange, 254, 20);
    vk_get_palette(paletteOutput);
    ok &= check(g_setPaletteCalls == paletteCallsBeforeClamp + 1 &&
                    paletteOutput[254 * 3] == paletteRange[0] &&
                    paletteOutput[255 * 3 + 2] == paletteRange[5],
                "palette range clips at the 256-entry upper bound");
    const uint32_t paletteCallsBeforeOutOfRange = g_setPaletteCalls;
    vk_set_palette_range(paletteRange, 256, 20);
    ok &= check(g_setPaletteCalls == paletteCallsBeforeOutOfRange,
                "palette range at or beyond the table is a no-op");

    ok &= check(vk_backbuffer_offset() == 0x10000 &&
                    vk_framebuffer_offset() == 0x20000 &&
                    vk_backbuffer_ptr() ==
                        g_arena.data() + voodka::demo::memory::kBackbufferOffset &&
                    vk_framebuffer_ptr() ==
                        g_arena.data() + voodka::demo::memory::kFramebufferOffset,
                "fixed overlay offsets and pointers use the active arena base");
    const uint32_t presentBefore = g_presentCalls;
    vk_present_frame();
    ok &= check(g_presentCalls == presentBefore + 1 && g_lastEvent == 2,
                "present forwards after palette updates");

    g_waitDelta = 7;
    ok &= check(vk_wait_vbl() == 7 && g_frameCounter == 7,
                "first wait returns elapsed ticks from zero");
    g_waitDelta = 2;
    ok &= check(vk_wait_vbl() == 2 && g_frameCounter == 9,
                "wait returns delta after a multi-tick stall");
    g_waitDelta = 0;
    ok &= check(vk_wait_vbl() == 0 && g_frameCounter == 9,
                "unchanged frame counter produces zero delta");
    g_waitDelta = 1;
    ok &= check(vk_wait_vbl() == 1 && g_waitCalls == 4,
                "subsequent frame tick remains independent of audio");

    ok &= check(vk_get_modpos_snapshot() == 0,
                "ModPos snapshot starts at the zero-initialized value");
    g_modpos = 0x1234;
    ok &= check(vk_get_modpos() == 0x1234 && g_audioPumpCalls == 1 &&
                    vk_get_modpos_snapshot() == 0x1234,
                "ModPos query pumps once and snapshots the requested position");
    g_modpos = 0x2345;
    ok &= check(vk_get_modpos_snapshot() == 0x1234 && g_audioPumpCalls == 1,
                "recording snapshot does not repoll moved audio");
    g_elapsedSeconds = 1.25;
    ok &= check(vk_audio_elapsed_us() == 1250000,
                "audio elapsed seconds convert to microseconds");

    const char archiveName[] = "vodka.dat";
    ok &= check(vk_load_internal_file(archiveName) == 0x00012340 &&
                    g_loadedName == archiveName && g_loadCalls == 1,
                "archive name and returned offset forward to the arena owner");
    ok &= check(vk_load_internal_file(archiveName) == 0x00012340 &&
                    g_loadCalls == 2,
                "Demo adapter delegates repeated loads to the cache-owning arena");
    const uint32_t logsBeforeNull = g_logCalls;
    const uint32_t loadsBeforeNull = g_loadCalls;
    ok &= check(vk_load_internal_file(nullptr) == 0 &&
                    g_loadCalls == loadsBeforeNull && g_logCalls == logsBeforeNull + 1,
                "null file request returns zero without reaching the arena");

    for (uint32_t index = 0; index < g_keyMap.size(); ++index)
        g_keyMap[index] = static_cast<uint8_t>(index % 3 == 0 ? 0x80 :
                                               index % 3 == 1 ? 1 : 0);
    uint8_t keyMapOutput[130];
    std::memset(keyMapOutput, 0xa5, sizeof keyMapOutput);
    vk_key_map_copy(keyMapOutput + 1);
    bool normalizedKeyMap = keyMapOutput[0] == 0xa5 && keyMapOutput[129] == 0xa5;
    for (uint32_t index = 0; index < g_keyMap.size(); ++index)
        normalizedKeyMap &= keyMapOutput[index + 1] ==
                            static_cast<uint8_t>(g_keyMap[index] != 0);
    ok &= check(normalizedKeyMap, "key-map snapshot normalizes all 128 entries");

    ok &= check(vk_audio_play() == -7 && vk_audio_stop() == 13,
                "legacy play/stop result values forward unchanged");
    ok &= check(vk_audio_seek_rows(0x2345) == 0x2445 && g_seekRows == 0x2345,
                "row seek forwards ModPos and reached value");
    ok &= check(vk_audio_seek_ms(-120) == static_cast<uint32_t>(-113) &&
                    g_seekMs == -120,
                "millisecond seek preserves signed argument bits and result");
    ok &= check(vk_audio_seek_order(11) == 13 && g_seekOrder == 11,
                "order seek forwards its argument and result");

    return ok ? 0 : 1;
}
