// demo_memory_contract_probe.cpp - verify the C/NASM Demo overlay contract.

#include "demo_memory_contract.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>

extern "C" const std::uint32_t voodka_demo_memory_contract_manifest[];

int main() {
    static_assert(voodka::demo::memory::kArenaReservedPrefixBytes == 0x00040000u);
    static_assert(voodka::demo::memory::kBackbufferOffset == 0x00010000u);
    static_assert(voodka::demo::memory::kFramebufferOffset == 0x00020000u);

    const std::uint32_t expected[] = {
        voodka::demo::memory::kArenaReservedPrefixBytes,
        voodka::demo::memory::kBackbufferOffset,
        voodka::demo::memory::kFramebufferOffset,
        0xffffffffu,
    };
    for (std::size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
        if (voodka_demo_memory_contract_manifest[i] != expected[i]) {
            std::fprintf(stderr,
                         "demo.memory_contract: entry %zu C=0x%08x NASM=0x%08x\n",
                         i, expected[i], voodka_demo_memory_contract_manifest[i]);
            return 1;
        }
    }

    std::puts("demo.memory_contract: OK");
    return 0;
}
