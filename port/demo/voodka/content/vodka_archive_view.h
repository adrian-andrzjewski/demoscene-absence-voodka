#ifndef VOODKA_DEMO_VODKA_ARCHIVE_VIEW_H
#define VOODKA_DEMO_VODKA_ARCHIVE_VIEW_H

#include "v3d_view.h"

namespace voodka::demo::content {

inline constexpr std::size_t kVodkaArchiveTableBytes = 8000;
inline constexpr std::uint32_t kVodkaDefinedAssetCount = 76;

enum class VodkaArchiveStatus : std::uint8_t {
    ok,
    invalid_argument,
    truncated_table,
    invalid_entry_offset,
    entry_out_of_bounds,
    index_out_of_range,
};

// Borrowed, immutable view over the canonical 1,000-entry VODKA table. The
// caller keeps the source bytes alive and immutable for the view lifetime; this
// type retains no ownership and allocates no memory. Only the 76
// manifest-defined Demo entries are addressable. Opening validates each one.
class VodkaArchiveView {
public:
    static VodkaArchiveStatus open(
        voodka::engine::assets::ByteView archive,
        VodkaArchiveView& out) noexcept;

    VodkaArchiveStatus entry(
        std::uint32_t index,
        voodka::engine::assets::ByteView& out) const noexcept;

    std::uint32_t entry_count() const noexcept;
    std::size_t archive_size() const noexcept;

private:
    voodka::engine::assets::ByteView archive_{};
    bool valid_ = false;
};

} // namespace voodka::demo::content

#endif
