#include "world_archive_view.h"

namespace voodka::toolset::world_archive {
namespace {

constexpr std::size_t kHeaderBytes = 4;
constexpr std::size_t kOffsetBytes = 4;

std::uint32_t read_u32_le(voodka::engine::assets::ByteView bytes,
                          std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(bytes.data[offset]) |
           (static_cast<std::uint32_t>(bytes.data[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(bytes.data[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(bytes.data[offset + 3]) << 24);
}

std::uint32_t read_offset(voodka::engine::assets::ByteView archive,
                          std::uint32_t index) noexcept {
    const std::size_t record = kHeaderBytes +
        static_cast<std::size_t>(index) * kOffsetBytes;
    return read_u32_le(archive, record);
}

} // namespace

ArchiveStatus WorldArchiveView::open(
    voodka::engine::assets::ByteView archive,
    WorldArchiveView& out) noexcept {
    out = {};
    if (archive.data == nullptr) return ArchiveStatus::invalid_argument;
    if (archive.size < kHeaderBytes) return ArchiveStatus::truncated_header;

    const std::uint32_t count = read_u32_le(archive, 0);
    if (count == 0) return ArchiveStatus::zero_object_count;

    const std::size_t available_offsets =
        (archive.size - kHeaderBytes) / kOffsetBytes;
    if (static_cast<std::size_t>(count) > available_offsets) {
        return ArchiveStatus::truncated_offset_table;
    }
    const std::size_t table_size =
        kHeaderBytes + static_cast<std::size_t>(count) * kOffsetBytes;

    std::uint32_t previous = 0;
    for (std::uint32_t index = 0; index < count; ++index) {
        const std::uint32_t offset = read_offset(archive, index);
        if (static_cast<std::size_t>(offset) < table_size) {
            return ArchiveStatus::offset_inside_table;
        }
        if (index != 0 && offset <= previous) {
            return ArchiveStatus::non_monotonic_offsets;
        }
        if (static_cast<std::size_t>(offset) >= archive.size) {
            return ArchiveStatus::object_offset_out_of_bounds;
        }
        previous = offset;
    }

    out.archive_ = archive;
    out.object_count_ = count;
    out.table_size_ = table_size;
    return ArchiveStatus::ok;
}

ArchiveStatus WorldArchiveView::object(
    std::uint32_t index,
    voodka::engine::assets::ByteView& out) const noexcept {
    out = {};
    if (archive_.data == nullptr || object_count_ == 0) {
        return ArchiveStatus::invalid_argument;
    }
    if (index >= object_count_) return ArchiveStatus::index_out_of_range;

    const std::size_t start = read_offset(archive_, index);
    const std::size_t end = index + 1 < object_count_
        ? static_cast<std::size_t>(read_offset(archive_, index + 1))
        : archive_.size;
    if (start < table_size_ || start >= end || end > archive_.size) {
        return ArchiveStatus::object_offset_out_of_bounds;
    }

    out = {archive_.data + start, end - start};
    return ArchiveStatus::ok;
}

std::uint32_t WorldArchiveView::object_count() const noexcept {
    return object_count_;
}

} // namespace voodka::toolset::world_archive
