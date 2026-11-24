#include "v3d_view.h"

#include <limits>

namespace voodka::engine::assets {
namespace {

constexpr std::size_t kV3dHeaderSize = 36;
constexpr std::size_t kVertexBytes = 12;
constexpr std::size_t kFaceBytes = 12;
constexpr std::size_t kUvBytes = 8;

std::uint32_t read_le_u32(const std::uint8_t* bytes) noexcept {
    return static_cast<std::uint32_t>(bytes[0]) |
           (static_cast<std::uint32_t>(bytes[1]) << 8) |
           (static_cast<std::uint32_t>(bytes[2]) << 16) |
           (static_cast<std::uint32_t>(bytes[3]) << 24);
}

std::int32_t signed_from_bits(std::uint32_t bits) noexcept {
    if (bits <= static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())) {
        return static_cast<std::int32_t>(bits);
    }
    return -1 - static_cast<std::int32_t>(~bits);
}

bool checked_extent(std::uint32_t count, std::size_t stride,
                    std::size_t& result) noexcept {
    if (stride != 0 && static_cast<std::size_t>(count) >
            std::numeric_limits<std::size_t>::max() / stride) {
        return false;
    }
    result = static_cast<std::size_t>(count) * stride;
    return true;
}

bool valid_face_indices(const std::uint8_t* faces, std::uint32_t face_count,
                        std::uint32_t vertex_count) noexcept {
    const std::size_t index_count = static_cast<std::size_t>(face_count) * 3;
    for (std::size_t i = 0; i < index_count; ++i) {
        const std::int32_t index = signed_from_bits(read_le_u32(faces + i * 4));
        if (index < 0 || static_cast<std::uint32_t>(index) >= vertex_count) {
            return false;
        }
    }
    return true;
}

ViewStatus open_payload(const std::uint8_t* data, std::size_t size,
                        std::uint32_t vertex_count,
                        std::uint32_t face_count,
                        bool require_uv,
                        ByteView& vertices_out,
                        ByteView& faces_out,
                        ByteView& uvs_out) noexcept {
    std::size_t vertex_bytes = 0;
    std::size_t face_bytes = 0;
    std::size_t uv_bytes = 0;
    if (!checked_extent(vertex_count, kVertexBytes, vertex_bytes) ||
        !checked_extent(face_count, kFaceBytes, face_bytes) ||
        !checked_extent(vertex_count, kUvBytes, uv_bytes)) {
        return ViewStatus::size_overflow;
    }
    if (size < vertex_bytes) return ViewStatus::truncated_vertices;
    const std::size_t remaining_after_vertices = size - vertex_bytes;
    if (remaining_after_vertices < face_bytes) return ViewStatus::truncated_faces;

    const std::uint8_t* faces = data + vertex_bytes;
    if (!valid_face_indices(faces, face_count, vertex_count)) {
        return ViewStatus::invalid_face_index;
    }

    const std::size_t remaining_after_faces = remaining_after_vertices - face_bytes;
    if (require_uv && remaining_after_faces < uv_bytes) {
        return ViewStatus::missing_required_uv;
    }

    vertices_out = {data, vertex_bytes};
    faces_out = {faces, face_bytes};
    if (remaining_after_faces >= uv_bytes) {
        uvs_out = {faces + face_bytes, uv_bytes};
    }
    return ViewStatus::ok;
}

} // namespace

ViewStatus open_v3d_view(const std::uint8_t* data, std::size_t size,
                         V3dView& out) noexcept {
    out = {};
    if (data == nullptr) return ViewStatus::invalid_argument;
    if (size < kV3dHeaderSize) return ViewStatus::truncated_header;

    const std::int32_t type = signed_from_bits(read_le_u32(data));
    const std::int32_t vertex_count = signed_from_bits(read_le_u32(data + 4));
    const std::int32_t face_count = signed_from_bits(read_le_u32(data + 8));
    if (type < 0 || type > 2) return ViewStatus::invalid_type;
    if (vertex_count <= 0) return ViewStatus::invalid_vertex_count;
    if (face_count <= 0) return ViewStatus::invalid_face_count;

    const auto vertices = static_cast<std::uint32_t>(vertex_count);
    const auto faces = static_cast<std::uint32_t>(face_count);
    const ViewStatus status = open_payload(
        data + kV3dHeaderSize, size - kV3dHeaderSize,
        vertices, faces, type == 1, out.vertices, out.faces, out.uvs);
    if (status != ViewStatus::ok) return status;

    out.type = static_cast<std::uint32_t>(type);
    out.vertex_count = vertices;
    out.face_count = faces;
    out.spin_x = signed_from_bits(read_le_u32(data + 12));
    out.spin_y = signed_from_bits(read_le_u32(data + 16));
    out.spin_z = signed_from_bits(read_le_u32(data + 20));
    return status;
}

ViewStatus open_v3m_view(const std::uint8_t* data, std::size_t size,
                         std::int32_t expected_vertex_count,
                         std::int32_t expected_face_count,
                         V3mView& out) noexcept {
    out = {};
    if (data == nullptr) return ViewStatus::invalid_argument;
    if (expected_vertex_count <= 0 || expected_face_count <= 0) {
        return ViewStatus::invalid_expected_topology;
    }

    const auto vertex_count = static_cast<std::uint32_t>(expected_vertex_count);
    const auto face_count = static_cast<std::uint32_t>(expected_face_count);
    const ViewStatus status = open_payload(
        data, size, vertex_count, face_count, false,
        out.vertices, out.faces, out.uvs);
    if (status != ViewStatus::ok) return status;
    out.vertex_count = vertex_count;
    out.face_count = face_count;
    return status;
}

} // namespace voodka::engine::assets
