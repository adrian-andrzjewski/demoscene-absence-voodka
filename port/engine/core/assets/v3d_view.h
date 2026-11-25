// Bounded, non-owning views over the legacy V3D and V3M byte formats.
#pragma once

#include <cstddef>
#include <cstdint>

namespace voodka::engine::assets {

enum class ViewStatus : std::uint8_t {
    ok,
    invalid_argument,
    truncated_header,
    invalid_type,
    invalid_vertex_count,
    invalid_face_count,
    invalid_expected_topology,
    size_overflow,
    truncated_vertices,
    truncated_faces,
    invalid_face_index,
    missing_required_uv,
};

struct ByteView {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;
};

struct V3dView {
    std::uint32_t type = 0; // 0=PIX, 1=TEX, 2=PHONG
    std::uint32_t vertex_count = 0;
    std::uint32_t face_count = 0;
    std::int32_t spin_x = 0;
    std::int32_t spin_y = 0;
    std::int32_t spin_z = 0;
    ByteView vertices;
    ByteView faces;
    ByteView uvs; // Optional except for type 1 (TEX).
};

struct V3mView {
    std::uint32_t vertex_count = 0;
    std::uint32_t face_count = 0;
    ByteView vertices;
    ByteView faces;
    ByteView uvs;
};

// Successful views borrow spans from data. The caller keeps data alive and
// immutable for the lifetime of the view. On failure, out is reset to empty.
// These functions validate records only; they do not allocate, scale, mutate,
// compute normals, or retain the source pointer.
ViewStatus open_v3d_view(const std::uint8_t* data, std::size_t size,
                         V3dView& out) noexcept;

// V3M has no header. Its topology must come from the companion V3D record.
// The vertex and face blocks are both exposed and validated; a trailing UV
// block is exposed when complete and is otherwise optional.
ViewStatus open_v3m_view(const std::uint8_t* data, std::size_t size,
                         std::int32_t expected_vertex_count,
                         std::int32_t expected_face_count,
                         V3mView& out) noexcept;

} // namespace voodka::engine::assets
