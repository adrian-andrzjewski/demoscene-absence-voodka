// Demo-specific arena overlay contract. Keep paired with demo_memory_contract.inc.
#pragma once

#include <cstdint>

namespace voodka {
namespace demo {
namespace memory {

constexpr std::uint32_t kArenaReservedPrefixBytes = 0x00040000u;
constexpr std::uint32_t kBackbufferOffset = 0x00010000u;
constexpr std::uint32_t kFramebufferOffset = 0x00020000u;

}  // namespace memory
}  // namespace demo
}  // namespace voodka
