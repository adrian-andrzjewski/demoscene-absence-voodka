// Production Engine.Core fixed-point camera transform and object rotation parity.

#include "engine_math.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static int failures = 0;
static inline int32_t s15(int32_t v) { return v >> 15; }

int main() {
    const int backend = vk_engine_cpu_initialize_v1(VK_ENGINE_CPU_REQUEST_AUTO);
    if (backend < 0) {
        std::printf("vrot.crosscheck: Engine CPU initialization failed (%d)\n", backend);
        return 1;
    }

    srand(31415);
    const int N = 64, NTRIALS = 4000;
    for (int t = 0; t < NTRIALS && failures < 20; t++) {
        const int32_t angles[3] = {
            rand() & 1023, rand() & 1023, rand() & 1023};
        int32_t camera_matrix[VK_ENGINE_CAMERA_MATRIX_DWORDS];
        vk_engine_camera_matrix_build_q15_v1(angles, camera_matrix);

        int32_t vec[N * 3], got[N * 3], ref[N * 3];
        for (int i = 0; i < N * 3; i++)
            vec[i] = static_cast<int32_t>((rand() % 40001) - 20000);
        std::memcpy(got, vec, sizeof vec);
        vk_engine_transform_xyz_q15_v1(got, N, camera_matrix, backend);

        for (int i = 0; i < N; i++) {
            const int32_t x = vec[i * 3], y = vec[i * 3 + 1], z = vec[i * 3 + 2];
            auto low32 = [](int64_t a, int32_t b) {
                return static_cast<int32_t>(a * b);
            };
            ref[i * 3 + 0] = s15(low32(x, camera_matrix[0])) +
                             s15(low32(y, camera_matrix[4])) +
                             s15(low32(z, camera_matrix[8]));
            ref[i * 3 + 1] = s15(low32(x, camera_matrix[1])) +
                             s15(low32(y, camera_matrix[5])) +
                             s15(low32(z, camera_matrix[9]));
            ref[i * 3 + 2] = s15(low32(x, camera_matrix[2])) +
                             s15(low32(y, camera_matrix[6])) +
                             s15(low32(z, camera_matrix[10]));
        }
        for (int i = 0; i < N * 3; i++) {
            if (got[i] != ref[i]) {
                std::printf("FAIL transform trial %d dword[%d]: engine=%d ref=%d\n",
                            t, i, got[i], ref[i]);
                if (++failures >= 20) break;
            }
        }

        int32_t combined_vertices[N * 3], direct_vertices[N * 3];
        int32_t combined_normals[N * 3], direct_normals[N * 3];
        for (int i = 0; i < N * 3; i++) {
            combined_vertices[i] = direct_vertices[i] = vec[i];
            combined_normals[i] = direct_normals[i] =
                static_cast<int32_t>((rand() % 2001) - 1000);
        }
        int32_t rotation[VK_ENGINE_ROTATION_MATRIX_DWORDS];
        vk_engine_rotation_matrix_build_q15_v1(angles, rotation);
        vk_engine_rotate_object_q15_v1(
            combined_vertices, N, combined_normals, angles);
        vk_engine_rotate_vertices_q15_v1(direct_vertices, N, rotation);
        vk_engine_rotate_normals_xy_q15_v1(direct_normals, N, rotation);
        if (std::memcmp(combined_vertices, direct_vertices, sizeof direct_vertices) != 0)
            std::printf("FAIL object vertex composition trial %d\n", t), ++failures;
        if (std::memcmp(combined_normals, direct_normals, sizeof direct_normals) != 0)
            std::printf("FAIL object normal composition trial %d\n", t), ++failures;
    }

    if (failures == 0) {
        std::printf("vrot.crosscheck: OK\n");
        return 0;
    }
    std::printf("vrot.crosscheck: %d failure(s)\n", failures);
    return 1;
}
