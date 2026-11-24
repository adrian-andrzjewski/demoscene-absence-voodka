#include "world_archive_view.h"

#include <cstdint>
#include <cstdio>
#include <vector>

using voodka::engine::assets::ByteView;
using voodka::toolset::world_archive::ArchiveStatus;
using voodka::toolset::world_archive::WorldArchiveView;

namespace {

constexpr std::size_t kTableBytes = 12;

void write_u32_le(std::vector<std::uint8_t>& bytes, std::size_t offset,
                  std::uint32_t value) {
    bytes[offset] = static_cast<std::uint8_t>(value);
    bytes[offset + 1] = static_cast<std::uint8_t>(value >> 8);
    bytes[offset + 2] = static_cast<std::uint8_t>(value >> 16);
    bytes[offset + 3] = static_cast<std::uint8_t>(value >> 24);
}

std::vector<std::uint8_t> make_archive() {
    std::vector<std::uint8_t> bytes(kTableBytes + 7, 0);
    write_u32_le(bytes, 0, 2);
    write_u32_le(bytes, 4, static_cast<std::uint32_t>(kTableBytes));
    write_u32_le(bytes, 8, static_cast<std::uint32_t>(kTableBytes + 3));
    bytes[12] = 0x10;
    bytes[13] = 0x11;
    bytes[14] = 0x12;
    bytes[15] = 0x20;
    bytes[16] = 0x21;
    bytes[17] = 0x22;
    bytes[18] = 0x23;
    return bytes;
}

bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "FAIL: %s\n", message);
    return condition;
}

ArchiveStatus open_status(std::vector<std::uint8_t>& bytes,
                          WorldArchiveView& view) {
    return WorldArchiveView::open({bytes.data(), bytes.size()}, view);
}

} // namespace

int main() {
    bool ok = true;
    std::vector<std::uint8_t> bytes = make_archive();
    const std::vector<std::uint8_t> original = bytes;

    WorldArchiveView view;
    ok &= check(open_status(bytes, view) == ArchiveStatus::ok,
                "opens a valid two-object archive");
    ok &= check(view.object_count() == 2,
                "view reports the declared object count");

    ByteView first;
    ByteView second;
    ok &= check(view.object(0, first) == ArchiveStatus::ok &&
                    first.size == 3 && first.data[0] == 0x10 &&
                    first.data[2] == 0x12,
                "first object is returned as a bounded borrowed span");
    ok &= check(view.object(1, second) == ArchiveStatus::ok &&
                    second.size == 4 && second.data[0] == 0x20 &&
                    second.data[3] == 0x23,
                "last object extends exactly to archive end");
    ok &= check(bytes == original,
                "opening and reading do not mutate source bytes");

    ByteView output{bytes.data(), bytes.size()};
    ok &= check(view.object(2, output) == ArchiveStatus::index_out_of_range &&
                    output.data == nullptr && output.size == 0,
                "out-of-range object index is rejected and clears output");

    WorldArchiveView invalid;
    ok &= check(WorldArchiveView::open({nullptr, 0}, invalid) ==
                    ArchiveStatus::invalid_argument &&
                    invalid.object_count() == 0,
                "null input is rejected and clears the view");
    ok &= check(WorldArchiveView::open({bytes.data(), 3}, invalid) ==
                    ArchiveStatus::truncated_header,
                "truncated count header is rejected");

    std::vector<std::uint8_t> malformed(4, 0);
    ok &= check(open_status(malformed, invalid) ==
                    ArchiveStatus::zero_object_count,
                "zero objects are rejected");

    malformed = bytes;
    malformed.resize(kTableBytes - 1);
    ok &= check(open_status(malformed, invalid) ==
                    ArchiveStatus::truncated_offset_table,
                "incomplete offset table is rejected");

    malformed = bytes;
    write_u32_le(malformed, 0, UINT32_MAX);
    ok &= check(open_status(malformed, invalid) ==
                    ArchiveStatus::truncated_offset_table,
                "overflow-scale object count is rejected before table access");

    malformed = bytes;
    write_u32_le(malformed, 4, static_cast<std::uint32_t>(kTableBytes - 1));
    ok &= check(open_status(malformed, invalid) ==
                    ArchiveStatus::offset_inside_table,
                "object data cannot overlap the count/offset table");

    malformed = bytes;
    write_u32_le(malformed, 8, static_cast<std::uint32_t>(kTableBytes));
    ok &= check(open_status(malformed, invalid) ==
                    ArchiveStatus::non_monotonic_offsets,
                "duplicate object offsets are rejected");

    malformed = bytes;
    write_u32_le(malformed, 4, static_cast<std::uint32_t>(kTableBytes + 2));
    write_u32_le(malformed, 8, static_cast<std::uint32_t>(kTableBytes + 1));
    ok &= check(open_status(malformed, invalid) ==
                    ArchiveStatus::non_monotonic_offsets,
                "descending object offsets are rejected");

    malformed = bytes;
    write_u32_le(malformed, 4, UINT32_MAX);
    ok &= check(open_status(malformed, invalid) ==
                    ArchiveStatus::object_offset_out_of_bounds,
                "an object offset beyond archive end is rejected");

    malformed = bytes;
    write_u32_le(malformed, 8,
                 static_cast<std::uint32_t>(malformed.size()));
    ok &= check(open_status(malformed, invalid) ==
                    ArchiveStatus::object_offset_out_of_bounds,
                "empty final object ranges are rejected");

    WorldArchiveView unopened;
    output = {bytes.data(), bytes.size()};
    ok &= check(unopened.object(0, output) == ArchiveStatus::invalid_argument &&
                    output.data == nullptr && output.size == 0,
                "an unopened view cannot return an object");

    if (ok) std::puts("WORLD archive bounds verified");
    return ok ? 0 : 1;
}
