#include "enhanced_renderer.h"
#include "demo_scene_ids.h"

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
                                        uint8_t* target, uint64_t epoch,
                                        uint16_t scene = VK_WATER_SCENE_P5,
                                        uint16_t domain = VK_WATER_DOMAIN_WORLD_PATCH,
                                        uint16_t left = 0, uint16_t top = 0,
                                        uint16_t right = 40, uint16_t bottom = 40) {
    VoodkaWaterSurfaceCommandV1 command{};
    command.version = VK_WATER_TYPES_VERSION_1;
    command.struct_size = VK_WATER_COMMAND_V1_SIZE;
    command.scene_id = scene;
    command.domain_kind = domain;
    command.tick_policy = VK_WATER_TICK_FRAME;
    command.shading_tier = VK_WATER_SHADING_CORE;
    command.field_count = 1;
    command.field = field;
    command.source = source;
    command.target = target;
    command.palette_epoch = epoch;
    command.clip_left = left;
    command.clip_top = top;
    command.clip_right = right;
    command.clip_bottom = bottom;
    return command;
}

void fillSceneBuffers(uint16_t scene, std::vector<float>& field,
                      std::vector<uint8_t>& source) {
    const uint32_t width = scene == VK_WATER_SCENE_P7 ? 160u : 320u;
    const uint32_t height = scene == VK_WATER_SCENE_P7 ? 100u : 200u;
    field.assign(static_cast<std::size_t>(width) * height, 0.0f);
    source.assign(static_cast<std::size_t>(width) * height, 0u);
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            field[static_cast<std::size_t>(y) * width + x] =
                static_cast<float>((x + y) % 32u) * 0.5f;
            source[static_cast<std::size_t>(y) * width + x] =
                static_cast<uint8_t>((x * 7u + y * 11u) % 200u + 20u);
        }
    }
}

bool testScreenSpaceCommand(uint16_t scene, uint32_t top, uint32_t bottom) {
    Surface surface;
    VoodkaEnhancedRendererOptions config{VK_ENHANCED_RENDERER_TILED, 1, 0,
                                         VK_ENHANCED_FILTER_NEAREST, 1,
                                         VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!expect(configure(config), "screen-space configure failed")) return false;
    if (!expect(vk_enhanced_begin_frame(&surface.frame, surface.worker.get()) == 1,
                "screen-space begin frame failed"))
        return false;
    const uint64_t epoch = vk_enhanced_get_palette_epoch();
    std::vector<float> field;
    std::vector<uint8_t> source;
    fillSceneBuffers(scene, field, source);
    VoodkaWaterSurfaceCommandV1 command =
        makeCommand(field.data(), source.data(), surface.pixels, epoch, scene,
                    VK_WATER_DOMAIN_SCREEN_RECT, 0, static_cast<uint16_t>(top),
                    320, static_cast<uint16_t>(bottom));
    if (!expect(vk_enhanced_submit_water_v1(surface.worker.get(), &command) == 1,
                "screen-space command rejected"))
        return false;
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    uint32_t changed = 0;
    for (uint32_t y = top; y < bottom; ++y)
        for (uint32_t x = 0; x < 320; ++x)
            if (surface.at(x, y) != kBackground) ++changed;
    if (!expect(changed > 0, "screen-space command produced no pixels"))
        return false;
    return expect(surface.guardsIntact(), "screen-space command touched a guard");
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

bool renderPaired(bool withWater, uint16_t scene, uint16_t domain,
                  uint32_t top, uint32_t bottom, uint64_t* hashOut) {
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
        std::vector<float> field;
        std::vector<uint8_t> source;
        fillSceneBuffers(scene, field, source);
        VoodkaWaterSurfaceCommandV1 command = makeCommand(
            field.data(), source.data(), surface.pixels, epoch, scene, domain,
            0, static_cast<uint16_t>(top), 320, static_cast<uint16_t>(bottom));
        if (scene == VK_WATER_SCENE_P5)
            command.flags = VK_WATER_COMMAND_FLAG_REFLECTION;
        if (!expect(vk_enhanced_submit_water_v1(surface.worker.get(), &command) == 1,
                    "capture water command rejected"))
            return false;
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    *hashOut = frameHash(surface);
    return surface.guardsIntact();
}

bool testPairedCaptures() {
    const struct {
        uint16_t scene;
        uint16_t domain;
        uint32_t top;
        uint32_t bottom;
        const char* name;
    } cases[] = {
        {VK_WATER_SCENE_P5, VK_WATER_DOMAIN_WORLD_PATCH, 0, 40, "p5"},
        {VK_WATER_SCENE_P2, VK_WATER_DOMAIN_SCREEN_RECT, 0, 200, "p2"},
        {VK_WATER_SCENE_P7, VK_WATER_DOMAIN_SCREEN_RECT, 0, 200, "p7"},
    };
    for (const auto& item : cases) {
        std::printf("water.enhanced_captures: rendering %s\n", item.name);
        std::fflush(stdout);
        uint64_t exact = 0;
        uint64_t enhanced = 0;
        uint64_t repeat = 0;
        if (!renderPaired(false, item.scene, item.domain, item.top, item.bottom,
                          &exact) ||
            !renderPaired(true, item.scene, item.domain, item.top, item.bottom,
                          &enhanced) ||
            !renderPaired(true, item.scene, item.domain, item.top, item.bottom,
                          &repeat))
            return false;
        if (!expect(exact != enhanced, "enhanced capture did not change the frame"))
            return false;
        if (!expect(enhanced == repeat, "enhanced capture is not deterministic"))
            return false;
        std::printf("water.enhanced_captures: %s exact=%016llx enhanced=%016llx "
                    "repeat=%016llx\n",
                    item.name, static_cast<unsigned long long>(exact),
                    static_cast<unsigned long long>(enhanced),
                    static_cast<unsigned long long>(repeat));
    }
    return true;
}

bool testPresentationRoute() {
    const VoodkaRenderIndexedCompatibilityProfileV1* profile =
        vk_render_get_indexed_compatibility_profile_v1(VK_RENDER_SCENE_P7);
    if (!expect(profile != nullptr, "P7 compatibility profile missing") ||
        !expect((profile->indexed_effect_mask &
                 VK_RENDER_INDEXED_EFFECT_WATER_SIMULATION) != 0,
                "P7 water compatibility flag was cleared"))
        return false;

    Surface surface;
    VoodkaEnhancedRendererOptions config{VK_ENHANCED_RENDERER_TILED, 1, 0,
                                         VK_ENHANCED_FILTER_NEAREST, 1,
                                         VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!expect(configure(config), "route configure failed") ||
        !expect(vk_enhanced_begin_frame(&surface.frame, surface.worker.get()) == 1,
                "route begin frame failed"))
        return false;
    const uint64_t epoch = vk_enhanced_get_palette_epoch();
    std::vector<float> field;
    std::vector<uint8_t> source;
    fillSceneBuffers(VK_WATER_SCENE_P7, field, source);
    VoodkaWaterSurfaceCommandV1 command = makeCommand(
        field.data(), source.data(), surface.pixels, epoch, VK_WATER_SCENE_P7,
        VK_WATER_DOMAIN_SCREEN_RECT, 0, 0, 320, 200);
    if (!expect(vk_enhanced_submit_water_v1(surface.worker.get(), &command) == 1,
                "route water command rejected"))
        return false;
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    const uint32_t route = vk_enhanced_prepare_present_frame_v1(
        surface.pixels, kPitch, g_palette, profile);
    if (!expect(route == VK_ENHANCED_PRESENTATION_ENHANCED_WATER,
                "water frame did not use the enhanced-water route"))
        return false;

    Surface plain;
    if (!expect(vk_enhanced_begin_frame(&plain.frame, plain.worker.get()) == 1,
                "plain begin frame failed"))
        return false;
    vk_enhanced_end_frame(&plain.frame, plain.worker.get());
    const uint32_t plainRoute = vk_enhanced_prepare_present_frame_v1(
        plain.pixels, kPitch, g_palette, profile);
    if (!expect(plainRoute == VK_ENHANCED_PRESENTATION_GEOMETRY ||
                    plainRoute == VK_ENHANCED_PRESENTATION_COMPATIBILITY,
                "non-water frame routing changed"))
        return false;
    std::printf("water.presentation_route: P7 mask retained, water=%u plain=%u\n",
                route, plainRoute);
    return true;
}

bool testWaterFallback() {
    Surface surface;
    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x)
            surface.pixels[static_cast<std::size_t>(y) * kPitch + x] =
                static_cast<uint8_t>((x * 13u + y * 7u) & 0xffu);
    }
    std::vector<uint8_t> expected(kPitch * kHeight);
    std::memcpy(expected.data(), surface.pixels, expected.size());
    uint8_t expectedPalette[768];
    std::memcpy(expectedPalette, g_palette, sizeof expectedPalette);

    VoodkaEnhancedRendererOptions config{VK_ENHANCED_RENDERER_TILED, 1, 0,
                                         VK_ENHANCED_FILTER_NEAREST, 1,
                                         VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!expect(configure(config), "fallback configure failed")) return false;
    if (!expect(vk_enhanced_begin_frame(&surface.frame, surface.worker.get()) == 1,
                "fallback begin frame failed"))
        return false;
    const uint64_t epoch = vk_enhanced_get_palette_epoch();
    std::vector<float> field;
    std::vector<uint8_t> source;
    fillSceneBuffers(VK_WATER_SCENE_P7, field, source);
    VoodkaWaterSurfaceCommandV1 command = makeCommand(
        field.data(), source.data(), surface.pixels, epoch, VK_WATER_SCENE_P7,
        VK_WATER_DOMAIN_SCREEN_RECT, 0, 0, 320, 200);
    vk_enhanced_test_fail_next_water_v1();
    if (!expect(vk_enhanced_submit_water_v1(surface.worker.get(), &command) == 0,
                "faulted water command was accepted"))
        return false;
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    if (!expect(std::memcmp(expected.data(), surface.pixels, expected.size()) == 0,
                "fallback changed the exact indexed frame") ||
        !expect(std::memcmp(expectedPalette, g_palette, sizeof expectedPalette) == 0,
                "fallback changed the palette"))
        return false;
    const VoodkaRenderIndexedCompatibilityProfileV1* profile =
        vk_render_get_indexed_compatibility_profile_v1(VK_RENDER_SCENE_P7);
    const uint32_t route = vk_enhanced_prepare_present_frame_v1(
        surface.pixels, kPitch, g_palette, profile);
    if (!expect(route == VK_ENHANCED_PRESENTATION_COMPATIBILITY,
                "fallback did not hand off the exact frame"))
        return false;
    std::printf("water.exact_fallback: faulted water command preserved exact "
                "frame and palette; route=%u\n", route);
    return true;
}

bool testWaterRuntimeConfig() {
    VoodkaWaterRuntimeConfigV1 invalid{};
    invalid.struct_size = VK_WATER_RUNTIME_CONFIG_V1_SIZE;
    invalid.version = VK_WATER_RUNTIME_CONFIG_VERSION_1;
    invalid.flags = 0xffffu;
    if (!expect(vk_enhanced_configure_water_v1(&invalid) == 0,
                "invalid water flags accepted"))
        return false;
    invalid.flags = VK_WATER_RUNTIME_REFLECTION;
    invalid.fft_resolution = 32;
    if (!expect(vk_enhanced_configure_water_v1(&invalid) == 0,
                "invalid FFT resolution accepted"))
        return false;
    VoodkaWaterRuntimeConfigV1 restored{
        VK_WATER_RUNTIME_CONFIG_V1_SIZE, VK_WATER_RUNTIME_CONFIG_VERSION_1,
        VK_WATER_RUNTIME_REFLECTION | VK_WATER_RUNTIME_CAUSTICS, 0, 0};
    if (!expect(vk_enhanced_configure_water_v1(&restored) == 1,
                "valid water config rejected"))
        return false;
    VoodkaWaterRuntimeConfigV1 actual{};
    if (!expect(vk_enhanced_water_config_v1(&actual) == 1 &&
                    actual.flags == restored.flags &&
                    actual.fft_resolution == 0,
                "water config getter mismatch"))
        return false;
    std::printf("water.surface_command: runtime water config validation passed\n");
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    const bool captures = argc > 1 && std::strcmp(argv[1], "--captures") == 0;
    const bool routing = argc > 1 && std::strcmp(argv[1], "--routing") == 0;
    const bool fault = argc > 1 && std::strcmp(argv[1], "--fault") == 0;
    for (uint32_t i = 0; i < 256; ++i) {
        g_palette[i * 3u] = static_cast<uint8_t>(i % 64u);
        g_palette[i * 3u + 1u] = static_cast<uint8_t>((i * 17u) % 64u);
        g_palette[i * 3u + 2u] = static_cast<uint8_t>((i * 31u) % 64u);
    }
    if (!testWaterRuntimeConfig()) return 1;
    if (captures) return testPairedCaptures() ? 0 : 1;
    if (routing) return testPresentationRoute() ? 0 : 1;
    if (fault) return testWaterFallback() ? 0 : 1;
    if (!testTiledWaterCommand()) return 1;
    if (!testScreenSpaceCommand(VK_WATER_SCENE_P2, 0, 200)) return 1;
    if (!testScreenSpaceCommand(VK_WATER_SCENE_P7, 0, 200)) return 1;
    if (!testInvalidAndExactOptOut()) return 1;
    std::printf("water.surface_command: tiled P5 water command wrote nonzero "
                "pixels with guards intact; exact opt-out unchanged\n");
    return 0;
}
