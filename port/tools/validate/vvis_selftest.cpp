// Toolset parity checks for Engine visibility/sort kernels and Demo adapters.

#include "engine_math.h"
#include "vr_math_compat.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace {

constexpr int kVirSortMax = 64;
constexpr int kVisibilityCount = 64;
int failures = 0;

int32_t shrd15(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint64_t>(
        static_cast<int64_t>(a) * b) >> 15);
}

uint16_t originalVirSortKey(int32_t value, int shift) {
    const uint16_t low = static_cast<uint16_t>(static_cast<uint32_t>(value));
    const int32_t signedLow = low < 0x8000u ? static_cast<int32_t>(low)
                                             : static_cast<int32_t>(low) - 0x10000;
    if (shift == 0) return low;
    const int32_t shifted = signedLow >= 0 ? signedLow / (1 << shift)
        : -((-signedLow + (1 << shift) - 1) / (1 << shift));
    return static_cast<uint16_t>(shifted);
}

void originalVirSortReference(const int32_t* values, int count, int shift,
                              int32_t* order) {
    // Test-only model of the original four stable 4-bit passes. Each pass
    // scatters in input order and gathers buckets 15..0 for far-to-near order.
    std::array<uint32_t, kVirSortMax> records{};
    std::array<uint32_t, kVirSortMax * 16> next{};
    for (int i = 0; i < count; ++i)
        records[i] = (static_cast<uint32_t>(i) << 16) |
                     originalVirSortKey(values[i], shift);

    for (int bit = 0; bit < 16; bit += 4) {
        std::array<int, 16> counts{};
        for (int i = 0; i < count; ++i) {
            const unsigned bucket = (records[i] >> bit) & 15u;
            next[static_cast<std::size_t>(bucket) * kVirSortMax + counts[bucket]++] =
                records[i];
        }
        int out = 0;
        for (int bucket = 15; bucket >= 0; --bucket) {
            const uint32_t* first =
                next.data() + static_cast<std::size_t>(bucket) * kVirSortMax;
            for (int i = 0; i < counts[bucket]; ++i) records[out++] = first[i];
        }
    }
    for (int i = 0; i < count; ++i)
        order[i] = static_cast<int32_t>(records[i] >> 16);
}

void stableSortReference(const int32_t* values, int count, int shift,
                         int direction, int32_t* order) {
    for (int i = 0; i < count; ++i) order[i] = i;
    for (int i = 1; i < count; ++i) {
        const int32_t item = order[i];
        const uint16_t itemKey = originalVirSortKey(values[item], shift);
        int j = i - 1;
        while (j >= 0) {
            const uint16_t priorKey = originalVirSortKey(values[order[j]], shift);
            if (priorKey == itemKey) break;
            const bool priorComesFirst = direction < 0
                ? priorKey < itemKey
                : priorKey > itemKey;
            if (priorComesFirst) break;
            order[j + 1] = order[j];
            --j;
        }
        order[j + 1] = item;
    }
}

bool equalOrder(const char* label, const int32_t* actual, const int32_t* expected,
                int count, int shift, int direction, int trial) {
    for (int i = 0; i < count; ++i) {
        if (actual[i] != expected[i]) {
            std::printf("FAIL %s trial=%d shift=%d direction=%d index=%d: got=%d expected=%d\n",
                        label, trial, shift, direction, i, actual[i], expected[i]);
            return false;
        }
    }
    return true;
}

bool checkVirSort(const int32_t* keys, int count, int shift, int trial) {
    std::array<int32_t, kVirSortMax> legacyOrder{};
    std::array<int32_t, kVirSortMax> engineOrder{};
    std::array<int32_t, kVirSortMax> profiledOrder{};
    std::array<int32_t, kVirSortMax> reference{};
    std::array<int32_t, kVirSortMax> ascending{};

    originalVirSortReference(keys, count, shift, reference.data());
    virsort_shift = shift;
    vk_virsort(keys, count, legacyOrder.data());
    if (!equalOrder("Demo legacy sort", legacyOrder.data(), reference.data(),
                    count, shift, VK_ENGINE_SORT_DIRECTION_FAR_TO_NEAR, trial))
        return false;

    vk_engine_stable_depth_sort_q15_v1(
        keys, count, engineOrder.data(), shift,
        VK_ENGINE_SORT_DIRECTION_FAR_TO_NEAR);
    if (!equalOrder("Engine far-to-near sort", engineOrder.data(), reference.data(),
                    count, shift, VK_ENGINE_SORT_DIRECTION_FAR_TO_NEAR, trial))
        return false;

    vk_virsort_profiled(keys, count, profiledOrder.data(), shift,
                        VK_ENGINE_SORT_DIRECTION_FAR_TO_NEAR);
    if (!equalOrder("Demo profiled sort", profiledOrder.data(), reference.data(),
                    count, shift, VK_ENGINE_SORT_DIRECTION_FAR_TO_NEAR, trial))
        return false;

    stableSortReference(keys, count, shift,
                        VK_ENGINE_SORT_DIRECTION_NEAR_TO_FAR, ascending.data());
    vk_engine_stable_depth_sort_q15_v1(
        keys, count, engineOrder.data(), shift,
        VK_ENGINE_SORT_DIRECTION_NEAR_TO_FAR);
    if (!equalOrder("Engine near-to-far sort", engineOrder.data(), ascending.data(),
                    count, shift, VK_ENGINE_SORT_DIRECTION_NEAR_TO_FAR, trial))
        return false;

    vk_virsort_profiled(keys, count, profiledOrder.data(), shift,
                        VK_ENGINE_SORT_DIRECTION_NEAR_TO_FAR);
    return equalOrder("Demo profiled near-to-far sort", profiledOrder.data(),
                      ascending.data(), count, shift,
                      VK_ENGINE_SORT_DIRECTION_NEAR_TO_FAR, trial);
}

void testVisibility(int trial, int avx2Available) {
    const int ax = rand() & 1023;
    const int ay = rand() & 1023;
    const int az = rand() & 1023;
    const int32_t angles[3] = {ax, ay, az};
    std::array<int32_t, VK_ENGINE_CAMERA_MATRIX_DWORDS> engineMatrix{};
    vk_engine_camera_matrix_build_q15_v1(angles, engineMatrix.data());
    vk_make_camera_matrix(ax, ay, az);

    for (int i = 0; i < VK_ENGINE_CAMERA_MATRIX_DWORDS; ++i) {
        if (engineMatrix[i] != cam_matrix[i]) {
            std::printf("FAIL camera adapter trial=%d matrix[%d]: engine=%d demo=%d\n",
                        trial, i, engineMatrix[i], cam_matrix[i]);
            ++failures;
            return;
        }
    }

    cam_cameraX = static_cast<int32_t>((rand() % 20001) - 10000);
    cam_cameraY = static_cast<int32_t>((rand() % 20001) - 10000);
    cam_cameraZ = static_cast<int32_t>((rand() % 20001) - 10000);

    std::array<int32_t, kVisibilityCount * 3> world{};
    std::array<int32_t, kVisibilityCount> engineDepth{};
    std::array<int32_t, kVisibilityCount> demoDepth{};
    std::array<uint8_t, kVisibilityCount> engineVisible{};
    std::array<uint8_t, kVisibilityCount> demoVisible{};
    for (int32_t& component : world)
        component = static_cast<int32_t>((rand() % 40001) - 20000);

    const int backend = avx2Available
        ? VK_ENGINE_CPU_BACKEND_AVX2
        : VK_ENGINE_CPU_BACKEND_SCALAR;
    vk_engine_visibility_q15_v1(
        world.data(), kVisibilityCount, &cam_cameraX, engineMatrix.data(),
        engineDepth.data(), engineVisible.data(), backend);
    vk_calc_visibility_scalar(
        world.data(), kVisibilityCount, demoDepth.data(), demoVisible.data());

    for (int i = 0; i < kVisibilityCount; ++i) {
        const int32_t x = static_cast<int32_t>(world[i * 3] - cam_cameraX);
        const int32_t y = static_cast<int32_t>(world[i * 3 + 1] - cam_cameraY);
        const int32_t z = static_cast<int32_t>(world[i * 3 + 2] - cam_cameraZ);
        const int32_t expected =
            shrd15(x, engineMatrix[2]) + shrd15(y, engineMatrix[6]) +
            shrd15(z, engineMatrix[10]);
        const uint8_t visible = expected >= 1 ? 1 : 0;
        if (engineDepth[i] != expected || demoDepth[i] != expected ||
            engineVisible[i] != visible || demoVisible[i] != visible) {
            std::printf("FAIL visibility trial=%d item=%d engine=%d demo=%d expected=%d flags=%u/%u/%u\n",
                        trial, i, engineDepth[i], demoDepth[i], expected,
                        engineVisible[i], demoVisible[i], visible);
            if (++failures >= 20) return;
        }
    }

    // The production compatibility entry routes through the Demo-selected
    // backend. An AVX2 request is only issued after the Engine CPUID check.
    const int selected = vk_simd_init(VK_ENGINE_CPU_REQUEST_AVX2);
    if (selected == VK_ENGINE_CPU_BACKEND_AVX2) {
        vk_calc_visibility(world.data(), kVisibilityCount,
                           demoDepth.data(), demoVisible.data());
        for (int i = 0; i < kVisibilityCount; ++i) {
            if (demoDepth[i] != engineDepth[i] || demoVisible[i] != engineVisible[i]) {
                std::printf("FAIL Demo AVX2 visibility dispatch trial=%d item=%d\n",
                            trial, i);
                if (++failures >= 20) return;
            }
        }
    } else if (selected < 0 && !avx2Available) {
        // Unsupported AVX2 is an expected capability result; the scalar path
        // above remains fully exercised.
    } else {
        std::printf("FAIL inconsistent AVX2 selection: engine=%d demo=%d\n",
                    avx2Available, selected);
        ++failures;
        return;
    }
    vk_simd_init(VK_ENGINE_CPU_REQUEST_SCALAR);
}

}  // namespace

int main() {
    srand(2024);
    const int avx2Request = vk_engine_cpu_initialize_v1(VK_ENGINE_CPU_REQUEST_AVX2);
    const int avx2Available = avx2Request == VK_ENGINE_CPU_BACKEND_AVX2;
    if (avx2Request < 0 && avx2Request != -2) {
        std::printf("vvis.crosscheck: Engine CPU detection failed (%d)\n", avx2Request);
        return 1;
    }
    vk_simd_init(VK_ENGINE_CPU_REQUEST_SCALAR);
    vk_engine_visibility_q15_v1(nullptr, 0, nullptr, nullptr, nullptr, nullptr,
                                VK_ENGINE_CPU_BACKEND_SCALAR);
    vk_engine_stable_depth_sort_q15_v1(
        nullptr, 0, nullptr, 0, VK_ENGINE_SORT_DIRECTION_FAR_TO_NEAR);
    vk_virsort(nullptr, 0, nullptr);

    const uint16_t pattern[] = {
        0x0000, 0x0001, 0x000f, 0x0010, 0x7fff, 0x8000, 0x8001, 0x800f,
        0x8010, 0xfff0, 0xffff, 0x8000, 0x7fff, 0x0000, 0xffff, 0x0001
    };
    int32_t boundaryKeys[kVirSortMax];
    for (int i = 0; i < kVirSortMax; ++i) {
        const uint32_t high = static_cast<uint32_t>((i * 977 + 0x531) & 0xffff) << 16;
        boundaryKeys[i] = static_cast<int32_t>(
            high | pattern[i % (sizeof(pattern) / sizeof(pattern[0]))]);
    }
    for (int shift : {0, 4}) {
        if (!checkVirSort(boundaryKeys, kVirSortMax, shift, -1)) ++failures;
        if (!checkVirSort(boundaryKeys, 1, shift, -2)) ++failures;
    }

    for (int trial = 0; trial < 4000 && failures < 20; ++trial) {
        testVisibility(trial, avx2Available);

        std::array<int32_t, kVirSortMax> keys{};
        for (int32_t& key : keys)
            key = static_cast<int32_t>((rand() % 70000) - 1000);
        for (int shift : {0, 4}) {
            if (!checkVirSort(keys.data(), kVirSortMax, shift, trial)) ++failures;
        }
    }

    if (failures == 0) {
        std::printf("vvis.crosscheck: OK (Engine API + Demo adapters; AVX2 %s)\n",
                    avx2Available ? "available" : "unavailable");
        return 0;
    }
    std::printf("vvis.crosscheck: %d failure(s)\n", failures);
    return 1;
}
