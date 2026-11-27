#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <intrin.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

constexpr int kWarmups = 2;
constexpr int kSamples = 20;
constexpr int kPassCount = 3;

LARGE_INTEGER g_frequency{};
volatile std::uint64_t g_sink = 0;

std::uint32_t hashBytes(const void* data, std::size_t size) {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::uint32_t hash = 0x811c9dc5u;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 0x01000193u;
    }
    return hash;
}

std::int32_t signed16(std::uint16_t bits) {
    return bits <= 0x7fffu ? static_cast<std::int32_t>(bits)
                           : static_cast<std::int32_t>(bits) - 0x10000;
}

std::int32_t arithmeticShiftRight(std::int32_t value, unsigned shift) {
    if (value >= 0) return value >> shift;
    const std::int32_t divisor = 1 << shift;
    return -(((-value) + divisor - 1) / divisor);
}

std::uint16_t wrapDifference(std::uint16_t a, std::uint16_t b) {
    return static_cast<std::uint16_t>(a - b);
}

std::uint16_t rippleStep(std::uint16_t center, std::uint16_t north,
                         std::uint16_t south, std::uint16_t east,
                         std::uint16_t west, unsigned damping) {
    const auto sum = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(north + south) + east) + west));
    const std::int32_t average = arithmeticShiftRight(signed16(sum), 1);
    const std::uint16_t difference = wrapDifference(static_cast<std::uint16_t>(average), center);
    const std::int32_t delta = signed16(difference);
    const std::int32_t damped = arithmeticShiftRight(delta, damping);
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(delta) -
                                      static_cast<std::uint16_t>(damped));
}

double elapsedNs(const LARGE_INTEGER& start, const LARGE_INTEGER& stop) {
    return static_cast<double>(stop.QuadPart - start.QuadPart) * 1.0e9 /
           static_cast<double>(g_frequency.QuadPart);
}

struct PassStats {
    std::array<double, kSamples> ns{};
    double median = 0.0;
    double p95 = 0.0;
};

void summarize(PassStats& stats) {
    std::sort(stats.ns.begin(), stats.ns.end());
    stats.median = (stats.ns[kSamples / 2 - 1] + stats.ns[kSamples / 2]) * 0.5;
    stats.p95 = stats.ns[kSamples - 2];
}

void cpuBrand(char* destination, std::size_t capacity) {
    if (capacity == 0) return;
    destination[0] = '\0';
    std::array<int, 4> registers{};
    __cpuid(registers.data(), 0x80000000);
    if (static_cast<std::uint32_t>(registers[0]) < 0x80000004u) {
        std::snprintf(destination, capacity, "unknown");
        return;
    }
    char brand[49]{};
    for (int leaf = 0; leaf < 3; ++leaf) {
        __cpuid(registers.data(), 0x80000002 + leaf);
        std::memcpy(brand + leaf * 16, registers.data(), 16);
    }
    brand[48] = '\0';
    const char* first = brand;
    while (*first == ' ') ++first;
    std::snprintf(destination, capacity, "%s", first);
}

struct P2State {
    std::vector<std::uint16_t> fieldA{std::vector<std::uint16_t>(320 * 200)};
    std::vector<std::uint16_t> fieldB{std::vector<std::uint16_t>(320 * 200)};
    std::vector<std::uint8_t> source{std::vector<std::uint8_t>(60 * 320 + 65536)};
    std::vector<std::uint8_t> target{std::vector<std::uint8_t>(64000)};

    void reset() {
        for (std::uint32_t i = 0; i < 320 * 200; ++i) {
            fieldA[i] = static_cast<std::uint16_t>((i * 17u + 3u) & 0xffffu);
            fieldB[i] = static_cast<std::uint16_t>((i * 29u + 7u) & 0xffffu);
        }
        for (std::size_t i = 0; i < source.size(); ++i)
            source[i] = static_cast<std::uint8_t>((i * 13u + 5u) & 0xffu);
        std::fill(target.begin(), target.end(), 0);
    }
};

void p2Copy(P2State& state) {
    std::memcpy(state.target.data(), state.source.data(), 64000);
}

void p2Draw(P2State& state) {
    const std::uint16_t* field = state.fieldA.data();
    for (std::uint32_t row = 0; row < 80; ++row) {
        for (std::uint32_t column = 0; column < 320; ++column) {
            const std::uint32_t index = row * 320 + column;
            const std::int32_t vertical = signed16(wrapDifference(field[index], field[index + 320]));
            const std::int32_t horizontal = signed16(wrapDifference(field[index], field[index + 1]));
            const std::uint8_t inner = static_cast<std::uint8_t>((128 - vertical) & 0xff);
            std::int32_t sampleRow = arithmeticShiftRight(vertical, 3) + static_cast<std::int32_t>(row);
            if (sampleRow < 0) sampleRow = 0;
            if (sampleRow > 199) sampleRow = 199;
            const std::int32_t sampleColumn =
                arithmeticShiftRight(horizontal, 3) + static_cast<std::int32_t>(column);
            const std::uint32_t offset = static_cast<std::uint16_t>(
                static_cast<std::uint32_t>(sampleRow * 320) +
                static_cast<std::uint32_t>(sampleColumn));
            const std::uint8_t sample = state.source[60 * 320 + offset];
            state.target[60 * 320 + (row + 1) * 320 + column] =
                static_cast<std::uint8_t>((static_cast<std::uint32_t>(sample) * inner) >> 8);
        }
    }
}

void p2Step(P2State& state) {
    for (std::uint32_t row = 0; row < 80; ++row) {
        const std::uint32_t rowBase = 321 + row * 320;
        for (std::uint32_t column = 0; column < 318; ++column) {
            const std::uint32_t index = rowBase + column;
            state.fieldB[index] = rippleStep(state.fieldB[index],
                                             state.fieldA[index - 320],
                                             state.fieldA[index + 320],
                                             state.fieldA[index + 1],
                                             state.fieldA[index - 1], 6);
        }
    }
    state.fieldA.swap(state.fieldB);
}

struct P5State {
    std::vector<std::uint16_t> fieldA{std::vector<std::uint16_t>(128 * 128 + 128)};
    std::vector<std::uint16_t> fieldB{std::vector<std::uint16_t>(128 * 128 + 128)};
    std::vector<std::uint8_t> texture{std::vector<std::uint8_t>(256 * 256)};
    std::vector<std::uint8_t> screen{std::vector<std::uint8_t>(64000)};
    std::vector<std::uint8_t> source{std::vector<std::uint8_t>(65536)};

    void reset() {
        for (std::size_t i = 0; i < fieldA.size(); ++i) {
            fieldA[i] = static_cast<std::uint16_t>((i * 19u + 11u) & 0xffffu);
            fieldB[i] = static_cast<std::uint16_t>((i * 31u + 5u) & 0xffffu);
        }
        for (std::size_t i = 0; i < texture.size(); ++i)
            texture[i] = static_cast<std::uint8_t>((i * 7u) & 0xffu);
        for (std::size_t i = 0; i < screen.size(); ++i)
            screen[i] = static_cast<std::uint8_t>((i * 23u + 9u) & 0xffu);
        for (std::size_t i = 0; i < source.size(); ++i)
            source[i] = static_cast<std::uint8_t>((i * 37u + 11u) & 0xffu);
    }
};

void p5Mirror(P5State& state) {
    for (std::uint32_t row = 0; row < 200; ++row) {
        for (std::uint32_t column = 0; column < 256; ++column) {
            const std::uint8_t value = state.screen[row * 320 + 32 + column] & 31u;
            state.texture[25 * 256 + row * 256 + column] |= value;
        }
    }
}

void p5Draw(P5State& state) {
    const std::uint16_t* field = state.fieldA.data();
    for (std::uint32_t row = 0; row < 128; ++row) {
        for (std::uint32_t column = 0; column < 128; ++column) {
            const std::uint32_t index = row * 128 + column;
            const std::int32_t vertical = signed16(wrapDifference(field[index], field[index + 128]));
            const std::int32_t horizontal = signed16(wrapDifference(field[index], field[index + 1]));
            const std::uint8_t inner = static_cast<std::uint8_t>((128 - vertical) & 0xff);
            const std::int32_t y = arithmeticShiftRight(vertical, 3) + static_cast<std::int32_t>(row);
            const std::int32_t x = arithmeticShiftRight(horizontal, 3) + static_cast<std::int32_t>(column);
            const std::uint32_t offset = static_cast<std::uint16_t>(
                (static_cast<std::uint16_t>(y) << 7) + static_cast<std::uint16_t>(x));
            const std::uint8_t sample = state.source[offset];
            const std::uint8_t output =
                static_cast<std::uint8_t>(((static_cast<std::uint32_t>(sample) * inner) >> 8) & 31u);
            const std::uint32_t out = row * 512 + column * 2;
            state.texture[out + 256] = output;
            state.texture[out + 257] = output;
            if (row < 127) {
                state.texture[out + 512] = output;
                state.texture[out + 513] = output;
            }
        }
    }
}

void p5Step(P5State& state) {
    for (std::uint32_t row = 0; row < 126; ++row) {
        const std::uint32_t rowBase = 129 + row * 128;
        for (std::uint32_t column = 0; column < 126; ++column) {
            const std::uint32_t index = rowBase + column;
            state.fieldB[index] = rippleStep(state.fieldB[index],
                                             state.fieldA[index - 128],
                                             state.fieldA[index + 128],
                                             state.fieldA[index + 1],
                                             state.fieldA[index - 1], 6);
        }
    }
    state.fieldA.swap(state.fieldB);
}

struct P7State {
    std::vector<std::uint8_t> fieldA{std::vector<std::uint8_t>(32000 + 640)};
    std::vector<std::uint8_t> fieldB{std::vector<std::uint8_t>(32000 + 640)};
    std::vector<std::uint8_t> source{std::vector<std::uint8_t>(16000)};
    std::vector<std::uint8_t> overlay{std::vector<std::uint8_t>(16000)};
    std::vector<std::uint8_t> target{std::vector<std::uint8_t>(64000)};

    void reset() {
        for (std::size_t i = 0; i < fieldA.size(); ++i) {
            fieldA[i] = static_cast<std::uint8_t>((i * 11u + 1u) & 0xffu);
            fieldB[i] = static_cast<std::uint8_t>((i * 13u + 3u) & 0xffu);
        }
        for (std::uint32_t i = 0; i < 16000; ++i) {
            source[i] = static_cast<std::uint8_t>((i * 17u + 5u) & 0xffu);
            overlay[i] = static_cast<std::uint8_t>((i % 7u == 0u) ? 0u : ((i * 29u) & 0xffu));
        }
        std::fill(target.begin(), target.end(), 0);
    }
};

void p7Mix(P7State& state) {
    for (std::uint32_t i = 0; i < 16000; ++i)
        state.source[i] = state.overlay[i] ? state.overlay[i] : state.source[i];
}

std::uint16_t p7Field(const std::vector<std::uint8_t>& field, std::uint32_t wordIndex) {
    const std::uint32_t byteIndex = wordIndex * 2;
    return static_cast<std::uint16_t>(field[byteIndex] |
                                      (static_cast<std::uint16_t>(field[byteIndex + 1]) << 8));
}

void p7Draw(P7State& state) {
    const auto& field = state.fieldA;
    for (std::uint32_t row = 0; row < 99; ++row) {
        for (std::uint32_t column = 0; column < 160; ++column) {
            const std::uint32_t index = row * 160 + column;
            const std::int32_t vertical =
                signed16(wrapDifference(p7Field(field, index), p7Field(field, index + 160)));
            const std::int32_t horizontal =
                signed16(wrapDifference(p7Field(field, index), p7Field(field, index + 1)));
            const std::uint8_t inner = static_cast<std::uint8_t>((128 - vertical) & 0xff);
            std::int32_t sampleRow = arithmeticShiftRight(vertical, 3) + static_cast<std::int32_t>(row);
            if (sampleRow < 0) sampleRow = 0;
            if (sampleRow > 99) sampleRow = 99;
            std::int32_t sampleColumn = arithmeticShiftRight(horizontal, 3) + static_cast<std::int32_t>(column);
            if (sampleColumn < 0) sampleColumn = 0;
            if (sampleColumn > 159) sampleColumn = 159;
            const std::uint8_t sample = state.source[static_cast<std::uint32_t>(sampleRow) * 160 +
                                                     static_cast<std::uint32_t>(sampleColumn)];
            const std::uint8_t output =
                static_cast<std::uint8_t>((static_cast<std::uint32_t>(sample) * inner) >> 8);
            const std::uint32_t out = row * 640 + column * 2;
            state.target[out + 320] = output;
            state.target[out + 321] = output;
            state.target[out + 640] = output;
            state.target[out + 641] = output;
        }
    }
}

void p7Step(P7State& state) {
    for (std::uint32_t row = 0; row < 98; ++row) {
        const std::uint32_t rowBase = 161 + row * 160;
        for (std::uint32_t column = 0; column < 158; ++column) {
            const std::uint32_t index = rowBase + column;
            const std::uint16_t center = p7Field(state.fieldB, index);
            const std::uint16_t north = p7Field(state.fieldA, index - 160);
            const std::uint16_t south = p7Field(state.fieldA, index + 160);
            const std::uint16_t east = p7Field(state.fieldA, index + 1);
            const std::uint16_t west = p7Field(state.fieldA, index - 1);
            const std::uint16_t next = rippleStep(center, north, south, east, west, 4);
            const std::uint32_t byteIndex = index * 2;
            state.fieldB[byteIndex] = static_cast<std::uint8_t>(next & 0xffu);
            state.fieldB[byteIndex + 1] = static_cast<std::uint8_t>(next >> 8);
        }
    }
    state.fieldA.swap(state.fieldB);
}

struct SceneStats {
    std::array<PassStats, kPassCount> passes{};
    std::uint32_t hash = 0;
    bool stable = true;
};

template <typename Reset, typename Run>
SceneStats measureScene(Reset&& reset, Run&& run) {
    SceneStats result;
    for (int sample = 0; sample < kWarmups + kSamples; ++sample) {
        reset();
        std::array<double, kPassCount> times{};
        run(times);
        const std::uint32_t hash = static_cast<std::uint32_t>(g_sink);
        if (sample < kWarmups) continue;
        for (int pass = 0; pass < kPassCount; ++pass)
            result.passes[pass].ns[sample - kWarmups] = times[pass];
        if (sample == kWarmups) result.hash = hash;
        if (hash != result.hash) result.stable = false;
    }
    for (auto& pass : result.passes) summarize(pass);
    return result;
}

void reportScene(const char* name, const char* const* passNames,
                 const SceneStats& stats, const int* items, bool trace) {
    std::printf("%s hash=%08x repeated=%s\n", name, stats.hash,
                stats.stable ? "yes" : "no");
    for (int pass = 0; pass < kPassCount; ++pass) {
        const double medianUs = stats.passes[pass].median / 1000.0;
        const double p95Us = stats.passes[pass].p95 / 1000.0;
        std::printf("  %-12s items=%6d median=%9.3f us p95=%9.3f us ns/item=%9.3f\n",
                    passNames[pass], items[pass], medianUs, p95Us,
                    stats.passes[pass].median / static_cast<double>(items[pass]));
        if (trace) {
            std::printf("    trace_us:");
            for (double value : stats.passes[pass].ns)
                std::printf(" %.1f", value / 1000.0);
            std::printf("\n");
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    const bool trace = argc > 1 && std::strcmp(argv[1], "--trace") == 0;
    if (!QueryPerformanceFrequency(&g_frequency)) return 2;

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
    std::printf("water_pass_bench: host=%s cpu=%s logical_processors=%lu build=%s "
                "backend=scalar-cpp-model audio=disabled qpc_hz=%lld warmups=%d samples=%d "
                "order=copy|draw|recurrence mirror|draw|recurrence mix|draw|recurrence "
                "uncertainty=median+p95\n",
                host, cpu, static_cast<unsigned long>(systemInfo.dwNumberOfProcessors),
                kBuild, static_cast<long long>(g_frequency.QuadPart), kWarmups, kSamples);
    std::puts("models exact loop bounds and arithmetic; not an instrumented production kernel.");
    std::fflush(stdout);

    P2State p2;
    const char* p2Names[kPassCount] = {"copy", "draw", "recurrence"};
    const int p2Items[kPassCount] = {64000, 80 * 320, 80 * 318};
    const SceneStats p2Stats = measureScene(
        [&] { p2.reset(); },
        [&](std::array<double, kPassCount>& times) {
            LARGE_INTEGER a{}, b{};
            QueryPerformanceCounter(&a);
            p2Copy(p2);
            QueryPerformanceCounter(&b);
            times[0] = elapsedNs(a, b);
            QueryPerformanceCounter(&a);
            p2Draw(p2);
            QueryPerformanceCounter(&b);
            times[1] = elapsedNs(a, b);
            QueryPerformanceCounter(&a);
            p2Step(p2);
            QueryPerformanceCounter(&b);
            times[2] = elapsedNs(a, b);
            g_sink = hashBytes(p2.target.data(), p2.target.size());
        });
    reportScene("P2", p2Names, p2Stats, p2Items, trace);
    if (!p2Stats.stable) return 3;

    P5State p5;
    const char* p5Names[kPassCount] = {"mirror", "draw", "recurrence"};
    const int p5Items[kPassCount] = {200 * 256, 128 * 128, 126 * 126};
    const SceneStats p5Stats = measureScene(
        [&] { p5.reset(); },
        [&](std::array<double, kPassCount>& times) {
            LARGE_INTEGER a{}, b{};
            QueryPerformanceCounter(&a);
            p5Mirror(p5);
            QueryPerformanceCounter(&b);
            times[0] = elapsedNs(a, b);
            QueryPerformanceCounter(&a);
            p5Draw(p5);
            QueryPerformanceCounter(&b);
            times[1] = elapsedNs(a, b);
            QueryPerformanceCounter(&a);
            p5Step(p5);
            QueryPerformanceCounter(&b);
            times[2] = elapsedNs(a, b);
            g_sink = hashBytes(p5.texture.data(), p5.texture.size());
        });
    reportScene("P5", p5Names, p5Stats, p5Items, trace);
    if (!p5Stats.stable) return 3;

    P7State p7;
    const char* p7Names[kPassCount] = {"mix", "draw", "recurrence"};
    const int p7Items[kPassCount] = {16000, 160 * 99, 158 * 98};
    const SceneStats p7Stats = measureScene(
        [&] { p7.reset(); },
        [&](std::array<double, kPassCount>& times) {
            LARGE_INTEGER a{}, b{};
            QueryPerformanceCounter(&a);
            p7Mix(p7);
            QueryPerformanceCounter(&b);
            times[0] = elapsedNs(a, b);
            QueryPerformanceCounter(&a);
            p7Draw(p7);
            QueryPerformanceCounter(&b);
            times[1] = elapsedNs(a, b);
            QueryPerformanceCounter(&a);
            p7Step(p7);
            QueryPerformanceCounter(&b);
            times[2] = elapsedNs(a, b);
            g_sink = hashBytes(p7.target.data(), p7.target.size());
        });
    reportScene("P7", p7Names, p7Stats, p7Items, trace);
    if (!p7Stats.stable) return 3;

    return 0;
}
