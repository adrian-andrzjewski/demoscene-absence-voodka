// Bounded mutation and loop-clamp checks for the project MOD parser.

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include "audio_mod_abi.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

bool readModule(const char* path, std::vector<uint8_t>& bytes) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return false;
    const std::streamoff size = file.tellg();
    if (size <= 0 || size > 512 * 1024) return false;
    bytes.resize(static_cast<size_t>(size));
    file.seekg(0, std::ios::beg);
    return static_cast<bool>(file.read(reinterpret_cast<char*>(bytes.data()), size));
}

void writeBE16(std::vector<uint8_t>& bytes, size_t offset, uint16_t value) {
    bytes[offset] = static_cast<uint8_t>(value >> 8);
    bytes[offset + 1] = static_cast<uint8_t>(value);
}

class GuardedParser {
public:
    explicit GuardedParser(size_t maximumBytes) {
        SYSTEM_INFO info{};
        GetSystemInfo(&info);
        pageBytes_ = info.dwPageSize;
        dataPages_ = (maximumBytes + pageBytes_ - 1) / pageBytes_;
        allocationBytes_ = (dataPages_ + 1) * pageBytes_;
        allocation_ = static_cast<uint8_t*>(VirtualAlloc(
            nullptr, allocationBytes_, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (!allocation_) return;
        guard_ = allocation_ + dataPages_ * pageBytes_;
        DWORD oldProtection = 0;
        if (!VirtualProtect(guard_, pageBytes_, PAGE_NOACCESS, &oldProtection)) {
            VirtualFree(allocation_, 0, MEM_RELEASE);
            allocation_ = nullptr;
        }
    }

    ~GuardedParser() {
        if (allocation_) VirtualFree(allocation_, 0, MEM_RELEASE);
    }

    bool valid() const { return allocation_ != nullptr; }

    bool parse(const std::vector<uint8_t>& bytes, int expectation,
               audio_abi::Summary* firstResult = nullptr) {
        if (!allocation_ || bytes.size() > dataPages_ * pageBytes_) return false;
        uint8_t* const input = guard_ - bytes.size();
        DWORD oldProtection = 0;
        const uintptr_t pageStart = reinterpret_cast<uintptr_t>(input) &
                                    ~(static_cast<uintptr_t>(pageBytes_) - 1u);
        const size_t protectedBytes = static_cast<size_t>(
            reinterpret_cast<uintptr_t>(guard_) - pageStart);
        if (!bytes.empty()) {
            if (!VirtualProtect(reinterpret_cast<void*>(pageStart), protectedBytes,
                                PAGE_READWRITE, &oldProtection))
                return false;
            std::memcpy(input, bytes.data(), bytes.size());
            DWORD writable = 0;
            if (!VirtualProtect(reinterpret_cast<void*>(pageStart), protectedBytes,
                                PAGE_READONLY, &writable))
                return false;
        }

        audio_abi::Summary first{};
        audio_abi::Summary second{};
        const uint32_t firstStatus = asm_audio_parse_mod(
            bytes.empty() ? nullptr : input,
            static_cast<uint32_t>(bytes.size()), &first);
        const uint32_t secondStatus = asm_audio_parse_mod(
            bytes.empty() ? nullptr : input,
            static_cast<uint32_t>(bytes.size()), &second);
        const bool deterministic = firstStatus == secondStatus &&
            std::memcmp(&first, &second, sizeof first) == 0;
        const bool accepted = firstStatus == 0 && first.status == 0;
        const bool rejected = firstStatus != 0 && first.status != 0;
        bool outputClearedOnFailure = true;
        if (!accepted) {
            const auto* tail = reinterpret_cast<const uint8_t*>(&first) + sizeof(first.status);
            for (size_t i = sizeof(first.status); i < sizeof first; ++i) {
                if (tail[i - sizeof(first.status)] != 0) {
                    outputClearedOnFailure = false;
                    break;
                }
            }
        }

        DWORD ignored = 0;
        if (!bytes.empty())
            VirtualProtect(reinterpret_cast<void*>(pageStart), protectedBytes,
                           PAGE_READWRITE, &ignored);
        if (firstResult) *firstResult = first;
        const bool expectedState = expectation == 0 ||
            (expectation > 0 ? accepted : rejected);
        return deterministic && outputClearedOnFailure && expectedState;
    }

private:
    uint8_t* allocation_ = nullptr;
    uint8_t* guard_ = nullptr;
    size_t pageBytes_ = 0;
    size_t dataPages_ = 0;
    size_t allocationBytes_ = 0;
};

bool checkLoopClamp(GuardedParser& parser, const std::vector<uint8_t>& original,
                    size_t sampleIndex, uint16_t start, uint16_t length,
                    uint32_t expectedStart, uint32_t expectedEnd,
                    uint32_t expectedFlags) {
    std::vector<uint8_t> mutated = original;
    const size_t header = 20u + sampleIndex * 30u;
    writeBE16(mutated, header + 26u, start);
    writeBE16(mutated, header + 28u, length);
    audio_abi::Summary parsed{};
    if (!parser.parse(mutated, 1, &parsed)) return false;
    const auto& sample = parsed.samples[sampleIndex];
    const bool matches = sample.loopStart == expectedStart &&
                         sample.loopEnd == expectedEnd &&
                         sample.flags == expectedFlags;
    if (!matches)
        std::cerr << "loop clamp sample=" << sampleIndex << " input_start=" << start
                  << " input_length=" << length << " got={" << sample.loopStart
                  << ',' << sample.loopEnd << ',' << sample.flags << "} expected={"
                  << expectedStart << ',' << expectedEnd << ',' << expectedFlags << "}\n";
    return matches;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: audio_native_conformance_probe <module.mod>\n";
        return 2;
    }
    std::vector<uint8_t> module;
    if (!readModule(argv[1], module)) {
        std::cerr << "audio_native_conformance_probe: cannot read module\n";
        return 1;
    }
    audio_abi::Summary validSummary{};
    if (asm_audio_parse_mod(module.data(), static_cast<uint32_t>(module.size()),
                            &validSummary) != 0 || validSummary.status != 0)
        return 1;
    GuardedParser parser(module.size());
    if (!parser.valid()) return 1;

    uint32_t cases = 0;
    auto run = [&](const std::string& label, const std::vector<uint8_t>& bytes,
                   int expectedState) {
        ++cases;
        if (parser.parse(bytes, expectedState)) return true;
        std::cerr << "audio_native_conformance_probe: failed " << label
                  << " bytes=" << bytes.size()
                  << " expected_state=" << expectedState << '\n';
        return false;
    };

    // Every truncated title/header prefix must be rejected without reading
    // beyond the caller's exact view.
    for (size_t size = 0; size < 1084; ++size) {
        std::vector<uint8_t> truncated(module.begin(), module.begin() + size);
        if (!run("header truncation", truncated, -1)) return 1;
    }

    const size_t patternBytes = 64u * validSummary.channelCount * 4u;
    const size_t sampleEnd = static_cast<size_t>(validSummary.sampleDataOffset) +
                             validSummary.sampleDataBytes;
    const std::vector<size_t> cuts = {
        validSummary.patternDataOffset,
        validSummary.patternDataOffset + patternBytes - 1u,
        validSummary.patternDataOffset + patternBytes,
        validSummary.patternDataOffset + patternBytes + 1u,
        validSummary.sampleDataOffset - 1u,
        validSummary.sampleDataOffset,
        sampleEnd - 1u,
    };
    for (size_t size : cuts) {
        std::vector<uint8_t> truncated(module.begin(), module.begin() + size);
        if (!run("structural truncation", truncated, -1)) return 1;
    }
    if (!run("valid module", module, 1)) return 1;

    // Mutate each fixed header byte and boundary bytes in the first, middle,
    // and final pattern. A structurally valid mutation may parse; it must
    // remain deterministic and bounded either way.
    for (size_t offset = 0; offset < 1084; ++offset) {
        std::vector<uint8_t> mutated = module;
        mutated[offset] ^= 0x80u;
        if (!run("header mutation", mutated, 0)) return 1;
    }
    for (uint32_t pattern : {0u, validSummary.patternCount / 2u,
                             validSummary.patternCount - 1u}) {
        const size_t begin = validSummary.patternDataOffset +
                             static_cast<size_t>(pattern) * patternBytes;
        for (size_t byte : {size_t{0}, size_t{1}, patternBytes / 2u,
                            patternBytes - 4u, patternBytes - 1u}) {
            std::vector<uint8_t> mutated = module;
            mutated[begin + byte] ^= 0xFFu;
            if (!run("pattern mutation", mutated, 0)) return 1;
        }
    }

    // Oversized sample data must fail bounds validation. Loop fields are
    // clamped to the sample itself and only enabled when at least 3 bytes remain.
    std::vector<uint8_t> oversized = module;
    writeBE16(oversized, 20u + 22u, 0xFFFFu);
    if (!run("oversized sample", oversized, -1)) return 1;
    if (!checkLoopClamp(parser, module, 0, 0xFFFFu, 0x0010u,
                        validSummary.samples[0].length,
                        validSummary.samples[0].length, 0u) ||
        !checkLoopClamp(parser, module, 0, 50u, 0xFFFFu,
                        100u, validSummary.samples[0].length, 2u) ||
        !checkLoopClamp(parser, module, 0,
                        static_cast<uint16_t>((validSummary.samples[0].length - 2u) / 2u),
                        2u, validSummary.samples[0].length - 2u,
                        validSummary.samples[0].length, 0u)) {
        std::cerr << "audio_native_conformance_probe: sample loop clamp mismatch\n";
        return 1;
    }
    ++cases;
    ++cases;
    ++cases;

    std::cout << "audio_native_conformance_probe: PASS cases=" << cases
              << " header_truncations=1084 header_mutations=1084"
              << " loop_clamp=3 guard=PAGE_NOACCESS deterministic=yes\n";
    return 0;
}
