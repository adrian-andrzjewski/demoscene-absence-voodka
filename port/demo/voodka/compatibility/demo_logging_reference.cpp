// demo_logging_reference.cpp - reference Demo filename and session policy.

#include "demo_logging_reference.h"

#include "log.h"

namespace vk::demo {

void logInit(const uint16_t* basename) {
    vk::logInit(basename);
    vk::logPrint("---- VOODKA x64 port session ----\n");
}

} // namespace vk::demo
