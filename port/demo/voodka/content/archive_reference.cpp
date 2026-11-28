// archive_reference.cpp - Demo-owned reference archive/content services.
// Engine.Memory owns only the backing arena and bounded offset allocation.

#include "platform_abi.h"
#include "engine_memory_abi.h"
#include "vodka_archive_view.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace vk {

using voodka::demo::content::VodkaArchiveStatus;
using voodka::demo::content::VodkaArchiveView;

namespace {

uint32_t g_reservedPrefix = 0;
uint32_t g_archiveOffset = 0;
size_t g_archiveSize = 0;
bool g_contentInitialized = false;
bool g_archiveLoaded = false;
bool g_archiveAvailable = false;
std::vector<uint8_t> g_archive;

bool isValidReservedPrefix(uint32_t bytes) {
    return (bytes & 15u) == 0 &&
           static_cast<uint64_t>(bytes) < ENGINE_MEMORY_ARENA_SIZE_BYTES;
}

// Archive format and positional file table are Demo policy. This reference
// provider keeps the existing executable-relative search order; the Toolset
// VIRTUAL viewer loads its WORLD archive independently.
bool loadArchive() {
    wchar_t exePath[MAX_PATH] = {};
    const DWORD pathLength = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (pathLength == 0 || pathLength >= MAX_PATH) return false;

    std::wstring directory(exePath);
    const auto slash = directory.find_last_of(L"\\/");
    if (slash != std::wstring::npos) directory.resize(slash + 1);

    const std::wstring candidates[] = {
        directory + L"data\\vodka.dat",
        directory + L"vodka.dat",
    };

    for (const std::wstring& candidate : candidates) {
        HANDLE file = CreateFileW(candidate.c_str(), GENERIC_READ,
                                  FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0,
                                  nullptr);
        if (file == INVALID_HANDLE_VALUE) continue;

        LARGE_INTEGER fileSize{};
        const bool sizeValid =
            GetFileSizeEx(file, &fileSize) && fileSize.QuadPart >= 0 &&
            static_cast<uint64_t>(fileSize.QuadPart) <= UINT32_MAX;
        std::vector<uint8_t> bytes;
        bool readComplete = sizeValid;
        if (readComplete) {
            bytes.resize(static_cast<size_t>(fileSize.QuadPart));
            DWORD bytesRead = 0;
            if (bytes.size() != 0) {
                readComplete =
                    ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()),
                             &bytesRead, nullptr) != FALSE &&
                    static_cast<size_t>(bytesRead) == bytes.size();
            }
        }
        CloseHandle(file);
        if (!readComplete) continue;

        VodkaArchiveView archiveView;
        const VodkaArchiveStatus archiveStatus = VodkaArchiveView::open(
            {bytes.data(), bytes.size()}, archiveView);
        if (archiveStatus != VodkaArchiveStatus::ok) {
            logPrint("[arena] ignoring invalid archive %S (table status=%u)\n",
                     candidate.c_str(),
                     static_cast<unsigned>(archiveStatus));
            continue;
        }

        g_archive.swap(bytes);
        g_archiveSize = g_archive.size();
        logPrint("[arena] loaded archive %S (%zu bytes)\n", candidate.c_str(),
                 g_archive.size());
        return true;
    }
    return false;
}

[[noreturn]] void failLegacyAllocation() {
    logFlush();
    MessageBoxA(nullptr, "VOODKA arena exhausted; refusing to grow.", "arena",
                MB_ICONERROR);
    ExitProcess(1);
}

}  // namespace

uint8_t* arena() {
    return reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(vk_arena_get()));
}

uint64_t arenaSize() { return vk_arena_size(); }

bool platformInit(uint32_t reservedPrefixBytes) {
    if (!isValidReservedPrefix(reservedPrefixBytes)) {
        logPrint("[arena] invalid reserved prefix: 0x%08x\n",
                 reservedPrefixBytes);
        return false;
    }
    if (g_contentInitialized && vk_arena_size() != 0) {
        if (g_reservedPrefix == reservedPrefixBytes) return true;
        logPrint("[arena] active reserved prefix differs: active=0x%08x requested=0x%08x\n",
                 g_reservedPrefix, reservedPrefixBytes);
        return false;
    }

    const uint32_t status =
        vk_engine_memory_initialize_v1(reservedPrefixBytes);
    if (status != ENGINE_MEMORY_STATUS_SUCCESS_V1) {
        if (status == ENGINE_MEMORY_STATUS_ALREADY_INITIALIZED_V1) {
            logPrint("[arena] active reserved prefix differs; requested=0x%08x\n",
                     reservedPrefixBytes);
        }
        return false;
    }

    g_reservedPrefix = reservedPrefixBytes;
    g_contentInitialized = true;
    if (loadArchive()) {
        logPrint("[arena] arena ready, 64 MB, base=%p\n",
                 static_cast<void*>(arena()));
        g_archiveOffset = 0;
        g_archiveLoaded = false;
        g_archiveAvailable = true;
    } else {
        g_archiveAvailable = false;
        logPrint("[arena] warning: archive not found\n");
    }
    return true;
}

void platformShutdown() {
    g_reservedPrefix = 0;
    g_archiveOffset = 0;
    g_archiveSize = 0;
    g_contentInitialized = false;
    g_archiveLoaded = false;
    g_archiveAvailable = false;
    std::vector<uint8_t>().swap(g_archive);
    vk_engine_memory_shutdown_v1();
}

uint32_t arenaAlloc(uint32_t bytes) {
    uint32_t offset = 0;
    if (vk_engine_memory_allocate_v1(bytes, &offset) !=
        ENGINE_MEMORY_STATUS_SUCCESS_V1) {
        failLegacyAllocation();
    }
    return offset;
}

void arenaFree(uint32_t offset) { vk_engine_memory_release_v1(offset); }

uint32_t loadInternalFile(const char* name) {
    if (!name ||
        (_stricmp(name, "voodka.dat") != 0 &&
         _stricmp(name, "vodka.dat") != 0) ||
        !g_contentInitialized || !g_archiveAvailable) {
        logPrint("[arena] loadInternalFile: unknown internal file '%s'\n",
                 name ? name : "(null)");
        return 0;
    }
    if (g_archiveLoaded) return g_archiveOffset;

    const uint32_t offset =
        arenaAlloc(static_cast<uint32_t>(g_archive.size()));
    uint8_t* const base = arena();
    if (!base) return 0;
    if (!g_archive.empty())
        std::memcpy(base + offset, g_archive.data(), g_archive.size());
    g_archiveOffset = offset;
    g_archiveLoaded = true;
    // Legacy code uses the arena copy from this point onward. Keeping the
    // staging vector would retain a second full archive for the process life.
    const size_t stagingCapacity = g_archive.capacity();
    std::vector<uint8_t>().swap(g_archive);
    logPrint("[arena] released archive staging buffer (%zu bytes, %zu capacity)\n",
             g_archiveSize, stagingCapacity);
    return g_archiveOffset;
}

const void* archiveBytes() {
    if (!g_archiveAvailable) return nullptr;
    return g_archiveLoaded ? arena() + g_archiveOffset : g_archive.data();
}

size_t archiveSize() { return g_archiveAvailable ? g_archiveSize : 0; }

}  // namespace vk
