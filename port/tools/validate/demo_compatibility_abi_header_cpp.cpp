// C++ compile-time witness for the Demo compatibility C ABI declarations.

#include "demo_compatibility_abi.h"

#include <type_traits>

static_assert(std::is_same<decltype(&vk_arena_alloc),
                           uint32_t (*)(uint32_t)>::value,
              "legacy arena allocator signature");
static_assert(std::is_same<decltype(&vk_wait_vbl),
                           uint64_t (*)(void)>::value,
              "EOS wait adapter signature");
static_assert(std::is_same<decltype(&vk_set_palette_range),
                           void (*)(const uint8_t*, uint32_t, uint32_t)>::value,
              "palette range adapter signature");
static_assert(std::is_same<decltype(&vk_audio_seek_rows),
                           uint32_t (*)(uint32_t)>::value,
              "legacy audio seek signature");
static_assert(sizeof(sel_base_table) / sizeof(sel_base_table[0]) == 512,
              "selector table compatibility capacity");
static_assert(std::is_same<decltype(vk_render_active_scene_id),
                           uint32_t>::value,
              "Demo render scene tag type");

extern "C" int demo_compatibility_abi_header_cpp_probe(void) {
    return 0;
}
