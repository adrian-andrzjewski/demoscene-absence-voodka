#include "v3d_view.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

using voodka::engine::assets::V3dView;
using voodka::engine::assets::V3mView;
using voodka::engine::assets::ViewStatus;
using voodka::engine::assets::open_v3d_view;
using voodka::engine::assets::open_v3m_view;

namespace {

int failures = 0;

void check(bool condition, const char* description) {
    if (!condition) {
        std::printf("FAIL %s\n", description);
        ++failures;
    }
}

void put_le_u32(std::vector<std::uint8_t>& bytes, std::size_t offset,
                std::uint32_t value) {
    bytes[offset + 0] = static_cast<std::uint8_t>(value);
    bytes[offset + 1] = static_cast<std::uint8_t>(value >> 8);
    bytes[offset + 2] = static_cast<std::uint8_t>(value >> 16);
    bytes[offset + 3] = static_cast<std::uint8_t>(value >> 24);
}

std::vector<std::uint8_t> make_payload(std::uint32_t vertex_count,
                                      std::uint32_t face_count,
                                      bool with_uvs) {
    const std::size_t vertex_bytes = static_cast<std::size_t>(vertex_count) * 12;
    const std::size_t face_bytes = static_cast<std::size_t>(face_count) * 12;
    const std::size_t uv_bytes = with_uvs ? static_cast<std::size_t>(vertex_count) * 8 : 0;
    std::vector<std::uint8_t> payload(vertex_bytes + face_bytes + uv_bytes, 0);
    for (std::uint32_t i = 0; i < vertex_count; ++i) {
        put_le_u32(payload, static_cast<std::size_t>(i) * 12, i + 10);
        put_le_u32(payload, static_cast<std::size_t>(i) * 12 + 4, i + 20);
        put_le_u32(payload, static_cast<std::size_t>(i) * 12 + 8, i + 30);
    }
    for (std::uint32_t i = 0; i < face_count; ++i) {
        const std::size_t face = vertex_bytes + static_cast<std::size_t>(i) * 12;
        put_le_u32(payload, face, 0);
        put_le_u32(payload, face + 4, 1);
        put_le_u32(payload, face + 8, 2);
    }
    for (std::size_t i = vertex_bytes + face_bytes; i < payload.size(); ++i) {
        payload[i] = static_cast<std::uint8_t>(i * 17);
    }
    return payload;
}

std::vector<std::uint8_t> make_v3d(std::int32_t type,
                                   std::int32_t vertex_count,
                                   std::int32_t face_count,
                                   bool with_uvs) {
    const std::uint32_t safe_vertices = vertex_count > 0 ?
        static_cast<std::uint32_t>(vertex_count) : 3;
    const std::uint32_t safe_faces = face_count > 0 ?
        static_cast<std::uint32_t>(face_count) : 1;
    const auto payload = make_payload(safe_vertices, safe_faces, with_uvs);
    std::vector<std::uint8_t> bytes(36 + payload.size(), 0);
    put_le_u32(bytes, 0, static_cast<std::uint32_t>(type));
    put_le_u32(bytes, 4, static_cast<std::uint32_t>(vertex_count));
    put_le_u32(bytes, 8, static_cast<std::uint32_t>(face_count));
    put_le_u32(bytes, 12, 7);
    put_le_u32(bytes, 16, static_cast<std::uint32_t>(-3));
    put_le_u32(bytes, 20, 11);
    std::memcpy(bytes.data() + 36, payload.data(), payload.size());
    return bytes;
}

bool view_is_empty(const V3dView& view) {
    return view.type == 0 && view.vertex_count == 0 && view.face_count == 0 &&
           view.spin_x == 0 && view.spin_y == 0 && view.spin_z == 0 &&
           view.vertices.data == nullptr && view.vertices.size == 0 &&
           view.faces.data == nullptr && view.faces.size == 0 &&
           view.uvs.data == nullptr && view.uvs.size == 0;
}

bool view_is_empty(const V3mView& view) {
    return view.vertex_count == 0 && view.face_count == 0 &&
           view.vertices.data == nullptr && view.vertices.size == 0 &&
           view.faces.data == nullptr && view.faces.size == 0 &&
           view.uvs.data == nullptr && view.uvs.size == 0;
}

void expect_v3d_failure(std::vector<std::uint8_t> bytes, ViewStatus expected,
                        const char* description) {
    const auto before = bytes;
    V3dView view;
    view.type = 99;
    view.vertices = {bytes.data(), bytes.size()};
    const ViewStatus status = open_v3d_view(bytes.data(), bytes.size(), view);
    check(status == expected, description);
    check(view_is_empty(view), "V3D failure clears output view");
    check(bytes == before, "V3D parsing leaves input unchanged");
}

void expect_v3m_failure(std::vector<std::uint8_t> bytes,
                        std::int32_t expected_vertices,
                        std::int32_t expected_faces,
                        ViewStatus expected, const char* description) {
    const auto before = bytes;
    V3mView view;
    view.vertex_count = 99;
    view.vertices = {bytes.data(), bytes.size()};
    const ViewStatus status = open_v3m_view(bytes.data(), bytes.size(),
                                            expected_vertices, expected_faces,
                                            view);
    check(status == expected, description);
    check(view_is_empty(view), "V3M failure clears output view");
    check(bytes == before, "V3M parsing leaves input unchanged");
}

void check_valid_v3d(std::int32_t type, bool with_uvs) {
    auto bytes = make_v3d(type, 3, 1, with_uvs);
    const auto before = bytes;
    V3dView view;
    check(open_v3d_view(bytes.data(), bytes.size(), view) == ViewStatus::ok,
          "valid V3D accepted");
    check(view.type == static_cast<std::uint32_t>(type), "V3D type decoded");
    check(view.vertex_count == 3 && view.face_count == 1, "V3D topology decoded");
    check(view.spin_x == 7 && view.spin_y == -3 && view.spin_z == 11,
          "V3D signed spin values decoded");
    check(view.vertices.data == bytes.data() + 36 && view.vertices.size == 36,
          "V3D vertex span borrows the input");
    check(view.faces.data == bytes.data() + 72 && view.faces.size == 12,
          "V3D face span borrows the input");
    if (with_uvs) {
        check(view.uvs.data == bytes.data() + 84 && view.uvs.size == 24,
              "V3D UV span borrows the input");
    } else {
        check(view.uvs.data == nullptr && view.uvs.size == 0,
              "V3D absent optional UV span is empty");
    }
    check(bytes == before, "valid V3D parsing leaves input unchanged");
}

} // namespace

int main() {
    check_valid_v3d(0, false);
    check_valid_v3d(1, true);
    check_valid_v3d(2, true);

    auto v3m = make_payload(3, 1, true);
    const auto v3m_before = v3m;
    V3mView morph;
    check(open_v3m_view(v3m.data(), v3m.size(), 3, 1, morph) == ViewStatus::ok,
          "valid V3M accepted");
    check(morph.vertex_count == 3 && morph.face_count == 1,
          "V3M caller topology exposed");
    check(morph.vertices.data == v3m.data() && morph.vertices.size == 36,
          "V3M vertex span borrows the input");
    check(morph.faces.data == v3m.data() + 36 && morph.faces.size == 12,
          "V3M face span borrows the input");
    check(morph.uvs.data == v3m.data() + 48 && morph.uvs.size == 24,
          "V3M UV span borrows the input");
    check(v3m == v3m_before, "valid V3M parsing leaves input unchanged");

    V3dView invalid_v3d;
    invalid_v3d.type = 99;
    check(open_v3d_view(nullptr, 36, invalid_v3d) == ViewStatus::invalid_argument,
          "null V3D input rejected");
    check(view_is_empty(invalid_v3d), "null V3D input clears output");
    check(open_v3m_view(nullptr, 48, 3, 1, morph) == ViewStatus::invalid_argument,
          "null V3M input rejected");
    check(view_is_empty(morph), "null V3M input clears output");

    expect_v3d_failure(std::vector<std::uint8_t>(35), ViewStatus::truncated_header,
                       "truncated V3D header rejected");
    expect_v3d_failure(make_v3d(3, 3, 1, true), ViewStatus::invalid_type,
                       "invalid V3D type rejected");
    expect_v3d_failure(make_v3d(0, 0, 1, true), ViewStatus::invalid_vertex_count,
                       "zero V3D vertex count rejected");
    expect_v3d_failure(make_v3d(0, 3, -1, true), ViewStatus::invalid_face_count,
                       "negative V3D face count rejected");

    auto truncated_vertices = make_v3d(0, 3, 1, true);
    truncated_vertices.resize(36);
    expect_v3d_failure(std::move(truncated_vertices), ViewStatus::truncated_vertices,
                       "truncated V3D vertex block rejected");
    auto truncated_faces = make_v3d(0, 3, 1, true);
    truncated_faces.resize(36 + 36);
    expect_v3d_failure(std::move(truncated_faces), ViewStatus::truncated_faces,
                       "truncated V3D face block rejected");
    expect_v3d_failure(make_v3d(1, 3, 1, false), ViewStatus::missing_required_uv,
                       "TEX V3D without UVs rejected");
    auto partial_uv = make_v3d(1, 3, 1, true);
    partial_uv.pop_back();
    expect_v3d_failure(std::move(partial_uv), ViewStatus::missing_required_uv,
                       "TEX V3D with truncated UVs rejected");

    auto negative_index = make_v3d(0, 3, 1, false);
    put_le_u32(negative_index, 36 + 36, static_cast<std::uint32_t>(-1));
    expect_v3d_failure(std::move(negative_index), ViewStatus::invalid_face_index,
                       "negative V3D face index rejected");
    auto large_index = make_v3d(0, 3, 1, false);
    put_le_u32(large_index, 36 + 36 + 4, 3);
    expect_v3d_failure(std::move(large_index), ViewStatus::invalid_face_index,
                       "out-of-range V3D face index rejected");

    auto huge_counts = std::vector<std::uint8_t>(36, 0);
    put_le_u32(huge_counts, 0, 0);
    put_le_u32(huge_counts, 4, 0x7fffffffU);
    put_le_u32(huge_counts, 8, 0x7fffffffU);
    expect_v3d_failure(std::move(huge_counts), ViewStatus::truncated_vertices,
                       "overflow-scale V3D counts fail before pointer access");

    auto short_v3m = make_payload(3, 1, false);
    short_v3m.resize(35);
    expect_v3m_failure(std::move(short_v3m), 3, 1,
                       ViewStatus::truncated_vertices,
                       "truncated V3M vertex block rejected");
    auto short_v3m_faces = make_payload(3, 1, false);
    short_v3m_faces.resize(36);
    expect_v3m_failure(std::move(short_v3m_faces), 3, 1,
                       ViewStatus::truncated_faces,
                       "truncated V3M face block rejected");
    expect_v3m_failure(make_payload(3, 1, false), 0, 1,
                       ViewStatus::invalid_expected_topology,
                       "invalid V3M caller topology rejected");
    auto bad_v3m_index = make_payload(3, 1, false);
    put_le_u32(bad_v3m_index, 36 + 8, 3);
    expect_v3m_failure(std::move(bad_v3m_index), 3, 1,
                       ViewStatus::invalid_face_index,
                       "out-of-range V3M face index rejected");

    if (failures == 0) {
        std::puts("engine.asset_views: OK");
        return 0;
    }
    std::printf("engine.asset_views: %d failure(s)\n", failures);
    return 1;
}
