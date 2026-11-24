// demo_compatibility_reference.cpp - C ABI services for the C++ reference Demo.

#include "demo_compatibility_abi.h"
#include "demo_memory_contract.h"
#include "pal_range.h"
#include "platform_abi.h"

#include <cstdint>
#include <cstring>

namespace {

uint32_t g_lastSceneRequestedModPos = 0;

}  // namespace

extern "C" {

// NASM scenes index the same selector table in the exact product. Keep the
// reference table in Demo compatibility state alongside its C adapters.
uint64_t sel_base_table[512] = {};
uint32_t vk_render_active_scene_id = 0;

uint32_t vk_arena_alloc(uint32_t bytes) {
    return vk::arenaAlloc(bytes);
}

void vk_arena_free(uint32_t offset) {
    vk::arenaFree(offset);
}

uint16_t vk_selector_alloc(uint64_t base, uint64_t limit) {
    (void)limit;
    for (uint32_t index = 1; index < 512; ++index) {
        if (sel_base_table[index] == 0) {
            sel_base_table[index] = base;
            return static_cast<uint16_t>(index);
        }
    }
    return 0xffff;
}

void vk_selector_free(uint16_t handle) {
    if (handle != 0 && handle < 512) sel_base_table[handle] = 0;
}

uint64_t vk_selector_base(uint16_t handle) {
    return handle < 512 ? sel_base_table[handle] : 0;
}

void vk_selector_reset_impl(void) {
    std::memset(sel_base_table, 0, sizeof sel_base_table);
}

uint64_t vk_wait_vbl(void) {
    static uint64_t previousFrame = 0;
    vk::waitVbl();
    const uint64_t currentFrame = vk::getFrameCounter();
    const uint64_t delta = currentFrame - previousFrame;
    previousFrame = currentFrame;
    return delta;
}

uint32_t vk_get_modpos(void) {
    vk::audioPump();
    g_lastSceneRequestedModPos = vk::getModPos();
    return g_lastSceneRequestedModPos;
}

uint32_t vk_get_modpos_snapshot(void) {
    return g_lastSceneRequestedModPos;
}

uint64_t vk_audio_elapsed_us(void) {
    return static_cast<uint64_t>(vk::audioElapsedSec() * 1000000.0);
}

uint32_t vk_load_internal_file(const char* name) {
    if (!name) {
        vk::logPrint("[arena] loadInternalFile: unknown internal file '(null)'\n");
        return 0;
    }
    return vk::loadInternalFile(name);
}

void vk_set_palette(const uint8_t* rgb) {
    uint8_t red[256];
    uint8_t green[256];
    uint8_t blue[256];
    for (uint32_t index = 0; index < 256; ++index) {
        red[index] = rgb[index * 3 + 0];
        green[index] = rgb[index * 3 + 1];
        blue[index] = rgb[index * 3 + 2];
    }
    vk::setPalette(red, green, blue);
}

void vk_get_palette(uint8_t* out) {
    vk::currentPalette(out);
}

void vk_set_palette_range(const uint8_t* src, uint32_t start, uint32_t count) {
    if (start >= 256) return;
    uint8_t current[768];
    vk::currentPalette(current);
    applyPaletteRange(current, src, start, count);
    vk_set_palette(current);
}

void vk_present_frame(void) {
    vk::presentFrame();
}

void* vk_backbuffer_ptr(void) {
    return vk::arena() + voodka::demo::memory::kBackbufferOffset;
}

void* vk_framebuffer_ptr(void) {
    return vk::arena() + voodka::demo::memory::kFramebufferOffset;
}

uint32_t vk_framebuffer_offset(void) {
    return voodka::demo::memory::kFramebufferOffset;
}

uint32_t vk_backbuffer_offset(void) {
    return voodka::demo::memory::kBackbufferOffset;
}

int32_t vk_audio_play(void) {
    return vk::audioPlay();
}

int32_t vk_audio_stop(void) {
    return vk::audioStop();
}

void vk_audio_clear(void) {
}

void vk_audio_set_pattern(int32_t position) {
    (void)position;
}

uint32_t vk_audio_seek_rows(uint32_t modpos) {
    return vk::audioSeekRows(modpos);
}

uint32_t vk_audio_seek_ms(int32_t milliseconds) {
    return vk::audioSeekMs(milliseconds);
}

uint32_t vk_audio_seek_order(int32_t order) {
    return vk::audioSeekOrder(order);
}

void vk_key_map_copy(uint8_t* destination) {
    const uint8_t* source = vk::rawKeyMap();
    for (uint32_t index = 0; index < 128; ++index)
        destination[index] = source[index] != 0 ? 1 : 0;
}

}  // extern "C"

namespace vk {

void resetSelectors() {
    vk_selector_reset_impl();
}

}  // namespace vk
