#include "render_state.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" void vk_p1_draw_triangle(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* triangle,
    const VoodkaRenderMaterial* material);
extern "C" void vk_p3_draw_triangle(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* triangle,
    const VoodkaRenderMaterial* material);
extern "C" void vk_p4_draw_triangle(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* triangle,
    const VoodkaRenderMaterial* material);
extern "C" void vk_p8_draw_triangle(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* triangle,
    const VoodkaRenderMaterial* material);

namespace {

constexpr std::size_t kTargetBytes = VK_RENDER_PITCH * VK_RENDER_HEIGHT;
constexpr std::uint8_t kScratchSentinel = 0xA5;

struct P4DrawArgs {
    std::int32_t xy[6];
    std::uint32_t attr0[3];
    std::uint32_t padding;
    const std::uint8_t* texture0;
    std::uint8_t* target;
    std::uint32_t color_offset;
    std::uint32_t reserved;
};

static_assert(sizeof(P4DrawArgs) == 64);
static_assert(offsetof(P4DrawArgs, texture0) == 40);
static_assert(offsetof(P4DrawArgs, target) == 48);
static_assert(offsetof(P4DrawArgs, color_offset) == 56);

VoodkaRenderWorkerContext g_worker{};
VoodkaRenderFrameContext g_frame{};
std::array<std::uint8_t, kTargetBytes> g_target{};
std::array<std::uint8_t, 64> g_texture{};
VoodkaRenderTriangle g_expected_triangle{};
VoodkaRenderMaterial g_expected_material{};
unsigned g_p1_calls = 0;
unsigned g_p3_calls = 0;
unsigned g_p4_calls = 0;
unsigned g_p8_calls = 0;
bool g_callback_arguments_match = true;

bool expect(bool condition, const char* message) {
    if (condition) return true;
    std::fprintf(stderr, "FAIL: %s\n", message);
    return false;
}

bool recordsMatchInWorkerScratch(VoodkaRenderWorkerContext* worker,
                                 const VoodkaRenderTriangle* triangle,
                                 const VoodkaRenderMaterial* material) {
    if (worker != &g_worker || !triangle || !material) return false;
    const std::uintptr_t scratch_begin =
        reinterpret_cast<std::uintptr_t>(worker->scratch);
    const std::uintptr_t scratch_end =
        scratch_begin + sizeof(worker->scratch);
    const std::uintptr_t triangle_begin =
        reinterpret_cast<std::uintptr_t>(triangle);
    const std::uintptr_t material_begin =
        reinterpret_cast<std::uintptr_t>(material);
    const bool triangle_in_scratch = triangle_begin >= scratch_begin &&
        triangle_begin + sizeof(*triangle) <= scratch_end;
    const bool material_in_scratch = material_begin >= scratch_begin &&
        material_begin + sizeof(*material) <= scratch_end;
    const bool records_do_not_overlap =
        triangle_begin + sizeof(*triangle) <= material_begin ||
        material_begin + sizeof(*material) <= triangle_begin;
    return triangle_in_scratch && material_in_scratch &&
        records_do_not_overlap &&
        std::memcmp(triangle, &g_expected_triangle, sizeof(*triangle)) == 0 &&
        std::memcmp(material, &g_expected_material, sizeof(*material)) == 0;
}

void resetWorker() {
    std::memset(&g_worker, 0, sizeof(g_worker));
    g_worker.frame = &g_frame;
    g_worker.scratch_bytes = VK_RENDER_WORKER_SCRATCH_BYTES;
    std::memset(g_worker.scratch, kScratchSentinel,
                sizeof(g_worker.scratch));
}

VoodkaRenderTriangle makeTriangle(std::int32_t y) {
    VoodkaRenderTriangle triangle{};
    triangle.xy[0] = 0x01020304;
    triangle.xy[1] = y;
    triangle.xy[2] = 0x11121314;
    triangle.xy[3] = y;
    triangle.xy[4] = 0x21222324;
    triangle.xy[5] = y;
    triangle.attr0[0] = 0x31323334u;
    triangle.attr0[1] = 0x41424344u;
    triangle.attr0[2] = 0x51525354u;
    triangle.attr1[0] = 0x61626364u;
    triangle.attr1[1] = 0x71727374u;
    triangle.attr1[2] = 0x81828384u;
    triangle.material_index = 0x12345678u;
    triangle.raster_kind = 0x23456789u;
    triangle.draw_sequence = 0x3456789Au;
    triangle.flags = 0x456789ABu;
    return triangle;
}

VoodkaRenderMaterial makeMaterial() {
    VoodkaRenderMaterial material{};
    material.texture0 = g_texture.data();
    material.texture1 = g_target.data();
    material.lookup = g_texture.data() + 8;
    material.kind = 0x10203040u;
    material.flags = 0x20304050u;
    material.shade_offset = 0x30405060u;
    material.color_offset = 0x40506070u;
    material.reserved = 0x50607080u;
    return material;
}

bool testP1() {
    resetWorker();
    g_expected_triangle = makeTriangle(250);
    g_expected_material = makeMaterial();
    const VoodkaRenderTriangle input_triangle = g_expected_triangle;
    g_p1_calls = 0;
    g_callback_arguments_match = true;
    vk_p1_draw_triangle(&g_worker, &g_expected_triangle,
                        &g_expected_material);
    return expect(g_p1_calls == 1, "P1 callback dispatched exactly once") &&
           expect(g_callback_arguments_match,
                  "P1 adapter passed intact worker-owned triangle/material") &&
           expect(std::memcmp(&g_expected_triangle,
                              &input_triangle,
                              sizeof(g_expected_triangle)) == 0,
                  "P1 adapter did not mutate the immutable command");
}

bool testP3() {
    resetWorker();
    g_expected_triangle = makeTriangle(250);
    g_expected_material = makeMaterial();
    const VoodkaRenderTriangle input_triangle = g_expected_triangle;
    g_p3_calls = 0;
    g_callback_arguments_match = true;
    vk_p3_draw_triangle(&g_worker, &g_expected_triangle,
                        &g_expected_material);
    return expect(g_p3_calls == 1, "P3 raster boundary called exactly once") &&
           expect(g_callback_arguments_match,
                  "P3 adapter passed intact worker-owned triangle/material") &&
           expect(std::memcmp(&g_expected_triangle, &input_triangle,
                              sizeof(input_triangle)) == 0,
                  "P3 adapter preserved the immutable command");
}

bool testP4() {
    resetWorker();
    g_expected_triangle = makeTriangle(250);
    g_expected_material = makeMaterial();
    const VoodkaRenderTriangle input_triangle = g_expected_triangle;
    const VoodkaRenderMaterial input_material = g_expected_material;
    g_p4_calls = 0;
    g_callback_arguments_match = true;
    vk_p4_draw_triangle(&g_worker, &g_expected_triangle,
                        &g_expected_material);
    return expect(g_p4_calls == 1,
                  "P4 callback dispatched exactly once") &&
           expect(g_callback_arguments_match,
                  "P4 adapter built the established draw argument record") &&
           expect(std::memcmp(&g_expected_triangle, &input_triangle,
                              sizeof(input_triangle)) == 0 &&
                  std::memcmp(&g_expected_material, &input_material,
                              sizeof(input_material)) == 0,
                  "P4 adapter preserved its immutable input records");
}

bool testP8() {
    resetWorker();
    g_expected_triangle = makeTriangle(250);
    g_expected_material = makeMaterial();
    g_p8_calls = 0;
    g_callback_arguments_match = true;
    const VoodkaRenderTriangle input_triangle = g_expected_triangle;
    vk_p8_draw_triangle(&g_worker, &g_expected_triangle,
                        &g_expected_material);
    return expect(g_p8_calls == 1, "P8 raster boundary called exactly once") &&
           expect(g_callback_arguments_match,
                  "P8 adapter passed intact worker-owned triangle/material") &&
           expect(std::memcmp(&g_expected_triangle, &input_triangle,
                              sizeof(input_triangle)) == 0,
                  "P8 adapter preserved the immutable command");
}

} // namespace

extern "C" void vk_tm_face(VoodkaRenderWorkerContext* worker,
                            const VoodkaRenderTriangle* triangle,
                            const VoodkaRenderMaterial* material) {
    ++g_p1_calls;
    g_callback_arguments_match =
        recordsMatchInWorkerScratch(worker, triangle, material);
}

extern "C" void p3_exact_face_kernel(VoodkaRenderWorkerContext* worker,
                                    const VoodkaRenderTriangle* triangle,
                                    const VoodkaRenderMaterial* material) {
    ++g_p3_calls;
    g_callback_arguments_match =
        recordsMatchInWorkerScratch(worker, triangle, material);
}

extern "C" void p8_exact_face_kernel(VoodkaRenderWorkerContext* worker,
                                    const VoodkaRenderTriangle* triangle,
                                    const VoodkaRenderMaterial* material) {
    ++g_p8_calls;
    g_callback_arguments_match =
        recordsMatchInWorkerScratch(worker, triangle, material);
}

extern "C" void vk_processorek_nevosolek_draw_triangle(
    const P4DrawArgs* args) {
    ++g_p4_calls;
    if (!args) {
        g_callback_arguments_match = false;
        return;
    }
    const std::uintptr_t scratch_begin =
        reinterpret_cast<std::uintptr_t>(g_worker.scratch);
    const std::uintptr_t scratch_end =
        scratch_begin + sizeof(g_worker.scratch);
    const std::uintptr_t args_begin = reinterpret_cast<std::uintptr_t>(args);
    g_callback_arguments_match =
        args_begin >= scratch_begin &&
        args_begin + sizeof(*args) <= scratch_end &&
        std::memcmp(args->xy, g_expected_triangle.xy,
                    sizeof(args->xy)) == 0 &&
        std::memcmp(args->attr0, g_expected_triangle.attr0,
                    sizeof(args->attr0)) == 0 &&
        args->texture0 == g_expected_material.texture0 &&
        args->target == reinterpret_cast<std::uint8_t*>(
                            g_frame.current_target) &&
        args->color_offset == g_expected_material.color_offset;
}

int main() {
    g_frame.current_target = reinterpret_cast<std::uint64_t>(g_target.data());
    g_frame.width = VK_RENDER_WIDTH;
    g_frame.height = VK_RENDER_HEIGHT;
    g_frame.pitch = VK_RENDER_PITCH;
    g_worker.frame = &g_frame;

    bool ok = true;
    ok &= testP1();
    ok &= testP3();
    ok &= testP4();
    ok &= testP8();
    return ok ? 0 : 1;
}
