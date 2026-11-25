// virtual_main.cpp - port of VIRTUAL/VIRTUAL.AS^, the standalone VR-engine
// test viewer (not part of the shipped demo link).
//
// Original flow: Allocate_System, Set13h, LoadVirtualObjects 'objects\world',
// wait for Escape, exit. The port loads the packed WORLD.PAS archive, validates
// its bounded object spans and V3D records, then idles in a small Win32 window
// until Escape or window close.
//
//   VIRTUAL.exe           load + report + idle until Escape
//   VIRTUAL.exe --check   load + report + exit (for CTest)

#include "log.h"
#include "v3d_view.h"
#include "world_archive_view.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>

namespace {
constexpr const wchar_t* kWinClass = L"VOODKA_VIRTUAL";
constexpr uint16_t kLogBasename[] = {
    'v', 'i', 'r', 't', 'u', 'a', 'l', '.', 'l', 'o', 'g', 0
};
constexpr std::uint64_t kMaxWorldArchiveBytes = 64ull * 1024ull * 1024ull;
volatile bool g_quit = false;
}

static LRESULT CALLBACK VWndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN) {
        UINT sc = (UINT)((l >> 16) & 0xFF);      // PC scancode
        if (sc == 0x01) g_quit = true;           // Escape
        return 0;
    }
    if (m == WM_DESTROY) { PostQuitMessage(0); g_quit = true; return 0; }
    return DefWindowProcW(h, m, w, l);
}

static std::wstring exeDir() {
    wchar_t p[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::wstring d(p);
    auto s = d.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"." : d.substr(0, s + 1);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    vk::logInit(kLogBasename);
    vk::logPrint("[virtual] VIRTUAL viewer port starting\n");

    // CTest and the Visual Studio launcher can pass an empty WinMain command
    // tail even when the process command line contains the switch. Read the
    // authoritative process command line so --check is deterministic.
    const char* commandLine = GetCommandLineA();
    bool checkOnly = commandLine && std::strstr(commandLine, "--check");

    std::vector<std::wstring> cands = { exeDir() + L"data\\world", exeDir() + L"world" };
    std::wstring dev;
    for (const char* p = VOODKA_REPO_ROOT; *p; ++p) {
        dev.push_back(static_cast<wchar_t>(static_cast<unsigned char>(*p)));
    }
    cands.push_back(dev + L"/demoscene-absence-voodka-master/VIRTUAL/OBJECTS/WORLD");

    std::vector<uint8_t> world;
    std::wstring used;
    for (auto& c : cands) {
        HANDLE h = CreateFileW(c.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        LARGE_INTEGER sz{};
        if (!GetFileSizeEx(h, &sz) ||
            sz.QuadPart < static_cast<LONGLONG>(sizeof(std::uint32_t)) ||
            static_cast<std::uint64_t>(sz.QuadPart) > kMaxWorldArchiveBytes) {
            CloseHandle(h);
            continue;
        }
        world.resize(static_cast<size_t>(sz.QuadPart));
        DWORD rd = 0;
        const DWORD requested = static_cast<DWORD>(world.size());
        const BOOL readOk = ReadFile(h, world.data(), requested, &rd, nullptr);
        CloseHandle(h);
        if (!readOk || rd != requested) {
            world.clear();
            continue;
        }
        used = c;
        break;
    }
    if (world.empty()) { vk::logPrint("[virtual] objects/world not found or unreadable\n"); return 1; }
    vk::logPrint("[virtual] loaded %S (%zu bytes)\n", used.c_str(), world.size());

    using voodka::engine::assets::ByteView;
    using voodka::engine::assets::V3dView;
    using voodka::engine::assets::ViewStatus;
    using voodka::engine::assets::open_v3d_view;
    using voodka::toolset::world_archive::ArchiveStatus;
    using voodka::toolset::world_archive::WorldArchiveView;

    WorldArchiveView archive;
    const ArchiveStatus archiveStatus = WorldArchiveView::open(
        {world.data(), world.size()}, archive);
    if (archiveStatus != ArchiveStatus::ok) {
        vk::logPrint("[virtual] invalid WORLD archive (status=%u)\n",
                     static_cast<unsigned>(archiveStatus));
        return 1;
    }

    for (std::uint32_t i = 0; i < archive.object_count(); ++i) {
        ByteView blob;
        if (archive.object(i, blob) != ArchiveStatus::ok) {
            vk::logPrint("[virtual] WORLD object %u failed bounds validation\n", i);
            return 1;
        }
        V3dView object;
        const ViewStatus objectStatus = open_v3d_view(
            blob.data, blob.size, object);
        if (objectStatus != ViewStatus::ok) {
            vk::logPrint("[virtual] WORLD object %u is not a valid V3D (status=%u)\n",
                         i, static_cast<unsigned>(objectStatus));
            return 1;
        }
        vk::logPrint("[virtual] object %u: type=%u nov=%u nof=%u\n",
                     i, object.type, object.vertex_count, object.face_count);
        std::printf("[virtual] object %u: type=%u nov=%u nof=%u\n",
                    i, object.type, object.vertex_count, object.face_count);
    }
    std::printf("[virtual] %u object(s) loaded\n", archive.object_count());

    if (checkOnly) { vk::logFlush(); return 0; }

    // minimal window (the original sat on a blank 13h screen until Escape)
    WNDCLASSW wc{};
    wc.lpfnWndProc = VWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = kWinClass;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, kWinClass, L"VIRTUAL viewer (Absence 1996) - Esc to quit",
                                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                                640, 400, nullptr, nullptr, hInst, nullptr);
    ShowWindow(hwnd, SW_SHOW);

    MSG msg;
    while (!g_quit && GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    vk::logFlush();
    return 0;
}
