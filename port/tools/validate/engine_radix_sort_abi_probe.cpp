#include "stable_radix_sort_u32.h"

static_assert(sizeof(VkEngineStableRadixSortU32ViewV1) == 64);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, input_values) == 8);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, input_byte_length) == 16);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, output_values) == 24);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, output_byte_length) == 32);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, scratch_values) == 40);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, scratch_byte_length) == 48);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, element_count) == 56);
static_assert(offsetof(VkEngineStableRadixSortU32ViewV1, reserved) == 60);

extern "C" int engine_radix_sort_abi_probe_c(void);

int main() {
    return engine_radix_sort_abi_probe_c();
}
