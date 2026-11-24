#include "vodka_archive_view.h"

#include <cstdint>
#include <cstdio>
#include <vector>

using voodka::demo::content::VodkaArchiveStatus;
using voodka::demo::content::VodkaArchiveView;
using voodka::engine::assets::ByteView;

namespace {

constexpr std::size_t kPayloadBytes = 3;

void write_u32_le(std::vector<std::uint8_t>& bytes, std::size_t offset,
                  std::uint32_t value) {
    bytes[offset] = static_cast<std::uint8_t>(value);
    bytes[offset + 1] = static_cast<std::uint8_t>(value >> 8);
    bytes[offset + 2] = static_cast<std::uint8_t>(value >> 16);
    bytes[offset + 3] = static_cast<std::uint8_t>(value >> 24);
}

std::vector<std::uint8_t> make_archive() {
    const std::size_t payloadSize =
        voodka::demo::content::kVodkaDefinedAssetCount * kPayloadBytes;
    std::vector<std::uint8_t> bytes(
        voodka::demo::content::kVodkaArchiveTableBytes + payloadSize, 0);
    for (std::uint32_t index = 0;
         index < voodka::demo::content::kVodkaDefinedAssetCount; ++index) {
        const std::size_t record = static_cast<std::size_t>(index) * 8;
        const std::uint32_t offset = static_cast<std::uint32_t>(
            voodka::demo::content::kVodkaArchiveTableBytes +
            static_cast<std::size_t>(index) * kPayloadBytes);
        write_u32_le(bytes, record, offset);
        write_u32_le(bytes, record + 4,
                     static_cast<std::uint32_t>(kPayloadBytes));
        bytes[offset] = static_cast<std::uint8_t>(index);
        bytes[offset + 1] = static_cast<std::uint8_t>(index ^ 0x5a);
        bytes[offset + 2] = static_cast<std::uint8_t>(index ^ 0xa5);
    }
    return bytes;
}

bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "FAIL: %s\n", message);
    return condition;
}

} // namespace

int main() {
    bool ok = true;
    std::vector<std::uint8_t> bytes = make_archive();
    const std::vector<std::uint8_t> original = bytes;

    VodkaArchiveView view;
    ok &= check(VodkaArchiveView::open({bytes.data(), bytes.size()}, view) ==
                    VodkaArchiveStatus::ok,
                "opens a complete archive after validating all 76 entries");
    ok &= check(view.entry_count() == 76 &&
                    view.archive_size() == bytes.size(),
                "view reports the defined count and borrowed archive size");

    ByteView first;
    ByteView last;
    ok &= check(view.entry(0, first) == VodkaArchiveStatus::ok &&
                    first.size == kPayloadBytes && first.data[0] == 0,
                "entry zero returns its bounded borrowed payload");
    ok &= check(view.entry(75, last) == VodkaArchiveStatus::ok &&
                    last.size == kPayloadBytes && last.data[0] == 75,
                "the final defined entry returns its bounded payload");
    ok &= check(bytes == original, "opening and reading do not mutate the archive");

    ByteView output{bytes.data(), bytes.size()};
    ok &= check(view.entry(76, output) ==
                    VodkaArchiveStatus::index_out_of_range &&
                    output.data == nullptr && output.size == 0,
                "index 76 is rejected and clears the output view");

    VodkaArchiveView invalid;
    ok &= check(VodkaArchiveView::open({nullptr, 0}, invalid) ==
                    VodkaArchiveStatus::invalid_argument &&
                    invalid.entry_count() == 0,
                "null input is rejected and clears the archive view");
    ok &= check(VodkaArchiveView::open({bytes.data(), 7999}, invalid) ==
                    VodkaArchiveStatus::truncated_table &&
                    invalid.entry_count() == 0,
                "a short table is rejected");

    std::vector<std::uint8_t> malformed = bytes;
    write_u32_le(malformed, 0, 7999);
    ok &= check(VodkaArchiveView::open(
                    {malformed.data(), malformed.size()}, invalid) ==
                    VodkaArchiveStatus::invalid_entry_offset,
                "defined entries cannot point into the offset table");

    malformed = bytes;
    const std::size_t lastRecord = 75u * 8u;
    write_u32_le(malformed, lastRecord,
                 static_cast<std::uint32_t>(malformed.size() - 1));
    write_u32_le(malformed, lastRecord + 4, 2);
    ok &= check(VodkaArchiveView::open(
                    {malformed.data(), malformed.size()}, invalid) ==
                    VodkaArchiveStatus::entry_out_of_bounds,
                "opening validates the final defined entry range");

    malformed = bytes;
    write_u32_le(malformed, 0, 8000);
    write_u32_le(malformed, 4, UINT32_MAX);
    ok &= check(VodkaArchiveView::open(
                    {malformed.data(), malformed.size()}, invalid) ==
                    VodkaArchiveStatus::entry_out_of_bounds,
                "large entry sizes fail without addition overflow");

    malformed = bytes;
    write_u32_le(malformed, 0, UINT32_MAX);
    write_u32_le(malformed, 4, 0);
    ok &= check(VodkaArchiveView::open(
                    {malformed.data(), malformed.size()}, invalid) ==
                    VodkaArchiveStatus::entry_out_of_bounds,
                "even an empty entry cannot start past archive end");

    malformed = bytes;
    write_u32_le(malformed, lastRecord,
                 static_cast<std::uint32_t>(malformed.size()));
    write_u32_le(malformed, lastRecord + 4, 0);
    ok &= check(VodkaArchiveView::open(
                    {malformed.data(), malformed.size()}, invalid) ==
                    VodkaArchiveStatus::ok,
                "a zero-length entry at archive end is safe");
    ByteView empty;
    ok &= check(invalid.entry(75, empty) == VodkaArchiveStatus::ok &&
                    empty.size == 0 &&
                    empty.data == malformed.data() + malformed.size(),
                "zero-length entries preserve a valid one-past-end view");

    if (ok) std::puts("VODKA archive view bounds verified");
    return ok ? 0 : 1;
}
