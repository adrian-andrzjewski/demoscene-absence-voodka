#pragma once

#include <stdint.h>

#define VK_ENGINE_MATH_ABI_VERSION 1
#define VK_ENGINE_CPU_FEATURE_DWORDS 4
#define VK_ENGINE_CAMERA_MATRIX_DWORDS 16
#define VK_ENGINE_ROTATION_MATRIX_DWORDS 12

enum VkEngineCpuRendererRequestV1 {
    VK_ENGINE_CPU_REQUEST_AUTO = 0,
    VK_ENGINE_CPU_REQUEST_SCALAR = 1,
    VK_ENGINE_CPU_REQUEST_AVX2 = 2,
};

enum VkEngineCpuRendererBackendV1 {
    VK_ENGINE_CPU_BACKEND_SCALAR = 0,
    VK_ENGINE_CPU_BACKEND_AVX2 = 1,
};

enum VkEngineCpuRendererStatusV1 {
    VK_ENGINE_CPU_STATUS_OK = 0,
    VK_ENGINE_CPU_STATUS_INVALID_REQUEST = 1,
    VK_ENGINE_CPU_STATUS_UNAVAILABLE = 2,
};

enum VkEngineSortDirectionV1 {
    VK_ENGINE_SORT_DIRECTION_NEAR_TO_FAR = -1,
    VK_ENGINE_SORT_DIRECTION_FAR_TO_NEAR = 1,
};

#ifdef __cplusplus
extern "C" {
#endif

// CPU feature words: max leaf, CPUID.1:ECX, CPUID.7.0:EBX, XCR0 low dword.
int vk_simd_supports_avx2(const uint32_t features[VK_ENGINE_CPU_FEATURE_DWORDS]);
int vk_simd_choose_backend(
    int request,
    const uint32_t features[VK_ENGINE_CPU_FEATURE_DWORDS],
    int* selected_backend);

// Returns a backend value on success (0 scalar, 1 AVX2), -1 for an invalid
// request, or -2 when AVX2 is unavailable. It does not store global state.
int vk_engine_cpu_initialize_v1(int request);

// Angles are 1024-step turns. The 9 matrix terms use the historical Q15
// fixed-point arithmetic; the final 3 dwords hold the low-32 cross terms
// consumed by the matching vertex and normal kernels.
void vk_engine_rotation_matrix_build_q15_v1(
    const int32_t angles_xyz[3],
    int32_t rotation[VK_ENGINE_ROTATION_MATRIX_DWORDS]);
void vk_engine_rotate_vertices_q15_v1(
    int32_t* vertices_xyz,
    int32_t count,
    const int32_t rotation[VK_ENGINE_ROTATION_MATRIX_DWORDS]);
// Each normal record is three dwords. The kernel updates x/y and preserves z.
void vk_engine_rotate_normals_xy_q15_v1(
    int32_t* normals_xyz,
    int32_t count,
    const int32_t rotation[VK_ENGINE_ROTATION_MATRIX_DWORDS]);

// Produces the legacy 4x4 camera matrix layout, including zeroed padding.
void vk_engine_camera_matrix_build_q15_v1(
    const int32_t angles_xyz[3],
    int32_t camera_matrix[VK_ENGINE_CAMERA_MATRIX_DWORDS]);

// Transforms interleaved xyz dwords in place. `backend` is an explicit scalar
// or AVX2 selection; AVX2 uses a scalar tail for counts not divisible by four.
void vk_engine_transform_xyz_q15_v1(
    int32_t* vertices_xyz,
    int32_t count,
    const int32_t camera_matrix[VK_ENGINE_CAMERA_MATRIX_DWORDS],
    int32_t backend);
void vk_engine_transform_xyz_scalar_q15_v1(
    int32_t* vertices_xyz,
    int32_t count,
    const int32_t camera_matrix[VK_ENGINE_CAMERA_MATRIX_DWORDS]);
void vk_engine_transform_xyz_avx2_q15_v1(
    int32_t* vertices_xyz,
    int32_t count,
    const int32_t camera_matrix[VK_ENGINE_CAMERA_MATRIX_DWORDS]);

// Convenience composition for Demo object adapters. All storage and choices
// are provided by the caller; the function has no camera/backend globals.
void vk_engine_rotate_object_q15_v1(
    int32_t* vertices_xyz,
    int32_t count,
    int32_t* normals_xyz_or_null,
    const int32_t angles_xyz[3]);

// Computes camera-space depth from caller-owned camera position/matrix views.
// `backend` must be a supported scalar/AVX2 selection from this API. The
// Win64 ABI places depth_out, visible_out, and backend in stack arguments 5-7.
// A point is visible when its wrapped camera-space depth is at least one.
void vk_engine_visibility_q15_v1(
    const int32_t* world_xyz,
    int32_t count,
    const int32_t camera_position_xyz[3],
    const int32_t camera_matrix[VK_ENGINE_CAMERA_MATRIX_DWORDS],
    int32_t* depth_out,
    uint8_t* visible_out,
    int32_t backend);

// Stable in-place index construction over the legacy signed low-16-bit depth
// key. key_shift is 0..15; equal keys preserve input order. A negative
// direction sorts near-to-far; a positive direction sorts far-to-near.
void vk_engine_stable_depth_sort_q15_v1(
    const int32_t* depths,
    int32_t count,
    int32_t* order_out,
    int32_t key_shift,
    int32_t direction);

#ifdef __cplusplus
}  // extern "C"
#endif

#if defined(__cplusplus)
static_assert(VK_ENGINE_MATH_ABI_VERSION == 1);
static_assert(VK_ENGINE_CPU_FEATURE_DWORDS == 4);
static_assert(VK_ENGINE_CAMERA_MATRIX_DWORDS == 16);
static_assert(VK_ENGINE_ROTATION_MATRIX_DWORDS == 12);
static_assert(VK_ENGINE_SORT_DIRECTION_NEAR_TO_FAR == -1);
static_assert(VK_ENGINE_SORT_DIRECTION_FAR_TO_NEAR == 1);
#endif
