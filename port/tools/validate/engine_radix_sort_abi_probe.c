#include "stable_radix_sort_u32.h"

#include <stddef.h>
#include <string.h>

int engine_radix_sort_abi_probe_c(void) {
    uint32_t input[5] = {UINT32_MAX, 0x80000000u, 1u, 0u, 0x7fffffffu};
    uint32_t output[5] = {0};
    uint32_t scratch[5] = {0};
    const uint32_t expected[5] = {0u, 1u, 0x7fffffffu, 0x80000000u,
                                  UINT32_MAX};
    VkEngineStableRadixSortU32ViewV1 view;

    if (sizeof(VkEngineStableRadixSortU32ViewV1) != 64 ||
        offsetof(VkEngineStableRadixSortU32ViewV1, input_values) != 8 ||
        offsetof(VkEngineStableRadixSortU32ViewV1, input_byte_length) != 16 ||
        offsetof(VkEngineStableRadixSortU32ViewV1, output_values) != 24 ||
        offsetof(VkEngineStableRadixSortU32ViewV1, output_byte_length) != 32 ||
        offsetof(VkEngineStableRadixSortU32ViewV1, scratch_values) != 40 ||
        offsetof(VkEngineStableRadixSortU32ViewV1, scratch_byte_length) != 48 ||
        offsetof(VkEngineStableRadixSortU32ViewV1, element_count) != 56 ||
        offsetof(VkEngineStableRadixSortU32ViewV1, reserved) != 60) {
        return 1;
    }

    memset(&view, 0, sizeof(view));
    view.struct_size = sizeof(view);
    view.version = VK_ENGINE_STABLE_RADIX_SORT_U32_ABI_VERSION;
    view.input_values = input;
    view.input_byte_length = sizeof(input);
    view.output_values = output;
    view.output_byte_length = sizeof(output);
    view.scratch_values = scratch;
    view.scratch_byte_length = sizeof(scratch);
    view.element_count = 5;
    if (vk_engine_stable_radix_sort_u32_v1(&view) !=
            VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_OK ||
        memcmp(output, expected, sizeof(expected)) != 0) {
        return 2;
    }

    memset(&view, 0, sizeof(view));
    view.struct_size = sizeof(view);
    view.version = VK_ENGINE_STABLE_RADIX_SORT_U32_ABI_VERSION;
    return vk_engine_stable_radix_sort_u32_v1(&view) ==
                   VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_OK
               ? 0
               : 3;
}
