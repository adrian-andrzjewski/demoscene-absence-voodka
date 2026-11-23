// win32_input_abi_probe.cpp - decorated vk:: input ABI witness.

#include "voodka_abi.h"

#include <cstdint>

extern "C" void vk_request_quit() {
    vk_input_request_quit_impl();
}

int main() {
    if (!vk_input_init_impl(nullptr)) return 1;

    vk_input_key_reset_impl();
    auto* keys = vk_input_raw_key_map_impl();
    if (!keys) return 2;
    for (int i = 0; i < 128; ++i) {
        if (keys[i] != 0 || vk_input_is_key_down_impl(i) != 0) return 3;
    }

    vk_input_key_down_impl(static_cast<uint8_t>(42));
    if (keys[42] != 1 || vk_input_is_key_down_impl(42) != 1) return 4;
    vk_input_key_up_impl(static_cast<uint8_t>(42));
    if (keys[42] != 0 || vk_input_is_key_down_impl(42) != 0) return 5;

    vk_input_clear_escape_queue_impl();
    if (vk_input_escape_queued_impl()) return 6;
    vk_input_key_down_impl(static_cast<uint8_t>(1));
    if (!vk_input_escape_queued_impl() || !vk_input_quit_requested_impl()) return 7;

    vk_input_shutdown_impl();
    vk_input_shutdown_impl();
    return 0;
}
