// audio_native.cpp - reference-host adapter for the project-owned MOD player.
//
// The exact product and the reference renderer share the same tracker,
// deterministic tick clock, mixer, timeline ring, and WASAPI worker. Keeping
// this adapter small leaves the reference executable's renderer policy in
// C++ without maintaining a second audio engine.

#include "platform_abi.h"
#include "timeline_api.h"

namespace vk {

uint32_t getModLength() {
    return ::vk_audio_backend_mod_length();
}

uint32_t audioSeekRows(uint32_t modpos) {
    return ::vk_audio_backend_seek_rows(modpos);
}

uint32_t audioSeekOrder(int order) {
    return ::vk_audio_backend_seek_order(order);
}

uint32_t audioSeekMs(int milliseconds) {
    return ::vk_audio_backend_seek_ms(milliseconds);
}

void audioPump() {
    ::vk_audio_backend_pump();
}

uint32_t getModPos() {
    uint32_t replayedModPos = 0;
    if (timelineReplayModPosRead(&replayedModPos))
        return replayedModPos;
    if (timelineReplayModPos(getFrameCounter(), &replayedModPos))
        return replayedModPos;
    return timelineModPosReadLive(::vk_audio_backend_modpos());
}

double audioElapsedSec() {
    return ::vk_audio_backend_elapsed_seconds();
}

int audioInit(const char* modulePath, int sampleRate) {
    return ::vk_audio_backend_init(modulePath ? modulePath : "", sampleRate);
}

void audioShutdown() {
    ::vk_audio_backend_shutdown();
}

int audioPlay() {
    return ::vk_audio_backend_play();
}

int audioStop() {
    return ::vk_audio_backend_stop();
}

int audioSelfCheck(int seconds) {
    return ::vk_audio_backend_self_check(seconds);
}

} // namespace vk
