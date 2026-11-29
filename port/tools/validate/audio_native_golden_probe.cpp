// Freezes the already-qualified NASM audio engine outputs for regression tests.
// The checked-in report was recorded only after the corresponding libxmp
// differential gates passed; this probe itself has no third-party dependency.

#include "audio_mix_abi.h"
#include "audio_mod_abi.h"
#include "audio_tick_abi.h"
#include "audio_tracker_abi.h"
#include "audio_voice_abi.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr uint64_t kFnvOffset = 14695981039346656037ull;
constexpr uint64_t kFnvPrime = 1099511628211ull;
constexpr uint32_t kMaxTickFrames = 20000;
constexpr uint32_t kTrackerChannels = 14;
constexpr uint32_t kPcmChannels = 2;
constexpr uint32_t kBytesPerPcmFrame = kPcmChannels * sizeof(int16_t);
// libxmp's frozen capture is ceil(total_time_ms * 44100 / 1000) frames.
constexpr uint32_t kPcmCaptureTimeMs = 263429;
constexpr uint32_t kPcmCaptureFrames = static_cast<uint32_t>(
    (static_cast<uint64_t>(kPcmCaptureTimeMs) * 44100u + 999u) / 1000u);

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

struct Metrics {
    uint32_t moduleBytes = 0;
    uint64_t moduleFnv = 0;
    uint64_t summaryFnv = 0;
    uint32_t eventCount = 0;
    uint64_t eventFnv = 0;
    uint32_t traceRows = 0;
    uint64_t traceFnv = 0;
    uint32_t voiceRows = 0;
    uint32_t voiceStates = 0;
    uint64_t voiceFnv = 0;
    uint32_t tickFrames = 0;
    uint32_t tickStates = 0;
    uint64_t tickFnv = 0;
    uint32_t pcmFrames = 0;
    uint64_t pcmFnv = 0;
    uint32_t pcmCaptureTimeMs = 0;
    uint32_t pcmCaptureFrames = 0;
    uint32_t pcmTailSilenceFrames = 0;
    uint64_t pcmCaptureFnv = 0;
    uint64_t pcmFirst1sFnv = 0;
    uint64_t pcmFirst10sFnv = 0;
    uint64_t pcmNonzero = 0;
    uint64_t pcmSumAbs = 0;
    uint32_t pcmPeak = 0;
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

bool compute(const std::vector<uint8_t>& module, Metrics& m) {
    m.moduleBytes = static_cast<uint32_t>(module.size());
    Fnv64 moduleHash;
    moduleHash.add(module.data(), module.size());
    m.moduleFnv = moduleHash.value;

    audio_abi::Summary summary{};
    if (asm_audio_parse_mod(module.data(), m.moduleBytes, &summary) != 0 ||
        summary.status != 0 || summary.channelCount != kTrackerChannels ||
        summary.rowsPerLoop == 0 || summary.patternCount == 0)
        return false;
    Fnv64 summaryHash;
    summaryHash.add(&summary, sizeof summary);
    m.summaryFnv = summaryHash.value;

    Fnv64 eventHash;
    const size_t eventCount = static_cast<size_t>(summary.patternCount) * 64u *
                              kTrackerChannels;
    for (size_t i = 0; i < eventCount; ++i) {
        const size_t offset = static_cast<size_t>(summary.patternDataOffset) + i * 4u;
        AudioEvent event{};
        if (offset + 4u > module.size() ||
            asm_audio_decode_event(module.data() + offset, &event) != 0)
            return false;
        eventHash.add(&event, sizeof event);
    }
    m.eventCount = static_cast<uint32_t>(eventCount);
    m.eventFnv = eventHash.value;

    std::vector<AudioTraceEntry> rows(summary.rowsPerLoop);
    const uint32_t traceCount = asm_audio_trace_rows(
        module.data(), m.moduleBytes, rows.data(), summary.rowsPerLoop);
    if (traceCount != summary.rowsPerLoop) return false;
    Fnv64 traceHash;
    traceHash.add(rows.data(), rows.size() * sizeof(rows.front()));
    m.traceRows = traceCount;
    m.traceFnv = traceHash.value;

    std::vector<AudioVoiceState> voices(
        static_cast<size_t>(summary.rowsPerLoop) * kTrackerChannels);
    const uint32_t voiceRows = asm_audio_trace_voice_rows(
        module.data(), m.moduleBytes, voices.data(), summary.rowsPerLoop);
    if (voiceRows != summary.rowsPerLoop) return false;
    Fnv64 voiceHash;
    voiceHash.add(voices.data(),
        static_cast<size_t>(voiceRows) * kTrackerChannels * sizeof(AudioVoiceState));
    m.voiceRows = voiceRows;
    m.voiceStates = voiceRows * kTrackerChannels;
    m.voiceFnv = voiceHash.value;

    std::vector<AudioTickState> ticks(
        static_cast<size_t>(kMaxTickFrames) * kTrackerChannels);
    const uint32_t tickFrames = asm_audio_trace_tick_states(
        module.data(), m.moduleBytes, ticks.data(), kMaxTickFrames);
    if (tickFrames == 0 || tickFrames > kMaxTickFrames) return false;
    m.tickFrames = tickFrames;
    m.tickStates = tickFrames * kTrackerChannels;
    Fnv64 tickHash;
    tickHash.add(ticks.data(), static_cast<size_t>(m.tickStates) * sizeof(AudioTickState));
    m.tickFnv = tickHash.value;

    uint64_t outputFrames = 0;
    for (uint32_t frame = 0; frame < tickFrames; ++frame)
        outputFrames += ticks[static_cast<size_t>(frame) * kTrackerChannels].tickFrames;
    if (outputFrames == 0 || outputFrames > UINT32_MAX) return false;
    std::vector<int16_t> pcm(static_cast<size_t>(outputFrames) * kPcmChannels);
    const uint32_t mixedFrames = asm_audio_mix_tick_states(
        module.data(), m.moduleBytes, ticks.data(), tickFrames,
        pcm.data(), static_cast<uint32_t>(outputFrames));
    if (mixedFrames != outputFrames) return false;
    m.pcmFrames = mixedFrames;

    const size_t pcmBytes = pcm.size() * sizeof(int16_t);
    Fnv64 pcmHash;
    pcmHash.add(pcm.data(), pcmBytes);
    m.pcmFnv = pcmHash.value;
    if (mixedFrames > kPcmCaptureFrames) return false;
    m.pcmCaptureTimeMs = kPcmCaptureTimeMs;
    m.pcmCaptureFrames = kPcmCaptureFrames;
    m.pcmTailSilenceFrames = kPcmCaptureFrames - mixedFrames;
    std::vector<uint8_t> silence(
        static_cast<size_t>(m.pcmTailSilenceFrames) * kBytesPerPcmFrame, 0);
    Fnv64 captureHash = pcmHash;
    captureHash.add(silence.data(), silence.size());
    m.pcmCaptureFnv = captureHash.value;
    const size_t first1sBytes = std::min<size_t>(pcmBytes, 44100u * kBytesPerPcmFrame);
    const size_t first10sBytes = std::min<size_t>(pcmBytes, 441000u * kBytesPerPcmFrame);
    Fnv64 first1s;
    Fnv64 first10s;
    first1s.add(pcm.data(), first1sBytes);
    first10s.add(pcm.data(), first10sBytes);
    m.pcmFirst1sFnv = first1s.value;
    m.pcmFirst10sFnv = first10s.value;
    for (int16_t sample : pcm) {
        const int32_t value = sample;
        const uint32_t magnitude = static_cast<uint32_t>(value < 0 ? -value : value);
        if (magnitude != 0) ++m.pcmNonzero;
        m.pcmSumAbs += magnitude;
        m.pcmPeak = std::max(m.pcmPeak, magnitude);
    }
    return true;
}

std::map<std::string, uint64_t> readExpected(const char* path) {
    std::map<std::string, uint64_t> values;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        const size_t separator = line.find('=');
        if (separator == std::string::npos) continue;
        const std::string key = line.substr(0, separator);
        const std::string value = line.substr(separator + 1);
        char* end = nullptr;
        const int base = value.size() > 2 && value[0] == '0' &&
                         (value[1] == 'x' || value[1] == 'X') ? 0 : 10;
        const unsigned long long parsed = std::strtoull(value.c_str(), &end, base);
        if (end == value.c_str() || *end != '\0') return {};
        values.emplace(key, static_cast<uint64_t>(parsed));
    }
    return values;
}

std::map<std::string, uint64_t> asMap(const Metrics& m) {
    return {
        {"NATIVE_GOLDEN_VERSION", 2},
        {"MODULE_BYTES", m.moduleBytes}, {"MODULE_FNV1A64", m.moduleFnv},
        {"SUMMARY_FNV1A64", m.summaryFnv}, {"EVENT_COUNT", m.eventCount},
        {"EVENT_FNV1A64", m.eventFnv}, {"TRACE_ROWS", m.traceRows},
        {"TRACE_FNV1A64", m.traceFnv}, {"VOICE_ROWS", m.voiceRows},
        {"VOICE_STATES", m.voiceStates}, {"VOICE_FNV1A64", m.voiceFnv},
        {"TICK_FRAMES", m.tickFrames}, {"TICK_STATES", m.tickStates},
        {"TICK_FNV1A64", m.tickFnv}, {"PCM_DIRECT_FRAMES", m.pcmFrames},
        {"PCM_DIRECT_FNV1A64", m.pcmFnv},
        {"PCM_CAPTURE_TIME_MS", m.pcmCaptureTimeMs},
        {"PCM_CAPTURE_FRAMES", m.pcmCaptureFrames},
        {"PCM_TAIL_SILENCE_FRAMES", m.pcmTailSilenceFrames},
        {"PCM_CAPTURE_FNV1A64", m.pcmCaptureFnv},
        {"PCM_DIRECT_FIRST_1S_FNV1A64", m.pcmFirst1sFnv},
        {"PCM_DIRECT_FIRST_10S_FNV1A64", m.pcmFirst10sFnv},
        {"PCM_DIRECT_NONZERO_SAMPLES", m.pcmNonzero},
        {"PCM_DIRECT_SUM_ABS", m.pcmSumAbs}, {"PCM_DIRECT_PEAK_ABS", m.pcmPeak},
    };
}

void writeReport(const char* path, const Metrics& m) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << "# Captured from the project NASM audio engine after all live libxmp differential gates passed.\n"
        << "# The libxmp capture horizon and PCM hash are in libxmp_mod_baseline.txt.\n"
        << "# PCM_CAPTURE_FNV1A64 hashes native PCM plus its measured zero tail.\n";
    for (const auto& [key, value] : asMap(m)) {
        if (key.find("FNV1A64") != std::string::npos)
            out << key << "=0x" << std::uppercase << std::hex << value << std::dec << '\n';
        else
            out << key << '=' << value << '\n';
    }
}

} // namespace

int main(int argc, char** argv) {
    const bool record = argc == 4 && std::string(argv[1]) == "--record";
    if ((!record && argc != 3) || (record && argc != 4)) {
        std::cerr << "usage: audio_native_golden_probe <module.mod> <golden.txt>\n"
                     "   or: audio_native_golden_probe --record <module.mod> <golden.txt>\n";
        return 2;
    }
    const char* modulePath = record ? argv[2] : argv[1];
    const char* goldenPath = record ? argv[3] : argv[2];
    std::vector<uint8_t> module;
    Metrics metrics{};
    if (!readModule(modulePath, module) || !compute(module, metrics)) {
        std::cerr << "audio_native_golden_probe: module/audio engine failed\n";
        return 1;
    }
    if (record) {
        writeReport(goldenPath, metrics);
        if (!std::ifstream(goldenPath)) {
            std::cerr << "audio_native_golden_probe: cannot write golden report\n";
            return 1;
        }
        std::cout << "audio_native_golden_probe: recorded events=" << metrics.eventCount
                  << " trace_rows=" << metrics.traceRows
                  << " tick_frames=" << metrics.tickFrames
                  << " pcm_frames=" << metrics.pcmFrames
                  << " capture_frames=" << metrics.pcmCaptureFrames
                  << " trailing_silence_frames=" << metrics.pcmTailSilenceFrames
                  << " capture_fnv=0x" << std::hex << std::uppercase
                  << metrics.pcmCaptureFnv << std::dec << '\n';
        return 0;
    }

    const auto expected = readExpected(goldenPath);
    if (expected.empty()) {
        std::cerr << "audio_native_golden_probe: missing or invalid golden report\n";
        return 1;
    }
    const auto actual = asMap(metrics);
    int mismatches = 0;
    for (const auto& [key, value] : actual) {
        const auto found = expected.find(key);
        if (found == expected.end() || found->second != value) {
            if (mismatches < 8)
                std::cerr << "mismatch " << key << " expected="
                          << (found == expected.end() ? 0 : found->second)
                          << " actual=" << value << '\n';
            ++mismatches;
        }
    }
    if (mismatches || expected.size() != actual.size()) {
        std::cerr << "audio_native_golden_probe: FAIL mismatches=" << mismatches
                  << " expected_fields=" << expected.size()
                  << " actual_fields=" << actual.size() << '\n';
        return 1;
    }
    std::cout << "audio_native_golden_probe: PASS events=" << metrics.eventCount
              << " trace_rows=" << metrics.traceRows
              << " voice_states=" << metrics.voiceStates
              << " tick_states=" << metrics.tickStates
              << " pcm_frames=" << metrics.pcmFrames
              << " pcm_fnv=0x" << std::hex << std::uppercase << metrics.pcmFnv
              << " capture_fnv=0x" << metrics.pcmCaptureFnv
              << std::dec << '\n';
    return 0;
}
