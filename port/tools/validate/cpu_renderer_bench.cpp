// Release-only paired QPC benchmark for scalar and AVX2 renderer kernels.
#include "cpu_renderer.h"
#include "p7_mix.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <intrin.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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

void cpuBrand(char* destination, size_t capacity) {
    if (capacity == 0) return;
    destination[0] = '\0';
    int registers[4]{};
    __cpuid(registers, 0x80000000);
    if (static_cast<uint32_t>(registers[0]) < 0x80000004u) {
        std::snprintf(destination, capacity, "unknown");
        return;
    }
    char brand[49]{};
    for (int leaf = 0; leaf < 3; ++leaf) {
        __cpuid(registers, 0x80000002 + leaf);
        std::memcpy(brand + leaf * 16, registers, 16);
    }
    brand[48] = '\0';
    const char* first = brand;
    while (*first == ' ') ++first;
    std::snprintf(destination, capacity, "%s", first);
}

uint64_t hashBytes(const void* data, size_t size) {
    const auto* bytes = static_cast<const uint8_t*>(data);
    uint64_t hash = 1469598103934665603ull;
    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ bytes[i]) * 1099511628211ull;
    return hash;
}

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
    for (int warmup = 0; warmup < 2; ++warmup) {
        if ((warmup & 1) == 0) {
            for (int i = 0; i < iterations; ++i) scalarFn();
            for (int i = 0; i < iterations; ++i) avxFn();
        } else {
            for (int i = 0; i < iterations; ++i) avxFn();
            for (int i = 0; i < iterations; ++i) scalarFn();
        }
    }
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
    char host[MAX_COMPUTERNAME_LENGTH + 1]{};
    DWORD hostLength = static_cast<DWORD>(sizeof(host));
    if (!GetComputerNameA(host, &hostLength)) std::snprintf(host, sizeof(host), "unknown");
    char cpu[128]{};
    cpuBrand(cpu, sizeof(cpu));
    SYSTEM_INFO systemInfo{};
    GetSystemInfo(&systemInfo);
#if defined(NDEBUG)
    constexpr const char* kBuild = "Release";
#elif defined(_DEBUG)
    constexpr const char* kBuild = "Debug";
#else
    constexpr const char* kBuild = "non-Release";
#endif
    std::printf("cpu_renderer_bench: host=%s cpu=%s logical_processors=%lu build=%s "
                "renderer=shared-cpu-kernels modes=scalar|AVX2 audio=disabled qpc_hz=%lld "
                "warmup_pairs=2 "
                "sample_pairs=7 order=alternating uncertainty=median+MAD\n",
                host, cpu, static_cast<unsigned long>(systemInfo.dwNumberOfProcessors), kBuild,
                static_cast<long long>(g_frequency.QuadPart));
    std::puts("output parity uses byte-exact scalar/AVX2 preflight and post-sample comparisons.");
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
        std::vector<int32_t> scalarDepth(static_cast<size_t>(count));
        std::vector<int32_t> avxDepth(static_cast<size_t>(count));
        std::vector<uint8_t> scalarVisible(static_cast<size_t>(count));
        std::vector<uint8_t> avxVisible(static_cast<size_t>(count));
        for (auto& value : input) value = static_cast<int32_t>(std::rand());
        scalar = input;
        avx = input;
        auto scalarPreflight = input;
        auto avxPreflight = input;
        vk_transform_scalar(scalarPreflight.data(), count);
        vk_transform_avx2(avxPreflight.data(), count);
        vk_calc_visibility_scalar(input.data(), count, scalarDepth.data(), scalarVisible.data());
        vk_calc_visibility_avx2(input.data(), count, avxDepth.data(), avxVisible.data());
        if (scalarPreflight != avxPreflight || scalarDepth != avxDepth ||
            scalarVisible != avxVisible) {
            std::fprintf(stderr, "output parity failed before timing: count=%d\n", count);
            return 1;
        }
        std::printf("output_parity: transform count=%d pass hash=%016llx\n", count,
                    static_cast<unsigned long long>(hashBytes(
                        scalarPreflight.data(), scalarPreflight.size() * sizeof(int32_t))));
        const auto transform = paired(count, 500000,
            [&] { vk_transform_scalar(scalar.data(), count); },
            [&] { vk_transform_avx2(avx.data(), count); });
        if (scalar != avx) {
            std::fprintf(stderr, "transform output parity diverged during timing: count=%d\n", count);
            return 1;
        }
        std::printf("post_sample_parity: transform count=%d pass hash=%016llx\n", count,
                    static_cast<unsigned long long>(hashBytes(
                        scalar.data(), scalar.size() * sizeof(int32_t))));
        printResult("transform", count, transform, 500000.0);
        std::fflush(stdout);
        const auto visibility = paired(count, 500000,
            [&] { vk_calc_visibility_scalar(input.data(), count, scalarDepth.data(), scalarVisible.data()); },
            [&] { vk_calc_visibility_avx2(input.data(), count, avxDepth.data(), avxVisible.data()); });
        if (scalarDepth != avxDepth || scalarVisible != avxVisible) {
            std::fprintf(stderr, "visibility output parity diverged during timing: count=%d\n", count);
            return 1;
        }
        std::printf("output_parity: visibility count=%d pass depth_hash=%016llx visible_hash=%016llx\n",
                    count,
                    static_cast<unsigned long long>(hashBytes(
                        scalarDepth.data(), scalarDepth.size() * sizeof(int32_t))),
                    static_cast<unsigned long long>(hashBytes(
                        scalarVisible.data(), scalarVisible.size())));
        printResult("visibility", count, visibility, 500000.0);
        std::fflush(stdout);
        g_sink += static_cast<uint32_t>(scalar[count]) +
                  static_cast<uint32_t>(avx[count]) +
                  static_cast<uint32_t>(scalarDepth[count - 1]) + scalarVisible[count - 1];
    }

    constexpr uint32_t kBytes = 160u * 100u;
    std::vector<uint8_t> overlay(kBytes), base(kBytes), scalarDst(kBytes), avxDst(kBytes);
    for (uint32_t i = 0; i < kBytes; ++i) {
        overlay[i] = static_cast<uint8_t>((i % 17) ? std::rand() : 0);
        base[i] = static_cast<uint8_t>(std::rand());
    }
    vk_p7_mix_scalar(scalarDst.data(), overlay.data(), base.data(), kBytes);
    vk_p7_mix_avx2(avxDst.data(), overlay.data(), base.data(), kBytes);
    if (scalarDst != avxDst) {
        std::fputs("output parity failed before timing: P7 mix\n", stderr);
        return 1;
    }
    std::printf("output_parity: P7 mix bytes=%u pass hash=%016llx\n", kBytes,
                static_cast<unsigned long long>(hashBytes(scalarDst.data(), scalarDst.size())));
    const auto mix = paired(static_cast<int>(kBytes), 4000000,
        [&] { vk_p7_mix_scalar(scalarDst.data(), overlay.data(), base.data(), kBytes); },
        [&] { vk_p7_mix_avx2(avxDst.data(), overlay.data(), base.data(), kBytes); });
    if (scalarDst != avxDst) {
        std::fputs("P7 mix output parity diverged during timing\n", stderr);
        return 1;
    }
    std::printf("post_sample_parity: P7 mix bytes=%u pass hash=%016llx\n", kBytes,
                static_cast<unsigned long long>(hashBytes(scalarDst.data(), scalarDst.size())));
    printResult("P7 mix", static_cast<int>(kBytes), mix, 4000000.0);
    std::fflush(stdout);
    g_sink += scalarDst[113];
    std::printf("benchmark sink=%u\n", static_cast<unsigned>(g_sink));
    return 0;
}
