#pragma once

#include <stddef.h>
#include <stdint.h>

#define VK_ENGINE_VERTEX_NORMALS_ABI_VERSION 1
#define VK_ENGINE_VERTEX_NORMALS_VIEW_V1_SIZE 88

enum VkEngineVertexNormalsStatusV1 {
    VK_ENGINE_VERTEX_NORMALS_STATUS_OK = 0,
    VK_ENGINE_VERTEX_NORMALS_STATUS_INVALID_VIEW = 1,
};

typedef struct VkEngineVertexNormalsViewV1 {
    uint32_t struct_size;
    uint32_t version;
    const int16_t* vertices_xyz;
    uint64_t vertices_byte_length;
    const uint16_t* face_indices;
    uint64_t face_indices_byte_length;
    int16_t* normals_xyz;
    uint64_t normals_byte_length;
    uint16_t* incidence_counts;
    uint64_t incidence_counts_byte_length;
    uint32_t vertex_count;
    uint32_t face_count;
    int32_t normal_scale;
    uint32_t face_index_shift;
} VkEngineVertexNormalsViewV1;

#ifdef __cplusplus
extern "C" {
#endif

// Preserves the legacy three-iteration unsigned Newton estimate used by the
// original normal generator. This is deliberately not specified as an exact
// floor square root for the full uint32 range.
uint32_t vk_engine_sqrt3_u32_v1(uint32_t value);

// Computes face normals from signed Q4 vertex triplets and averages them into
// the caller's signed int16 normal triplets. `face_indices` contains three
// uint16 values per face; each encoded value is `vertex_index <<
// face_index_shift`. Incidence counts are reset by the function. Existing
// normal values are accumulated into before averaging, matching legacy
// behavior; callers must zero a fresh normal output if they want fresh output.
// Isolated vertices retain their existing normal values. All views must be
// 2-byte aligned, sized for their counts, and mutually non-overlapping. The
// function validates the complete view and every decoded index before writing
// either output buffer, and performs no allocation.
uint32_t vk_engine_vertex_normals_q15_v1(
    const VkEngineVertexNormalsViewV1* view);

#ifdef __cplusplus
}  // extern "C"

static_assert(sizeof(VkEngineVertexNormalsViewV1) ==
              VK_ENGINE_VERTEX_NORMALS_VIEW_V1_SIZE);
static_assert(offsetof(VkEngineVertexNormalsViewV1, struct_size) == 0);
static_assert(offsetof(VkEngineVertexNormalsViewV1, version) == 4);
static_assert(offsetof(VkEngineVertexNormalsViewV1, vertices_xyz) == 8);
static_assert(offsetof(VkEngineVertexNormalsViewV1, vertices_byte_length) == 16);
static_assert(offsetof(VkEngineVertexNormalsViewV1, face_indices) == 24);
static_assert(offsetof(VkEngineVertexNormalsViewV1,
                       face_indices_byte_length) == 32);
static_assert(offsetof(VkEngineVertexNormalsViewV1, normals_xyz) == 40);
static_assert(offsetof(VkEngineVertexNormalsViewV1, normals_byte_length) == 48);
static_assert(offsetof(VkEngineVertexNormalsViewV1, incidence_counts) == 56);
static_assert(offsetof(VkEngineVertexNormalsViewV1,
                       incidence_counts_byte_length) == 64);
static_assert(offsetof(VkEngineVertexNormalsViewV1, vertex_count) == 72);
static_assert(offsetof(VkEngineVertexNormalsViewV1, face_count) == 76);
static_assert(offsetof(VkEngineVertexNormalsViewV1, normal_scale) == 80);
static_assert(offsetof(VkEngineVertexNormalsViewV1, face_index_shift) == 84);
#endif
