#include "fixed_rotation_q15.h"

static_assert(sizeof(VkEngineFixedRotationBuildViewV1) == 40);
static_assert(offsetof(VkEngineFixedRotationBuildViewV1, angles_xyz) == 8);
static_assert(offsetof(VkEngineFixedRotationBuildViewV1,
                       angles_byte_length) == 16);
static_assert(offsetof(VkEngineFixedRotationBuildViewV1, matrix_q15) == 24);
static_assert(offsetof(VkEngineFixedRotationBuildViewV1,
                       matrix_byte_length) == 32);

static_assert(sizeof(VkEngineFixedRotationApplyViewV1) == 64);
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

extern "C" int engine_fixed_rotation_abi_probe_c(void);

int main() {
    return engine_fixed_rotation_abi_probe_c();
}
