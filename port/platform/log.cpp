// log.cpp - C++ formatting over the Engine Win32 log sink.

#include "log.h"
#include "engine_diagnostics_win32.h"

#include <cstdio>
#include <cstdarg>
#include <cstring>

#if defined(VOODKA_ASSEMBLY_PLATFORM)
extern "C" int asm_log_format_supported(const char*);
extern "C" int asm_log_vformat(char*, unsigned, const char*, const char*);
#endif

namespace vk {

void logInit(const uint16_t* basename) {
    vk_engine_win32_log_open_executable_sidecar_v1(basename);
}

void logPrint(const char* fmt, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
#if defined(VOODKA_ASSEMBLY_PLATFORM)
    const int length = asm_log_vformat(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (length >= 0)
        vk_engine_win32_log_write_v1(buf, static_cast<uint32_t>(length));
#else
    const int length = std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (length > 0)
        vk_engine_win32_log_write_v1(
            buf, static_cast<uint32_t>(std::strlen(buf)));
#endif
}

void logFlush() {
    vk_engine_win32_log_flush_v1();
}

void logShutdown() {
    logFlush();
    vk_engine_win32_log_close_v1();
}

}  // namespace vk
