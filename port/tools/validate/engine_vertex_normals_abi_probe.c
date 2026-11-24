/* C caller probe for the versioned Engine.Core vertex-normal ABI. */
#include "vertex_normals_q15.h"

int engine_vertex_normals_abi_probe_c(void) {
    int16_t vertices[3] = {0, 0, 0};
    uint16_t faces[3] = {0, 0, 0};
    int16_t normals[3] = {0, 0, 0};
    uint16_t counts[1] = {0xffff};
    VkEngineVertexNormalsViewV1 view = {0};

    view.struct_size = sizeof(view);
    view.version = VK_ENGINE_VERTEX_NORMALS_ABI_VERSION;
    view.vertices_xyz = vertices;
    view.vertices_byte_length = sizeof(vertices);
    view.face_indices = faces;
    view.face_indices_byte_length = sizeof(faces);
    view.normals_xyz = normals;
    view.normals_byte_length = sizeof(normals);
    view.incidence_counts = counts;
    view.incidence_counts_byte_length = sizeof(counts);
    view.vertex_count = 1;
    view.face_count = 1;
    view.normal_scale = 1;
    view.face_index_shift = 0;

    if (vk_engine_sqrt3_u32_v1(0) != 0 ||
        vk_engine_sqrt3_u32_v1(1) != 1 ||
        vk_engine_vertex_normals_q15_v1(&view) !=
            VK_ENGINE_VERTEX_NORMALS_STATUS_OK ||
        normals[0] != 0 || normals[1] != 0 || normals[2] != 0 ||
        counts[0] != 3) {
        return 1;
    }

    faces[0] = 1;
    normals[0] = 7;
    counts[0] = 9;
    if (vk_engine_vertex_normals_q15_v1(&view) !=
            VK_ENGINE_VERTEX_NORMALS_STATUS_INVALID_VIEW ||
        normals[0] != 7 || counts[0] != 9) {
        return 2;
    }
    return 0;
}
