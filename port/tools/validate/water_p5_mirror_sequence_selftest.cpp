#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

constexpr std::uint32_t kSize = 128;
constexpr std::uint32_t kFieldWords = kSize * kSize + 128;
constexpr std::uint32_t kTextureBytes = 256 * 256;
constexpr std::uint32_t kScreenBytes = 320 * 200;
constexpr std::uint32_t kSourceBytes = 65536;
constexpr std::uint32_t kMirrorStartRow = 25;
constexpr std::uint32_t kMirrorRows = 200;
constexpr std::uint32_t kMirrorColumns = 256;
constexpr std::uint32_t kFrames = 8;
constexpr const char* kOperation = "VK_WATER_P5_MIRROR_OR_TRANSIENT_V1";

std::int32_t signed16(std::uint16_t bits) {
    return bits <= 0x7fffu ? static_cast<std::int32_t>(bits)
                           : static_cast<std::int32_t>(bits) - 0x10000;
}

std::int32_t arithmeticShiftRight(std::int32_t value, unsigned shift) {
    if (value >= 0) return value >> shift;
    const std::int32_t divisor = 1 << shift;
    return -(((-value) + divisor - 1) / divisor);
}

std::uint16_t difference(std::uint16_t a, std::uint16_t b) {
    return static_cast<std::uint16_t>(a - b);
}

std::uint16_t rippleStep(std::uint16_t center, std::uint16_t north,
                         std::uint16_t south, std::uint16_t east,
                         std::uint16_t west) {
    const auto sum = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(north + south) + east) + west));
    const std::int32_t average = arithmeticShiftRight(signed16(sum), 1);
    const std::uint16_t delta = difference(static_cast<std::uint16_t>(average), center);
    const std::int32_t value = signed16(delta);
    const std::int32_t damped = arithmeticShiftRight(value, 6);
    return static_cast<std::uint16_t>(delta - static_cast<std::uint16_t>(damped));
}

std::uint32_t hashBytes(const std::uint8_t* data, std::size_t size) {
    std::uint32_t hash = 0x811c9dc5u;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= data[i];
        hash *= 0x01000193u;
    }
    return hash;
}

struct DiffSample {
    std::uint32_t offset;
    std::uint8_t before;
    std::uint8_t after;
};

struct FrameRecord {
    std::uint32_t beforeHash;
    std::uint32_t afterMirrorHash;
    std::uint32_t afterDrawHash;
    std::uint32_t mirrorChangedBytes;
    std::uint32_t drawRewritesInMirrorRegion;
    DiffSample mirrorSample{};
    DiffSample drawSample{};
};

struct State {
    std::vector<std::uint16_t> fieldA{std::vector<std::uint16_t>(kFieldWords)};
    std::vector<std::uint16_t> fieldB{std::vector<std::uint16_t>(kFieldWords)};
    std::vector<std::uint8_t> texture{std::vector<std::uint8_t>(kTextureBytes)};
    std::vector<std::uint8_t> screen{std::vector<std::uint8_t>(kScreenBytes)};
    std::vector<std::uint8_t> source{std::vector<std::uint8_t>(kSourceBytes)};

    void reset() {
        for (std::uint32_t i = 0; i < kFieldWords; ++i) {
            fieldA[i] = static_cast<std::uint16_t>((i * 19u + 11u) & 0xffffu);
            fieldB[i] = static_cast<std::uint16_t>((i * 31u + 5u) & 0xffffu);
        }
        for (std::uint32_t i = 0; i < kTextureBytes; ++i)
            texture[i] = static_cast<std::uint8_t>((i * 7u) & 0xffu);
        for (std::uint32_t i = 0; i < kScreenBytes; ++i)
            screen[i] = static_cast<std::uint8_t>((i * 23u + 9u) & 0xffu);
        for (std::uint32_t i = 0; i < kSourceBytes; ++i)
            source[i] = static_cast<std::uint8_t>((i * 37u + 11u) & 0xffu);
    }
};

void mirrorBake(State& state) {
    for (std::uint32_t row = 0; row < kMirrorRows; ++row) {
        const std::uint32_t destination = (kMirrorStartRow + row) * 256;
        const std::uint32_t sourceRow = row * 320 + 32;
        for (std::uint32_t column = 0; column < kMirrorColumns; ++column) {
            state.texture[destination + column] |=
                static_cast<std::uint8_t>(state.screen[sourceRow + column] & 31u);
        }
    }
}

void waterDraw(State& state, std::vector<std::uint8_t>& written) {
    for (std::uint32_t row = 0; row < kSize; ++row) {
        for (std::uint32_t column = 0; column < kSize; ++column) {
            const std::uint32_t index = row * kSize + column;
            const std::int32_t vertical = signed16(difference(state.fieldA[index],
                                                              state.fieldA[index + kSize]));
            const std::int32_t horizontal = signed16(difference(state.fieldA[index],
                                                                state.fieldA[index + 1]));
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
            written[out + 256] = 1;
            written[out + 257] = 1;
            if (row < kSize - 1) {
                state.texture[out + 512] = output;
                state.texture[out + 513] = output;
                written[out + 512] = 1;
                written[out + 513] = 1;
            }
        }
    }
}

void rippleUpdate(State& state) {
    for (std::uint32_t row = 0; row < 126; ++row) {
        const std::uint32_t rowBase = 129 + row * kSize;
        for (std::uint32_t column = 0; column < 126; ++column) {
            const std::uint32_t index = rowBase + column;
            state.fieldB[index] = rippleStep(
                state.fieldB[index], state.fieldA[index - kSize],
                state.fieldA[index + kSize], state.fieldA[index + 1],
                state.fieldA[index - 1]);
        }
    }
    state.fieldA.swap(state.fieldB);
}

std::vector<FrameRecord> runSequence() {
    State state;
    state.reset();
    std::vector<FrameRecord> records;
    records.reserve(kFrames);

    for (std::uint32_t frame = 0; frame < kFrames; ++frame) {
        FrameRecord record{};
        const std::vector<std::uint8_t> before = state.texture;
        record.beforeHash = hashBytes(before.data(), before.size());

        mirrorBake(state);
        record.afterMirrorHash = hashBytes(state.texture.data(), state.texture.size());
        for (std::uint32_t i = 0; i < kTextureBytes; ++i) {
            if (state.texture[i] != before[i]) {
                ++record.mirrorChangedBytes;
                if (record.mirrorChangedBytes == 1)
                    record.mirrorSample = {i, before[i], state.texture[i]};
            }
        }

        const std::vector<std::uint8_t> afterMirror = state.texture;
        std::vector<std::uint8_t> written(kTextureBytes, 0);
        waterDraw(state, written);
        record.afterDrawHash = hashBytes(state.texture.data(), state.texture.size());
        bool drawSampleTaken = false;
        const std::uint32_t mirrorFirst = kMirrorStartRow * 256;
        const std::uint32_t mirrorLast = (kMirrorStartRow + kMirrorRows) * 256;
        for (std::uint32_t offset = mirrorFirst; offset < mirrorLast; ++offset) {
            if (!written[offset]) continue;
            ++record.drawRewritesInMirrorRegion;
            if (!drawSampleTaken) {
                record.drawSample = {offset, afterMirror[offset], state.texture[offset]};
                drawSampleTaken = true;
            }
        }
        records.push_back(record);
        rippleUpdate(state);
    }
    return records;
}

bool equalRecords(const std::vector<FrameRecord>& a,
                  const std::vector<FrameRecord>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].beforeHash != b[i].beforeHash ||
            a[i].afterMirrorHash != b[i].afterMirrorHash ||
            a[i].afterDrawHash != b[i].afterDrawHash ||
            a[i].mirrorChangedBytes != b[i].mirrorChangedBytes ||
            a[i].drawRewritesInMirrorRegion != b[i].drawRewritesInMirrorRegion)
            return false;
    }
    return true;
}

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.p5_mirror_sequence: %s\n", message);
    return condition;
}

}  // namespace

int main() {
    const std::vector<FrameRecord> first = runSequence();
    const std::vector<FrameRecord> second = runSequence();

    if (!expect(equalRecords(first, second), "frame sequence is not reproducible"))
        return 1;
    for (std::uint32_t i = 0; i < kFrames; ++i) {
        if (!expect(first[i].mirrorChangedBytes > 0, "mirror OR changed no texture bytes"))
            return 1;
        if (!expect(first[i].drawRewritesInMirrorRegion == kMirrorRows * kMirrorColumns,
                    "water draw did not rewrite every mirrored texture byte"))
            return 1;
        if (i + 1 < kFrames &&
            !expect(first[i + 1].beforeHash == first[i].afterDrawHash,
                    "mirror OR persisted into the next frame"))
            return 1;
    }

    std::printf("water.p5_mirror_sequence: operation=%s classification=%s frames=%u\n",
                kOperation, "OR_THEN_FULL_OVERWRITE_BEFORE_PRESENT", kFrames);
    for (std::uint32_t i = 0; i < kFrames; ++i) {
        const FrameRecord& record = first[i];
        std::printf("  frame=%u before=%08x after_mirror=%08x after_draw=%08x "
                    "or_bytes=%u draw_rewrite_of_or_region=%u/%u "
                    "or_sample=%u:%02x->%02x draw_sample=%u:%02x->%02x\n",
                    i, record.beforeHash, record.afterMirrorHash, record.afterDrawHash,
                    record.mirrorChangedBytes, record.drawRewritesInMirrorRegion,
                    kMirrorRows * kMirrorColumns, record.mirrorSample.offset,
                    record.mirrorSample.before, record.mirrorSample.after,
                    record.drawSample.offset, record.drawSample.before,
                    record.drawSample.after);
    }
    return 0;
}
