// p4_raster_probe.cpp - deterministic NASM-vs-C++ processorek Nevosolek
// rasterizer witness.

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "p4_raster_reference.h"

extern "C" void vk_processorek_nevosolek_draw_triangle_asm(const ProcessorekNevosolekDrawArgs* args);

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 200;
constexpr size_t kPixels = static_cast<size_t>(kWidth) * kHeight;
constexpr size_t kGuardBytes = 32;

struct GuardedFrame {
    std::array<uint8_t, kGuardBytes> before{};
    std::array<uint8_t, kPixels> pixels{};
    std::array<uint8_t, kGuardBytes> after{};
};

void initFrame(GuardedFrame& frame) {
    frame.before.fill(0x6d);
    frame.pixels.fill(0xa5);
    frame.after.fill(0x6d);
}

bool guardsIntact(const GuardedFrame& frame) {
    for (uint8_t value : frame.before) if (value != 0x6d) return false;
    for (uint8_t value : frame.after) if (value != 0x6d) return false;
    return true;
}

uint32_t packedUv(uint8_t u, uint8_t v) {
    return (static_cast<uint32_t>(u) << 8) |
           (static_cast<uint32_t>(v) << 24);
}

uint32_t packedUv88(uint16_t u, uint16_t v) {
    return static_cast<uint32_t>(u) | (static_cast<uint32_t>(v) << 16);
}

bool checkTriangle(const ProcessorekNevosolekDrawArgs& input,
                   const std::array<uint8_t, 65536>& texture,
                   size_t caseIndex) {
    GuardedFrame reference{};
    GuardedFrame assembly{};
    initFrame(reference);
    initFrame(assembly);

    ProcessorekNevosolekDrawArgs ref = input;
    ref.texture = texture.data();
    ref.screen = reference.pixels.data();
    ProcessorekNevosolekDrawArgs asmArgs = ref;
    asmArgs.screen = assembly.pixels.data();
    p4_raster_reference::drawTriangle(&ref);
    vk_processorek_nevosolek_draw_triangle_asm(&asmArgs);

    if (!guardsIntact(reference) || !guardsIntact(assembly)) {
        std::fprintf(stderr, "processorek Nevosolek (P4) raster guard overwrite case=%zu\n",
                     caseIndex);
        return false;
    }
    if (std::memcmp(reference.pixels.data(), assembly.pixels.data(), kPixels) == 0)
        return true;

    size_t mismatch = 0;
    while (mismatch < kPixels && reference.pixels[mismatch] == assembly.pixels[mismatch])
        ++mismatch;
    std::fprintf(stderr,
                 "processorek Nevosolek (P4) raster mismatch case=%zu pixel=%zu ref=%u asm=%u\n",
                 caseIndex, mismatch,
                 static_cast<unsigned>(reference.pixels[mismatch]),
                 static_cast<unsigned>(assembly.pixels[mismatch]));
    return false;
}

bool checkRtlBoundaryCoverage() {
    std::array<uint8_t, 65536> texture{};
    texture.fill(1);
    GuardedFrame frame{};
    initFrame(frame);
    ProcessorekNevosolekDrawArgs args = {
        {319, 0, 100, 100, 319, 198},
        {packedUv88(0x1000, 0x2000), packedUv88(0x5000, 0x6000),
         packedUv88(0x1000, 0x2000)}, texture.data(), frame.pixels.data(), 41};
    vk_processorek_nevosolek_draw_triangle_asm(&args);
    if (!guardsIntact(frame) || frame.pixels[319] != 0xa5 ||
        frame.pixels[kWidth + 319] != 0xa5 || frame.pixels[kWidth + 318] != 42) {
        std::fprintf(stderr,
                     "processorek Nevosolek (P4) RTL edge coverage changed at x=319/318\n");
        return false;
    }
    return true;
}

int runBenchmark(const ProcessorekNevosolekDrawArgs* cases, size_t caseCount,
                 const uint8_t* texture, int repetitions) {
    std::array<uint8_t, kPixels> screen{};
    std::array<double, 7> samples{};
    for (size_t batch = 0; batch < samples.size(); ++batch) {
        const auto begin = std::chrono::steady_clock::now();
        for (int repetition = 0; repetition < repetitions; ++repetition) {
            for (size_t i = 0; i < caseCount; ++i) {
                ProcessorekNevosolekDrawArgs args = cases[i];
                args.texture = texture;
                args.screen = screen.data();
                vk_processorek_nevosolek_draw_triangle_asm(&args);
            }
        }
        const auto end = std::chrono::steady_clock::now();
        samples[batch] = std::chrono::duration<double, std::nano>(end - begin).count() /
                         (repetitions * caseCount);
    }
    std::sort(samples.begin(), samples.end());
    std::fprintf(stderr,
                 "p4 raster median: %.1f ns/triangle (%d repetitions x %zu cases)\n",
                 samples[samples.size() / 2], repetitions, caseCount);
    return 0;
}

int runStageBenchmark(int repetitions) {
    std::array<uint8_t, 65536> texture{};
    texture.fill(1);
    std::array<uint8_t, kPixels> setupScreen{};
    std::array<uint8_t, kPixels> fillScreen{};
    setupScreen.fill(0xa5);
    fillScreen.fill(0xa5);
    const uint32_t uv = packedUv88(0, 0);
    ProcessorekNevosolekDrawArgs setupOnly = {
        {400, 0, 719, 0, 560, 198}, {uv, uv, uv},
        texture.data(), setupScreen.data(), 0};
    ProcessorekNevosolekDrawArgs filled = {
        {0, 0, 319, 0, 160, 198}, {uv, uv, uv},
        texture.data(), fillScreen.data(), 0};

    if (!checkTriangle(setupOnly, texture, 0) ||
        !checkTriangle(filled, texture, 1))
        return 1;
    vk_processorek_nevosolek_draw_triangle_asm(&filled);
    const size_t coveredPixels = static_cast<size_t>(std::count_if(
        fillScreen.begin(), fillScreen.end(),
        [](uint8_t value) { return value != 0xa5; }));
    if (coveredPixels == 0) {
        std::fprintf(stderr, "P4 fill benchmark produced no covered pixels\n");
        return 1;
    }

    std::array<double, 7> setupNs{};
    std::array<double, 7> fillNs{};
    auto measure = [&](ProcessorekNevosolekDrawArgs& triangle,
                       uint8_t* screen, double& nsPerTriangle) {
        triangle.screen = screen;
        const auto begin = std::chrono::steady_clock::now();
        for (int repetition = 0; repetition < repetitions; ++repetition)
            vk_processorek_nevosolek_draw_triangle_asm(&triangle);
        const auto end = std::chrono::steady_clock::now();
        nsPerTriangle = std::chrono::duration<double, std::nano>(end - begin)
                             .count() / repetitions;
    };
    for (size_t sample = 0; sample < setupNs.size(); ++sample) {
        if ((sample & 1u) == 0) {
            measure(setupOnly, setupScreen.data(), setupNs[sample]);
            measure(filled, fillScreen.data(), fillNs[sample]);
        } else {
            measure(filled, fillScreen.data(), fillNs[sample]);
            measure(setupOnly, setupScreen.data(), setupNs[sample]);
        }
    }
    std::sort(setupNs.begin(), setupNs.end());
    std::sort(fillNs.begin(), fillNs.end());
    const double setupMedian = setupNs[setupNs.size() / 2];
    const double fillMedian = fillNs[fillNs.size() / 2];
    const double deltaPerPixel = (fillMedian - setupMedian) / coveredPixels;
    std::fprintf(stderr,
                 "P4 scanline stages: offscreen setup/row walk %.1f ns/triangle; %zu-pixel fill %.1f ns/triangle; incremental pixel loop %.3f ns/pixel\n",
                 setupMedian, coveredPixels, fillMedian, deltaPerPixel);
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    std::array<uint8_t, 65536> texture{};
    for (size_t i = 0; i < texture.size(); ++i)
        texture[i] = static_cast<uint8_t>((i * 37u + (i >> 8) * 11u) & 0xff);

    const ProcessorekNevosolekDrawArgs cases[] = {
        {{10, 20, 200, 35, 70, 180},
         {packedUv(3, 7), packedUv(211, 19), packedUv(127, 250)}, nullptr, nullptr, 5},
        {{70, 180, 10, 20, 200, 35},
         {packedUv(127, 250), packedUv(3, 7), packedUv(211, 19)}, nullptr, nullptr, 0},
        {{-80, -30, 410, 40, 120, 260},
         {packedUv(255, 0), packedUv(1, 254), packedUv(200, 128)}, nullptr, nullptr, 63},
        {{0, 100, 319, 100, 160, 0},
         {packedUv(15, 15), packedUv(31, 31), packedUv(63, 63)}, nullptr, nullptr, 129},
        {{0, 0, 160, 100, 319, 199},
         {packedUv(0, 0), packedUv(128, 128), packedUv(255, 255)}, nullptr, nullptr, 255},
        {{-300, 20, -100, 40, -200, 180},
         {packedUv(1, 1), packedUv(2, 2), packedUv(3, 3)}, nullptr, nullptr, 17},
        {{50, 50, 150, 50, 250, 50},
         {packedUv(8, 240), packedUv(80, 160), packedUv(240, 8)}, nullptr, nullptr, 33},
        {{319, 0, 500, 200, 0, 199},
         {packedUv(240, 240), packedUv(120, 120), packedUv(8, 8)}, nullptr, nullptr, 201},
    };

    if (argc >= 2 && std::strcmp(argv[1], "--bench") == 0) {
        const int repetitions = argc >= 3 ? (std::max)(1, std::atoi(argv[2])) : 256;
        return runBenchmark(cases, sizeof(cases) / sizeof(cases[0]),
                            texture.data(), repetitions);
    }
    if (argc >= 2 && std::strcmp(argv[1], "--bench-stages") == 0) {
        const int repetitions = argc >= 3 ? (std::max)(1, std::atoi(argv[2])) : 1024;
        return runStageBenchmark(repetitions);
    }

    size_t caseIndex = 0;
    for (const auto& triangle : cases) {
        if (!checkTriangle(triangle, texture, caseIndex++)) return 1;
    }

    // Source-rule edges: flat top/bottom, all-horizontal, vertical/zero-width,
    // signed viewport clips, byte-wrap UVs, and 32-bit slope overflow cases.
    const ProcessorekNevosolekDrawArgs edgeCases[] = {
        {{20, 30, 200, 30, 100, 100},
         {packedUv88(0x00ff, 0x00ff), packedUv88(0xff01, 0x0100),
          packedUv88(0x7fff, 0x8000)}, nullptr, nullptr, 255},
        {{30, 10, 200, 100, 100, 100},
         {packedUv88(0xff80, 0x0080), packedUv88(0x8080, 0xff80),
          packedUv88(0x0101, 0x0101)}, nullptr, nullptr, 129},
        {{10, 60, 200, 60, 100, 60},
         {packedUv88(0x8001, 0x7fff), packedUv88(0x0001, 0xffff),
          packedUv88(0xffff, 0x0001)}, nullptr, nullptr, 255},
        {{160, 0, 160, 100, 160, 198},
         {packedUv88(0x00ff, 0xff00), packedUv88(0x0100, 0x00ff),
          packedUv88(0xffff, 0xffff)}, nullptr, nullptr, 250},
        // Original RTL clipping advances past x=319, unlike the LTR path.
        {{319, 0, 100, 100, 319, 198},
         {packedUv88(0x1000, 0x2000), packedUv88(0x5000, 0x6000),
          packedUv88(0x1000, 0x2000)}, nullptr, nullptr, 41},
        {{0, 0, 160, 100, 319, 199},
         {packedUv88(0x0001, 0x0002), packedUv88(0x0101, 0x0202),
          packedUv88(0x0201, 0x0302)}, nullptr, nullptr, 7},
        {{-120, -90, 120, 20, 400, 210},
         {packedUv88(0xffff, 0x8000), packedUv88(0x7fff, 0x0101),
          packedUv88(0x00ff, 0xff01)}, nullptr, nullptr, 63},
        {{-500, 0, -100, 100, -300, 198},
         {packedUv88(1, 2), packedUv88(3, 4), packedUv88(5, 6)}, nullptr, nullptr, 9},
        {{500, 0, 900, 100, 700, 198},
         {packedUv88(1, 2), packedUv88(3, 4), packedUv88(5, 6)}, nullptr, nullptr, 9},
        {{0, -32768, 160, 0, 319, 32767},
         {packedUv88(0x8000, 0x7fff), packedUv88(0x7fff, 0x8000),
          packedUv88(0xffff, 0xffff)}, nullptr, nullptr, 251},
        {{-32768, -100, 32767, 0, 100, 100},
         {packedUv88(0xaaaa, 0x5555), packedUv88(0x5555, 0xaaaa),
          packedUv88(0xffff, 0x0001)}, nullptr, nullptr, 127},
        {{0, 199, 319, 200, 160, 250},
         {packedUv88(0, 0), packedUv88(0xffff, 0xffff),
          packedUv88(0x7fff, 0x8000)}, nullptr, nullptr, 33},
        {{0, -20, 100, -10, 200, -1},
         {packedUv88(1, 2), packedUv88(3, 4), packedUv88(5, 6)}, nullptr, nullptr, 77},
    };
    for (const auto& triangle : edgeCases) {
        if (!checkTriangle(triangle, texture, caseIndex++)) return 1;
    }
    if (!checkRtlBoundaryCoverage()) return 1;

    // Deterministic random signed-word coordinates and full 8.8 attributes.
    uint32_t random = 0x4d595df4u;
    auto nextRandom = [&random]() {
        random = random * 1664525u + 1013904223u;
        return random;
    };
    for (int i = 0; i < 600; ++i) {
        auto coordinate = [&nextRandom]() {
            return static_cast<int32_t>(nextRandom() % 1401u) - 700;
        };
        ProcessorekNevosolekDrawArgs triangle = {
            {coordinate(), coordinate(), coordinate(), coordinate(), coordinate(), coordinate()},
            {nextRandom(), nextRandom(), nextRandom()}, nullptr, nullptr, nextRandom()};
        if (!checkTriangle(triangle, texture, caseIndex++)) return 1;
    }
    return 0;
}
