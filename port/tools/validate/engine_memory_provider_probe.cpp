// Exercise an Engine.Memory provider without linking Demo or Toolset runtime
// services. CMake builds this same probe once per provider implementation.

#include "engine_memory_abi.h"

#include <cstdint>

int main() {
    constexpr uint32_t capacity =
        static_cast<uint32_t>(ENGINE_MEMORY_ARENA_SIZE_BYTES);

    if (vk_arena_get() != 0 || vk_arena_size() != 0) return 1;
    if (vk_engine_memory_initialize_v1(1) !=
            ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1 ||
        vk_engine_memory_initialize_v1(capacity) !=
            ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1 ||
        vk_engine_memory_initialize_v1(capacity + 16u) !=
            ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1) return 2;

    uint32_t untouched = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(1, &untouched) !=
            ENGINE_MEMORY_STATUS_NOT_INITIALIZED_V1 ||
        untouched != UINT32_C(0xdeadbeef)) return 3;

    if (vk_engine_memory_initialize_v1(0) !=
            ENGINE_MEMORY_STATUS_SUCCESS_V1) return 4;
    const uint64_t base = vk_arena_get();
    if (base == 0 || vk_arena_size() != ENGINE_MEMORY_ARENA_SIZE_BYTES) return 5;
    if (vk_engine_memory_initialize_v1(0) !=
            ENGINE_MEMORY_STATUS_SUCCESS_V1 ||
        vk_engine_memory_initialize_v1(16) !=
            ENGINE_MEMORY_STATUS_ALREADY_INITIALIZED_V1 ||
        vk_arena_get() != base) return 6;

    uint32_t first = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(1, &first) !=
            ENGINE_MEMORY_STATUS_SUCCESS_V1 || first != 0) return 7;
    const auto* bytes = reinterpret_cast<const uint8_t*>(
        static_cast<uintptr_t>(base));
    for (uint32_t i = 0; i < 16; ++i) {
        if (bytes[first + i] != 0) return 8;
    }

    uint32_t second = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(17, &second) !=
            ENGINE_MEMORY_STATUS_SUCCESS_V1 || second != 16) return 9;
    for (uint32_t i = 0; i < 32; ++i) {
        if (bytes[second + i] != 0) return 10;
    }

    untouched = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(capacity, &untouched) !=
            ENGINE_MEMORY_STATUS_OUT_OF_MEMORY_V1 ||
        untouched != UINT32_C(0xdeadbeef)) return 11;
    if (vk_engine_memory_allocate_v1(UINT32_MAX, &untouched) !=
            ENGINE_MEMORY_STATUS_OUT_OF_MEMORY_V1 ||
        untouched != UINT32_C(0xdeadbeef)) return 12;
    if (vk_engine_memory_allocate_v1(1, nullptr) !=
        ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1) return 13;

    vk_engine_memory_release_v1(first);
    uint32_t third = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(1, &third) !=
            ENGINE_MEMORY_STATUS_SUCCESS_V1 || third != 48) return 14;

    vk_engine_memory_shutdown_v1();
    vk_engine_memory_shutdown_v1();
    if (vk_arena_get() != 0 || vk_arena_size() != 0) return 15;
    untouched = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(1, &untouched) !=
            ENGINE_MEMORY_STATUS_NOT_INITIALIZED_V1 ||
        untouched != UINT32_C(0xdeadbeef)) return 16;

    if (vk_engine_memory_initialize_v1(64) !=
        ENGINE_MEMORY_STATUS_SUCCESS_V1) return 17;
    uint32_t prefixed = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(1, &prefixed) !=
            ENGINE_MEMORY_STATUS_SUCCESS_V1 || prefixed != 64) return 18;
    vk_engine_memory_shutdown_v1();
    return 0;
}
