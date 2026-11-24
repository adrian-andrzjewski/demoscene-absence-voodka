#pragma once

namespace vk {

void logInit();
void logPrint(const char* fmt, ...);
void logFlush();
void logShutdown();

} // namespace vk
