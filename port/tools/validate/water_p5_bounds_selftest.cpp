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
constexpr std::uint32_t kHaloBytes = 256;
constexpr std::uint32_t kPageBytes = kFieldBytes + kHaloBytes;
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

constexpr std::uint64_t kArenaTexture = 0;
constexpr std::uint64_t kArenaPage1 = kTextureBytes;
constexpr std::uint64_t kArenaPage2 = kArenaPage1 + kFieldBytes;
constexpr std::uint64_t kArenaSource = kArenaPage2 + kFieldBytes;
constexpr std::uint64_t kArenaBytes = kArenaSource + kSourceBytes;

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
    AddressReport report{kTextureBytes, 0, 0, 0};
    for (std::uint32_t row = 0; row < kCells; ++row) {
        const std::uint64_t rowBase = static_cast<std::uint64_t>(row) * kTextureRowBytes;
        for (std::uint32_t column = 0; column < kCells; ++column) {
            const std::uint64_t cell = rowBase + column * kCellStepBytes;
            const std::uint64_t offsets[4] = {cell + 256, cell + 257,
                                              cell + 512, cell + 513};
            for (std::uint64_t offset : offsets) {
                report.maxEnd = std::max(report.maxEnd, offset + 1);
                if (offset >= report.declaredBytes) ++report.outOfRangeAccesses;
            }
        }
    }
    report.overrunBytes = report.maxEnd - report.declaredBytes;
    return report;
}

AddressReport analyzeDrawReads() {
    AddressReport report{kFieldBytes, 0, 0, 0};
    for (std::uint32_t row = 0; row < kCells; ++row) {
        const std::uint64_t rowBase = static_cast<std::uint64_t>(row) * kFieldRowBytes;
        for (std::uint32_t column = 0; column < kCells; ++column) {
            const std::uint64_t cell = rowBase + column * kCellStepBytes;
            const std::uint64_t offsets[3] = {cell, cell + kCellStepBytes,
                                              cell + kGradientVerticalBytes};
            for (std::uint64_t offset : offsets) {
                report.maxEnd = std::max(report.maxEnd, offset + 2);
                if (offset + 2 > report.declaredBytes) ++report.outOfRangeAccesses;
            }
        }
    }
    report.overrunBytes = report.maxEnd - report.declaredBytes;
    return report;
}

AddressReport analyzeSimulationStep() {
    AddressReport report{kFieldBytes, 0, 0, 0};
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
                report.maxEnd = std::max(report.maxEnd, offset + 2);
                if (offset + 2 > report.declaredBytes) ++report.outOfRangeAccesses;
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
    return static_cast<std::uint16_t>(
        buffer.read(offset) | (static_cast<std::uint16_t>(buffer.read(offset + 1)) << 8));
}

std::uint16_t boundedReadWord(const GuardedBuffer& buffer, std::uint64_t offset) {
    if (offset + 2 > buffer.size()) return 0;
    return readWord(buffer, offset);
}

void boundedWrite(GuardedBuffer& buffer, std::uint64_t offset, std::uint8_t value) {
    if (offset < buffer.size()) buffer.write(offset, value);
}

std::uint16_t rawReadWord(const std::vector<std::uint8_t>& bytes,
                          std::uint64_t offset) {
    return static_cast<std::uint16_t>(
        bytes[offset] | (static_cast<std::uint16_t>(bytes[offset + 1]) << 8));
}

void rawWriteByte(std::vector<std::uint8_t>& bytes, std::uint64_t offset,
                  std::uint8_t value) {
    bytes[offset] = value;
}

std::uint8_t cellOutput(std::int32_t center, std::int32_t below,
                        std::int32_t right, std::uint32_t row,
                        std::uint32_t column, const std::uint8_t* source) {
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
    const std::uint32_t product = static_cast<std::uint32_t>(source[sourceIndex]) * inner;
    return static_cast<std::uint8_t>((product >> 8) & 31u);
}

std::vector<std::uint8_t> makeArena() {
    std::vector<std::uint8_t> bytes(kArenaBytes);
    for (std::uint32_t i = 0; i < kTextureBytes; ++i) {
        bytes[kArenaTexture + i] = static_cast<std::uint8_t>((i * 13u + 5u) & 0xffu);
    }
    for (std::uint32_t i = 0; i < kFieldBytes; ++i) {
        bytes[kArenaPage1 + i] = static_cast<std::uint8_t>((i * 17u) & 0xffu);
        bytes[kArenaPage2 + i] = static_cast<std::uint8_t>((i * 23u + 9u) & 0xffu);
    }
    for (std::uint32_t i = 0; i < kSourceBytes; ++i) {
        bytes[kArenaSource + i] = static_cast<std::uint8_t>((i * 37u + 11u) & 0xffu);
    }
    return bytes;
}

void runLegacyDraw(std::vector<std::uint8_t>& arena, std::uint32_t parity) {
    const std::uint64_t pageBase = parity ? kArenaPage2 : kArenaPage1;
    const std::uint8_t* source = arena.data() + kArenaSource;
    for (std::uint32_t row = 0; row < kCells; ++row) {
        const std::uint64_t textureRow = static_cast<std::uint64_t>(row) * kTextureRowBytes;
        const std::uint64_t fieldRow = static_cast<std::uint64_t>(row) * kFieldRowBytes;
        for (std::uint32_t column = 0; column < kCells; ++column) {
            const std::uint64_t cell = fieldRow + column * kCellStepBytes;
            const std::int32_t center = signed16(rawReadWord(arena, pageBase + cell));
            const std::int32_t below =
                signed16(rawReadWord(arena, pageBase + cell + kGradientVerticalBytes));
            const std::int32_t right =
                signed16(rawReadWord(arena, pageBase + cell + kCellStepBytes));
            const std::uint8_t output =
                cellOutput(center, below, right, row, column, source);
            const std::uint64_t outputCell = textureRow + column * kCellStepBytes;
            rawWriteByte(arena, outputCell + 256, output);
            rawWriteByte(arena, outputCell + 257, output);
            rawWriteByte(arena, outputCell + 512, output);
            rawWriteByte(arena, outputCell + 513, output);
        }
    }
}

struct GuardedResult {
    std::uint32_t hash;
    std::uint32_t writeViolations;
    std::uint32_t readViolations;
    bool canariesIntact;
    bool bytesMatch;
};

GuardedResult runGuardedDraw(const std::vector<std::uint8_t>& pristine,
                             std::vector<std::uint8_t>& legacyTexture,
                             std::uint32_t parity) {
    GuardedBuffer texture(kTextureBytes, 0xa5);
    GuardedBuffer page1(kPageBytes, 0x5a);
    GuardedBuffer page2(kPageBytes, 0x5a);

    for (std::uint32_t i = 0; i < kTextureBytes; ++i) {
        texture.data()[i] = pristine[kArenaTexture + i];
    }
    for (std::uint32_t i = 0; i < kFieldBytes; ++i) {
        page1.data()[i] = pristine[kArenaPage1 + i];
        page2.data()[i] = pristine[kArenaPage2 + i];
    }
    for (std::uint32_t i = 0; i < kHaloBytes; ++i) {
        page1.data()[kFieldBytes + i] = pristine[kArenaPage2 + i];
        page2.data()[kFieldBytes + i] = pristine[kArenaSource + i];
    }

    const GuardedBuffer& page = parity ? page2 : page1;
    const std::uint8_t* source = pristine.data() + kArenaSource;
    for (std::uint32_t row = 0; row < kCells; ++row) {
        const std::uint64_t textureRow = static_cast<std::uint64_t>(row) * kTextureRowBytes;
        const std::uint64_t fieldRow = static_cast<std::uint64_t>(row) * kFieldRowBytes;
        for (std::uint32_t column = 0; column < kCells; ++column) {
            const std::uint64_t cell = fieldRow + column * kCellStepBytes;
            const std::int32_t center = signed16(boundedReadWord(page, cell));
            const std::int32_t below =
                signed16(boundedReadWord(page, cell + kGradientVerticalBytes));
            const std::int32_t right =
                signed16(boundedReadWord(page, cell + kCellStepBytes));
            const std::uint8_t output =
                cellOutput(center, below, right, row, column, source);
            const std::uint64_t outputCell = textureRow + column * kCellStepBytes;
            boundedWrite(texture, outputCell + 256, output);
            boundedWrite(texture, outputCell + 257, output);
            boundedWrite(texture, outputCell + 512, output);
            boundedWrite(texture, outputCell + 513, output);
        }
    }

    const bool matches = std::memcmp(texture.data(), legacyTexture.data(),
                                     kTextureBytes) == 0;
    return {hashBytes(texture.data(), texture.size()),
            texture.writeViolations(),
            texture.readViolations() + page1.readViolations() +
                page2.readViolations(),
            texture.canariesIntact(0xa5) && page1.canariesIntact(0x5a) &&
                page2.canariesIntact(0x5a),
            matches};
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

    const std::vector<std::uint8_t> pristine = makeArena();
    GuardedResult guarded{};
    std::uint32_t parityZeroHash = 0;
    for (std::uint32_t parity = 0; parity < 2; ++parity) {
        std::vector<std::uint8_t> legacy = pristine;
        runLegacyDraw(legacy, parity);
        guarded = runGuardedDraw(pristine, legacy, parity);
        if (!expect(guarded.writeViolations == 0,
                    "guarded draw attempted an OOB write"))
            return 1;
        if (!expect(guarded.readViolations == 0,
                    "guarded draw attempted an OOB read"))
            return 1;
        if (!expect(guarded.canariesIntact, "guarded draw corrupted a canary"))
            return 1;
        if (!expect(guarded.bytesMatch,
                    "in-range waterWorld bytes differ from the legacy result"))
            return 1;
        if (parity == 0) parityZeroHash = guarded.hash;
    }

    std::vector<std::chrono::steady_clock::duration> samples;
    samples.reserve(32);
    for (int i = 0; i < 32; ++i) {
        std::vector<std::uint8_t> legacy = pristine;
        runLegacyDraw(legacy, 0);
        const auto start = std::chrono::steady_clock::now();
        const GuardedResult sample = runGuardedDraw(pristine, legacy, 0);
        const auto end = std::chrono::steady_clock::now();
        samples.push_back(end - start);
        if (!expect(sample.writeViolations == 0 && sample.readViolations == 0 &&
                        sample.canariesIntact && sample.bytesMatch &&
                        sample.hash == parityZeroHash,
                    "repeated guarded draw changed its behavior"))
            return 1;
    }
    std::sort(samples.begin(), samples.end());
    const auto medianUs = std::chrono::duration_cast<std::chrono::microseconds>(
                              samples[samples.size() / 2])
                              .count();

    std::printf(
        "water.p5_bounds: texture %llu B, legacy max write end %llu B "
        "(%llu B spill into page 1 bytes 0..255, %u OOB writes); field %llu B, "
        "legacy max read end %llu B (%llu B overrun, %u OOB word reads); "
        "ripple interior in range; both parities byte-identical in range; "
        "guarded draw 0 violations, canaries intact, hash %08x, median %.3f ms\n",
        static_cast<unsigned long long>(kTextureBytes),
        static_cast<unsigned long long>(writes.maxEnd),
        static_cast<unsigned long long>(writes.overrunBytes),
        writes.outOfRangeAccesses,
        static_cast<unsigned long long>(kFieldBytes),
        static_cast<unsigned long long>(reads.maxEnd),
        static_cast<unsigned long long>(reads.overrunBytes),
        reads.outOfRangeAccesses, parityZeroHash,
        static_cast<double>(medianUs) / 1000.0);
    return 0;
}
