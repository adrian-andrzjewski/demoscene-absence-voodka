// Release-only paired QPC benchmark for scalar and AVX2 renderer kernels.
#include "cpu_renderer.h"
#include "p7_mix.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

extern "C" void vk_make_camera_matrix(int ax, int ay, int az);
extern "C" int32_t cam_cameraX, cam_cameraY, cam_cameraZ;

namespace {

volatile uint32_t g_sink = 0;
LARGE_INTEGER g_frequency{};

struct Samples {
    std::array<double, 7> scalar{};
    std::array<double, 7> avx2{};
};

double median(std::array<double, 7> values) {
    std::sort(values.begin(), values.end());
    return values[3];
}

double mad(const std::array<double, 7>& values, double center) {
    std::array<double, 7> deviations{};
    for (size_t i = 0; i < values.size(); ++i)
        deviations[i] = values[i] > center ? values[i] - center : center - values[i];
    return median(deviations);
}

template <typename Fn>
double measure(Fn&& fn) {
    LARGE_INTEGER start{}, stop{};
    QueryPerformanceCounter(&start);
    fn();
    QueryPerformanceCounter(&stop);
    return static_cast<double>(stop.QuadPart - start.QuadPart) * 1.0e9 /
           static_cast<double>(g_frequency.QuadPart);
}

void printResult(const char* name, int count, const Samples& samples, double itemsPerCall) {
    const double scalar = median(samples.scalar);
    const double avx2 = median(samples.avx2);
    const double scalarMad = mad(samples.scalar, scalar);
    const double avxMad = mad(samples.avx2, avx2);
    std::array<double, 7> pairedSpeedups{};
    for (size_t i = 0; i < pairedSpeedups.size(); ++i)
        pairedSpeedups[i] = samples.scalar[i] / samples.avx2[i];
    const double speedup = median(pairedSpeedups);
    const double speedupMad = mad(pairedSpeedups, speedup);
    std::printf("%-12s n=%5d scalar=%7.3f avx2=%7.3f ns/item  paired speedup=%5.2fx MAD=%4.1f%% (time MAD=%4.1f%%/%4.1f%%)\n",
        name, count, scalar / itemsPerCall, avx2 / itemsPerCall,
        speedup, speedup > 0.0 ? 100.0 * speedupMad / speedup : 0.0,
        scalar > 0.0 ? 100.0 * scalarMad / scalar : 0.0,
        avx2 > 0.0 ? 100.0 * avxMad / avx2 : 0.0);
}

template <typename FnScalar, typename FnAvx>
Samples paired(int count, int targetItems, FnScalar&& scalarFn, FnAvx&& avxFn) {
    Samples samples;
    const int iterations = std::max(64, targetItems / std::max(count, 1));
    for (int batch = 0; batch < 7; ++batch) {
        if ((batch & 1) == 0) {
            samples.scalar[batch] = measure([&] { for (int i = 0; i < iterations; ++i) scalarFn(); });
            samples.avx2[batch] = measure([&] { for (int i = 0; i < iterations; ++i) avxFn(); });
        } else {
            samples.avx2[batch] = measure([&] { for (int i = 0; i < iterations; ++i) avxFn(); });
            samples.scalar[batch] = measure([&] { for (int i = 0; i < iterations; ++i) scalarFn(); });
        }
    }
    return samples;
}

}  // namespace

int main() {
    if (!QueryPerformanceFrequency(&g_frequency)) return 2;
    if (vk_simd_init(VK_CPU_RENDERER_AVX2) != 1) {
        std::puts("AVX2 unavailable (requires hardware AVX2 and enabled Windows YMM state)");
        return 77;
    }
    std::puts("benchmark: AVX2 available");
    std::fflush(stdout);
    vk_make_camera_matrix(121, 371, 818);
    cam_cameraX = -313;
    cam_cameraY = 277;
    cam_cameraZ = 901;
    std::srand(1807);

    std::puts("Paired 7-batch QPC medians; MAD reports within-backend spread. Lower ns/item is faster.");
    // Counts from shipped CODE/DATAS and V3D meshes, plus the P8 minimum.
    for (const int count : {8, 33, 40, 81, 114, 128, 222, 256, 341, 346, 434, 602}) {
        std::vector<int32_t> input(static_cast<size_t>(count) * 3);
        std::vector<int32_t> scalar = input;
        std::vector<int32_t> avx = input;
        std::vector<int32_t> depth(static_cast<size_t>(count));
        std::vector<uint8_t> visible(static_cast<size_t>(count));
        for (auto& value : input) value = static_cast<int32_t>(std::rand());
        scalar = input;
        avx = input;
        const auto transform = paired(count, 500000,
            [&] { vk_transform_scalar(scalar.data(), count); },
            [&] { vk_transform_avx2(avx.data(), count); });
        printResult("transform", count, transform, 500000.0);
        std::fflush(stdout);
        const auto visibility = paired(count, 500000,
            [&] { vk_calc_visibility_scalar(input.data(), count, depth.data(), visible.data()); },
            [&] { vk_calc_visibility_avx2(input.data(), count, depth.data(), visible.data()); });
        printResult("visibility", count, visibility, 500000.0);
        std::fflush(stdout);
        g_sink += static_cast<uint32_t>(scalar[count]) +
                  static_cast<uint32_t>(avx[count]) +
                  static_cast<uint32_t>(depth[count - 1]) + visible[count - 1];
    }

    constexpr uint32_t kBytes = 160u * 100u;
    std::vector<uint8_t> overlay(kBytes), base(kBytes), dst(kBytes);
    for (uint32_t i = 0; i < kBytes; ++i) {
        overlay[i] = static_cast<uint8_t>((i % 17) ? std::rand() : 0);
        base[i] = static_cast<uint8_t>(std::rand());
    }
    const auto mix = paired(static_cast<int>(kBytes), 4000000,
        [&] { vk_p7_mix_scalar(dst.data(), overlay.data(), base.data(), kBytes); },
        [&] { vk_p7_mix_avx2(dst.data(), overlay.data(), base.data(), kBytes); });
    printResult("P7 mix", static_cast<int>(kBytes), mix, 4000000.0);
    std::fflush(stdout);
    g_sink += dst[113];
    std::printf("benchmark sink=%u\n", static_cast<unsigned>(g_sink));
    return 0;
}
