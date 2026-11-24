// Exercise an Engine.Memory provider without linking Demo or Toolset runtime
// services. CMake builds this same probe once per provider implementation.

#include "voodka_abi.h"

#include <cstdint>

int main() {
    constexpr uint32_t capacity =
        static_cast<uint32_t>(VOODKA_ARENA_SIZE_BYTES);

    if (vk_arena_get() != 0 || vk_arena_size() != 0) return 1;
    if (vk_engine_memory_initialize_v1(1) !=
            VOODKA_ENGINE_MEMORY_INVALID_ARGUMENT ||
        vk_engine_memory_initialize_v1(capacity) !=
            VOODKA_ENGINE_MEMORY_INVALID_ARGUMENT ||
        vk_engine_memory_initialize_v1(capacity + 16u) !=
            VOODKA_ENGINE_MEMORY_INVALID_ARGUMENT) return 2;

    uint32_t untouched = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(1, &untouched) !=
            VOODKA_ENGINE_MEMORY_NOT_INITIALIZED ||
        untouched != UINT32_C(0xdeadbeef)) return 3;

    if (vk_engine_memory_initialize_v1(0) !=
            VOODKA_ENGINE_MEMORY_SUCCESS) return 4;
    const uint64_t base = vk_arena_get();
    if (base == 0 || vk_arena_size() != VOODKA_ARENA_SIZE_BYTES) return 5;
    if (vk_engine_memory_initialize_v1(0) !=
            VOODKA_ENGINE_MEMORY_SUCCESS ||
        vk_engine_memory_initialize_v1(16) !=
            VOODKA_ENGINE_MEMORY_ALREADY_INITIALIZED ||
        vk_arena_get() != base) return 6;

    uint32_t first = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(1, &first) !=
            VOODKA_ENGINE_MEMORY_SUCCESS || first != 0) return 7;
    const auto* bytes = reinterpret_cast<const uint8_t*>(
        static_cast<uintptr_t>(base));
    for (uint32_t i = 0; i < 16; ++i) {
        if (bytes[first + i] != 0) return 8;
    }

    uint32_t second = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(17, &second) !=
            VOODKA_ENGINE_MEMORY_SUCCESS || second != 16) return 9;
    for (uint32_t i = 0; i < 32; ++i) {
        if (bytes[second + i] != 0) return 10;
    }

    untouched = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(capacity, &untouched) !=
            VOODKA_ENGINE_MEMORY_OUT_OF_MEMORY ||
        untouched != UINT32_C(0xdeadbeef)) return 11;
    if (vk_engine_memory_allocate_v1(UINT32_MAX, &untouched) !=
            VOODKA_ENGINE_MEMORY_OUT_OF_MEMORY ||
        untouched != UINT32_C(0xdeadbeef)) return 12;
    if (vk_engine_memory_allocate_v1(1, nullptr) !=
        VOODKA_ENGINE_MEMORY_INVALID_ARGUMENT) return 13;

    vk_engine_memory_release_v1(first);
    uint32_t third = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(1, &third) !=
            VOODKA_ENGINE_MEMORY_SUCCESS || third != 48) return 14;

    vk_engine_memory_shutdown_v1();
    vk_engine_memory_shutdown_v1();
    if (vk_arena_get() != 0 || vk_arena_size() != 0) return 15;
    untouched = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(1, &untouched) !=
            VOODKA_ENGINE_MEMORY_NOT_INITIALIZED ||
        untouched != UINT32_C(0xdeadbeef)) return 16;

    if (vk_engine_memory_initialize_v1(64) !=
        VOODKA_ENGINE_MEMORY_SUCCESS) return 17;
    uint32_t prefixed = UINT32_C(0xdeadbeef);
    if (vk_engine_memory_allocate_v1(1, &prefixed) !=
            VOODKA_ENGINE_MEMORY_SUCCESS || prefixed != 64) return 18;
    vk_engine_memory_shutdown_v1();
    return 0;
}
