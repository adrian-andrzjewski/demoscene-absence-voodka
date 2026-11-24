// Bounded, non-owning view over the WORLD.PAS count/offset archive.
#pragma once

#include <cstddef>
#include <cstdint>

#include "v3d_view.h"

namespace voodka::toolset::world_archive {

enum class ArchiveStatus : std::uint8_t {
    ok,
    invalid_argument,
    truncated_header,
    zero_object_count,
    truncated_offset_table,
    offset_inside_table,
    non_monotonic_offsets,
    object_offset_out_of_bounds,
    index_out_of_range,
};

// Successful views borrow the archive bytes. The caller keeps the source
// alive and immutable for the view lifetime. Opening validates the complete
// table and every inferred object range; it does not allocate or retain data.
class WorldArchiveView {
public:
    static ArchiveStatus open(voodka::engine::assets::ByteView archive,
                              WorldArchiveView& out) noexcept;

    ArchiveStatus object(std::uint32_t index,
                         voodka::engine::assets::ByteView& out) const noexcept;
    std::uint32_t object_count() const noexcept;

private:
    voodka::engine::assets::ByteView archive_{};
    std::uint32_t object_count_ = 0;
    std::size_t table_size_ = 0;
};

} // namespace voodka::toolset::world_archive
