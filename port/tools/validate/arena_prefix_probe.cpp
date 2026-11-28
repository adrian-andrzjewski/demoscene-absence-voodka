// arena_prefix_probe.cpp - reference-provider reserved-prefix lifecycle gate.

#include "platform_abi.h"
#include "engine_memory_abi.h"
#include "demo_memory_contract.h"

#define PSAPI_VERSION 2
#include <windows.h>
#include <psapi.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdio>

namespace {

bool processPrivateBytes(std::size_t& bytes) {
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb = sizeof counters;
    if (!GetProcessMemoryInfo(
            GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
            sizeof counters))
        return false;
    bytes = static_cast<std::size_t>(counters.PrivateUsage);
    return true;
}

}  // namespace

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

    std::size_t privateBytesWithStaging = 0;
    const bool haveStagingMemory = processPrivateBytes(privateBytesWithStaging);
    const uint32_t archive = vk::loadInternalFile("vodka.dat");
    if (!archive || archive != demoPrefix || vk::archiveSize() == 0 ||
        vk::archiveBytes() != base + archive) return 6;
    std::size_t privateBytesAfterLoad = 0;
    if (haveStagingMemory && processPrivateBytes(privateBytesAfterLoad)) {
        const int64_t delta = static_cast<int64_t>(privateBytesAfterLoad) -
                              static_cast<int64_t>(privateBytesWithStaging);
        std::printf("win32.arena_prefix.memory: archive_bytes=%zu "
                    "private_before=%zu private_after=%zu delta=%lld\n",
                    vk::archiveSize(), privateBytesWithStaging,
                    privateBytesAfterLoad, static_cast<long long>(delta));
    }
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
    if (vk::archiveBytes() != vk::arena() + secondPrefix ||
        std::memcmp(vk::arena() + secondPrefix, vk::archiveBytes(),
                    vk::archiveSize()) != 0) return 20;
    vk::platformShutdown();
    if (vk::arena() != nullptr || vk::arenaSize() != 0) return 15;

    if (!vk::platformInit(0u)) return 16;
    if (vk::arenaAlloc(1u) != 0u) return 17;
    vk::platformShutdown();
    return vk::arena() == nullptr && vk::arenaSize() == 0 ? 0 : 18;
}
