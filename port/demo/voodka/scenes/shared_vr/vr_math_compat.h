#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Demo-owned camera state retained for the legacy P2/P5 object and visibility
// routines. Engine math consumes these values only through explicit arguments.
extern int32_t cam_eyeAX, cam_eyeAY, cam_eyeAZ;
extern int32_t cam_cameraX, cam_cameraY, cam_cameraZ;
extern int32_t cam_matrix[16];
extern int32_t virsort_shift;
extern uint32_t vk_simd_selected;
extern uint32_t vk_simd_transform_enabled;
extern uint32_t vk_simd_visibility_enabled;

// Demo compatibility adapters. New Engine and Toolset clients should call the
// explicit v1 functions in engine_math.h.
void vk_make_camera_matrix(int eyeAX, int eyeAY, int eyeAZ);
int vk_simd_init(int request);
void vk_simd_set_backend_for_test(int backend);
void vk_transform(int32_t* vertices_xyz, int32_t count);
void vk_transform_scalar(int32_t* vertices_xyz, int32_t count);
void vk_transform_avx2(int32_t* vertices_xyz, int32_t count);

void vk_prep_rot_matrix(int ax, int ay, int az);
void vk_mrotate(int32_t* vertices_xyz, int32_t count);
void vk_mrotate_normals(int32_t* normals_xyz, int32_t count);
void vk_rotate_object(int32_t* vertices_xyz, int32_t count,
                      int32_t* normals_xyz_or_null, int ax, int ay, int az);

// Demo-owned wrappers retain legacy global camera/backend policy while the
// Engine visibility and stable-sort kernels use explicit parameters.
void vk_calc_visibility(const int32_t* world_xyz, int32_t count,
                        int32_t* depth_out, uint8_t* visible_out);
void vk_calc_visibility_scalar(const int32_t* world_xyz, int32_t count,
                               int32_t* depth_out, uint8_t* visible_out);
void vk_calc_visibility_avx2(const int32_t* world_xyz, int32_t count,
                             int32_t* depth_out, uint8_t* visible_out);
void vk_virsort(const int32_t* depths, int32_t count, int32_t* order_out);
void vk_virsort_profiled(const int32_t* depths, int32_t count,
                          int32_t* order_out, int32_t key_shift,
                          int32_t direction);

#ifdef __cplusplus
}  // extern "C"
#endif
