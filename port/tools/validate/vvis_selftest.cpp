// vvis_selftest.cpp - CTest for visibility + painter sort (vvis.asm).
//
//   vk_calc_visibility: camera-space z via (p-cam) . matrix 3rd column (shrd15)
//                       -> exact byte-for-byte vs reference; visibility flag.
//   vk_virsort:         orderOut must equal a stable DESCENDING sort by
//                       key=(uint16)((int16)low16(zet)>>virsort_shift)
//                       (painter far->near, like VirSort's 15->0 bucket
//                       gather in INC/VIRSORT.PM and P5/VIRSORT.PM).
//
// Returns 0 on success, non-zero on any mismatch.

#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <array>

extern "C" void vk_make_camera_matrix(int ax, int ay, int az);
extern "C" int32_t cam_matrix[16];
extern "C" int32_t cam_cameraX, cam_cameraY, cam_cameraZ;
extern "C" void vk_calc_visibility(const int32_t* w, int c, int32_t* zet, uint8_t* vis);
extern "C" void vk_virsort(const int32_t* zet, int c, int32_t* order);
extern "C" int32_t virsort_shift;

static int failures = 0;
static constexpr int kVirSortMax = 64;

static inline int32_t shrd15(int32_t a, int32_t b) {
    return (int32_t)(((uint64_t)((int64_t)a * b)) >> 15);
}

static uint16_t originalVirSortKey(int32_t value, int shift) {
    const uint16_t low = static_cast<uint16_t>(static_cast<uint32_t>(value));
    if (shift == 0) return low;
    const int32_t signedLow = low < 0x8000u ? static_cast<int32_t>(low)
                                             : static_cast<int32_t>(low) - 0x10000;
    // P5/VIRSORT.PM uses 16-bit SAR, which rounds negative values down.
    const int32_t shifted = signedLow >= 0 ? signedLow / 16
                                           : -((-signedLow + 15) / 16);
    return static_cast<uint16_t>(shifted);
}

static void originalVirSortReference(const int32_t* values, int count, int shift,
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
            next[static_cast<std::size_t>(bucket) * kVirSortMax + counts[bucket]++] = records[i];
        }
        int out = 0;
        for (int bucket = 15; bucket >= 0; --bucket) {
            const uint32_t* first = next.data() + static_cast<std::size_t>(bucket) * kVirSortMax;
            for (int i = 0; i < counts[bucket]; ++i) records[out++] = first[i];
        }
    }
    for (int i = 0; i < count; ++i) order[i] = static_cast<int32_t>(records[i] >> 16);
}

static bool checkVirSort(const int32_t* keys, int count, int shift, int trial) {
    std::array<int32_t, kVirSortMax> order{};
    std::array<int32_t, kVirSortMax> reference{};
    vk_virsort(keys, count, order.data());
    originalVirSortReference(keys, count, shift, reference.data());
    for (int i = 0; i < count; ++i) {
        if (order[i] != reference[i]) {
            std::printf("FAIL virsort t=%d shift=%d order[%d]: nasm=%d radix=%d\n",
                        trial, shift, i, order[i], reference[i]);
            return false;
        }
    }
    return true;
}

int main() {
    srand(2024);
    const int NTRIALS = 4000, N = kVirSortMax;

    // Explicit tie and sign boundaries for P2's low16 key and P5's 16-bit SAR.
    {
        const uint16_t pattern[] = {
            0x0000, 0x0001, 0x000f, 0x0010, 0x7fff, 0x8000, 0x8001, 0x800f,
            0x8010, 0xfff0, 0xffff, 0x8000, 0x7fff, 0x0000, 0xffff, 0x0001
        };
        int32_t keys[N];
        for (int i = 0; i < N; ++i) {
            const uint32_t high = static_cast<uint32_t>((i * 977 + 0x531) & 0xffff) << 16;
            keys[i] = static_cast<int32_t>(high | pattern[i % (sizeof(pattern) / sizeof(pattern[0]))]);
        }
        const int shifts[] = {0, 4};
        for (int shift : shifts) {
            virsort_shift = shift;
            if (!checkVirSort(keys, N, shift, -1)) ++failures;
        }
        virsort_shift = 0;
        if (!checkVirSort(keys, 1, 0, -2)) ++failures;
        virsort_shift = 4;
        if (!checkVirSort(keys, 1, 4, -3)) ++failures;
        vk_virsort(nullptr, 0, nullptr);
    }

    for (int t = 0; t < NTRIALS && failures < 20; t++) {
        int ax = rand() & 1023, ay = rand() & 1023, az = rand() & 1023;
        vk_make_camera_matrix(ax, ay, az);
        int32_t cx = (int32_t)((rand()%20001)-10000), cy = (int32_t)((rand()%20001)-10000), cz = (int32_t)((rand()%20001)-10000);
        cam_cameraX = cx; cam_cameraY = cy; cam_cameraZ = cz;

        int32_t w[N*3], zet[N]; uint8_t vis[N];
        for (int i = 0; i < N*3; i++) w[i] = (int32_t)((rand()%40001)-20000);
        vk_calc_visibility(w, N, zet, vis);
            int32_t m13=cam_matrix[2], m23=cam_matrix[6], m33=cam_matrix[10];
            for (int i = 0; i < N; i++) {
            int32_t z = shrd15(w[i*3]-cx, m13) + shrd15(w[i*3+1]-cy, m23) + shrd15(w[i*3+2]-cz, m33);
            uint8_t v = z >= 1 ? 1 : 0;
            if (zet[i] != z) { std::printf("FAIL vis t=%d zet[%d]: nasm=%d ref=%d\n",t,i,zet[i],z); if(++failures>=20)break; }
            if (vis[i] != v) { std::printf("FAIL vis t=%d flag[%d]: nasm=%d ref=%d\n",t,i,vis[i],v); if(++failures>=20)break; }
        }

        // VirSort on a shuffled zet array, compared to original radix buckets
        // in both modes (P2 shift=0, P5 signed 16-bit shift=4).
        int32_t keys[N]; for (int i=0;i<N;i++) keys[i]=(int32_t)((rand()%70000)-1000);
        for (int shift = 0; shift <= 4 && failures < 20; shift += 4) {
            virsort_shift = shift;
            if (!checkVirSort(keys, N, shift, t)) ++failures;
        }
        virsort_shift = 0;
    }

    if (failures == 0) { std::printf("vvis.crosscheck: OK\n"); return 0; }
    std::printf("vvis.crosscheck: %d failure(s)\n", failures);
    return 1;
}
