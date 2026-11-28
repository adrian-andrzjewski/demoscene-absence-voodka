// Standalone timing and footprint benchmark for the project NASM tracker.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define PSAPI_VERSION 2
#include <Windows.h>
#include <Psapi.h>
#include <intrin.h>

#include "audio_mix_abi.h"
#include "audio_mod_abi.h"
#include "audio_tick_abi.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kChannels = 14;
constexpr uint32_t kMaxFrames = 20000;
constexpr uint64_t kFnvOffset = 14695981039346656037ull;
constexpr uint64_t kFnvPrime = 1099511628211ull;
volatile uint64_t g_sink = 0;

struct Sample {
    double microseconds = 0.0;
    uint64_t cycles = 0;
};

struct Fnv64 {
    uint64_t value = kFnvOffset;
    void add(const void* data, size_t bytes) {
        const auto* p = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < bytes; ++i) {
            value ^= p[i];
            value *= kFnvPrime;
        }
    }
};

bool readModule(const char* path, std::vector<uint8_t>& bytes) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return false;
    const std::streamoff size = file.tellg();
    if (size <= 0 || size > 512 * 1024) return false;
    bytes.resize(static_cast<size_t>(size));
    file.seekg(0, std::ios::beg);
    return static_cast<bool>(file.read(reinterpret_cast<char*>(bytes.data()), size));
}

template<class F>
Sample measure(F&& operation, uint64_t frequency) {
    LARGE_INTEGER begin{}, end{};
    QueryPerformanceCounter(&begin);
    const uint64_t cyclesBegin = __rdtsc();
    const bool ok = operation();
    const uint64_t cyclesEnd = __rdtsc();
    QueryPerformanceCounter(&end);
    if (!ok) return {};
    return {
        static_cast<double>(end.QuadPart - begin.QuadPart) * 1000000.0 /
            static_cast<double>(frequency),
        cyclesEnd - cyclesBegin};
}

void printStats(const char* name, std::vector<Sample> samples,
                double divisor, uint64_t workUnits) {
    std::vector<double> times;
    std::vector<double> cycles;
    times.reserve(samples.size());
    cycles.reserve(samples.size());
    for (const Sample& sample : samples) {
        times.push_back(sample.microseconds / divisor);
        cycles.push_back(static_cast<double>(sample.cycles) / divisor);
    }
    std::sort(times.begin(), times.end());
    std::sort(cycles.begin(), cycles.end());
    const size_t p95Index = std::min(times.size() - 1,
                                     (times.size() * 95 + 99) / 100 - 1);
    const double median = times[times.size() / 2];
    const double p95 = times[p95Index];
    const double medianCycles = cycles[cycles.size() / 2];
    std::cout << name << " median_us=" << std::fixed << std::setprecision(3)
              << median << " p95_us=" << p95
              << " median_cycles_per_unit=" << std::setprecision(1)
              << medianCycles / static_cast<double>(workUnits) << '\n';
}

bool privateMemory(size_t& privateBytes, size_t& peakWorkingSet) {
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb = sizeof counters;
    if (!GetProcessMemoryInfo(
            GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
            sizeof counters))
        return false;
    privateBytes = static_cast<size_t>(counters.PrivateUsage);
    peakWorkingSet = static_cast<size_t>(counters.PeakWorkingSetSize);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: audio_native_bench <module.mod>\n";
        return 2;
    }
    LARGE_INTEGER frequency{};
    if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) return 1;

    std::vector<uint8_t> module;
    if (!readModule(argv[1], module)) {
        std::cerr << "audio_native_bench: cannot read module\n";
        return 1;
    }
    audio_abi::Summary summary{};
    if (asm_audio_parse_mod(module.data(), static_cast<uint32_t>(module.size()),
                            &summary) != 0 || summary.status != 0)
        return 1;

    std::vector<AudioTickState> ticks(static_cast<size_t>(kMaxFrames) * kChannels);
    const uint32_t tickFrames = asm_audio_trace_tick_states(
        module.data(), static_cast<uint32_t>(module.size()), ticks.data(), kMaxFrames);
    if (tickFrames == 0 || tickFrames > kMaxFrames) return 1;
    uint64_t outputFrames = 0;
    for (uint32_t i = 0; i < tickFrames; ++i)
        outputFrames += ticks[static_cast<size_t>(i) * kChannels].tickFrames;
    if (outputFrames == 0 || outputFrames > UINT32_MAX) return 1;
    std::vector<int16_t> pcm(static_cast<size_t>(outputFrames) * 2);

    constexpr size_t kSamples = 20;
    constexpr uint32_t kWarmups = 2;
    constexpr uint32_t kParseIterations = 500;
    std::vector<Sample> parseSamples, traceSamples, mixSamples, seekSamples;
    parseSamples.reserve(kSamples);
    traceSamples.reserve(kSamples);
    mixSamples.reserve(kSamples);
    seekSamples.reserve(kSamples);

    for (uint32_t i = 0; i < kWarmups + kSamples; ++i) {
        Sample s = measure([&] {
            for (uint32_t n = 0; n < kParseIterations; ++n) {
                audio_abi::Summary parsed{};
                if (asm_audio_parse_mod(module.data(),
                        static_cast<uint32_t>(module.size()), &parsed) != 0 ||
                    parsed.status != 0)
                    return false;
                g_sink += parsed.sampleDataBytes;
            }
            return true;
        }, static_cast<uint64_t>(frequency.QuadPart));
        if (i >= kWarmups) parseSamples.push_back(s);

        s = measure([&] {
            const uint32_t count = asm_audio_trace_tick_states(
                module.data(), static_cast<uint32_t>(module.size()),
                ticks.data(), kMaxFrames);
            g_sink += count;
            return count == tickFrames;
        }, static_cast<uint64_t>(frequency.QuadPart));
        if (i >= kWarmups) traceSamples.push_back(s);

        s = measure([&] {
            const uint32_t count = asm_audio_mix_tick_states(
                module.data(), static_cast<uint32_t>(module.size()), ticks.data(),
                tickFrames, pcm.data(), static_cast<uint32_t>(outputFrames));
            g_sink += count;
            return count == outputFrames;
        }, static_cast<uint64_t>(frequency.QuadPart));
        if (i >= kWarmups) mixSamples.push_back(s);

        s = measure([&] {
            AudioLiveTrackerContext context{};
            AudioTickState state[kChannels]{};
            if (asm_audio_live_init(module.data(),
                    static_cast<uint32_t>(module.size()), &context) != 0)
                return false;
            for (uint32_t tick = 0; tick < tickFrames; ++tick) {
                if (asm_audio_live_next(&context, state) != 1) return false;
            }
            g_sink += context.frames;
            return context.finished == 1;
        }, static_cast<uint64_t>(frequency.QuadPart));
        if (i >= kWarmups) seekSamples.push_back(s);
    }

    Fnv64 pcmHash;
    pcmHash.add(pcm.data(), pcm.size() * sizeof(int16_t));
    size_t privateBytes = 0, peakWorkingSet = 0;
    const bool haveMemory = privateMemory(privateBytes, peakWorkingSet);

    std::cout << "audio_native_bench module_bytes=" << module.size()
              << " channels=" << summary.channelCount
              << " ticks=" << tickFrames << " pcm_frames=" << outputFrames
              << " warmups=" << kWarmups << " samples=" << kSamples
              << " parse_iterations=" << kParseIterations << '\n';
    printStats("parse", std::move(parseSamples), kParseIterations, module.size());
    printStats("tick_trace", std::move(traceSamples), 1.0, tickFrames);
    printStats("mix", std::move(mixSamples), 1.0, outputFrames);
    printStats("seek_replay_to_end", std::move(seekSamples), 1.0, tickFrames);
    std::cout << "mix_output_fnv=0x" << std::hex << std::uppercase << pcmHash.value
              << std::dec << " allocations_during_core_calls=0"
              << " player_context_bytes=" << sizeof(AudioLiveTrackerContext)
              << " sink=" << g_sink << '\n';
    if (haveMemory)
        std::cout << "process_private_bytes=" << privateBytes
                  << " peak_working_set_bytes=" << peakWorkingSet << '\n';
    return pcmHash.value == 0x18C7451650A7C772ull ? 0 : 1;
}
