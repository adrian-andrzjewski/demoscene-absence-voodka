#include "fixed_rotation_q15.h"

#include <string.h>

int engine_fixed_rotation_abi_probe_c(void) {
    const int16_t angles[3] = {0, 0, 0};
    int32_t matrix[9];
    int16_t input[3] = {1000, -2000, 3000};
    int16_t vertices[3] = {0, 0, 0};
    int16_t normals[2] = {0, 0};
    VkEngineFixedRotationBuildViewV1 build;
    VkEngineFixedRotationApplyViewV1 apply;

    memset(&build, 0, sizeof(build));
    build.struct_size = sizeof(build);
    build.version = VK_ENGINE_FIXED_ROTATION_ABI_VERSION;
    build.angles_xyz = angles;
    build.angles_byte_length = sizeof(angles);
    build.matrix_q15 = matrix;
    build.matrix_byte_length = sizeof(matrix);
    if (vk_engine_fixed_rotation_matrix_q15_v1(&build) !=
        VK_ENGINE_FIXED_ROTATION_STATUS_OK) {
        return 1;
    }
    if (matrix[0] != 32766 || matrix[1] != 0 || matrix[2] != 0 ||
        matrix[3] != 0 || matrix[4] != 32766 || matrix[5] != 0 ||
        matrix[6] != 0 || matrix[7] != 0 || matrix[8] != 32766) {
        return 2;
    }

    memset(&apply, 0, sizeof(apply));
    apply.struct_size = sizeof(apply);
    apply.version = VK_ENGINE_FIXED_ROTATION_ABI_VERSION;
    apply.input_xyz = input;
    apply.input_byte_length = sizeof(input);
    apply.output_records = vertices;
    apply.output_byte_length = sizeof(vertices);
    apply.matrix_q15 = matrix;
    apply.matrix_byte_length = sizeof(matrix);
    apply.record_count = 1;
    if (vk_engine_rotate_i16_xyz_q15_v1(&apply) !=
        VK_ENGINE_FIXED_ROTATION_STATUS_OK ||
        vertices[0] != 999 || vertices[1] != -2000 || vertices[2] != 2999) {
        return 3;
    }

    apply.output_records = normals;
    apply.output_byte_length = sizeof(normals);
    if (vk_engine_rotate_i16_normals_xy_q15_v1(&apply) !=
        VK_ENGINE_FIXED_ROTATION_STATUS_OK ||
        normals[0] != 999 || normals[1] != -2000) {
        return 4;
    }

    memset(&apply, 0, sizeof(apply));
    apply.struct_size = sizeof(apply);
    apply.version = VK_ENGINE_FIXED_ROTATION_ABI_VERSION;
    return vk_engine_rotate_i16_xyz_q15_v1(&apply) ==
                   VK_ENGINE_FIXED_ROTATION_STATUS_OK &&
               vk_engine_rotate_i16_normals_xy_q15_v1(&apply) ==
                   VK_ENGINE_FIXED_ROTATION_STATUS_OK
               ? 0
               : 5;
}
