#include "vodka_archive_view.h"

namespace voodka::demo::content {

namespace {

using voodka::engine::assets::ByteView;

constexpr std::size_t kVodkaEntryBytes = 8;

std::uint32_t read_u32_le(ByteView bytes, std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(bytes.data[offset]) |
           (static_cast<std::uint32_t>(bytes.data[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(bytes.data[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(bytes.data[offset + 3]) << 24);
}

VodkaArchiveStatus read_entry(ByteView archive, std::uint32_t index,
                              ByteView& out) noexcept {
    out = {};
    if (!archive.data) return VodkaArchiveStatus::invalid_argument;
    if (archive.size < kVodkaArchiveTableBytes)
        return VodkaArchiveStatus::truncated_table;
    if (index >= kVodkaDefinedAssetCount)
        return VodkaArchiveStatus::index_out_of_range;

    const std::size_t record = static_cast<std::size_t>(index) *
                               kVodkaEntryBytes;
    const std::uint32_t offset = read_u32_le(archive, record);
    const std::uint32_t size = read_u32_le(archive, record + 4);
    if (offset < kVodkaArchiveTableBytes)
        return VodkaArchiveStatus::invalid_entry_offset;

    const std::size_t archiveOffset = offset;
    if (archiveOffset > archive.size ||
        static_cast<std::size_t>(size) > archive.size - archiveOffset) {
        return VodkaArchiveStatus::entry_out_of_bounds;
    }

    out = {archive.data + archiveOffset, size};
    return VodkaArchiveStatus::ok;
}

} // namespace

VodkaArchiveStatus VodkaArchiveView::open(ByteView archive,
                                          VodkaArchiveView& out) noexcept {
    out = {};
    if (!archive.data) return VodkaArchiveStatus::invalid_argument;
    if (archive.size < kVodkaArchiveTableBytes)
        return VodkaArchiveStatus::truncated_table;

    for (std::uint32_t index = 0; index < kVodkaDefinedAssetCount; ++index) {
        ByteView ignored;
        const VodkaArchiveStatus status = read_entry(archive, index, ignored);
        if (status != VodkaArchiveStatus::ok) return status;
    }

    out.archive_ = archive;
    out.valid_ = true;
    return VodkaArchiveStatus::ok;
}

VodkaArchiveStatus VodkaArchiveView::entry(std::uint32_t index,
                                           ByteView& out) const noexcept {
    out = {};
    if (!valid_) return VodkaArchiveStatus::invalid_argument;
    return read_entry(archive_, index, out);
}

std::uint32_t VodkaArchiveView::entry_count() const noexcept {
    return valid_ ? kVodkaDefinedAssetCount : 0;
}

std::size_t VodkaArchiveView::archive_size() const noexcept {
    return valid_ ? archive_.size : 0;
}

} // namespace voodka::demo::content
