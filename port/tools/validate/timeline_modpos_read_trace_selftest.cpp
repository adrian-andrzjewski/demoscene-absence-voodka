#include "timeline_api.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace vk {

void logPrint(const char*, ...) {}
double audioElapsedSec() { return 0.0; }

} // namespace vk

int main() {
    constexpr char kTracePath[] = "timeline_modpos_read_trace_selftest.txt";
    constexpr uint32_t kFirstModPos = 0x0304;
    constexpr uint32_t kSecondModPos = 0x0305;
    std::remove(kTracePath);

    if (!vk::timelineModPosReadTraceInit(kTracePath, nullptr) ||
        vk::timelineModPosReadLive(kFirstModPos) != kFirstModPos ||
        vk::timelineModPosReadLive(kSecondModPos) != kSecondModPos ||
        !vk::timelineModPosReadTraceClose()) {
        std::remove(kTracePath);
        return 1;
    }

    std::ifstream traceFile(kTracePath, std::ios::binary);
    const std::string trace((std::istreambuf_iterator<char>(traceFile)),
                            std::istreambuf_iterator<char>());
    const std::string expectedTrace =
        "# Voodka ModPos read trace v1\n"
        "# read_index modpos\n"
        "1 772\n"
        "2 773\n";
    traceFile.close();
    if (trace != expectedTrace ||
        !vk::timelineModPosReadTraceInit(nullptr, kTracePath)) {
        std::remove(kTracePath);
        return 2;
    }

    uint32_t first = 0;
    uint32_t second = 0;
    const bool replayedFirst = vk::timelineReplayModPosRead(&first);
    const bool replayedSecond = vk::timelineReplayModPosRead(&second);
    if (!replayedFirst || !replayedSecond || first != kFirstModPos ||
        second != kSecondModPos || !vk::timelineModPosReadTraceClose()) {
        std::remove(kTracePath);
        return 3;
    }

    if (!vk::timelineModPosReadTraceInit(nullptr, kTracePath)) {
        std::remove(kTracePath);
        return 4;
    }
    uint32_t third = 0;
    if (!vk::timelineReplayModPosRead(&first) ||
        !vk::timelineReplayModPosRead(&second) ||
        !vk::timelineReplayModPosRead(&third) || third != kSecondModPos ||
        vk::timelineModPosReadTraceClose()) {
        std::remove(kTracePath);
        return 5;
    }

    std::remove(kTracePath);
    return 0;
}
