#pragma once
#include <cstdint>

namespace vk {

// Open the Engine sidecar sink using a caller-selected UTF-16 basename.
void logInit(const uint16_t* basename);
void logPrint(const char* fmt, ...);
void logFlush();
void logShutdown();

} // namespace vk
