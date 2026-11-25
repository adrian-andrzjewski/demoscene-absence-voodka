// demo_pause_reference_probe.cpp - Reference Demo pause response witness.
#include "platform_abi.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace {
constexpr uint32_t kModPos = 0x1234;
constexpr double kElapsedSeconds = 12.5;
uint32_t g_audio_pumps = 0;
uint32_t g_log_calls = 0;
char g_log[256] = {};
}

namespace vk {

uint32_t getModPos() { return kModPos; }
double audioElapsedSec() { return kElapsedSeconds; }
void audioPump() { ++g_audio_pumps; }

void logPrint(const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(g_log, sizeof(g_log), format, arguments);
    va_end(arguments);
    ++g_log_calls;
}

bool isPaused();
void pauseToggle();

} // namespace vk

int main() {
    if (vk::isPaused()) return 1;

    vk::pauseToggle();
    if (!vk::isPaused() || g_audio_pumps != 1 || g_log_calls != 1) return 2;
    if (std::strcmp(g_log,
                    "[pause] PAUSED  ModPos=0x1234 elapsed=12.50s toggle=1\n") != 0)
        return 3;

    vk::pauseToggle();
    if (vk::isPaused() || g_audio_pumps != 2 || g_log_calls != 2) return 4;
    if (std::strcmp(g_log,
                    "[pause] RESUMED ModPos=0x1234 elapsed=12.50s toggle=2\n") != 0)
        return 5;
    return 0;
}
