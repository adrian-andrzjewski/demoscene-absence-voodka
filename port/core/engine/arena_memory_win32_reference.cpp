// arena_memory_win32_reference.cpp - C++ Engine.Memory provider for reference
// and Toolset products. Its contract matches arena_memory_win32.asm.

#include "engine_memory_abi.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <cstring>

namespace {

uint8_t* g_arena = nullptr;
uint32_t g_cursor = 0;
uint32_t g_reservedPrefix = 0;

}  // namespace

extern "C" uint32_t vk_engine_memory_initialize_v1(
    uint32_t reservedPrefixBytes) {
    if ((reservedPrefixBytes & 15u) != 0 ||
        static_cast<uint64_t>(reservedPrefixBytes) >=
            ENGINE_MEMORY_ARENA_SIZE_BYTES) {
        return ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1;
    }

    if (g_arena) {
        return g_reservedPrefix == reservedPrefixBytes
                   ? ENGINE_MEMORY_STATUS_SUCCESS_V1
                   : ENGINE_MEMORY_STATUS_ALREADY_INITIALIZED_V1;
    }

    g_arena = static_cast<uint8_t*>(VirtualAlloc(
        nullptr, static_cast<SIZE_T>(ENGINE_MEMORY_ARENA_SIZE_BYTES),
        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!g_arena) return ENGINE_MEMORY_STATUS_OUT_OF_MEMORY_V1;

    g_cursor = reservedPrefixBytes;
    g_reservedPrefix = reservedPrefixBytes;
    return ENGINE_MEMORY_STATUS_SUCCESS_V1;
}

extern "C" void vk_engine_memory_shutdown_v1(void) {
    if (g_arena) VirtualFree(g_arena, 0, MEM_RELEASE);
    g_arena = nullptr;
    g_cursor = 0;
    g_reservedPrefix = 0;
}

extern "C" uint64_t vk_arena_get(void) {
    return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(g_arena));
}

extern "C" uint64_t vk_arena_size(void) {
    return g_arena ? ENGINE_MEMORY_ARENA_SIZE_BYTES : 0;
}

extern "C" uint32_t vk_engine_memory_allocate_v1(uint32_t byteCount,
                                                    uint32_t* outOffset) {
    if (!outOffset) return ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1;
    if (!g_arena) return ENGINE_MEMORY_STATUS_NOT_INITIALIZED_V1;
    if (byteCount > UINT32_MAX - 15u)
        return ENGINE_MEMORY_STATUS_OUT_OF_MEMORY_V1;

    const uint32_t alignedBytes = (byteCount + 15u) & ~15u;
    if (g_cursor > ENGINE_MEMORY_ARENA_SIZE_BYTES ||
        alignedBytes > ENGINE_MEMORY_ARENA_SIZE_BYTES - g_cursor) {
        return ENGINE_MEMORY_STATUS_OUT_OF_MEMORY_V1;
    }

    const uint32_t offset = g_cursor;
    g_cursor += alignedBytes;
    if (alignedBytes != 0) std::memset(g_arena + offset, 0, alignedBytes);
    *outOffset = offset;
    return ENGINE_MEMORY_STATUS_SUCCESS_V1;
}

extern "C" void vk_engine_memory_release_v1(uint32_t offset) {
    (void)offset;  // monotonic arena: reclaim all allocations at shutdown
}
