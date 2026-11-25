// demo_reference_crash_probe.cpp - C++ Demo callback over Engine filter/sink.

#include "demo_crash_report.h"
#include "engine_diagnostics_win32.h"
#include "log.h"
#include "demo_logging_reference.h"

#include <windows.h>

#include <cstdio>
#include <string>

namespace {
constexpr uint16_t kLogName[] = {
    'r', 'e', 'f', 'e', 'r', 'e', 'n', 'c', 'e', '-', 'c', 'r', 'a', 's',
    'h', '-', 'p', 'r', 'o', 'b', 'e', '.', 'l', 'o', 'g', 0
};

std::wstring g_log_path;

LONG WINAPI placeholder_filter(EXCEPTION_POINTERS*) {
    return EXCEPTION_CONTINUE_SEARCH;
}

struct FilterRestore {
    LPTOP_LEVEL_EXCEPTION_FILTER previous = nullptr;

    FilterRestore() {
        previous = SetUnhandledExceptionFilter(nullptr);
        SetUnhandledExceptionFilter(previous);
    }

    ~FilterRestore() { SetUnhandledExceptionFilter(previous); }
};

bool resolve_sidecar() {
    wchar_t module[32768] = {};
    const DWORD capacity = static_cast<DWORD>(sizeof(module) / sizeof(module[0]));
    const DWORD length = GetModuleFileNameW(nullptr, module, capacity);
    if (!length || length >= capacity) return false;
    g_log_path.assign(module, module + length);
    const size_t slash = g_log_path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return false;
    g_log_path.resize(slash + 1);
    g_log_path.append(reinterpret_cast<const wchar_t*>(kLogName));
    return true;
}

bool read_log(std::string& bytes) {
    HANDLE file = CreateFileW(g_log_path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 ||
        size.QuadPart > 1024 * 1024) {
        CloseHandle(file);
        return false;
    }
    bytes.assign(static_cast<size_t>(size.QuadPart), '\0');
    DWORD read = 0;
    const BOOL ok = bytes.empty() ||
                    ReadFile(file, bytes.data(),
                             static_cast<DWORD>(bytes.size()), &read, nullptr);
    CloseHandle(file);
    return ok && read == bytes.size();
}

std::string crash_lines(const EXCEPTION_RECORD& record, const CONTEXT& context) {
    char expected[1024] = {};
    std::snprintf(expected, sizeof(expected),
                  "[CRASH] code=0x%08x at %p\n"
                  "[CRASH] rax=%p rbx=%p rcx=%p rdx=%p\n"
                  "[CRASH] rsi=%p rdi=%p rbp=%p rsp=%p rip=%p\n",
                  record.ExceptionCode, record.ExceptionAddress,
                  reinterpret_cast<void*>(context.Rax),
                  reinterpret_cast<void*>(context.Rbx),
                  reinterpret_cast<void*>(context.Rcx),
                  reinterpret_cast<void*>(context.Rdx),
                  reinterpret_cast<void*>(context.Rsi),
                  reinterpret_cast<void*>(context.Rdi),
                  reinterpret_cast<void*>(context.Rbp),
                  reinterpret_cast<void*>(context.Rsp),
                  reinterpret_cast<void*>(context.Rip));
    return expected;
}

LPTOP_LEVEL_EXCEPTION_FILTER capture_engine_filter() {
    const auto installed = SetUnhandledExceptionFilter(&placeholder_filter);
    SetUnhandledExceptionFilter(installed);
    return installed;
}

bool fail(const char* message) {
    std::fprintf(stderr, "reference crash probe: %s\n", message);
    return false;
}
} // namespace

int main() {
    FilterRestore restore_filter;
    if (!resolve_sidecar())
        return fail("could not resolve the executable sidecar") ? 0 : 1;
    DeleteFileW(g_log_path.c_str());
    vk::demo::logInit(kLogName);
    constexpr char session[] = "---- VOODKA x64 port session ----\n";

    EXCEPTION_RECORD record{};
    CONTEXT context{};
    EXCEPTION_POINTERS pointers{&record, &context};
    record.ExceptionCode = EXCEPTION_ACCESS_VIOLATION;
    record.ExceptionAddress = reinterpret_cast<void*>(0x123456789ABCDEF0ull);
    context.Rax = 0x1111111111111111ull;
    context.Rbx = 0x2222222222222222ull;
    context.Rcx = 0x3333333333333333ull;
    context.Rdx = 0x4444444444444444ull;
    context.Rsi = 0x5555555555555555ull;
    context.Rdi = 0x6666666666666666ull;
    context.Rbp = 0x7777777777777777ull;
    context.Rsp = 0x8888888888888888ull;
    context.Rip = 0x9999999999999999ull;

    if (!vk_demo_install_crash_filter_v1())
        return fail("reference Demo callback did not install") ? 0 : 3;
    const auto engine_filter = capture_engine_filter();
    if (!engine_filter)
        return fail("Engine did not register the generic filter") ? 0 : 4;

    const std::string expected = std::string(session) + crash_lines(record, context);
    const auto filter = reinterpret_cast<LONG(WINAPI*)(EXCEPTION_POINTERS*)>(
        engine_filter);
    std::string observed;
    if (filter(&pointers) != EXCEPTION_CONTINUE_SEARCH ||
        !read_log(observed) || observed != expected)
        return fail("reference crash bytes or disposition changed") ? 0 : 5;

    vk::logShutdown();
    if (!vk_engine_win32_log_close_v1())
        return fail("reference shutdown must close the Engine sink idempotently") ? 0 : 6;
    if (!read_log(observed) || observed != expected)
        return fail("reference on-disk crash output changed") ? 0 : 7;
    DeleteFileW(g_log_path.c_str());
    return 0;
}
