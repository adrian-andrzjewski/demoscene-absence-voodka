// win32_arena_probe.cpp - production NASM arena/archive service witness.

#include "voodka_abi.h"

#include <cstddef>
#include <cstdint>

extern "C" void vk_log_printf(const char*, ...) {}

int main() {
    if (vk_platform_arena_size_impl() != 0) return 13;
    if (!vk_platform_init_impl()) return 1;

    uint8_t* base = vk_platform_arena_base_impl();
    if (!base) return 2;
    if (vk_platform_arena_size_impl() != VOODKA_ARENA_SIZE_BYTES) return 14;

    const uint32_t first = vk_platform_arena_alloc_impl(1);
    // The archive is decoded into the arena during platformInit, so normal
    // allocations begin immediately after that persistent runtime buffer.
    if (first <= 0x00040000) return 3;
    for (uint32_t i = 0; i < 16; ++i) {
        if (base[first + i] != 0) return 4;
    }

    const uint32_t second = vk_platform_arena_alloc_impl(17);
    if (second != first + 16) return 5;
    for (uint32_t i = 0; i < 32; ++i) {
        if (base[second + i] != 0) return 6;
    }
    const uint32_t archive = vk_platform_load_internal_file_impl("VoOdKa.DaT");
    if (!archive) return 70;
    if (!vk_platform_archive_bytes_impl()) return 71;
    if (vk_platform_archive_size_impl() == 0) return 72;
    if (archive == first || archive == second) return 8;
    if (vk_platform_load_internal_file_impl("vodka.dat") != archive) return 9;
    const auto* source = static_cast<const uint8_t*>(vk_platform_archive_bytes_impl());
    const auto* copy = base + archive;
    for (size_t i = 0; i < vk_platform_archive_size_impl(); ++i) {
        if (source[i] != copy[i]) return 10;
    }
    const uint32_t archiveHeader =
        *reinterpret_cast<const uint32_t*>(base + archive);
    if (archiveHeader != 8000) return 11;

    vk_platform_shutdown_impl();
    if (vk_platform_arena_base_impl() != nullptr ||
        vk_platform_arena_size_impl() != 0 ||
        vk_platform_archive_bytes_impl() != nullptr ||
        vk_platform_archive_size_impl() != 0) return 12;
    return 0;
}
