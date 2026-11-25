// demo_crash_report_reference.cpp - reference product crash-report policy.

#include "demo_crash_report.h"

#include "engine_diagnostics_win32.h"
#include "log.h"

#include <windows.h>

namespace {

int32_t report_exception(void* opaque_exception_pointers, void*) {
    auto* ep = static_cast<EXCEPTION_POINTERS*>(opaque_exception_pointers);
    EXCEPTION_RECORD* er = ep->ExceptionRecord;
    CONTEXT* cx = ep->ContextRecord;
    vk::logPrint("[CRASH] code=0x%08x at %p\n",
                 er->ExceptionCode, er->ExceptionAddress);
    vk::logPrint("[CRASH] rax=%p rbx=%p rcx=%p rdx=%p\n",
                 reinterpret_cast<void*>(cx->Rax),
                 reinterpret_cast<void*>(cx->Rbx),
                 reinterpret_cast<void*>(cx->Rcx),
                 reinterpret_cast<void*>(cx->Rdx));
    vk::logPrint("[CRASH] rsi=%p rdi=%p rbp=%p rsp=%p rip=%p\n",
                 reinterpret_cast<void*>(cx->Rsi),
                 reinterpret_cast<void*>(cx->Rdi),
                 reinterpret_cast<void*>(cx->Rbp),
                 reinterpret_cast<void*>(cx->Rsp),
                 reinterpret_cast<void*>(cx->Rip));
    return EXCEPTION_CONTINUE_SEARCH;
}

} // namespace

extern "C" int32_t vk_demo_install_crash_filter_v1(void) {
    return vk_engine_win32_crash_filter_install_v1(&report_exception, nullptr);
}
