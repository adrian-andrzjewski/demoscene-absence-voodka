#include "enhanced_renderer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

uint8_t g_palette[768];

extern "C" void vk_get_palette(uint8_t* rgb768) {
    std::memcpy(rgb768, g_palette, sizeof g_palette);
}

extern "C" void vk_tm_face(VoodkaRenderWorkerContext*,
                           const VoodkaRenderTriangle*,
                           const VoodkaRenderMaterial*) {}

extern "C" void vk_p1_draw_triangle(VoodkaRenderWorkerContext* worker,
                                    const VoodkaRenderTriangle* triangle,
                                    const VoodkaRenderMaterial* material) {
    vk_tm_face(worker, triangle, material);
}

extern "C" void vk_p3_draw_triangle(VoodkaRenderWorkerContext* worker,
                                    const VoodkaRenderTriangle* triangle,
                                    const VoodkaRenderMaterial* material) {
    vk_tm_face(worker, triangle, material);
}

extern "C" void vk_p4_draw_triangle(VoodkaRenderWorkerContext* worker,
                                    const VoodkaRenderTriangle* triangle,
                                    const VoodkaRenderMaterial* material) {
    vk_tm_face(worker, triangle, material);
}

extern "C" void vk_p8_draw_triangle(VoodkaRenderWorkerContext* worker,
                                    const VoodkaRenderTriangle* triangle,
                                    const VoodkaRenderMaterial* material) {
    vk_tm_face(worker, triangle, material);
}

namespace {

constexpr uint32_t kWidth = 320;
constexpr uint32_t kHeight = 200;
constexpr uint32_t kPitch = 320;
constexpr uint32_t kGuardBytes = 64;
constexpr uint8_t kGuardValue = 0xa5u;
constexpr uint8_t kBackground = 7u;

struct Surface {
    Surface()
        : storage(kGuardBytes + static_cast<std::size_t>(kPitch) * kHeight + kGuardBytes,
                  kGuardValue),
          pixels(storage.data() + kGuardBytes),
          worker(std::make_unique<VoodkaRenderWorkerContext>()) {
        for (uint32_t y = 0; y < kHeight; ++y)
            std::fill_n(pixels + static_cast<std::size_t>(y) * kPitch, kWidth, kBackground);
        frame.backbuffer = reinterpret_cast<uint64_t>(pixels);
        frame.palette = reinterpret_cast<uint64_t>(g_palette);
        frame.width = kWidth;
        frame.height = kHeight;
        frame.pitch = kPitch;
        worker->frame = &frame;
        worker->scratch_bytes = VK_RENDER_WORKER_SCRATCH_BYTES;
    }

    uint8_t at(uint32_t x, uint32_t y) const {
        return pixels[static_cast<std::size_t>(y) * kPitch + x];
    }

    bool guardsIntact() const {
        for (std::size_t i = 0; i < kGuardBytes; ++i)
            if (storage[i] != kGuardValue ||
                storage[kGuardBytes + static_cast<std::size_t>(kPitch) * kHeight + i] !=
                    kGuardValue)
                return false;
        for (uint32_t y = 0; y < kHeight; ++y) {
            const uint8_t* padding = pixels + static_cast<std::size_t>(y) * kPitch + kWidth;
            if (!std::all_of(padding, padding + (kPitch - kWidth),
                             [](uint8_t value) { return value == kGuardValue; }))
                return false;
        }
        return true;
    }

    std::vector<uint8_t> storage;
    uint8_t* pixels;
    VoodkaRenderFrameContext frame{};
    std::unique_ptr<VoodkaRenderWorkerContext> worker;
};

bool configure(VoodkaEnhancedRendererOptions& config) {
    VoodkaEnhancedAAConfigV1 aa{};
    aa.struct_size = sizeof aa;
    aa.version = VK_ENHANCED_AA_CONFIG_VERSION_1;
    aa.mode = VK_ENHANCED_AA_NONE;
    return vk_enhanced_configure_aa_v1(&aa) && vk_enhanced_configure(&config);
}

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.surface_command: %s\n", message);
    return condition;
}

VoodkaWaterSurfaceCommandV1 makeCommand(float* field, uint8_t* source,
                                        uint8_t* target, uint64_t epoch) {
    VoodkaWaterSurfaceCommandV1 command{};
    command.version = VK_WATER_TYPES_VERSION_1;
    command.struct_size = VK_WATER_COMMAND_V1_SIZE;
    command.scene_id = VK_WATER_SCENE_P5;
    command.domain_kind = VK_WATER_DOMAIN_WORLD_PATCH;
    command.tick_policy = VK_WATER_TICK_FRAME;
    command.shading_tier = VK_WATER_SHADING_CORE;
    command.field_count = 1;
    command.field = field;
    command.source = source;
    command.target = target;
    command.palette_epoch = epoch;
    command.clip_right = 40;
    command.clip_bottom = 40;
    return command;
}

bool testTiledWaterCommand() {
    Surface surface;
    VoodkaEnhancedRendererOptions config{VK_ENHANCED_RENDERER_TILED, 1, 0,
                                         VK_ENHANCED_FILTER_NEAREST, 1,
                                         VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!expect(configure(config), "tiled configure failed")) return false;
    if (!expect(vk_enhanced_begin_frame(&surface.frame, surface.worker.get()) == 1,
                "begin frame failed"))
        return false;
    const uint64_t epoch = vk_enhanced_get_palette_epoch();

    std::vector<float> field(128u * 128u, 0.0f);
    std::vector<uint8_t> source(128u * 128u, 0u);
    for (uint32_t y = 0; y < 128; ++y) {
        for (uint32_t x = 0; x < 128; ++x) {
            field[y * 128u + x] = static_cast<float>((x + y) % 32u) * 0.5f;
            source[y * 128u + x] = static_cast<uint8_t>((x * 7u + y * 11u) % 200u + 20u);
        }
    }
    VoodkaWaterSurfaceCommandV1 command =
        makeCommand(field.data(), source.data(), surface.pixels, epoch);
    if (!expect(vk_enhanced_submit_water_v1(surface.worker.get(), &command) == 1,
                "valid water command rejected"))
        return false;
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());

    uint32_t changed = 0;
    for (uint32_t y = 0; y < 40; ++y)
        for (uint32_t x = 0; x < 40; ++x)
            if (surface.at(x, y) != kBackground) ++changed;
    if (!expect(changed > 0, "water command produced no pixels")) return false;
    if (!expect(surface.guardsIntact(), "water command touched a frame guard"))
        return false;
    return true;
}

bool testInvalidAndExactOptOut() {
    Surface surface;
    VoodkaEnhancedRendererOptions exact{VK_ENHANCED_RENDERER_EXACT, 1, 0,
                                        VK_ENHANCED_FILTER_NEAREST, 1,
                                        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!expect(configure(exact), "exact configure failed")) return false;
    VoodkaWaterSurfaceCommandV1 command =
        makeCommand(nullptr, nullptr, surface.pixels, 0);
    if (!expect(vk_enhanced_submit_water_v1(surface.worker.get(), &command) == 0,
                "water command accepted without an active tiled frame"))
        return false;
    for (uint32_t y = 0; y < kHeight; ++y)
        for (uint32_t x = 0; x < kWidth; ++x)
            if (!expect(surface.at(x, y) == kBackground,
                        "exact opt-out changed the framebuffer"))
                return false;
    return true;
}

uint64_t frameHash(const Surface& surface) {
    uint64_t hash = 1469598103934665603ull;
    for (std::size_t i = 0; i < static_cast<std::size_t>(kPitch) * kHeight; ++i) {
        hash ^= surface.storage[kGuardBytes + i];
        hash *= 1099511628211ull;
    }
    return hash;
}

bool renderPaired(bool withWater, uint64_t* hashOut) {
    Surface surface;
    VoodkaEnhancedRendererOptions config{VK_ENHANCED_RENDERER_TILED, 1, 0,
                                         VK_ENHANCED_FILTER_NEAREST, 1,
                                         VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!expect(configure(config), "capture configure failed")) return false;
    if (!expect(vk_enhanced_begin_frame(&surface.frame, surface.worker.get()) == 1,
                "capture begin frame failed"))
        return false;
    if (withWater) {
        const uint64_t epoch = vk_enhanced_get_palette_epoch();
        std::vector<float> field(128u * 128u, 0.0f);
        std::vector<uint8_t> source(128u * 128u, 0u);
        for (uint32_t y = 0; y < 128; ++y) {
            for (uint32_t x = 0; x < 128; ++x) {
                field[y * 128u + x] = static_cast<float>((x + y) % 32u) * 0.5f;
                source[y * 128u + x] =
                    static_cast<uint8_t>((x * 7u + y * 11u) % 200u + 20u);
            }
        }
        VoodkaWaterSurfaceCommandV1 command =
            makeCommand(field.data(), source.data(), surface.pixels, epoch);
        command.clip_right = 40;
        command.clip_bottom = 40;
        if (!expect(vk_enhanced_submit_water_v1(surface.worker.get(), &command) == 1,
                    "capture water command rejected"))
            return false;
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    *hashOut = frameHash(surface);
    return surface.guardsIntact();
}

bool testPairedCaptures() {
    uint64_t exact = 0;
    uint64_t enhanced = 0;
    uint64_t repeat = 0;
    if (!renderPaired(false, &exact) || !renderPaired(true, &enhanced) ||
        !renderPaired(true, &repeat))
        return false;
    if (!expect(exact != enhanced, "enhanced capture did not change the frame"))
        return false;
    if (!expect(enhanced == repeat, "enhanced capture is not deterministic"))
        return false;
    std::printf("water.enhanced_captures: exact=%016llx enhanced=%016llx "
                "repeat=%016llx\n",
                static_cast<unsigned long long>(exact),
                static_cast<unsigned long long>(enhanced),
                static_cast<unsigned long long>(repeat));
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    const bool captures = argc > 1 && std::strcmp(argv[1], "--captures") == 0;
    for (uint32_t i = 0; i < 256; ++i) {
        g_palette[i * 3u] = static_cast<uint8_t>(i % 64u);
        g_palette[i * 3u + 1u] = static_cast<uint8_t>((i * 17u) % 64u);
        g_palette[i * 3u + 2u] = static_cast<uint8_t>((i * 31u) % 64u);
    }
    if (captures) return testPairedCaptures() ? 0 : 1;
    if (!testTiledWaterCommand()) return 1;
    if (!testInvalidAndExactOptOut()) return 1;
    std::printf("water.surface_command: tiled P5 water command wrote nonzero "
                "pixels with guards intact; exact opt-out unchanged\n");
    return 0;
}
