// win32_crash_probe.cpp - Engine filter and exact Demo callback witness.

#include "demo_crash_report.h"
#include "engine_diagnostics_win32.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <string>

extern "C" void vk_log_init(void);
extern "C" void vk_log_shutdown(void);

namespace {
constexpr uint16_t kLogName[] = {
    'e', 'n', 'g', 'i', 'n', 'e', '-', 'c', 'r', 'a', 's', 'h', '-',
    'p', 'r', 'o', 'b', 'e', '.', 'l', 'o', 'g', 0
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
                  "[CRASH] code=0x%08x at %llx\n"
                  "[CRASH] rax=%llx rbx=%llx rcx=%llx rdx=%llx\n"
                  "[CRASH] rsi=%llx rdi=%llx rbp=%llx rsp=%llx rip=%llx\n",
                  record.ExceptionCode,
                  static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(
                      record.ExceptionAddress)),
                  static_cast<unsigned long long>(context.Rax),
                  static_cast<unsigned long long>(context.Rbx),
                  static_cast<unsigned long long>(context.Rcx),
                  static_cast<unsigned long long>(context.Rdx),
                  static_cast<unsigned long long>(context.Rsi),
                  static_cast<unsigned long long>(context.Rdi),
                  static_cast<unsigned long long>(context.Rbp),
                  static_cast<unsigned long long>(context.Rsp),
                  static_cast<unsigned long long>(context.Rip));
    return expected;
}

bool fail(const char* message) {
    std::fprintf(stderr, "win32 crash probe: %s\n", message);
    return false;
}

LPTOP_LEVEL_EXCEPTION_FILTER capture_engine_filter() {
    const auto installed = SetUnhandledExceptionFilter(&placeholder_filter);
    SetUnhandledExceptionFilter(installed);
    return installed;
}

struct ForwardingState {
    void* exception_pointers = nullptr;
    void* context = nullptr;
    bool called = false;
};

int32_t capture_callback(void* exception_pointers, void* opaque_context) {
    auto* state = static_cast<ForwardingState*>(opaque_context);
    state->exception_pointers = exception_pointers;
    state->context = opaque_context;
    state->called = true;
    static constexpr char marker[] = "[crash-probe] callback completed\n";
    vk_engine_win32_log_write_v1(marker, sizeof(marker) - 1);
    return EXCEPTION_CONTINUE_EXECUTION;
}
} // namespace

int main() {
    FilterRestore restore_filter;
    if (!resolve_sidecar())
        return fail("could not resolve the executable sidecar") ? 0 : 1;
    DeleteFileW(g_log_path.c_str());
    if (!vk_engine_win32_log_open_executable_sidecar_v1(kLogName))
        return fail("Engine log sidecar did not open") ? 0 : 2;
    vk_log_init(); // Idempotent open; keeps the probe-selected sidecar name.
    constexpr char session[] = "---- VOODKA x64 port session ----\n";

    if (vk_engine_win32_crash_filter_install_v1(nullptr, nullptr))
        return fail("a null callback must be rejected") ? 0 : 3;
    ForwardingState forwarding{};
    if (!vk_engine_win32_crash_filter_install_v1(&capture_callback, &forwarding))
        return fail("Engine filter registration failed") ? 0 : 4;
    const auto engine_filter = capture_engine_filter();
    if (!engine_filter)
        return fail("Engine did not install its generic filter") ? 0 : 5;
    if (vk_engine_win32_crash_filter_install_v1(nullptr, nullptr) ||
        capture_engine_filter() != engine_filter)
        return fail("invalid callback replaced the active process filter") ? 0 : 6;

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

    const auto filter = reinterpret_cast<LONG(WINAPI*)(EXCEPTION_POINTERS*)>(
        engine_filter);
    static constexpr char callback_line[] =
        "[crash-probe] callback completed\n";
    if (filter(&pointers) != EXCEPTION_CONTINUE_EXECUTION ||
        !forwarding.called || forwarding.exception_pointers != &pointers ||
        forwarding.context != &forwarding)
        return fail("Engine did not forward opaque data and disposition") ? 0 : 7;

    std::string observed;
    const std::string forwarding_bytes = std::string(session) + callback_line;
    if (!read_log(observed) || observed != forwarding_bytes)
        return fail("generic callback writes were not visible after filter return") ? 0 : 8;

    if (!vk_demo_install_crash_filter_v1() ||
        capture_engine_filter() != engine_filter)
        return fail("exact Demo crash adapter did not install its callback") ? 0 : 9;
    const std::string expected = forwarding_bytes + crash_lines(record, context);
    if (filter(&pointers) != EXCEPTION_CONTINUE_SEARCH ||
        !read_log(observed) || observed != expected)
        return fail("exact crash report bytes or disposition changed") ? 0 : 10;

    vk_log_shutdown();
    if (!vk_engine_win32_log_close_v1())
        return fail("Demo shutdown must close the Engine sink idempotently") ? 0 : 11;
    if (!read_log(observed) || observed != expected)
        return fail("the on-disk crash log differs from the callback order") ? 0 : 12;
    DeleteFileW(g_log_path.c_str());
    return 0;
}
