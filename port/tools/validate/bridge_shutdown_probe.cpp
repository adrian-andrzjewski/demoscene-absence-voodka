// bridge_shutdown_probe.cpp - production shutdown adapter dispatch witness.

#include <cstdint>
#include <cstdio>
#include "demo_compatibility_abi.h"
#include "demo_product_abi.h"
#include "demo_timeline_abi.h"

extern "C" {
uint32_t vk_shutdown_input();
void vk_shutdown_audio();
void vk_shutdown_recording();
void vk_shutdown_diagnostics();
void vk_shutdown_timeline();
void vk_shutdown_present();
void vk_shutdown_selectors();
void vk_shutdown_platform();
void vk_shutdown_log_flush();
void vk_shutdown_log_shutdown();
uint32_t vk_input_shutdown_impl();
void asm_arena_platform_shutdown();
}

namespace {
uint32_t g_order[16]{};
uint32_t g_count = 0;

void mark(uint32_t id) {
    if (g_count < 16) g_order[g_count++] = id;
}
}

uint32_t g_input_shutdown_status = 0;
extern "C" uint32_t vk_input_shutdown_impl() {
    mark(1);
    return g_input_shutdown_status;
}
extern "C" void asm_arena_platform_shutdown() { mark(8); }

extern "C" void vk_audio_shutdown_impl() { mark(2); }
extern "C" void vk_recording_close_impl() { mark(3); }
extern "C" void vk_diagnostics_readback_shutdown_impl() { mark(4); }
extern "C" void vk_timeline_close() { mark(5); }
extern "C" void vk_renderer_shutdown_impl() { mark(6); }
extern "C" void vk_selector_reset_impl() { mark(7); }
extern "C" void vk_log_flush() { mark(9); }
extern "C" void vk_log_shutdown() { mark(10); }

static bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "bridge shutdown: %s\n", message);
    return condition;
}

int main() {
    g_input_shutdown_status = 7;
    const uint32_t input_status = vk_shutdown_input();
    g_input_shutdown_status = 0;
    vk_shutdown_audio();
    vk_shutdown_recording();
    vk_shutdown_diagnostics();
    vk_shutdown_timeline();
    vk_shutdown_present();
    vk_shutdown_selectors();
    vk_shutdown_platform();
    vk_shutdown_log_flush();
    vk_shutdown_log_shutdown();

    const uint32_t expected[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    bool ok = check(input_status == 7,
                    "input shutdown adapter preserves worker-stop failure");
    ok &= check(g_count == 10, "every shutdown adapter dispatches once");
    for (uint32_t i = 0; i < 10 && ok; ++i)
        ok &= check(g_order[i] == expected[i], "teardown service mapping/order");
    return ok ? 0 : 1;
}
