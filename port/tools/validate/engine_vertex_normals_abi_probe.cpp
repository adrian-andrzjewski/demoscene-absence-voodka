// C++ layout checks paired with the C caller probe for Engine.Core normals.
#include "vertex_normals_q15.h"

#include <cstddef>

static_assert(sizeof(VkEngineVertexNormalsViewV1) == 88);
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

extern "C" int engine_vertex_normals_abi_probe_c(void);

int main() {
    return engine_vertex_normals_abi_probe_c();
}
