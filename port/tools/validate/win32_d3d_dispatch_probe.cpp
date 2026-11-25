// win32_d3d_dispatch_probe.cpp - production NASM D3D11 service witness.

#include "demo_product_abi.h"
#include "demo_compatibility_abi.h"
#include "engine_indexed_presenter.h"
#include "render_state.h"
#include <windows.h>

#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace {

constexpr size_t kArenaBytes = 0x20000u + 320u * 200u;
constexpr size_t kFrameBytes = 320u * 200u;
constexpr size_t kPaletteBytes = 768u;
constexpr size_t kGpuBytes = 128u * 64u * 4u;

std::array<uint8_t, kArenaBytes> g_arena{};
std::array<uint8_t, kPaletteBytes> g_uploadedPalette{};
int g_initCalls = 0;
int g_drawCalls = 0;
int g_readbackCalls = 0;
int g_presentCalls = 0;
int g_shutdownCalls = 0;
int g_updateInputCalls = 0;
int g_shutdownExitCalls = 0;
int g_framebufferPointerCalls = 0;
uint32_t g_lastDrawOffset = 0;
uint32_t g_lastReadbackCapacity = 0;
uint64_t g_probeVblFrame = 0;
uint32_t g_probeModPos = 0;
std::string g_log;

std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return {};
    input.seekg(0, std::ios::end);
    const std::streamoff size = input.tellg();
    input.seekg(0, std::ios::beg);
    if (size < 0) return {};
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    input.read(reinterpret_cast<char*>(bytes.data()), size);
    return bytes;
}

bool checkFile(const std::string& path, const uint8_t* expected, size_t count) {
    const auto bytes = readFile(path);
    return bytes.size() == count && std::memcmp(bytes.data(), expected, count) == 0;
}

bool checkRepeatedFile(const std::string& path, const uint8_t* expected,
                       size_t count, size_t repetitions) {
    const auto bytes = readFile(path);
    if (bytes.size() != count * repetitions) return false;
    for (size_t i = 0; i < repetitions; ++i)
        if (std::memcmp(bytes.data() + i * count, expected, count) != 0)
            return false;
    return true;
}

bool checkRecordedFrames(const std::string& path, const uint8_t* frame,
                         const uint8_t* palette, size_t count) {
    const auto bytes = readFile(path);
    if (bytes.size() != count * (kFrameBytes + kPaletteBytes)) return false;
    for (size_t i = 0; i < count; ++i) {
        const size_t offset = i * (kFrameBytes + kPaletteBytes);
        if (std::memcmp(bytes.data() + offset, frame, kFrameBytes) != 0 ||
            std::memcmp(bytes.data() + offset + kFrameBytes, palette,
                        kPaletteBytes) != 0)
            return false;
    }
    return true;
}

bool checkRecordedMetadata(const std::string& path,
                           const uint64_t* vblFrames,
                           const uint32_t* modpos, size_t count) {
    const auto bytes = readFile(path);
    constexpr size_t kHeaderBytes = 8;
    constexpr size_t kRecordBytes = sizeof(uint64_t) + sizeof(uint32_t);
    if (bytes.size() != kHeaderBytes + count * kRecordBytes ||
        std::memcmp(bytes.data(), "VPMD", 4) != 0 ||
        bytes[4] != 2 || bytes[5] != 0 || bytes[6] != 0 || bytes[7] != 0)
        return false;
    for (size_t i = 0; i < count; ++i) {
        uint64_t actualVbl = 0;
        uint32_t actualModPos = 0;
        const size_t offset = kHeaderBytes + i * kRecordBytes;
        std::memcpy(&actualVbl, bytes.data() + offset, sizeof(actualVbl));
        std::memcpy(&actualModPos, bytes.data() + offset + sizeof(actualVbl),
                    sizeof(actualModPos));
        if (actualVbl != vblFrames[i] || actualModPos != modpos[i])
            return false;
    }
    return true;
}

bool checkGpuFile(const std::string& path, size_t repetitions) {
    const auto bytes = readFile(path);
    if (bytes.size() != kGpuBytes * repetitions) return false;
    for (uint8_t value : bytes) if (value != 0x5a) return false;
    return true;
}

void cleanup(const std::string& dir) {
    const char* names[] = {
        "frames.raw", "frames.meta", "frame_gpu.raw", "frame_src.raw",
        "frame_pal.raw"
    };
    for (const char* name : names)
        DeleteFileA((dir + "\\" + name).c_str());
    RemoveDirectoryA(dir.c_str());
}

} // namespace

extern "C" uint32_t vk_get_modpos_snapshot() { return g_probeModPos; }

extern "C" uint64_t vk_timer_get_frame_counter() {
    return g_probeVblFrame;
}

extern "C" void* vk_framebuffer_ptr() {
    ++g_framebufferPointerCalls;
    return g_arena.data() + 0x20000;
}
extern "C" void vk_platform_update_input() { ++g_updateInputCalls; }
extern "C" int vk_platform_quit_requested() { return 0; }
extern "C" void vk_app_shutdown_and_exit() { ++g_shutdownExitCalls; }

extern "C" void vk_log_printf(const char* format, ...) {
    char line[512]{};
    va_list ap;
    va_start(ap, format);
    std::vsnprintf(line, sizeof(line), format, ap);
    va_end(ap);
    g_log += line;
}

extern "C" int32_t vk_engine_win32_log_write_v1(
    const void* text, uint32_t length) {
    if (text && length)
        g_log.append(static_cast<const char*>(text), length);
    return 1;
}

extern "C" uint32_t asm_present_init(void*, uint32_t width, uint32_t height) {
    ++g_initCalls;
    return width == 128 && height == 64 ? 0u : 1u;
}
extern "C" uint32_t voodka_engine_present_indexed_v1(
    const VoodkaRenderTargetViewV1* target,
    const VoodkaRenderPaletteViewV1* palette) {
    ++g_drawCalls;
    if (!target || !palette ||
        target->struct_size != sizeof(*target) ||
        target->version != VK_RENDER_TARGET_VIEW_VERSION_1 ||
        target->pixels != g_arena.data() + 0x20000 ||
        target->byte_length != kFrameBytes ||
        target->width != VK_RENDER_WIDTH ||
        target->height != VK_RENDER_HEIGHT ||
        target->row_stride_bytes != VK_RENDER_PITCH ||
        target->format != VK_RENDER_PIXEL_FORMAT_INDEX8 ||
        target->flags != 0 || target->reserved != 0 ||
        palette->struct_size != sizeof(*palette) ||
        palette->version != VK_RENDER_PALETTE_VIEW_VERSION_1 ||
        palette->entries == nullptr ||
        palette->byte_length != VK_RENDER_DAC_RGB6_PALETTE_BYTES ||
        palette->entry_count != VK_RENDER_DAC_RGB6_ENTRY_COUNT ||
        palette->format != VK_RENDER_PALETTE_FORMAT_DAC_RGB6 ||
        palette->flags != 0 || palette->reserved != 0)
        return 1;
    g_lastDrawOffset = static_cast<uint32_t>(
        target->pixels - g_arena.data());
    std::memcpy(g_uploadedPalette.data(), palette->entries, kPaletteBytes);
    return 0;
}
extern "C" uint32_t asm_present_readback(uint8_t* out, uint32_t capacity) {
    ++g_readbackCalls;
    g_lastReadbackCapacity = capacity;
    if (capacity != kGpuBytes) return 1;
    std::memset(out, 0x5a, capacity);
    return 0;
}
extern "C" int32_t asm_present_present() {
    ++g_presentCalls;
    return 0;
}
extern "C" void asm_present_shutdown() { ++g_shutdownCalls; }

int main() {
    const std::string dir = "win32_d3d_dispatch_probe_artifacts";
    cleanup(dir);
    CreateDirectoryA(dir.c_str(), nullptr);

    if (!vk_renderer_present_init_impl(nullptr, 128, 64)) {
        std::fprintf(stderr, "presenter init failed: %s\n", g_log.c_str());
        return 1;
    }
    vk_diagnostics_self_test_pattern_impl();
    const uint8_t* selfFrame = g_arena.data() + 0x20000;
    if (selfFrame[0] != 0 || selfFrame[79] != 0 || selfFrame[80] != 1 ||
        selfFrame[50 * 320] != 2) return 2;

    std::array<uint8_t, 256> r{}, g{}, b{};
    for (int i = 0; i < 256; ++i) {
        r[i] = static_cast<uint8_t>(i);
        g[i] = static_cast<uint8_t>(i + 1);
        b[i] = static_cast<uint8_t>(i + 2);
    }
    vk_renderer_set_palette_impl(r.data(), g.data(), b.data());
    std::array<uint8_t, kPaletteBytes> palette{};
    vk_renderer_get_palette_impl(palette.data());
    for (int i = 0; i < 256; ++i) {
        if (palette[i * 3 + 0] != (r[i] & 63) ||
            palette[i * 3 + 1] != (g[i] & 63) ||
            palette[i * 3 + 2] != (b[i] & 63)) return 3;
    }

    auto* frame = g_arena.data() + 0x20000;
    for (size_t i = 0; i < kFrameBytes; ++i)
        frame[i] = static_cast<uint8_t>((i * 13u + 7u) & 0xff);
    vk_recording_init_impl(dir.c_str());
    vk_diagnostics_readback_init_impl(dir.c_str());
    if (!vk_diagnostics_readback_enabled_impl()) {
        std::fprintf(stderr, "diagnostic init failed: %s\n", g_log.c_str());
        cleanup(dir);
        return 4;
    }
    g_probeModPos = 0x0f20;
    g_probeVblFrame = 41;
    vk_renderer_present_frame_impl();
    g_probeModPos = 0x1200;
    g_probeVblFrame = 42;
    vk_renderer_present_frame_impl();

    const std::string frames = dir + "\\frames.raw";
    const std::string metadata = dir + "\\frames.meta";
    const std::string source = dir + "\\frame_src.raw";
    const std::string palettePath = dir + "\\frame_pal.raw";
    const std::string gpu = dir + "\\frame_gpu.raw";
    const uint64_t expectedVblFrames[] = { 41, 42 };
    const uint32_t expectedModPos[] = { 0x0f20, 0x1200 };
    if (!checkRecordedFrames(frames, frame, palette.data(), 2) ||
        !checkRecordedMetadata(metadata, expectedVblFrames, expectedModPos, 2) ||
        !checkRepeatedFile(source, frame, kFrameBytes, 2) ||
        !checkRepeatedFile(palettePath, palette.data(), kPaletteBytes, 2) ||
        !checkGpuFile(gpu, 2) ||
        std::memcmp(g_uploadedPalette.data(), palette.data(), kPaletteBytes) != 0)
        return 5;

    vk_diagnostics_readback_shutdown_impl();
    vk_recording_close_impl();
    vk_renderer_shutdown_impl();
    const bool ok =
        g_initCalls == 1 && g_drawCalls == 2 &&
        g_readbackCalls == 2 && g_lastReadbackCapacity == kGpuBytes &&
        g_presentCalls == 2 && g_shutdownCalls == 1 &&
        g_updateInputCalls == 2 && g_shutdownExitCalls == 0 &&
        g_framebufferPointerCalls == 3 &&
        g_lastDrawOffset == 0x20000 &&
        g_log.find("assembly readback diagnostics on ->") != std::string::npos;
    if (!ok) {
        std::fprintf(stderr,
            "dispatch counters init=%d draw=%d readback=%d "
            "present=%d shutdown=%d input=%d exit=%d offset=%u log=%s\n",
            g_initCalls, g_drawCalls, g_readbackCalls,
            g_presentCalls, g_shutdownCalls, g_updateInputCalls,
            g_shutdownExitCalls, g_lastDrawOffset, g_log.c_str());
    }
    cleanup(dir);
    return ok ? 0 : 6;
}
