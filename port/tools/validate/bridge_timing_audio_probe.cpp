// bridge_timing_audio_probe.cpp - C ABI witness for the production timing/audio adapters.

#include <cstdint>
#include <cstdio>
#include "voodka_abi.h"

extern "C" {
uint64_t vk_wait_vbl();
uint32_t vk_get_modpos();
uint32_t vk_get_modpos_snapshot();
uint64_t vk_audio_elapsed_us();
int vk_audio_play();
int vk_audio_stop();
void vk_audio_clear();
void vk_audio_set_pattern(int pos);
uint32_t vk_audio_seek_rows(uint32_t modpos);
uint32_t vk_audio_seek_ms(int milliseconds);
uint32_t vk_audio_seek_order(int order);
}

namespace {
uint64_t g_frameCounter = 0;
uint64_t g_frameDeltaPerWait = 0;
uint32_t g_modPos = 0;
double g_elapsedSeconds = 0.0;
uint32_t g_waitCalls = 0;
uint32_t g_pumpCalls = 0;
uint32_t g_lastRows = 0;
int g_lastMs = 0;
int g_lastOrder = 0;
}

extern "C" void vk_timer_wait_vbl() {
    ++g_waitCalls;
    g_frameCounter += g_frameDeltaPerWait;
}

extern "C" uint64_t vk_timer_get_frame_counter() {
    return g_frameCounter;
}

extern "C" void vk_audio_pump_impl() {
    ++g_pumpCalls;
}

extern "C" uint32_t vk_audio_get_modpos_impl() {
    return g_modPos;
}

extern "C" double vk_audio_elapsed_seconds_impl() {
    return g_elapsedSeconds;
}

extern "C" int32_t vk_audio_play_impl() {
    return -7;
}

extern "C" int32_t vk_audio_stop_impl() {
    return 13;
}

extern "C" uint32_t vk_audio_seek_rows_impl(uint32_t modpos) {
    g_lastRows = modpos;
    return modpos + 0x100;
}

extern "C" uint32_t vk_audio_seek_ms_impl(int32_t milliseconds) {
    g_lastMs = milliseconds;
    return static_cast<uint32_t>(milliseconds + 7);
}

extern "C" uint32_t vk_audio_seek_order_impl(int32_t order) {
    g_lastOrder = order;
    return static_cast<uint32_t>(order + 2);
}

static bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "bridge timing/audio: %s\n", message);
    return condition;
}

int main() {
    bool ok = true;

    g_modPos = 0x1234;
    g_elapsedSeconds = 1.25;
    g_frameDeltaPerWait = 7;
    ok &= check(vk_wait_vbl() == 7 && g_frameCounter == 7,
                "first wait returns absolute progress from zero as tick delta");
    g_frameDeltaPerWait = 2;
    ok &= check(vk_wait_vbl() == 2 && g_frameCounter == 9,
                "wait returns completed-frame delta after a multi-tick stall");
    g_frameDeltaPerWait = 0;
    ok &= check(vk_wait_vbl() == 0 && g_frameCounter == 9,
                "unchanged host frame counter produces zero delta");
    g_frameDeltaPerWait = 1;
    ok &= check(vk_wait_vbl() == 1 && g_frameCounter == 10,
                "host tick progression is independent of audio position/time");
    ok &= check(g_waitCalls == 4 && g_pumpCalls == 0,
                "each wait forwards once without polling the audio snapshot");

    ok &= check(vk_get_modpos() == 0x1234 && g_pumpCalls == 1,
                "ModPos query pumps audio before reading position");
    ok &= check(vk_get_modpos_snapshot() == 0x1234,
                "recording snapshot retains the last scene-requested ModPos");
    g_modPos = 0x2345;
    ok &= check(vk_get_modpos_snapshot() == 0x1234,
                "audio movement does not change the last-requested snapshot");

    ok &= check(vk_audio_elapsed_us() == 1250000,
                "audio elapsed seconds convert to microseconds");
    ok &= check(vk_audio_play() == -7 && vk_audio_stop() == 13,
                "audio play/stop forwarding");

    vk_audio_clear();
    vk_audio_set_pattern(37);
    ok &= check(vk_audio_seek_rows(0x2345) == 0x2445 && g_lastRows == 0x2345,
                "row seek forwarding");
    ok &= check(vk_audio_seek_ms(-120) == static_cast<uint32_t>(-113) &&
                    g_lastMs == -120,
                "millisecond seek forwarding");
    ok &= check(vk_audio_seek_order(11) == 13 && g_lastOrder == 11,
                "order seek forwarding");

    return ok ? 0 : 1;
}
