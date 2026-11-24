// Cross-check Engine.Core's bounded vertex-normal API against a scalar model
// of the legacy 32-bit arithmetic and verify invalid views are rejected before
// either output buffer changes.

#include "vertex_normals_q15.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void check(const char* name, bool passed) {
    std::printf("%-32s %s\n", name, passed ? "PASS" : "FAIL");
    if (!passed) ++failures;
}

int32_t from_u32(uint32_t bits) {
    int32_t value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

int16_t from_u16(uint16_t bits) {
    int16_t value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

int32_t wrap_add(int32_t a, int32_t b) {
    return from_u32(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

int32_t wrap_sub(int32_t a, int32_t b) {
    return from_u32(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

int32_t wrap_mul(int32_t a, int32_t b) {
    return from_u32(static_cast<uint32_t>(
        static_cast<uint64_t>(static_cast<uint32_t>(a)) *
        static_cast<uint64_t>(static_cast<uint32_t>(b))));
}

int32_t arithmetic_shift_q4(int16_t value) {
    const int32_t widened = value;
    return widened >= 0 ? widened / 16 : -((-widened + 15) / 16);
}

uint32_t ref_sqrt3(uint32_t value) {
    if (value == 0) return 0;
    uint32_t top_bit = 31;
    while (top_bit != 0 && (value >> top_bit) == 0) --top_bit;
    uint32_t estimate = value >> (top_bit >> 1);
    for (int step = 0; step < 3; ++step) {
        estimate = static_cast<uint32_t>(
            estimate + value / estimate) >> 1;
    }
    return estimate;
}

void reference_normals(const std::vector<int16_t>& vertices,
                       const std::vector<uint16_t>& encoded_faces,
                       uint32_t face_index_shift,
                       int32_t normal_scale,
                       std::vector<int16_t>& normals,
                       std::vector<uint16_t>& counts) {
    std::fill(counts.begin(), counts.end(), 0);
    const uint32_t face_count =
        static_cast<uint32_t>(encoded_faces.size() / 3);
    const uint32_t mask = face_index_shift == 0
        ? 0
        : (uint32_t{1} << face_index_shift) - 1;

    for (uint32_t face = 0; face < face_count; ++face) {
        int32_t xyz[3][3] = {};
        uint32_t indices[3] = {};
        for (uint32_t corner = 0; corner < 3; ++corner) {
            const uint32_t encoded = encoded_faces[face * 3 + corner];
            if ((encoded & mask) != 0) continue;
            const uint32_t index = encoded >> face_index_shift;
            indices[corner] = index;
            for (uint32_t axis = 0; axis < 3; ++axis) {
                xyz[corner][axis] = arithmetic_shift_q4(
                    vertices[index * 3 + axis]);
            }
        }

        const int32_t y21 = wrap_sub(xyz[1][1], xyz[0][1]);
        const int32_t z31 = wrap_sub(xyz[2][2], xyz[0][2]);
        const int32_t y31 = wrap_sub(xyz[2][1], xyz[0][1]);
        const int32_t z21 = wrap_sub(xyz[1][2], xyz[0][2]);
        const int32_t x21 = wrap_sub(xyz[1][0], xyz[0][0]);
        const int32_t x31 = wrap_sub(xyz[2][0], xyz[0][0]);
        const int32_t x32 = wrap_sub(xyz[1][0], xyz[0][0]);

        int32_t normal[3];
        normal[0] = from_u32(0u - static_cast<uint32_t>(wrap_sub(
            wrap_mul(y21, z31), wrap_mul(y31, z21))));
        normal[1] = wrap_sub(wrap_mul(x21, z31),
                             wrap_mul(x31, z21));
        normal[2] = from_u32(0u - static_cast<uint32_t>(wrap_sub(
            wrap_mul(y21, x31), wrap_mul(y31, x32))));

        uint32_t squared = static_cast<uint32_t>(wrap_mul(normal[0], normal[0]));
        squared += static_cast<uint32_t>(wrap_mul(normal[1], normal[1]));
        squared += static_cast<uint32_t>(wrap_mul(normal[2], normal[2]));
        const uint32_t denominator = squared == 0
            ? static_cast<uint32_t>(normal_scale)
            : ref_sqrt3(squared);
        int16_t normalized[3] = {};
        for (uint32_t axis = 0; axis < 3; ++axis) {
            const int64_t product =
                static_cast<int64_t>(normal[axis]) * normal_scale;
            const int32_t divisor = from_u32(denominator);
            normalized[axis] = from_u16(static_cast<uint16_t>(
                product / divisor));
        }
        for (uint32_t corner = 0; corner < 3; ++corner) {
            const uint32_t vertex = indices[corner];
            ++counts[vertex];
            const size_t offset = static_cast<size_t>(vertex) * 3;
            normals[offset + 0] = from_u16(static_cast<uint16_t>(
                static_cast<uint16_t>(normals[offset + 0]) +
                static_cast<uint16_t>(normalized[0])));
            normals[offset + 1] = from_u16(static_cast<uint16_t>(
                static_cast<uint16_t>(normals[offset + 1]) +
                static_cast<uint16_t>(normalized[1])));
            normals[offset + 2] = from_u16(static_cast<uint16_t>(
                static_cast<uint16_t>(normals[offset + 2]) +
                static_cast<uint16_t>(normalized[2])));
        }
    }

    for (size_t vertex = 0; vertex < counts.size(); ++vertex) {
        const int16_t divisor = from_u16(counts[vertex]);
        if (divisor == 0) continue;
        for (size_t axis = 0; axis < 3; ++axis) {
            const size_t offset = vertex * 3 + axis;
            normals[offset] = from_u16(static_cast<uint16_t>(
                normals[offset] / divisor));
        }
    }
}

VkEngineVertexNormalsViewV1 make_view(
    const std::vector<int16_t>& vertices,
    const std::vector<uint16_t>& faces,
    std::vector<int16_t>& normals,
    std::vector<uint16_t>& counts,
    uint32_t vertex_count,
    uint32_t face_index_shift,
    int32_t scale) {
    VkEngineVertexNormalsViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENGINE_VERTEX_NORMALS_ABI_VERSION;
    view.vertices_xyz = vertices.data();
    view.vertices_byte_length = vertices.size() * sizeof(int16_t);
    view.face_indices = faces.data();
    view.face_indices_byte_length = faces.size() * sizeof(uint16_t);
    view.normals_xyz = normals.data();
    view.normals_byte_length = normals.size() * sizeof(int16_t);
    view.incidence_counts = counts.data();
    view.incidence_counts_byte_length = counts.size() * sizeof(uint16_t);
    view.vertex_count = vertex_count;
    view.face_count = static_cast<uint32_t>(faces.size() / 3);
    view.normal_scale = scale;
    view.face_index_shift = face_index_shift;
    return view;
}

bool equal(const std::vector<int16_t>& left,
           const std::vector<int16_t>& right) {
    return left == right;
}

}  // namespace

int main() {
    bool sqrt3_parity = true;
    const uint32_t sqrt_cases[] = {
        0u, 1u, 2u, 3u, 15u, 16u, 17u, 0x7fffffffu,
        0x80000000u, 0xfffffffeu, 0xffffffffu,
    };
    for (uint32_t value : sqrt_cases)
        sqrt3_parity &= vk_engine_sqrt3_u32_v1(value) == ref_sqrt3(value);
    uint32_t random = 0x91e10da5u;
    for (uint32_t i = 0; i < 10000; ++i) {
        random = random * 1664525u + 1013904223u;
        sqrt3_parity &= vk_engine_sqrt3_u32_v1(random) == ref_sqrt3(random);
    }
    check("legacy sqrt3 full-range parity", sqrt3_parity);

    const std::vector<int16_t> vertices = {
          0,    0,  1600,
       1600,    0, -1600,
      -1600,    0, -1600,
          0, 2400,  3200,
        800,  800,  800,
       -800, 1200,  400,
    };
    const uint16_t source_faces[] = {
        0, 1, 2,  0, 2, 3,  0, 1, 4,  1, 2, 4,  5, 5, 5,
    };
    std::vector<uint16_t> faces0(source_faces,
                                 source_faces + sizeof(source_faces) /
                                                   sizeof(source_faces[0]));
    std::vector<uint16_t> faces1 = faces0;
    for (uint16_t& index : faces1) index = static_cast<uint16_t>(index << 1);

    bool index_shift_parity = true;
    const uint32_t index_shifts[] = {0u, 1u};
    for (uint32_t shift : index_shifts) {
        const std::vector<uint16_t>& faces = shift == 0 ? faces0 : faces1;
        std::vector<int16_t> actual(vertices.size(), 0);
        std::vector<uint16_t> actual_counts(vertices.size() / 3, 0xbeef);
        std::vector<int16_t> expected = actual;
        std::vector<uint16_t> expected_counts = actual_counts;
        reference_normals(vertices, faces, shift, 80,
                          expected, expected_counts);
        auto view = make_view(vertices, faces, actual, actual_counts,
                              6, shift, 80);
        const uint32_t result = vk_engine_vertex_normals_q15_v1(&view);
        index_shift_parity &= result == VK_ENGINE_VERTEX_NORMALS_STATUS_OK &&
                              equal(actual, expected) &&
                              actual_counts == expected_counts;
    }
    check("normal bytes and index encodings", index_shift_parity);

    // The legacy signed IMUL keeps EDX:EAX until IDIV. These boundary
    // coordinates make normal*scale exceed INT32_MAX without overflowing the
    // documented 16-bit output, catching accidental CDQ/low-word truncation.
    const std::vector<int16_t> wide_vertices = {
        0, -32768, -32768,
        0,  32752,  32752,
        0,  32752, -32768,
    };
    const std::vector<uint16_t> wide_faces = {0, 2, 4};
    std::vector<int16_t> wide_actual(9, 0);
    std::vector<uint16_t> wide_counts(3, 0);
    std::vector<int16_t> wide_expected = wide_actual;
    std::vector<uint16_t> wide_expected_counts = wide_counts;
    reference_normals(wide_vertices, wide_faces, 1, 200,
                      wide_expected, wide_expected_counts);
    auto wide_view = make_view(wide_vertices, wide_faces, wide_actual,
                               wide_counts, 3, 1, 200);
    check("normal full-width IMUL parity",
          vk_engine_vertex_normals_q15_v1(&wide_view) ==
                  VK_ENGINE_VERTEX_NORMALS_STATUS_OK &&
              wide_actual == wide_expected &&
              wide_counts == wide_expected_counts);

    // Confirm the API preserves its documented in/out behavior for an existing
    // normal sum and overwrites caller-provided incidence values.
    std::vector<int16_t> seeded(vertices.size());
    for (size_t i = 0; i < seeded.size(); ++i)
        seeded[i] = static_cast<int16_t>(static_cast<int>(i % 7) - 3);
    std::vector<uint16_t> seeded_counts(vertices.size() / 3, 0x1234);
    std::vector<int16_t> expected_seeded = seeded;
    std::vector<uint16_t> expected_seeded_counts = seeded_counts;
    reference_normals(vertices, faces1, 1, 72,
                      expected_seeded, expected_seeded_counts);
    auto seeded_view = make_view(vertices, faces1, seeded, seeded_counts,
                                 6, 1, 72);
    check("normal accumulation semantics",
          vk_engine_vertex_normals_q15_v1(&seeded_view) ==
                  VK_ENGINE_VERTEX_NORMALS_STATUS_OK &&
              seeded == expected_seeded &&
              seeded_counts == expected_seeded_counts);

    // Invalid views are rejected before any caller output is touched.
    std::vector<int16_t> guarded_normals(vertices.size(), 0x1357);
    std::vector<uint16_t> guarded_counts(vertices.size() / 3, 0x2468);
    const auto saved_normals = guarded_normals;
    const auto saved_counts = guarded_counts;
    auto invalid_view = make_view(vertices, faces1, guarded_normals,
                                  guarded_counts, 6, 1, 80);
    invalid_view.face_indices_byte_length -= 1;
    const bool short_span_rejected =
        vk_engine_vertex_normals_q15_v1(&invalid_view) ==
            VK_ENGINE_VERTEX_NORMALS_STATUS_INVALID_VIEW &&
        guarded_normals == saved_normals && guarded_counts == saved_counts;
    check("short face span is atomic", short_span_rejected);

    invalid_view = make_view(vertices, faces1, guarded_normals,
                             guarded_counts, 6, 1, 80);
    std::vector<uint16_t> invalid_faces = faces1;
    invalid_faces[0] = static_cast<uint16_t>(1);  // not aligned to 2^shift
    invalid_view.face_indices = invalid_faces.data();
    invalid_view.face_indices_byte_length =
        invalid_faces.size() * sizeof(uint16_t);
    const bool invalid_index_rejected =
        vk_engine_vertex_normals_q15_v1(&invalid_view) ==
            VK_ENGINE_VERTEX_NORMALS_STATUS_INVALID_VIEW &&
        guarded_normals == saved_normals && guarded_counts == saved_counts;
    check("misencoded index is atomic", invalid_index_rejected);

    std::vector<uint16_t> overlapping_outputs(18, 0x5555);
    invalid_view = make_view(vertices, faces1, guarded_normals,
                             guarded_counts, 6, 1, 80);
    invalid_view.normals_xyz = reinterpret_cast<int16_t*>(
        overlapping_outputs.data());
    invalid_view.normals_byte_length =
        overlapping_outputs.size() * sizeof(uint16_t);
    invalid_view.incidence_counts = overlapping_outputs.data();
    invalid_view.incidence_counts_byte_length =
        overlapping_outputs.size() * sizeof(uint16_t);
    const bool overlap_rejected =
        vk_engine_vertex_normals_q15_v1(&invalid_view) ==
            VK_ENGINE_VERTEX_NORMALS_STATUS_INVALID_VIEW &&
        guarded_counts == saved_counts;
    check("overlapping outputs rejected", overlap_rejected);

    invalid_view = make_view(vertices, faces1, guarded_normals,
                             guarded_counts, 6, 1, 80);
    invalid_view.normal_scale = 0;
    const bool invalid_scale_rejected =
        vk_engine_vertex_normals_q15_v1(&invalid_view) ==
            VK_ENGINE_VERTEX_NORMALS_STATUS_INVALID_VIEW &&
        guarded_normals == saved_normals && guarded_counts == saved_counts;
    check("nonpositive scale rejected", invalid_scale_rejected);

    VkEngineVertexNormalsViewV1 empty{};
    empty.struct_size = sizeof(empty);
    empty.version = VK_ENGINE_VERTEX_NORMALS_ABI_VERSION;
    empty.normal_scale = 1;
    check("empty view accepted",
          vk_engine_vertex_normals_q15_v1(&empty) ==
              VK_ENGINE_VERTEX_NORMALS_STATUS_OK);

    std::printf(failures == 0 ? "engine_vertex_normals_selftest: PASS\n"
                              : "engine_vertex_normals_selftest: FAILED\n");
    return failures == 0 ? 0 : 1;
}
