// Deterministic exactness checks for the scalar/AVX2 CPU renderer kernels.
#include "cpu_renderer.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C" void vk_make_camera_matrix(int ax, int ay, int az);
extern "C" int32_t cam_matrix[16];
extern "C" int32_t cam_cameraX, cam_cameraY, cam_cameraZ;
extern "C" uint32_t vk_simd_transform_enabled;
extern "C" uint32_t vk_simd_visibility_enabled;
extern "C" uint32_t vk_simd_p7_mix_enabled;

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 200;
constexpr int kVertices = 64;
constexpr int kMixBytes = 160 * 100;
constexpr uint8_t kGuard = 0xD7;

uint32_t g_rng = 0x92d68ca2u;

uint32_t nextRandom() {
    g_rng = g_rng * 1664525u + 1013904223u;
    return g_rng;
}

int32_t signedBits(uint32_t value) {
    int32_t result;
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

int32_t wrapAdd(int32_t a, int32_t b) {
    return signedBits(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

int32_t wrapSub(int32_t a, int32_t b) {
    return signedBits(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

int32_t productShift15(int32_t a, int32_t b) {
    const int64_t product = static_cast<int64_t>(a) * b;
    return signedBits(static_cast<uint32_t>(static_cast<uint64_t>(product) >> 15));
}

uint32_t crc32(const uint8_t* data, size_t size, uint32_t crc = 0xFFFFFFFFu) {
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return crc;
}

int failures = 0;

void fail(const char* message) {
    if (failures < 20) std::printf("FAIL %s\n", message);
    ++failures;
}

bool checkDispatchSelector() {
    constexpr uint32_t kAvxOs = (1u << 27) | (1u << 28);
    constexpr uint32_t kAvx2 = 1u << 5;
    const uint32_t capable[4] = {7, kAvxOs, kAvx2, 6};
    const uint32_t noLeaf7[4] = {6, kAvxOs, kAvx2, 6};
    const uint32_t noOsxsave[4] = {7, 1u << 28, kAvx2, 6};
    const uint32_t noAvx[4] = {7, 1u << 27, kAvx2, 6};
    const uint32_t noAvx2[4] = {7, kAvxOs, 0, 6};
    const uint32_t noXmm[4] = {7, kAvxOs, kAvx2, 4};
    const uint32_t noYmm[4] = {7, kAvxOs, kAvx2, 2};
    const uint32_t* invalid[] = {noLeaf7, noOsxsave, noAvx, noAvx2, noXmm, noYmm};
    if (!vk_simd_supports_avx2(capable)) fail("capable AVX2 feature record rejected");
    for (const auto* features : invalid)
        if (vk_simd_supports_avx2(features)) fail("incomplete AVX2 feature record accepted");

    int selected = -1;
    if (vk_simd_choose_backend(VK_CPU_RENDERER_AUTO, capable, &selected) != 0 || selected != 1)
        fail("auto selector did not choose AVX2");
    if (vk_simd_choose_backend(VK_CPU_RENDERER_AUTO, noAvx2, &selected) != 0 || selected != 0)
        fail("auto selector did not fall back to scalar");
    if (vk_simd_choose_backend(VK_CPU_RENDERER_SCALAR, capable, &selected) != 0 || selected != 0)
        fail("scalar selector did not stay scalar");
    if (vk_simd_choose_backend(VK_CPU_RENDERER_AVX2, noYmm, &selected) != VK_CPU_RENDERER_UNAVAILABLE)
        fail("forced AVX2 did not reject disabled OS YMM state");
    if (vk_simd_choose_backend(3, capable, &selected) != VK_CPU_RENDERER_INVALID_REQUEST)
        fail("invalid backend request was accepted");
    return failures == 0;
}

void checkTransformAndVisibility(bool checkAvx2) {
    g_rng = 0x4f1bbcdcu;
    for (int count = 0; count <= 37; ++count) {
        vk_make_camera_matrix(static_cast<int>(nextRandom() & 1023),
                             static_cast<int>(nextRandom() & 1023),
                             static_cast<int>(nextRandom() & 1023));
        cam_cameraX = signedBits(nextRandom());
        cam_cameraY = signedBits(nextRandom());
        cam_cameraZ = signedBits(nextRandom());

        std::vector<uint8_t> sourceBytes(static_cast<size_t>(count) * 12 + 40, 0xA1);
        std::vector<uint8_t> scalarBytes(sourceBytes.size(), 0xA1);
        std::vector<uint8_t> avxBytes(sourceBytes.size(), 0xA1);
        auto* source = reinterpret_cast<int32_t*>(sourceBytes.data() + 4);
        auto* scalar = reinterpret_cast<int32_t*>(scalarBytes.data() + 4);
        auto* avx = reinterpret_cast<int32_t*>(avxBytes.data() + 4);
        for (int i = 0; i < count * 3; ++i) source[i] = signedBits(nextRandom());
        std::memcpy(scalar, source, static_cast<size_t>(count) * 12);
        std::memcpy(avx, source, static_cast<size_t>(count) * 12);
        vk_transform_scalar(scalar, count);
        if (checkAvx2) {
            vk_transform_avx2(avx, count);
            if (std::memcmp(scalarBytes.data(), avxBytes.data(), scalarBytes.size()) != 0) {
                fail("vk_transform AVX2 mismatch or guard write");
                for (int i = 0; i < count * 3; ++i) {
                    if (scalar[i] != avx[i]) {
                        std::printf("  count=%d dword=%d scalar=%08x avx2=%08x\n",
                                    count, i, static_cast<uint32_t>(scalar[i]),
                                    static_cast<uint32_t>(avx[i]));
                        break;
                    }
                }
            }
        }

        std::vector<int32_t> zetScalar(static_cast<size_t>(count) + 4, 0x5a5a5a5a);
        std::vector<int32_t> zetAvx(static_cast<size_t>(count) + 4, 0x5a5a5a5a);
        std::vector<uint8_t> visScalar(static_cast<size_t>(count) + 8, 0xB6);
        std::vector<uint8_t> visAvx(static_cast<size_t>(count) + 8, 0xB6);
        vk_calc_visibility_scalar(source, count, zetScalar.data() + 2, visScalar.data() + 3);
        if (checkAvx2) {
            vk_calc_visibility_avx2(source, count, zetAvx.data() + 2, visAvx.data() + 3);
            if (zetScalar != zetAvx || visScalar != visAvx)
                fail("vk_calc_visibility AVX2 mismatch or guard write");
        }

        for (int i = 0; i < count; ++i) {
            const int32_t x = wrapSub(source[i * 3], cam_cameraX);
            const int32_t y = wrapSub(source[i * 3 + 1], cam_cameraY);
            const int32_t z = wrapSub(source[i * 3 + 2], cam_cameraZ);
            const int32_t expected = wrapAdd(
                wrapAdd(productShift15(x, cam_matrix[2]),
                        productShift15(y, cam_matrix[6])),
                productShift15(z, cam_matrix[10]));
            if (zetScalar[static_cast<size_t>(i) + 2] != expected ||
                visScalar[static_cast<size_t>(i) + 3] != static_cast<uint8_t>(expected >= 1))
                fail("visibility scalar diverges from independent 32-bit-wrap oracle");
        }
    }
}

void checkP7Mix(bool checkAvx2) {
    g_rng = 0x7ab619e3u;
    for (uint32_t count = 0; count <= 129; ++count) {
        std::vector<uint8_t> overlay(count + 64, 0x11);
        std::vector<uint8_t> base(count + 64, 0x22);
        std::vector<uint8_t> scalar(count + 64, kGuard);
        std::vector<uint8_t> avx(count + 64, kGuard);
        for (uint32_t i = 0; i < count; ++i) {
            overlay[i + 7] = static_cast<uint8_t>(nextRandom());
            base[i + 11] = static_cast<uint8_t>(nextRandom());
        }
        vk_p7_mix_scalar(scalar.data() + 5, overlay.data() + 7,
                         base.data() + 11, count);
        if (checkAvx2) {
            vk_p7_mix_avx2(avx.data() + 5, overlay.data() + 7,
                           base.data() + 11, count);
            if (scalar != avx) fail("P7 AVX2 mix mismatch or guard write");
        }
    }
    std::vector<uint8_t> overlay(kMixBytes), base(kMixBytes), scalar(kMixBytes), avx(kMixBytes);
    for (int i = 0; i < kMixBytes; ++i) {
        overlay[i] = static_cast<uint8_t>((i % 13) == 0 ? 0 : nextRandom());
        base[i] = static_cast<uint8_t>(nextRandom());
    }
    vk_p7_mix_scalar(scalar.data(), overlay.data(), base.data(), kMixBytes);
    if (checkAvx2) {
        vk_p7_mix_avx2(avx.data(), overlay.data(), base.data(), kMixBytes);
        if (scalar != avx) fail("P7 production-size AVX2 mix mismatch");
    }
}

std::array<uint32_t, 8> replay(int backend) {
    vk_simd_set_backend_for_test(backend);
    std::array<uint32_t, 8> hashes{};
    std::array<int32_t, kVertices * 3> vertices{};
    std::array<int32_t, kVertices * 3> transformed{};
    std::array<int32_t, kVertices> depth{};
    std::array<uint8_t, kVertices> visible{};
    std::array<uint8_t, kMixBytes> overlay{}, base{}, mixed{};
    std::array<uint8_t, kWidth * kHeight> framebuffer{};
    std::array<uint8_t, 768> palette{};
    g_rng = 0x14a66c31u;

    for (int frame = 0; frame < static_cast<int>(hashes.size()); ++frame) {
        vk_make_camera_matrix(71 + frame * 37, 131 + frame * 19, 257 + frame * 11);
        cam_cameraX = frame * 173 - 401;
        cam_cameraY = 215 - frame * 71;
        cam_cameraZ = frame * 113 - 327;
        for (auto& value : vertices) value = signedBits(nextRandom());
        transformed = vertices;
        vk_transform(transformed.data(), kVertices);
        vk_calc_visibility(transformed.data(), kVertices, depth.data(), visible.data());

        for (int i = 0; i < kMixBytes; ++i) {
            const int vertex = (i * 17 + frame * 11) % kVertices;
            base[i] = static_cast<uint8_t>((static_cast<uint32_t>(depth[vertex]) + i + frame) & 255u);
            overlay[i] = ((i + frame) % 19 == 0)
                ? static_cast<uint8_t>(((i * 7 + frame) % 255) + 1) : 0;
        }
        vk_p7_mix(mixed.data(), overlay.data(), base.data(), kMixBytes);

        for (int pixel = 0; pixel < kWidth * kHeight; ++pixel) {
            const int vertex = (pixel * 13 + frame * 23) % kVertices;
            const int channel = pixel % 3;
            const uint8_t value = static_cast<uint8_t>(
                static_cast<uint32_t>(transformed[vertex * 3 + channel]) +
                mixed[(pixel * 29 + vertex) % kMixBytes] + pixel + frame);
            framebuffer[pixel] = visible[vertex] ? value : static_cast<uint8_t>((pixel + frame) & 255);
        }
        for (int i = 0; i < static_cast<int>(palette.size()); ++i)
            palette[i] = static_cast<uint8_t>((i * 37 + frame * 53 + (i >> 3)) & 255);
        uint32_t crc = crc32(framebuffer.data(), framebuffer.size());
        crc = crc32(palette.data(), palette.size(), crc) ^ 0xFFFFFFFFu;
        hashes[frame] = crc;
    }
    return hashes;
}

}  // namespace

int main() {
    checkDispatchSelector();
    if (failures != 0) return 1;

    checkTransformAndVisibility(false);
    if (failures != 0) return 1;
    checkP7Mix(false);
    if (failures != 0) return 1;

    const int autoBackend = vk_simd_init(VK_CPU_RENDERER_AUTO);
    if (autoBackend < 0) fail("auto backend initialization failed");
    if (autoBackend == 1 &&
        (vk_simd_transform_enabled != 0 || vk_simd_visibility_enabled != 0 ||
         vk_simd_p7_mix_enabled != 1))
        fail("auto policy must promote only the measured P7 mix kernel");
    if (autoBackend == 0 &&
        (vk_simd_transform_enabled != 0 || vk_simd_visibility_enabled != 0 ||
         vk_simd_p7_mix_enabled != 0))
        fail("scalar auto fallback enabled a SIMD kernel");
    if (vk_simd_init(VK_CPU_RENDERER_SCALAR) != 0 ||
        vk_simd_transform_enabled || vk_simd_visibility_enabled || vk_simd_p7_mix_enabled)
        fail("forced scalar request enabled a SIMD kernel");
    if (failures != 0) return 1;

    const int avx2 = vk_simd_init(VK_CPU_RENDERER_AVX2);
    if (avx2 != 1) {
        if (avx2 != -2) {
            fail("forced AVX2 returned an unexpected status");
            return 1;
        }
        std::printf("cpu_renderer.crosscheck: scalar/oracle checks passed; AVX2 unavailable, SIMD checks skipped\n");
        return 77;
    }
    if (vk_simd_transform_enabled != 1 || vk_simd_visibility_enabled != 1 ||
        vk_simd_p7_mix_enabled != 1)
        fail("forced AVX2 request did not enable all candidate kernels");
    checkTransformAndVisibility(true);
    checkP7Mix(true);
    if (failures != 0) return 1;
    const auto scalarHashes = replay(0);
    const auto avxHashes = replay(1);
    for (size_t i = 0; i < scalarHashes.size(); ++i) {
        std::printf("frame %zu crc scalar=%08x avx2=%08x\n", i,
                    scalarHashes[i], avxHashes[i]);
        if (scalarHashes[i] != avxHashes[i]) fail("deterministic framebuffer+palette checksum mismatch");
    }
    vk_simd_set_backend_for_test(0);
    if (failures == 0) {
        std::printf("cpu_renderer.crosscheck: OK\n");
        return 0;
    }
    std::printf("cpu_renderer.crosscheck: %d failure(s)\n", failures);
    return 1;
}
