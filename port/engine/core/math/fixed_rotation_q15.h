#pragma once

#include <stddef.h>
#include <stdint.h>

#define VK_ENGINE_FIXED_ROTATION_ABI_VERSION 1
#define VK_ENGINE_FIXED_ROTATION_BUILD_VIEW_V1_SIZE 40
#define VK_ENGINE_FIXED_ROTATION_APPLY_VIEW_V1_SIZE 64

enum VkEngineFixedRotationStatusV1 {
    VK_ENGINE_FIXED_ROTATION_STATUS_OK = 0,
    VK_ENGINE_FIXED_ROTATION_STATUS_INVALID_VIEW = 1,
};

// The legacy 1024-step Euler convention used by the signed-word VOODKA mesh
// path. The sine samples come from Engine.Core's immutable generated table.
typedef struct VkEngineFixedRotationBuildViewV1 {
    uint32_t struct_size;
    uint32_t version;
    const int16_t* angles_xyz;
    uint64_t angles_byte_length;
    int32_t* matrix_q15;
    uint64_t matrix_byte_length;
} VkEngineFixedRotationBuildViewV1;

// Shared input view for signed-word XYZ vertices and XY-only normal output.
// Each operation defines its record strides; all accessed ranges must be
// adequately sized, 2-byte aligned, and mutually disjoint.
typedef struct VkEngineFixedRotationApplyViewV1 {
    uint32_t struct_size;
    uint32_t version;
    const int16_t* input_xyz;
    uint64_t input_byte_length;
    int16_t* output_records;
    uint64_t output_byte_length;
    const int32_t* matrix_q15;
    uint64_t matrix_byte_length;
    uint32_t record_count;
    uint32_t reserved;
} VkEngineFixedRotationApplyViewV1;

#ifdef __cplusplus
extern "C" {
#endif

// Builds the legacy 3x3 Q15 Euler matrix from signed 16-bit 1024-step angles.
// It preserves the legacy 32-bit operation order and writes nine dwords.
uint32_t vk_engine_fixed_rotation_matrix_q15_v1(
    const VkEngineFixedRotationBuildViewV1* view);

// Transforms count signed-word XYZ records (6-byte input and output records).
uint32_t vk_engine_rotate_i16_xyz_q15_v1(
    const VkEngineFixedRotationApplyViewV1* view);

// Transforms count signed-word XYZ input records and writes only XY (4 bytes)
// per record. This is the legacy normal transform; it does not normalize.
uint32_t vk_engine_rotate_i16_normals_xy_q15_v1(
    const VkEngineFixedRotationApplyViewV1* view);

#ifdef __cplusplus
}  // extern "C"

static_assert(sizeof(VkEngineFixedRotationBuildViewV1) ==
              VK_ENGINE_FIXED_ROTATION_BUILD_VIEW_V1_SIZE);
static_assert(offsetof(VkEngineFixedRotationBuildViewV1, struct_size) == 0);
static_assert(offsetof(VkEngineFixedRotationBuildViewV1, version) == 4);
static_assert(offsetof(VkEngineFixedRotationBuildViewV1, angles_xyz) == 8);
static_assert(offsetof(VkEngineFixedRotationBuildViewV1,
                       angles_byte_length) == 16);
static_assert(offsetof(VkEngineFixedRotationBuildViewV1, matrix_q15) == 24);
static_assert(offsetof(VkEngineFixedRotationBuildViewV1,
                       matrix_byte_length) == 32);

static_assert(sizeof(VkEngineFixedRotationApplyViewV1) ==
              VK_ENGINE_FIXED_ROTATION_APPLY_VIEW_V1_SIZE);
static_assert(offsetof(VkEngineFixedRotationApplyViewV1, struct_size) == 0);
static_assert(offsetof(VkEngineFixedRotationApplyViewV1, version) == 4);
static_assert(offsetof(VkEngineFixedRotationApplyViewV1, input_xyz) == 8);
static_assert(offsetof(VkEngineFixedRotationApplyViewV1,
                       input_byte_length) == 16);
static_assert(offsetof(VkEngineFixedRotationApplyViewV1,
                       output_records) == 24);
static_assert(offsetof(VkEngineFixedRotationApplyViewV1,
                       output_byte_length) == 32);
static_assert(offsetof(VkEngineFixedRotationApplyViewV1, matrix_q15) == 40);
static_assert(offsetof(VkEngineFixedRotationApplyViewV1,
                       matrix_byte_length) == 48);
static_assert(offsetof(VkEngineFixedRotationApplyViewV1, record_count) == 56);
static_assert(offsetof(VkEngineFixedRotationApplyViewV1, reserved) == 60);
#endif
