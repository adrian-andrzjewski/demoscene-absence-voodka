#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

constexpr std::uint32_t kP2Width = 320;
constexpr std::uint32_t kP2Height = 200;
constexpr std::uint32_t kP2FieldWords = kP2Width * kP2Height;
constexpr std::uint32_t kP2SourceBase = 60 * 320;
constexpr std::uint32_t kP2AssetBytes = 64000;
constexpr std::uint32_t kP2InteriorRows = 80;
constexpr std::uint32_t kP2InteriorColumns = 318;
constexpr std::uint32_t kP2InteriorStart = 321;
constexpr std::uint32_t kP2Damping = 6;

constexpr std::uint32_t kP5Size = 128;
constexpr std::uint32_t kP5AssetBytes = 128 * 128;
constexpr std::uint32_t kP5FieldWords = kP5Size * kP5Size;
constexpr std::uint32_t kP5HaloWords = 128;
constexpr std::uint32_t kP5Interior = 126;
constexpr std::uint32_t kP5InteriorStart = 129;
constexpr std::uint32_t kP5Damping = 6;

constexpr std::uint32_t kFrames = 32;

struct Frequency {
    std::uint64_t samples;
    std::uint64_t legacyExceeds;
    std::uint64_t enhancedExceeds;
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

std::uint32_t nextRandom(std::uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

std::uint16_t rippleStep(std::uint16_t north, std::uint16_t south,
                         std::uint16_t east, std::uint16_t west,
                         std::uint16_t previous, unsigned damping) {
    const auto sum = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(north + south) + east) + west));
    const std::int32_t average = arithmeticShiftRight(signed16(sum), 1);
    const auto difference = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(average) - previous);
    const std::int32_t delta = signed16(difference);
    const std::int32_t damped = arithmeticShiftRight(delta, damping);
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(delta) - static_cast<std::uint16_t>(damped));
}

Frequency measureP2() {
    std::vector<std::uint16_t> field(kP2FieldWords, 0);
    std::vector<std::uint16_t> next(kP2FieldWords, 0);
    Frequency frequency{};

    std::uint32_t random = 0x1234abcdU;
    for (std::uint32_t frame = 0; frame < kFrames; ++frame) {
        const std::uint32_t offset =
            kP2InteriorStart + (nextRandom(random) % kP2InteriorRows) * kP2Width +
            nextRandom(random) % kP2InteriorColumns;
        field[offset] = 0x00ff;

        for (std::uint32_t row = 0; row < kP2InteriorRows; ++row) {
            const std::uint32_t rowBase = kP2InteriorStart + row * kP2Width;
            for (std::uint32_t column = 0; column < kP2InteriorColumns; ++column) {
                const std::uint32_t index = rowBase + column;
                next[index] = rippleStep(field[index - kP2Width],
                                         field[index + kP2Width],
                                         field[index + 1], field[index - 1],
                                         field[index], kP2Damping);
            }
        }
        field.swap(next);

        for (std::uint32_t row = 0; row < kP2InteriorRows; ++row) {
            const std::uint32_t fieldRow = row * kP2Width;
            for (std::uint32_t column = 0; column < kP2Width; ++column) {
                const std::uint32_t index = fieldRow + column;
                const std::int32_t vertical = signed16(static_cast<std::uint16_t>(
                    static_cast<std::uint16_t>(field[index]) -
                    static_cast<std::uint16_t>(field[index + kP2Width])));
                const std::int32_t horizontal = signed16(static_cast<std::uint16_t>(
                    static_cast<std::uint16_t>(field[index]) -
                    static_cast<std::uint16_t>(field[index + 1])));

                std::int32_t sampleRow = arithmeticShiftRight(vertical, 3) +
                                         static_cast<std::int32_t>(row);
                if (sampleRow < 0) sampleRow = 0;
                if (sampleRow > 199) sampleRow = 199;
                const std::int32_t sampleColumn =
                    arithmeticShiftRight(horizontal, 3) +
                    static_cast<std::int32_t>(column);
                const std::uint32_t legacyOffset = static_cast<std::uint16_t>(
                    static_cast<std::uint32_t>(sampleRow * static_cast<std::int32_t>(kP2Width)) +
                    static_cast<std::uint32_t>(sampleColumn));
                const std::uint32_t legacyAddress = kP2SourceBase + legacyOffset;
                const std::uint32_t enhancedAddress = legacyAddress % kP2AssetBytes;

                ++frequency.samples;
                if (legacyAddress >= kP2AssetBytes) ++frequency.legacyExceeds;
                if (enhancedAddress >= kP2AssetBytes) ++frequency.enhancedExceeds;
            }
        }
    }
    return frequency;
}

Frequency measureP5() {
    std::vector<std::uint16_t> field(kP5FieldWords + kP5HaloWords, 0);
    std::vector<std::uint16_t> next(kP5FieldWords + kP5HaloWords, 0);
    Frequency frequency{};

    std::uint32_t random = 0x5a6b7c8dU;
    for (std::uint32_t frame = 0; frame < kFrames; ++frame) {
        const std::uint32_t offset =
            kP5InteriorStart + (nextRandom(random) % kP5Interior) * kP5Size +
            nextRandom(random) % kP5Interior;
        field[offset] = 0x00ff;

        for (std::uint32_t row = 0; row < kP5Interior; ++row) {
            const std::uint32_t rowBase = kP5InteriorStart + row * kP5Size;
            for (std::uint32_t column = 0; column < kP5Interior; ++column) {
                const std::uint32_t index = rowBase + column;
                next[index] = rippleStep(field[index - kP5Size],
                                         field[index + kP5Size],
                                         field[index + 1], field[index - 1],
                                         field[index], kP5Damping);
            }
        }
        field.swap(next);

        for (std::uint32_t row = 0; row < kP5Size; ++row) {
            const std::uint32_t fieldRow = row * kP5Size;
            for (std::uint32_t column = 0; column < kP5Size; ++column) {
                const std::uint32_t index = fieldRow + column;
                const std::int32_t vertical = signed16(static_cast<std::uint16_t>(
                    static_cast<std::uint16_t>(field[index]) -
                    static_cast<std::uint16_t>(field[index + kP5Size])));
                const std::int32_t horizontal = signed16(static_cast<std::uint16_t>(
                    static_cast<std::uint16_t>(field[index]) -
                    static_cast<std::uint16_t>(field[index + 1])));
                const std::int32_t y = arithmeticShiftRight(vertical, 3) +
                                       static_cast<std::int32_t>(row);
                const std::int32_t x = arithmeticShiftRight(horizontal, 3) +
                                       static_cast<std::int32_t>(column);
                const std::uint32_t legacyIndex = static_cast<std::uint16_t>(
                    (static_cast<std::uint16_t>(y) << 7) +
                    static_cast<std::uint16_t>(x));
                const std::uint32_t enhancedIndex = legacyIndex % kP5AssetBytes;

                ++frequency.samples;
                if (legacyIndex >= kP5AssetBytes) ++frequency.legacyExceeds;
                if (enhancedIndex >= kP5AssetBytes) ++frequency.enhancedExceeds;
            }
        }
    }
    return frequency;
}

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.edge_policy: %s\n", message);
    return condition;
}

} // namespace

int main() {
    const Frequency p2 = measureP2();
    const Frequency p5 = measureP5();

    if (!expect(p2.samples == kFrames * kP2InteriorRows * kP2Width,
                "P2 sample count is wrong"))
        return 1;
    if (!expect(p5.samples == kFrames * kP5Size * kP5Size,
                "P5 sample count is wrong"))
        return 1;
    if (!expect(p2.legacyExceeds > 0 && p5.legacyExceeds > 0,
                "probe did not exercise any legacy asset-exceeding read"))
        return 1;
    if (!expect(p2.enhancedExceeds == 0 && p5.enhancedExceeds == 0,
                "enhanced wrap policy still leaves the asset"))
        return 1;

    const double p2Rate = 100.0 * static_cast<double>(p2.legacyExceeds) /
                          static_cast<double>(p2.samples);
    const double p5Rate = 100.0 * static_cast<double>(p5.legacyExceeds) /
                          static_cast<double>(p5.samples);
    std::printf(
        "water.edge_policy: P2 LEGACY_WRAP16_ROW60_CLAMP asset=%u samples=%llu "
        "exceeds=%llu (%.3f%%) enhanced=WRAP_MODULO_ASSET exceeds=0; "
        "P5 LEGACY_WRAP16_TOROIDAL asset=%u samples=%llu exceeds=%llu (%.3f%%) "
        "enhanced=WRAP_MODULO_ASSET exceeds=0\n",
        kP2AssetBytes, static_cast<unsigned long long>(p2.samples),
        static_cast<unsigned long long>(p2.legacyExceeds), p2Rate,
        kP5AssetBytes, static_cast<unsigned long long>(p5.samples),
        static_cast<unsigned long long>(p5.legacyExceeds), p5Rate);
    return 0;
}
