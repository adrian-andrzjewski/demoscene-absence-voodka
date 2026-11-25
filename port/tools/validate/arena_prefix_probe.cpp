// arena_prefix_probe.cpp - reference-provider reserved-prefix lifecycle gate.

#include "platform_abi.h"
#include "engine_memory_abi.h"
#include "demo_memory_contract.h"

#include <cstdint>
#include <cstring>

namespace vk {

void logPrint(const char*, ...) {}
void logFlush() {}

}  // namespace vk

int main() {
    const uint32_t capacity = static_cast<uint32_t>(ENGINE_MEMORY_ARENA_SIZE_BYTES);
    const uint32_t demoPrefix =
        voodka::demo::memory::kArenaReservedPrefixBytes;
    if (vk::arena() != nullptr || vk::arenaSize() != 0) return 1;

    if (vk::platformInit(1u) || vk::platformInit(capacity) ||
        vk::platformInit(capacity + 16u) || vk::arena() != nullptr ||
        vk::arenaSize() != 0) return 2;

    if (!vk::platformInit(demoPrefix)) return 3;
    uint8_t* const base = vk::arena();
    if (!base || vk::arenaSize() != ENGINE_MEMORY_ARENA_SIZE_BYTES) return 4;
    if (!vk::platformInit(demoPrefix) || vk::arena() != base) return 5;

    const uint32_t archive = vk::loadInternalFile("vodka.dat");
    if (!archive || archive != demoPrefix || vk::archiveSize() == 0 ||
        !vk::archiveBytes()) return 6;
    if (std::memcmp(base + archive, vk::archiveBytes(), vk::archiveSize()) != 0)
        return 19;
    if (vk::loadInternalFile("voodka.dat") != archive) return 7;

    const uint32_t alignedArchiveEnd =
        (demoPrefix + static_cast<uint32_t>(vk::archiveSize()) + 15u) & ~15u;
    const uint32_t first = vk::arenaAlloc(1u);
    if (first != alignedArchiveEnd) return 8;
    if (vk::platformInit(0u) || vk::arena() != base ||
        vk::arenaSize() != ENGINE_MEMORY_ARENA_SIZE_BYTES) return 9;
    if (vk::arenaAlloc(1u) != first + 16u) return 10;

    vk::platformShutdown();
    if (vk::arena() != nullptr || vk::arenaSize() != 0) return 11;

    const uint32_t secondPrefix = demoPrefix - 0x00010000u;
    if (!vk::platformInit(secondPrefix)) return 12;
    if (vk::loadInternalFile("vodka.dat") != secondPrefix) return 13;
    if (vk::loadInternalFile("voodka.dat") != secondPrefix) return 14;
    if (std::memcmp(vk::arena() + secondPrefix, vk::archiveBytes(),
                    vk::archiveSize()) != 0) return 20;
    vk::platformShutdown();
    if (vk::arena() != nullptr || vk::arenaSize() != 0) return 15;

    if (!vk::platformInit(0u)) return 16;
    if (vk::arenaAlloc(1u) != 0u) return 17;
    vk::platformShutdown();
    return vk::arena() == nullptr && vk::arenaSize() == 0 ? 0 : 18;
}
