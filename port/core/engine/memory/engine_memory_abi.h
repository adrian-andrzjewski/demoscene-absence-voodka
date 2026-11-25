// engine_memory_abi.h - fixed-width Engine.Memory service contract.
#ifndef ENGINE_MEMORY_ABI_H
#define ENGINE_MEMORY_ABI_H

#include <stdint.h>

// Fixed-size arena capacity owned by Engine.Memory. Demo owns the meaning of
// offsets stored in the legacy scene data.
#define ENGINE_MEMORY_ARENA_SIZE_BYTES UINT64_C(0x04000000)

// APIs return uint32_t so the C/NASM boundary does not depend on enum width.
enum EngineMemoryStatusV1 {
    ENGINE_MEMORY_STATUS_SUCCESS_V1 = 0,
    ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1 = 1,
    ENGINE_MEMORY_STATUS_NOT_INITIALIZED_V1 = 2,
    ENGINE_MEMORY_STATUS_ALREADY_INITIALIZED_V1 = 3,
    ENGINE_MEMORY_STATUS_OUT_OF_MEMORY_V1 = 4
};

#if defined(__cplusplus)
extern "C" {
#endif

// The provider-owned arena base/capacity are borrowed until shutdown. Size is
// zero while no arena is active. Allocation rounds to 16 bytes, zeroes memory,
// and writes the output offset only on success; release is a no-op.
uint64_t vk_arena_get(void);
uint64_t vk_arena_size(void);
uint32_t vk_engine_memory_initialize_v1(uint32_t reserved_prefix_bytes);
void vk_engine_memory_shutdown_v1(void);
uint32_t vk_engine_memory_allocate_v1(uint32_t byte_count,
                                      uint32_t* out_offset);
void vk_engine_memory_release_v1(uint32_t offset);

#if defined(__cplusplus)
} // extern "C"
#endif

#endif // ENGINE_MEMORY_ABI_H
