// win32_log_probe.cpp - Engine diagnostics sink integration witness.

#include "engine_diagnostics_win32.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

namespace {
constexpr uint32_t kThreads = 6;
constexpr uint32_t kMessagesPerThread = 160;
constexpr uint32_t kMessageCount = kThreads * kMessagesPerThread;

constexpr uint16_t kLogName[] = {
    'e', 'n', 'g', 'i', 'n', 'e', '-', 'l', 'o', 'g', '-', 'p', 'r', 'o',
    'b', 'e', '.', 'l', 'o', 'g', 0
};
constexpr uint16_t kIgnoredName[] = {
    'i', 'g', 'n', 'o', 'r', 'e', 'd', '-', 'l', 'o', 'g', '.', 'l', 'o', 'g', 0
};

int fail(const char* message, int code) {
    std::fprintf(stderr, "engine diagnostics log probe: %s\n", message);
    return code;
}

bool executable_sidecar_path(const uint16_t* basename, std::wstring& result) {
    wchar_t module[32768] = {};
    const DWORD capacity = static_cast<DWORD>(std::size(module));
    const DWORD length = GetModuleFileNameW(nullptr, module, capacity);
    if (!length || length >= capacity) return false;
    result.assign(module, module + length);
    const size_t slash = result.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return false;
    result.resize(slash + 1);
    result.append(reinterpret_cast<const wchar_t*>(basename));
    return true;
}

bool read_file(const std::wstring& path, std::string& contents) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 ||
        size.QuadPart > 16 * 1024 * 1024) {
        CloseHandle(file);
        return false;
    }
    contents.assign(static_cast<size_t>(size.QuadPart), '\0');
    DWORD read = 0;
    const BOOL ok = contents.empty() ||
                    ReadFile(file, contents.data(),
                             static_cast<DWORD>(contents.size()), &read,
                             nullptr);
    CloseHandle(file);
    return ok && read == contents.size();
}
} // namespace

int main() {
    static constexpr uint16_t emptyName[] = {0};
    static constexpr uint16_t dotName[] = {'.', 0};
    static constexpr uint16_t parentName[] = {'.', '.', 0};
    static constexpr uint16_t pathName[] = {'b', 'a', 'd', '/', 'n', 'a', 'm', 'e', 0};
    static constexpr uint16_t driveName[] = {'C', ':', 'x', 0};
    if (vk_engine_win32_log_open_executable_sidecar_v1(nullptr) ||
        vk_engine_win32_log_open_executable_sidecar_v1(emptyName) ||
        vk_engine_win32_log_open_executable_sidecar_v1(dotName) ||
        vk_engine_win32_log_open_executable_sidecar_v1(parentName) ||
        vk_engine_win32_log_open_executable_sidecar_v1(pathName) ||
        vk_engine_win32_log_open_executable_sidecar_v1(driveName))
        return fail("invalid sidecar basenames must be rejected", 1);

    std::wstring logPath;
    std::wstring ignoredPath;
    if (!executable_sidecar_path(kLogName, logPath) ||
        !executable_sidecar_path(kIgnoredName, ignoredPath))
        return fail("could not resolve executable sidecar paths", 2);
    DeleteFileW(logPath.c_str());
    DeleteFileW(ignoredPath.c_str());

    if (!vk_engine_win32_log_open_executable_sidecar_v1(kLogName) ||
        !vk_engine_win32_log_open_executable_sidecar_v1(kIgnoredName))
        return fail("first and repeated opens should succeed", 3);

    std::atomic<bool> writesOk{true};
    std::vector<std::string> expected;
    expected.reserve(kMessageCount);
    for (uint32_t thread = 0; thread < kThreads; ++thread) {
        for (uint32_t sequence = 0; sequence < kMessagesPerThread; ++sequence) {
            char line[64] = {};
            std::snprintf(line, sizeof(line), "writer=%02u seq=%04u token=%08x\n",
                          thread, sequence, thread * 65537u + sequence);
            expected.emplace_back(line);
        }
    }

    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (uint32_t thread = 0; thread < kThreads; ++thread) {
        workers.emplace_back([&, thread] {
            for (uint32_t sequence = 0; sequence < kMessagesPerThread; ++sequence) {
                const std::string& line =
                    expected[thread * kMessagesPerThread + sequence];
                if (!vk_engine_win32_log_write_v1(
                        line.data(), static_cast<uint32_t>(line.size()))) {
                    writesOk.store(false, std::memory_order_relaxed);
                    return;
                }
            }
        });
    }
    for (auto& worker : workers) worker.join();
    if (!writesOk.load(std::memory_order_relaxed))
        return fail("a concurrent complete-message write failed", 4);
    if (!vk_engine_win32_log_flush_v1() ||
        !vk_engine_win32_log_flush_v1() ||
        !vk_engine_win32_log_close_v1() ||
        !vk_engine_win32_log_close_v1())
        return fail("flush and close must be retry-safe and idempotent", 5);
    if (vk_engine_win32_log_write_v1("closed\n", 7))
        return fail("write after close must report a closed sink", 6);

    std::string contents;
    if (!read_file(logPath, contents))
        return fail("closed sidecar log could not be read", 7);
    std::vector<std::string> actual;
    size_t begin = 0;
    while (begin < contents.size()) {
        const size_t end = contents.find('\n', begin);
        if (end == std::string::npos)
            return fail("a serialized message ended without its newline", 8);
        actual.emplace_back(contents.substr(begin, end + 1 - begin));
        begin = end + 1;
    }
    std::sort(expected.begin(), expected.end());
    std::sort(actual.begin(), actual.end());
    if (actual != expected)
        return fail("concurrent writes were missing, duplicated, or interleaved", 9);
    if (GetFileAttributesW(ignoredPath.c_str()) != INVALID_FILE_ATTRIBUTES)
        return fail("repeated open replaced the first active sidecar", 10);

    DeleteFileW(logPath.c_str());
    return 0;
}
