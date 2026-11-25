#pragma once

#include <stddef.h>
#include <stdint.h>

#define VK_ENGINE_STABLE_RADIX_SORT_U32_ABI_VERSION 1
#define VK_ENGINE_STABLE_RADIX_SORT_U32_VIEW_V1_SIZE 64

enum VkEngineStableRadixSortU32StatusV1 {
    VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_OK = 0,
    VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_INVALID_VIEW = 1,
};

// Borrowed spans for an allocation-free, stable ascending uint32 sort.
// Input and output may overlap, including exact in-place sorting. For nonempty
// input, only the first element_count values of each span are accessed. The
// scratch prefix must be disjoint from the accessed input and output prefixes;
// lengths may describe larger capacities.
typedef struct VkEngineStableRadixSortU32ViewV1 {
    uint32_t struct_size;
    uint32_t version;
    const uint32_t* input_values;
    uint64_t input_byte_length;
    uint32_t* output_values;
    uint64_t output_byte_length;
    uint32_t* scratch_values;
    uint64_t scratch_byte_length;
    uint32_t element_count;
    uint32_t reserved;
} VkEngineStableRadixSortU32ViewV1;

#ifdef __cplusplus
extern "C" {
#endif

// Sorts complete unsigned 32-bit values in ascending order using caller-owned
// spans. The function reads the input once, writes the final order to output,
// and uses scratch for its intermediate passes. A zero-element view accepts
// null spans after its versioned header is validated.
uint32_t vk_engine_stable_radix_sort_u32_v1(
    const VkEngineStableRadixSortU32ViewV1* view);

#ifdef __cplusplus
}  // extern "C"

static_assert(sizeof(VkEngineStableRadixSortU32ViewV1) ==
              VK_ENGINE_STABLE_RADIX_SORT_U32_VIEW_V1_SIZE);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, struct_size) == 0);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, version) == 4);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, input_values) == 8);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1,
                       input_byte_length) == 16);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, output_values) == 24);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1,
                       output_byte_length) == 32);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, scratch_values) == 40);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1,
                       scratch_byte_length) == 48);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, element_count) == 56);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, reserved) == 60);
#endif
