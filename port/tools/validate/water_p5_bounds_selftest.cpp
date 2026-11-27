#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

constexpr std::uint32_t kCells = 128;
constexpr std::uint32_t kFieldBytes = kCells * kCells * 2;
constexpr std::uint32_t kTextureBytes = 256 * 256;
constexpr std::uint32_t kTextureRowBytes = 512;
constexpr std::uint32_t kFieldRowBytes = 256;
constexpr std::uint32_t kCellStepBytes = 2;
constexpr std::uint32_t kGradientVerticalBytes = 256;
constexpr std::uint32_t kGuardBytes = 64;
constexpr std::uint32_t kSourceBytes = 128 * 128;
constexpr std::uint32_t kInteriorCells = 126;
constexpr std::uint32_t kInteriorStartWords = 129;
constexpr std::uint32_t kDampingShift = 6;

constexpr std::uint64_t kLegacyMaxWriteEnd =
    (kCells - 1) * kTextureRowBytes + (kCells - 1) * kCellStepBytes + 512 + 2;
constexpr std::uint64_t kLegacyMaxReadEnd =
    (kCells - 1) * kFieldRowBytes + (kCells - 1) * kCellStepBytes +
    kGradientVerticalBytes + 2;
constexpr std::uint64_t kLegacySpillBytes = kLegacyMaxWriteEnd - kTextureBytes;
constexpr std::uint64_t kLegacyReadOverrunBytes = kLegacyMaxReadEnd - kFieldBytes;

struct AddressReport {
    std::uint64_t declaredBytes;
    std::uint64_t maxEnd;
    std::uint64_t overrunBytes;
    std::uint32_t outOfRangeAccesses;
    std::uint32_t totalAccesses;
};

std::int32_t signed16(std::uint16_t bits) {
    return bits <= 0x7fffu ? static_cast<std::int32_t>(bits)
                           : static_cast<std::int32_t>(bits) - 0x10000;
}

std::int32_t arithmeticShiftRight(std::int32_t value, unsigned shift) {
    if (value >= 0) return value >> shift;
    const std::int32_t divisor = 1 << shift;
    return -(((-value) + divisor - 1) / divisor);
}

std::uint32_t hashBytes(const std::uint8_t* data, std::size_t size,
                        std::uint32_t seed = 0x811c9dc5u) {
    std::uint32_t hash = seed;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= data[i];
        hash *= 0x01000193u;
    }
    return hash;
}

AddressReport analyzeDrawWrites() {
    AddressReport report{kTextureBytes, 0, 0, 0, 0};
    for (std::uint32_t row = 0; row < kCells; ++row) {
        const std::uint64_t rowBase = static_cast<std::uint64_t>(row) * kTextureRowBytes;
        for (std::uint32_t column = 0; column < kCells; ++column) {
            const std::uint64_t cell = rowBase + column * kCellStepBytes;
            const std::uint64_t offsets[4] = {cell + 256, cell + 257,
                                              cell + 512, cell + 513};
            for (std::uint64_t offset : offsets) {
                const std::uint64_t end = offset + 1;
                ++report.totalAccesses;
                report.maxEnd = std::max(report.maxEnd, end);
                if (offset >= report.declaredBytes) ++report.outOfRangeAccesses;
            }
        }
    }
    report.overrunBytes = report.maxEnd - report.declaredBytes;
    return report;
}

AddressReport analyzeDrawReads() {
    AddressReport report{kFieldBytes, 0, 0, 0, 0};
    for (std::uint32_t row = 0; row < kCells; ++row) {
        const std::uint64_t rowBase = static_cast<std::uint64_t>(row) * kFieldRowBytes;
        for (std::uint32_t column = 0; column < kCells; ++column) {
            const std::uint64_t cell = rowBase + column * kCellStepBytes;
            const std::uint64_t offsets[3] = {cell, cell + kCellStepBytes,
                                              cell + kGradientVerticalBytes};
            for (std::uint64_t offset : offsets) {
                const std::uint64_t end = offset + 2;
                ++report.totalAccesses;
                report.maxEnd = std::max(report.maxEnd, end);
                if (end > report.declaredBytes) ++report.outOfRangeAccesses;
            }
        }
    }
    report.overrunBytes = report.maxEnd - report.declaredBytes;
    return report;
}

AddressReport analyzeSimulationStep() {
    AddressReport report{kFieldBytes, 0, 0, 0, 0};
    for (std::uint32_t row = 0; row < kInteriorCells; ++row) {
        const std::uint64_t rowBase =
            static_cast<std::uint64_t>(kInteriorStartWords) * kCellStepBytes +
            row * kFieldRowBytes;
        for (std::uint32_t column = 0; column < kInteriorCells; ++column) {
            const std::uint64_t cell = rowBase + column * kCellStepBytes;
            const std::uint64_t offsets[5] = {cell, cell + kCellStepBytes,
                                              cell + kGradientVerticalBytes,
                                              cell - kCellStepBytes,
                                              cell - kGradientVerticalBytes};
            for (std::uint64_t offset : offsets) {
                const std::uint64_t end = offset + 2;
                ++report.totalAccesses;
                report.maxEnd = std::max(report.maxEnd, end);
                if (end > report.declaredBytes) ++report.outOfRangeAccesses;
            }
        }
    }
    report.overrunBytes = report.maxEnd > report.declaredBytes
                              ? report.maxEnd - report.declaredBytes
                              : 0;
    return report;
}

class GuardedBuffer {
public:
    GuardedBuffer(std::uint32_t declaredBytes, std::uint8_t guardByte)
        : declaredBytes_(declaredBytes),
          storage_(kGuardBytes + declaredBytes + kGuardBytes, guardByte),
          data_(storage_.data() + kGuardBytes) {}

    std::uint32_t size() const { return declaredBytes_; }
    std::uint8_t* data() { return data_; }
    const std::uint8_t* data() const { return data_; }

    void write(std::uint64_t offset, std::uint8_t value) {
        if (offset >= declaredBytes_) {
            ++writeViolations_;
            return;
        }
        data_[offset] = value;
    }

    std::uint8_t read(std::uint64_t offset) const {
        if (offset >= declaredBytes_) {
            ++readViolations_;
            return 0;
        }
        return data_[offset];
    }

    std::uint32_t writeViolations() const { return writeViolations_; }
    std::uint32_t readViolations() const { return readViolations_; }

    bool canariesIntact(std::uint8_t expected) const {
        for (std::uint32_t i = 0; i < kGuardBytes; ++i) {
            if (storage_[i] != expected) return false;
            if (storage_[kGuardBytes + declaredBytes_ + i] != expected) return false;
        }
        return true;
    }

private:
    std::uint32_t declaredBytes_;
    std::vector<std::uint8_t> storage_;
    std::uint8_t* data_;
    mutable std::uint32_t readViolations_ = 0;
    std::uint32_t writeViolations_ = 0;
};

std::uint16_t readWord(const GuardedBuffer& buffer, std::uint64_t offset) {
    const std::uint8_t low = buffer.read(offset);
    const std::uint8_t high = buffer.read(offset + 1);
    return static_cast<std::uint16_t>(low | (static_cast<std::uint16_t>(high) << 8));
}

void writeWord(GuardedBuffer& buffer, std::uint64_t offset, std::uint16_t value) {
    buffer.write(offset, static_cast<std::uint8_t>(value & 0xffu));
    buffer.write(offset + 1, static_cast<std::uint8_t>(value >> 8));
}

std::uint16_t boundedReadWord(const GuardedBuffer& buffer, std::uint64_t offset) {
    if (offset + 2 > buffer.size()) return 0;
    return readWord(buffer, offset);
}

void boundedWrite(GuardedBuffer& buffer, std::uint64_t offset, std::uint8_t value) {
    if (offset < buffer.size()) buffer.write(offset, value);
}

std::uint16_t rippleStep(std::uint16_t north, std::uint16_t south,
                         std::uint16_t east, std::uint16_t west,
                         std::uint16_t previous) {
    const auto sum = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(north + south) + east) + west));
    const std::int32_t average = arithmeticShiftRight(signed16(sum), 1);
    const auto difference = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(average) - previous);
    const std::int32_t delta = signed16(difference);
    const std::int32_t damped = arithmeticShiftRight(delta, kDampingShift);
    const auto result = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(delta) - static_cast<std::uint16_t>(damped));
    return result;
}

struct GuardedResult {
    std::uint32_t hash;
    std::uint32_t writeViolations;
    std::uint32_t readViolations;
    bool canariesIntact;
};

GuardedResult runGuardedPass() {
    GuardedBuffer texture(kTextureBytes, 0xa5);
    GuardedBuffer pageA(kFieldBytes, 0x5a);
    GuardedBuffer pageB(kFieldBytes, 0x5a);
    std::vector<std::uint8_t> source(kSourceBytes);

    for (std::uint32_t i = 0; i < kSourceBytes; ++i) {
        source[i] = static_cast<std::uint8_t>((i * 37u + 11u) & 0xffu);
    }
    for (std::uint32_t i = 0; i < kFieldBytes; ++i) {
        const std::uint8_t value = static_cast<std::uint8_t>((i * 17u) & 0xffu);
        pageA.data()[i] = value;
        pageB.data()[i] = static_cast<std::uint8_t>(value ^ 0x80u);
    }

    for (std::uint32_t row = 0; row < kCells; ++row) {
        const std::uint64_t textureRow = static_cast<std::uint64_t>(row) * kTextureRowBytes;
        const std::uint64_t fieldRow = static_cast<std::uint64_t>(row) * kFieldRowBytes;
        for (std::uint32_t column = 0; column < kCells; ++column) {
            const std::uint64_t cell = fieldRow + column * kCellStepBytes;
            const std::int32_t center = signed16(boundedReadWord(pageA, cell));
            const std::int32_t below =
                signed16(boundedReadWord(pageA, cell + kGradientVerticalBytes));
            const std::int32_t right =
                signed16(boundedReadWord(pageA, cell + kCellStepBytes));
            const std::int32_t vertical = static_cast<std::int16_t>(center - below);
            const std::int32_t horizontal = static_cast<std::int16_t>(center - right);
            const std::uint8_t inner = static_cast<std::uint8_t>(
                (128 - static_cast<std::uint16_t>(vertical)) & 0xffu);
            const std::int32_t yOffset =
                arithmeticShiftRight(vertical, 3) + static_cast<std::int32_t>(row);
            const std::int32_t xOffset =
                arithmeticShiftRight(horizontal, 3) + static_cast<std::int32_t>(column);
            const std::uint32_t sourceIndex = static_cast<std::uint16_t>(
                (static_cast<std::uint16_t>(yOffset) << 7) +
                static_cast<std::uint16_t>(xOffset)) % kSourceBytes;
            const std::uint32_t product =
                static_cast<std::uint32_t>(source[sourceIndex]) * inner;
            const std::uint8_t output = static_cast<std::uint8_t>((product >> 8) & 31u);

            const std::uint64_t outputCell =
                textureRow + column * kCellStepBytes;
            boundedWrite(texture, outputCell + 256, output);
            boundedWrite(texture, outputCell + 257, output);
            boundedWrite(texture, outputCell + 512, output);
            boundedWrite(texture, outputCell + 513, output);
        }
    }

    for (std::uint32_t row = 0; row < kInteriorCells; ++row) {
        const std::uint64_t rowBase =
            static_cast<std::uint64_t>(kInteriorStartWords) * kCellStepBytes +
            row * kFieldRowBytes;
        for (std::uint32_t column = 0; column < kInteriorCells; ++column) {
            const std::uint64_t cell = rowBase + column * kCellStepBytes;
            const std::uint16_t next = rippleStep(
                readWord(pageB, cell + kGradientVerticalBytes),
                readWord(pageB, cell - kGradientVerticalBytes),
                readWord(pageB, cell + kCellStepBytes),
                readWord(pageB, cell - kCellStepBytes),
                readWord(pageA, cell));
            writeWord(pageA, cell, next);
        }
    }

    return {hashBytes(texture.data(), texture.size()),
            texture.writeViolations() + pageA.writeViolations(),
            texture.readViolations() + pageA.readViolations() +
                pageB.readViolations(),
            texture.canariesIntact(0xa5) && pageA.canariesIntact(0x5a) &&
                pageB.canariesIntact(0x5a)};
}

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.p5_bounds: %s\n", message);
    return condition;
}

} // namespace

int main() {
    const AddressReport writes = analyzeDrawWrites();
    const AddressReport reads = analyzeDrawReads();
    const AddressReport simulation = analyzeSimulationStep();

    if (!expect(writes.maxEnd == kLegacyMaxWriteEnd,
                "legacy draw write extent does not match the closed-form bound"))
        return 1;
    if (!expect(writes.overrunBytes == kLegacySpillBytes,
                "legacy draw does not spill 256 bytes into page 1"))
        return 1;
    if (!expect(writes.outOfRangeAccesses == 256,
                "legacy draw does not perform 256 out-of-range writes"))
        return 1;
    if (!expect(writes.overrunBytes <= kFieldBytes,
                "legacy draw spill exceeds the adjacent ripple page"))
        return 1;
    if (!expect(reads.maxEnd == kLegacyMaxReadEnd,
                "legacy draw read extent does not match the closed-form bound"))
        return 1;
    if (!expect(reads.overrunBytes == kLegacyReadOverrunBytes,
                "legacy draw does not over-read 256 bytes past a ripple page"))
        return 1;
    if (!expect(reads.outOfRangeAccesses == 129,
                "legacy draw does not perform 129 out-of-range word reads"))
        return 1;
    if (!expect(simulation.outOfRangeAccesses == 0 && simulation.overrunBytes == 0,
                "ripple recurrence interior unexpectedly leaves the field"))
        return 1;

    GuardedResult guarded = runGuardedPass();
    if (!expect(guarded.writeViolations == 0, "guarded pass attempted an OOB write"))
        return 1;
    if (!expect(guarded.readViolations == 0, "guarded pass attempted an OOB read"))
        return 1;
    if (!expect(guarded.canariesIntact, "guarded pass corrupted a canary"))
        return 1;

    std::vector<std::chrono::steady_clock::duration> samples;
    samples.reserve(32);
    std::uint32_t repeatHash = 0;
    for (int i = 0; i < 32; ++i) {
        const auto start = std::chrono::steady_clock::now();
        const GuardedResult sample = runGuardedPass();
        const auto end = std::chrono::steady_clock::now();
        samples.push_back(end - start);
        if (i == 0) repeatHash = sample.hash;
        if (!expect(sample.writeViolations == 0 && sample.readViolations == 0 &&
                        sample.canariesIntact,
                    "repeated guarded pass changed its bounds behavior"))
            return 1;
        if (!expect(sample.hash == guarded.hash,
                    "guarded pass output is not deterministic"))
            return 1;
    }
    if (!expect(repeatHash == guarded.hash,
                "first repeated hash differs from the initial pass")) return 1;

    std::sort(samples.begin(), samples.end());
    const auto medianUs = std::chrono::duration_cast<std::chrono::microseconds>(
                              samples[samples.size() / 2])
                              .count();

    std::printf(
        "water.p5_bounds: texture %llu B, legacy max write end %llu B "
        "(%llu B spill into page 1 bytes 0..255, %u OOB writes); field %llu B, "
        "legacy max read end "
        "%llu B (%llu B overrun, %u OOB word reads); ripple interior in range; "
        "guarded pass 0 violations, canaries intact, hash %08x, median %.3f ms\n",
        static_cast<unsigned long long>(kTextureBytes),
        static_cast<unsigned long long>(writes.maxEnd),
        static_cast<unsigned long long>(writes.overrunBytes),
        writes.outOfRangeAccesses,
        static_cast<unsigned long long>(kFieldBytes),
        static_cast<unsigned long long>(reads.maxEnd),
        static_cast<unsigned long long>(reads.overrunBytes),
        reads.outOfRangeAccesses, guarded.hash,
        static_cast<double>(medianUs) / 1000.0);
    return 0;
}
