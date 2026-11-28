// Compare the NASM ABI constants to the authoritative C headers.

#include "engine_memory_abi.h"
#include "demo_product_abi.h"
#include "textured_triangle_raster_abi.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

extern "C" const uint64_t toolset_shared_abi_layout_constants_v1[];

namespace {

constexpr std::array<uint64_t, 24> kExpected = {
    ENGINE_MEMORY_ARENA_SIZE_BYTES,
    ENGINE_MEMORY_STATUS_SUCCESS_V1,
    ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1,
    ENGINE_MEMORY_STATUS_NOT_INITIALIZED_V1,
    ENGINE_MEMORY_STATUS_ALREADY_INITIALIZED_V1,
    ENGINE_MEMORY_STATUS_OUT_OF_MEMORY_V1,

    offsetof(DemoProductStartupConfigV1, hwnd),
    offsetof(DemoProductStartupConfigV1, recDir),
    offsetof(DemoProductStartupConfigV1, diagDir),
    offsetof(DemoProductStartupConfigV1, timelinePath),
    offsetof(DemoProductStartupConfigV1, musicPath),
    offsetof(DemoProductStartupConfigV1, audioPolicyReserved),
    offsetof(DemoProductStartupConfigV1, audioReserved),
    offsetof(DemoProductStartupConfigV1, asmPresenter),
    offsetof(DemoProductStartupConfigV1, autoPauseMs),
    offsetof(DemoProductStartupConfigV1, autoCloseMs),
    offsetof(DemoProductStartupConfigV1, arenaReservedPrefixBytes),
    sizeof(DemoProductStartupConfigV1),

    offsetof(DemoP4RasterTriangleArgsV1, xy),
    offsetof(DemoP4RasterTriangleArgsV1, uv),
    offsetof(DemoP4RasterTriangleArgsV1, texture),
    offsetof(DemoP4RasterTriangleArgsV1, screen),
    offsetof(DemoP4RasterTriangleArgsV1, color),
    sizeof(DemoP4RasterTriangleArgsV1),
};

static_assert(kExpected.size() == 24, "layout probe table count");

} // namespace

int main() {
    for (size_t index = 0; index < kExpected.size(); ++index) {
        if (toolset_shared_abi_layout_constants_v1[index] != kExpected[index]) {
            std::fprintf(stderr,
                         "shared ABI mismatch at entry %zu: NASM=%llu C=%llu\n",
                         index,
                         static_cast<unsigned long long>(
                             toolset_shared_abi_layout_constants_v1[index]),
                         static_cast<unsigned long long>(kExpected[index]));
            return 1;
        }
    }
    return 0;
}
