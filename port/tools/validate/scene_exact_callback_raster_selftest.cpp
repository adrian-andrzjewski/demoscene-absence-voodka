#include "render_state.h"
#include "textured_triangle_raster_abi.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

extern "C" void vk_p1_draw_triangle(VoodkaRenderWorkerContext*,
                                      const VoodkaRenderTriangle*,
                                      const VoodkaRenderMaterial*);
extern "C" void vk_p4_draw_triangle(VoodkaRenderWorkerContext*,
                                      const VoodkaRenderTriangle*,
                                      const VoodkaRenderMaterial*);
extern "C" void vk_p3_draw_triangle(VoodkaRenderWorkerContext*,
                                      const VoodkaRenderTriangle*,
                                      const VoodkaRenderMaterial*);
extern "C" void vk_p8_draw_triangle(VoodkaRenderWorkerContext*,
                                      const VoodkaRenderTriangle*,
                                      const VoodkaRenderMaterial*);
extern "C" void vk_tm_face(VoodkaRenderWorkerContext*,
                            const VoodkaRenderTriangle*,
                            const VoodkaRenderMaterial*);
extern "C" void vk_processorek_nevosolek_draw_triangle(
    const DemoP4RasterTriangleArgsV1*);
extern "C" void p3_exact_face_kernel(VoodkaRenderWorkerContext*,
                                      const VoodkaRenderTriangle*,
                                      const VoodkaRenderMaterial*);
extern "C" void test_p8_exact_face_kernel_direct(
    VoodkaRenderWorkerContext*, const VoodkaRenderTriangle*,
    const VoodkaRenderMaterial*);

namespace {

constexpr uint32_t kWidth = VK_RENDER_WIDTH;
constexpr uint32_t kHeight = VK_RENDER_HEIGHT;
constexpr uint32_t kPitch = VK_RENDER_PITCH;
constexpr size_t kGuardBytes = 64;
constexpr uint8_t kGuardValue = 0xa5;
constexpr uint8_t kBackground = 0x5a;

struct Target {
    std::vector<uint8_t> storage = std::vector<uint8_t>(
        kGuardBytes + static_cast<size_t>(kPitch) * kHeight + kGuardBytes,
        kGuardValue);

    uint8_t* pixels() { return storage.data() + kGuardBytes; }
    const uint8_t* pixels() const { return storage.data() + kGuardBytes; }

    void clear() {
        std::fill_n(pixels(), static_cast<size_t>(kPitch) * kHeight,
                    kBackground);
    }

    bool guardsIntact() const {
        return std::all_of(storage.begin(), storage.begin() + kGuardBytes,
                           [](uint8_t value) { return value == kGuardValue; }) &&
               std::all_of(storage.end() - kGuardBytes, storage.end(),
                           [](uint8_t value) { return value == kGuardValue; });
    }
};

struct RenderContext {
    Target target;
    VoodkaRenderFrameContext frame{};
    std::unique_ptr<VoodkaRenderWorkerContext> worker =
        std::make_unique<VoodkaRenderWorkerContext>();

    RenderContext() {
        target.clear();
        frame.backbuffer = static_cast<uint64_t>(
            reinterpret_cast<uintptr_t>(target.pixels()));
        frame.current_target = frame.backbuffer;
        frame.width = kWidth;
        frame.height = kHeight;
        frame.pitch = kPitch;
        worker->frame = &frame;
        worker->scratch_bytes = VK_RENDER_WORKER_SCRATCH_BYTES;
    }
};

uint32_t packedUv88(uint16_t u, uint16_t v) {
    return (static_cast<uint32_t>(u) << 16u) | v;
}

bool compareP1AdapterToKernel(
    const VoodkaRenderTriangle& triangle,
    const VoodkaRenderMaterial& material) {
    RenderContext direct;
    RenderContext adapted;
    vk_tm_face(direct.worker.get(), &triangle, &material);
    vk_p1_draw_triangle(adapted.worker.get(), &triangle, &material);
    const bool matches = direct.target.storage == adapted.target.storage;
    const bool coveredPixels = std::any_of(
        direct.target.pixels(), direct.target.pixels() +
            static_cast<size_t>(kPitch) * kHeight,
        [](uint8_t value) { return value != kBackground; });
    return matches && coveredPixels && direct.target.guardsIntact() &&
           adapted.target.guardsIntact();
}

bool compareP4AdapterToKernel(
    const VoodkaRenderTriangle& triangle,
    const VoodkaRenderMaterial& material) {
    RenderContext direct;
    RenderContext adapted;
    const DemoP4RasterTriangleArgsV1 args{
        {triangle.xy[0], triangle.xy[1], triangle.xy[2], triangle.xy[3],
         triangle.xy[4], triangle.xy[5]},
        {triangle.attr0[0], triangle.attr0[1], triangle.attr0[2]},
        material.texture0, direct.target.pixels(), material.color_offset};
    vk_processorek_nevosolek_draw_triangle(&args);
    vk_p4_draw_triangle(adapted.worker.get(), &triangle, &material);
    const bool matches = direct.target.storage == adapted.target.storage;
    const bool coveredPixels = std::any_of(
        direct.target.pixels(), direct.target.pixels() +
            static_cast<size_t>(kPitch) * kHeight,
        [](uint8_t value) { return value != kBackground; });
    return matches && coveredPixels && direct.target.guardsIntact() &&
           adapted.target.guardsIntact();
}

bool compareP3AdapterToKernel(
    const VoodkaRenderTriangle& triangle,
    const VoodkaRenderMaterial& material) {
    RenderContext direct;
    RenderContext adapted;
    VoodkaRenderTriangle directTriangle = triangle;
    VoodkaRenderTriangle adaptedTriangle = triangle;
    p3_exact_face_kernel(direct.worker.get(), &directTriangle, &material);
    vk_p3_draw_triangle(adapted.worker.get(), &adaptedTriangle, &material);
    const bool matches = direct.target.storage == adapted.target.storage;
    const bool coveredPixels = std::any_of(
        direct.target.pixels(), direct.target.pixels() +
            static_cast<size_t>(kPitch) * kHeight,
        [](uint8_t value) { return value != kBackground; });
    const bool adapterPreservedInput =
        std::memcmp(&adaptedTriangle, &triangle, sizeof(triangle)) == 0;
    return matches && coveredPixels && adapterPreservedInput &&
           direct.target.guardsIntact() && adapted.target.guardsIntact();
}

bool compareP8AdapterToKernel(
    const VoodkaRenderTriangle& triangle,
    const VoodkaRenderMaterial& material) {
    RenderContext direct;
    RenderContext adapted;
    test_p8_exact_face_kernel_direct(
        direct.worker.get(), &triangle, &material);
    vk_p8_draw_triangle(adapted.worker.get(), &triangle, &material);
    const bool matches = direct.target.storage == adapted.target.storage;
    const bool coveredPixels = std::any_of(
        direct.target.pixels(), direct.target.pixels() +
            static_cast<size_t>(kPitch) * kHeight,
        [](uint8_t value) { return value != kBackground; });
    return matches && coveredPixels && direct.target.guardsIntact() &&
           adapted.target.guardsIntact();
}

} // namespace

int main() {
    std::array<uint8_t, 256u * 256u> texture{};
    std::array<uint8_t, 256u * 256u> secondTexture{};
    for (size_t i = 0; i < texture.size(); ++i)
        texture[i] = static_cast<uint8_t>((i * 73u + i / 256u * 19u + 11u) &
                                          0xffu);
    for (size_t i = 0; i < secondTexture.size(); ++i)
        secondTexture[i] = static_cast<uint8_t>(
            (i * 29u + i / 256u * 47u + 83u) & 0xffu);

    VoodkaRenderMaterial material{};
    material.texture0 = texture.data();
    material.texture1 = secondTexture.data();
    material.kind = 1;
    material.color_offset = 41;

    VoodkaRenderTriangle triangle{};
    triangle.xy[0] = 10;
    triangle.xy[1] = 10;
    triangle.xy[2] = 100;
    triangle.xy[3] = 10;
    triangle.xy[4] = 50;
    triangle.xy[5] = 80;
    triangle.attr0[0] = packedUv88(0x1000, 0x2000);
    triangle.attr0[1] = packedUv88(0x5000, 0x6000);
    triangle.attr0[2] = packedUv88(0x1000, 0x2000);
    triangle.attr1[0] = packedUv88(0x3000, 0x1000);
    triangle.attr1[1] = packedUv88(0x7000, 0x4000);
    triangle.attr1[2] = packedUv88(0x2000, 0x6000);
    triangle.material_index = 0;
    triangle.flags = 1;

    const VoodkaRenderTriangle originalTriangle = triangle;
    const VoodkaRenderMaterial originalMaterial = material;
    const bool p1Matches = compareP1AdapterToKernel(triangle, material);
    const bool p3Matches = compareP3AdapterToKernel(triangle, material);
    const bool p4Matches = compareP4AdapterToKernel(triangle, material);
    const bool p8Matches = compareP8AdapterToKernel(triangle, material);
    const bool inputsPreserved =
        std::memcmp(&triangle, &originalTriangle, sizeof(triangle)) == 0 &&
        std::memcmp(&material, &originalMaterial, sizeof(material)) == 0;

    if (!p1Matches || !p3Matches || !p4Matches || !p8Matches ||
        !inputsPreserved) {
        std::fprintf(stderr,
                     "P1: %s; P3: %s; P4: %s; P8: %s; immutable inputs: %s\n",
                     p1Matches ? "PASS" : "FAIL",
                     p3Matches ? "PASS" : "FAIL",
                     p4Matches ? "PASS" : "FAIL",
                     p8Matches ? "PASS" : "FAIL",
                     inputsPreserved ? "PASS" : "FAIL");
        return 1;
    }
    std::puts("P1/P3/P4/P8 production exact callback adapters match direct raster output and preserve their input records");
    return 0;
}
