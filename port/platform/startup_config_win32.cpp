#include "startup_config_win32.h"
#include "startup_config_resource.h"
#include "startup_config_command_line.h"
#include "../engine/platform/win32/engine_window_resource.h"

#include <windows.h>
#include <shellapi.h>
#include <dxgi1_2.h>
#include <mmdeviceapi.h>
#include <propsys.h>
#include <propvarutil.h>

namespace {

constexpr uint32_t kMaximumMonitors = 16;
constexpr uint32_t kMaximumAdapters = 32;
constexpr uint32_t kMaximumAudioDevices = 32;
constexpr uint32_t kMaximumModes = 96;
constexpr uint32_t kDefaultWindowWidth = 1280;
constexpr uint32_t kDefaultWindowHeight = 800;
constexpr wchar_t kSettingsSection[] = L"Startup";
constexpr wchar_t kConfiguredLaunchToken[] = L"--startup-configured";
constexpr wchar_t kConfigureToken[] = L"--configure";
constexpr wchar_t kNoDialogToken[] = L"--no-startup-dialog";

struct MonitorItem {
    WCHAR device[CCHDEVICENAME];
    WCHAR label[160];
    RECT monitor_rect;
    RECT work_rect;
    BOOL primary;
};

struct AdapterItem {
    WCHAR label[128];
    uint32_t luid_low;
    int32_t luid_high;
};

struct AudioItem {
    WCHAR label[160];
    WCHAR endpoint_id[512];
};

struct ResolutionItem {
    uint32_t width;
    uint32_t height;
    BOOL current_display_mode;
};

struct DialogState {
    HINSTANCE instance;
    uint32_t target_kind;
    BOOL enhanced_available;
    BOOL show_status;
    WCHAR status[320];
    VoodkaStartupConfigV1 config;
    MonitorItem monitors[kMaximumMonitors];
    uint32_t monitor_count;
    AdapterItem adapters[kMaximumAdapters];
    uint32_t adapter_count;
    AudioItem audio_devices[kMaximumAudioDevices];
    uint32_t audio_device_count;
    ResolutionItem resolutions[kMaximumModes];
    uint32_t resolution_count;
};

VoodkaStartupConfigV1 g_config = {
    sizeof(VoodkaStartupConfigV1), VOODKA_STARTUP_CONFIG_ABI_VERSION_1,
    VOODKA_STARTUP_RENDERER_CLASSIC_V1, 0,
    {sizeof(EngineWin32PlatformSettingsV1),
     ENGINE_WIN32_PLATFORM_SETTINGS_ABI_VERSION_1, 0,
     ENGINE_WIN32_SCALE_INTEGER_V1, ENGINE_WIN32_FILTER_NEAREST_V1,
     ENGINE_WIN32_PIXEL_ASPECT_SQUARE_V1, ENGINE_WIN32_DISPLAY_WINDOWED_V1,
     kDefaultWindowWidth, kDefaultWindowHeight, 0, 0, {}, {}}
};

DialogState g_dialog_state{};
WCHAR g_settings_path[1200];

void zero_bytes(void* destination, size_t count) {
    volatile unsigned char* out =
        static_cast<volatile unsigned char*>(destination);
    for (size_t i = 0; i < count; ++i) out[i] = 0;
}

void copy_wide(WCHAR* destination, size_t capacity, const WCHAR* source) {
    if (!destination || capacity == 0) return;
    size_t i = 0;
    if (source) {
        while (i + 1 < capacity && source[i]) {
            destination[i] = source[i];
            ++i;
        }
    }
    destination[i] = L'\0';
}

void copy_bytes(void* destination, const void* source, size_t count) {
    volatile unsigned char* out =
        static_cast<volatile unsigned char*>(destination);
    const volatile unsigned char* in =
        static_cast<const volatile unsigned char*>(source);
    for (size_t i = 0; i < count; ++i) out[i] = in[i];
}

bool append_wide(WCHAR* destination, size_t capacity, const WCHAR* suffix) {
    if (!destination || !suffix || capacity == 0) return false;
    const size_t used = lstrlenW(destination);
    const size_t add = lstrlenW(suffix);
    if (used + add + 1 > capacity) return false;
    for (size_t i = 0; i <= add; ++i) destination[used + i] = suffix[i];
    return true;
}

bool contains_token(const WCHAR* text, const WCHAR* token) {
    if (!text || !token || !token[0]) return false;
    const size_t token_length = lstrlenW(token);
    for (const WCHAR* p = text; *p; ++p) {
        if ((p == text || p[-1] == L' ' || p[-1] == L'\t' ||
             p[-1] == L'\"') &&
            CompareStringOrdinal(p, static_cast<int>(token_length), token,
                                 static_cast<int>(token_length), TRUE) == CSTR_EQUAL &&
            (p[token_length] == L'\0' || p[token_length] == L' ' ||
             p[token_length] == L'\t' || p[token_length] == L'='))
            return true;
    }
    return false;
}

bool command_has_arguments(const WCHAR* command_line) {
    if (!command_line) return false;
    const WCHAR* p = command_line;
    while (*p == L' ' || *p == L'\t') ++p;
    if (*p == L'\"') {
        ++p;
        while (*p && *p != L'\"') ++p;
        if (*p == L'\"') ++p;
    } else {
        while (*p && *p != L' ' && *p != L'\t') ++p;
    }
    while (*p == L' ' || *p == L'\t') ++p;
    return *p != L'\0';
}

void append_status(DialogState* state, const WCHAR* message) {
    if (!state || !message || !message[0]) return;
    const size_t used = lstrlenW(state->status);
    if (used && used + 2 < sizeof(state->status) / sizeof(state->status[0])) {
        state->status[used] = L' ';
        state->status[used + 1] = L'\0';
    }
    const size_t offset = lstrlenW(state->status);
    if (offset < sizeof(state->status) / sizeof(state->status[0]))
        copy_wide(state->status + offset,
                  sizeof(state->status) / sizeof(state->status[0]) - offset,
                  message);
    state->show_status = TRUE;
}

void default_config(DialogState* state) {
    if (!state) return;
    zero_bytes(&state->config, sizeof(state->config));
    state->config.struct_size = sizeof(state->config);
    state->config.abi_version = VOODKA_STARTUP_CONFIG_ABI_VERSION_1;
    state->config.renderer = state->target_kind ==
                                     VOODKA_STARTUP_TARGET_REFERENCE_EXE_V1
                                 ? VOODKA_STARTUP_RENDERER_ENHANCED_V1
                                 : VOODKA_STARTUP_RENDERER_CLASSIC_V1;
    EngineWin32PlatformSettingsV1& platform = state->config.platform;
    platform.struct_size = sizeof(platform);
    platform.abi_version = ENGINE_WIN32_PLATFORM_SETTINGS_ABI_VERSION_1;
    platform.flags = ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1;
    platform.scale_mode = ENGINE_WIN32_SCALE_INTEGER_V1;
    platform.filter = ENGINE_WIN32_FILTER_NEAREST_V1;
    platform.pixel_aspect = ENGINE_WIN32_PIXEL_ASPECT_SQUARE_V1;
    platform.display_mode = ENGINE_WIN32_DISPLAY_WINDOWED_V1;
    platform.display_width = kDefaultWindowWidth;
    platform.display_height = kDefaultWindowHeight;
}

bool settings_path() {
    const size_t capacity = sizeof(g_settings_path) / sizeof(g_settings_path[0]);
    g_settings_path[0] = L'\0';
    const DWORD length = GetEnvironmentVariableW(
        L"LOCALAPPDATA", g_settings_path, static_cast<DWORD>(capacity));
    if (length == 0 || length >= capacity) return false;
    if (!append_wide(g_settings_path, capacity, L"\\Absence")) return false;
    CreateDirectoryW(g_settings_path, nullptr);
    if (!append_wide(g_settings_path, capacity, L"\\VOODKA")) return false;
    CreateDirectoryW(g_settings_path, nullptr);
    return append_wide(g_settings_path, capacity, L"\\settings.ini");
}

void load_settings(DialogState* state) {
    if (!settings_path()) return;
    const WCHAR* path = g_settings_path;
    EngineWin32PlatformSettingsV1& p = state->config.platform;
    state->config.renderer = GetPrivateProfileIntW(
        kSettingsSection, L"Renderer", state->config.renderer, path);
    p.display_mode = GetPrivateProfileIntW(
        kSettingsSection, L"DisplayMode", p.display_mode, path);
    p.scale_mode = GetPrivateProfileIntW(
        kSettingsSection, L"ScaleMode", p.scale_mode, path);
    p.filter = GetPrivateProfileIntW(
        kSettingsSection, L"Filter", p.filter, path);
    p.pixel_aspect = GetPrivateProfileIntW(
        kSettingsSection, L"PixelAspect", p.pixel_aspect, path);
    p.display_width = GetPrivateProfileIntW(
        kSettingsSection, L"Width", p.display_width, path);
    p.display_height = GetPrivateProfileIntW(
        kSettingsSection, L"Height", p.display_height, path);
    p.adapter_luid_low = GetPrivateProfileIntW(
        kSettingsSection, L"AdapterLuidLow", p.adapter_luid_low, path);
    p.adapter_luid_high = static_cast<int32_t>(GetPrivateProfileIntW(
        kSettingsSection, L"AdapterLuidHigh",
        static_cast<uint32_t>(p.adapter_luid_high), path));
    GetPrivateProfileStringW(kSettingsSection, L"Monitor", L"",
                             p.monitor_device_name, 32, path);
    GetPrivateProfileStringW(kSettingsSection, L"AudioEndpoint", L"",
                             p.audio_endpoint_id, 512, path);
    p.flags = ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1;
    if (state->config.renderer > VOODKA_STARTUP_RENDERER_ENHANCED_V1)
        state->config.renderer = state->target_kind ==
                                         VOODKA_STARTUP_TARGET_REFERENCE_EXE_V1
                                     ? VOODKA_STARTUP_RENDERER_ENHANCED_V1
                                     : VOODKA_STARTUP_RENDERER_CLASSIC_V1;
    if (p.display_mode > ENGINE_WIN32_DISPLAY_FULLSCREEN_V1)
        p.display_mode = ENGINE_WIN32_DISPLAY_WINDOWED_V1;
    if (p.scale_mode > ENGINE_WIN32_SCALE_STRETCH_V1)
        p.scale_mode = ENGINE_WIN32_SCALE_INTEGER_V1;
    if (p.filter > ENGINE_WIN32_FILTER_BILINEAR_V1)
        p.filter = ENGINE_WIN32_FILTER_NEAREST_V1;
    if (p.pixel_aspect > ENGINE_WIN32_PIXEL_ASPECT_DOS_VGA_V1)
        p.pixel_aspect = ENGINE_WIN32_PIXEL_ASPECT_SQUARE_V1;
    if (p.display_width < 320 || p.display_width > 16384)
        p.display_width = kDefaultWindowWidth;
    if (p.display_height < 200 || p.display_height > 16384)
        p.display_height = kDefaultWindowHeight;
}

void save_settings(const VoodkaStartupConfigV1* config) {
    if (!config || !settings_path()) return;
    const WCHAR* path = g_settings_path;
    WCHAR number[32];
    const EngineWin32PlatformSettingsV1& p = config->platform;
#define WRITE_NUMBER(key, value) \
    wsprintfW(number, L"%u", static_cast<unsigned>(value)); \
    WritePrivateProfileStringW(kSettingsSection, key, number, path)
    WRITE_NUMBER(L"Renderer", config->renderer);
    WRITE_NUMBER(L"DisplayMode", p.display_mode);
    WRITE_NUMBER(L"ScaleMode", p.scale_mode);
    WRITE_NUMBER(L"Filter", p.filter);
    WRITE_NUMBER(L"PixelAspect", p.pixel_aspect);
    WRITE_NUMBER(L"Width", p.display_width);
    WRITE_NUMBER(L"Height", p.display_height);
    WRITE_NUMBER(L"AdapterLuidLow", p.adapter_luid_low);
    WRITE_NUMBER(L"AdapterLuidHigh", static_cast<uint32_t>(p.adapter_luid_high));
#undef WRITE_NUMBER
    WritePrivateProfileStringW(kSettingsSection, L"Monitor",
                               p.monitor_device_name, path);
    WritePrivateProfileStringW(kSettingsSection, L"AudioEndpoint",
                               p.audio_endpoint_id, path);
}

BOOL CALLBACK collect_monitor(HMONITOR monitor, HDC, LPRECT, LPARAM context) {
    auto* state = reinterpret_cast<DialogState*>(context);
    if (!state || state->monitor_count >= kMaximumMonitors) return TRUE;
    MONITORINFOEXW info;
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info)) return TRUE;
    MonitorItem& item = state->monitors[state->monitor_count++];
    copy_wide(item.device, CCHDEVICENAME, info.szDevice);
    item.monitor_rect = info.rcMonitor;
    item.work_rect = info.rcWork;
    item.primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
    wsprintfW(item.label, L"%s  (%ld x %ld)%s",
              item.primary ? L"Primary display" : L"Display",
              info.rcMonitor.right - info.rcMonitor.left,
              info.rcMonitor.bottom - info.rcMonitor.top,
              item.primary ? L" - primary" : L"");
    const size_t used = lstrlenW(item.label);
    if (used + 3 < sizeof(item.label) / sizeof(item.label[0])) {
        item.label[used] = L' ';
        item.label[used + 1] = L' ';
        item.label[used + 2] = L'\0';
        lstrcatW(item.label, item.device);
    }
    if (item.primary && state->monitor_count > 1) {
        MonitorItem primary;
        copy_bytes(&primary, &item, sizeof(primary));
        for (uint32_t i = state->monitor_count - 1; i > 0; --i)
            copy_bytes(&state->monitors[i], &state->monitors[i - 1],
                       sizeof(MonitorItem));
        copy_bytes(&state->monitors[0], &primary, sizeof(primary));
    }
    return TRUE;
}

void enumerate_monitors(DialogState* state) {
    EnumDisplayMonitors(nullptr, nullptr, collect_monitor,
                        reinterpret_cast<LPARAM>(state));
    if (state->monitor_count != 0) return;
    MonitorItem& fallback = state->monitors[state->monitor_count++];
    copy_wide(fallback.device, CCHDEVICENAME, L"\\.\\DISPLAY1");
    fallback.primary = TRUE;
    fallback.monitor_rect = {0, 0, GetSystemMetrics(SM_CXSCREEN),
                             GetSystemMetrics(SM_CYSCREEN)};
    fallback.work_rect = fallback.monitor_rect;
    wsprintfW(fallback.label, L"Primary display (%ld x %ld)",
              fallback.monitor_rect.right, fallback.monitor_rect.bottom);
    append_status(state, L"Monitor enumeration failed; using the primary display.");
}

void enumerate_adapters(DialogState* state) {
    IDXGIFactory1* factory = nullptr;
    HRESULT result = CreateDXGIFactory1(
        __uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory));
    if (FAILED(result) || !factory) {
        append_status(state, L"GPU enumeration unavailable; using Windows default.");
        return;
    }
    for (UINT index = 0; index < 128 &&
                         state->adapter_count < kMaximumAdapters; ++index) {
        IDXGIAdapter1* adapter = nullptr;
        result = factory->EnumAdapters1(index, &adapter);
        if (result == DXGI_ERROR_NOT_FOUND) break;
        if (FAILED(result) || !adapter) break;
        DXGI_ADAPTER_DESC1 description;
        result = adapter->GetDesc1(&description);
        if (SUCCEEDED(result) &&
            (description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
            AdapterItem& item = state->adapters[state->adapter_count++];
            copy_wide(item.label, sizeof(item.label) / sizeof(item.label[0]),
                      description.Description);
            item.luid_low = description.AdapterLuid.LowPart;
            item.luid_high = description.AdapterLuid.HighPart;
        }
        adapter->Release();
    }
    factory->Release();
    if (!state->adapter_count)
        append_status(state, L"No hardware GPU listed; using Windows default.");
}

void append_audio_device(DialogState* state, IMMDevice* device) {
    if (!state || !device ||
        state->audio_device_count >= kMaximumAudioDevices) return;
    WCHAR* endpoint_id = nullptr;
    if (FAILED(device->GetId(&endpoint_id)) || !endpoint_id) return;
    AudioItem& item = state->audio_devices[state->audio_device_count];
    copy_wide(item.endpoint_id,
              sizeof(item.endpoint_id) / sizeof(item.endpoint_id[0]), endpoint_id);
    CoTaskMemFree(endpoint_id);

    IPropertyStore* properties = nullptr;
    if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &properties)) && properties) {
        const PROPERTYKEY friendly_name_key = {
            {0xa45c254e, 0xdf1c, 0x4efd,
             {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};
        PROPVARIANT value;
        zero_bytes(&value, sizeof(value));
        if (SUCCEEDED(properties->GetValue(friendly_name_key, &value)) &&
            value.vt == VT_LPWSTR && value.pwszVal) {
            copy_wide(item.label,
                      sizeof(item.label) / sizeof(item.label[0]), value.pwszVal);
        }
        PropVariantClear(&value);
        properties->Release();
    }
    if (!item.label[0])
        copy_wide(item.label, sizeof(item.label) / sizeof(item.label[0]),
                  item.endpoint_id);
    ++state->audio_device_count;
}

void enumerate_audio(DialogState* state) {
    const HRESULT init_result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool uninitialize = SUCCEEDED(init_result);
    if (FAILED(init_result) && init_result != RPC_E_CHANGED_MODE) {
        append_status(state, L"Audio enumeration unavailable; using system default.");
        return;
    }
    IMMDeviceEnumerator* enumerator = nullptr;
    HRESULT result = CoCreateInstance(
        __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator));
    IMMDeviceCollection* collection = nullptr;
    if (SUCCEEDED(result) && enumerator)
        result = enumerator->EnumAudioEndpoints(
            eRender, DEVICE_STATE_ACTIVE, &collection);
    if (SUCCEEDED(result) && collection) {
        UINT count = 0;
        if (SUCCEEDED(collection->GetCount(&count))) {
            for (UINT i = 0; i < count; ++i) {
                IMMDevice* device = nullptr;
                if (SUCCEEDED(collection->Item(i, &device)) && device) {
                    append_audio_device(state, device);
                    device->Release();
                }
            }
        }
    }
    if (collection) collection->Release();
    if (enumerator) enumerator->Release();
    if (uninitialize) CoUninitialize();
    if (!state->audio_device_count)
        append_status(state, L"No active audio outputs found; Windows default will be tried.");
}

bool equal_id(const WCHAR* left, const WCHAR* right) {
    if (!left || !right) return false;
    return lstrcmpiW(left, right) == 0;
}

int find_monitor(const DialogState* state, const WCHAR* device) {
    for (uint32_t i = 0; i < state->monitor_count; ++i)
        if (equal_id(state->monitors[i].device, device)) return static_cast<int>(i);
    return -1;
}

bool windowed_size_fits(const MonitorItem& monitor, uint32_t width,
                        uint32_t height) {
    RECT window_rect;
    window_rect.left = 0;
    window_rect.top = 0;
    window_rect.right = static_cast<LONG>(width);
    window_rect.bottom = static_cast<LONG>(height);
    if (!AdjustWindowRectEx(&window_rect, WS_OVERLAPPEDWINDOW, FALSE,
                            WS_EX_TOPMOST))
        return false;
    const LONG outer_width = window_rect.right - window_rect.left;
    const LONG outer_height = window_rect.bottom - window_rect.top;
    return outer_width <= monitor.work_rect.right - monitor.work_rect.left &&
           outer_height <= monitor.work_rect.bottom - monitor.work_rect.top;
}

void add_resolution(DialogState* state, const MonitorItem& monitor,
                    uint32_t width, uint32_t height, bool fullscreen,
                    bool current_display_mode = false) {
    if (width < 320 || height < 200 || width > 16384 || height > 16384 ||
        state->resolution_count >= kMaximumModes) return;
    if (!fullscreen && !windowed_size_fits(monitor, width, height)) return;
    for (uint32_t i = 0; i < state->resolution_count; ++i)
        if (state->resolutions[i].width == width &&
            state->resolutions[i].height == height) {
            if (current_display_mode)
                state->resolutions[i].current_display_mode = TRUE;
            return;
        }
    ResolutionItem& item = state->resolutions[state->resolution_count++];
    item.width = width;
    item.height = height;
    item.current_display_mode = current_display_mode ? TRUE : FALSE;
}

void enumerate_resolutions(DialogState* state, uint32_t monitor_index,
                           bool fullscreen) {
    state->resolution_count = 0;
    if (monitor_index >= state->monitor_count) return;
    const MonitorItem& monitor = state->monitors[monitor_index];
    DEVMODEW current;
    current.dmSize = sizeof(current);
    const bool has_current = EnumDisplaySettingsW(
        monitor.device, ENUM_CURRENT_SETTINGS, &current) != FALSE;
    if (has_current)
        add_resolution(state, monitor, current.dmPelsWidth,
                       current.dmPelsHeight, fullscreen, true);
    if (!fullscreen) {
        add_resolution(state, monitor, 320, 200, false);
        add_resolution(state, monitor, 480, 300, false);
        add_resolution(state, monitor, 640, 400, false);
        add_resolution(state, monitor, 800, 500, false);
        add_resolution(state, monitor, 960, 600, false);
        add_resolution(state, monitor, 1280, 800, false);
        add_resolution(state, monitor, 1600, 1000, false);
    }
    for (DWORD index = 0; index < 4096 &&
                            state->resolution_count < kMaximumModes; ++index) {
        DEVMODEW mode;
        mode.dmSize = sizeof(mode);
        if (!EnumDisplaySettingsW(monitor.device, index, &mode)) break;
        add_resolution(state, monitor, mode.dmPelsWidth, mode.dmPelsHeight,
                       fullscreen);
    }
}

void fill_resolutions(HWND dialog, DialogState* state, uint32_t monitor_index,
                      bool fullscreen, uint32_t selected_width,
                      uint32_t selected_height) {
    enumerate_resolutions(state, monitor_index, fullscreen);
    const HWND combo = GetDlgItem(dialog, IDC_RESOLUTION);
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    int selected = -1;
    for (uint32_t i = 0; i < state->resolution_count; ++i) {
        const ResolutionItem& resolution = state->resolutions[i];
        WCHAR label[48];
        const WCHAR* qualifier = resolution.current_display_mode
            ? (fullscreen ? L" (desktop)" : L" (display size)") : L"";
        wsprintfW(label, L"%u x %u%s", resolution.width, resolution.height,
                  qualifier);
        const LRESULT row = SendMessageW(combo, CB_ADDSTRING, 0,
                                          reinterpret_cast<LPARAM>(label));
        SendMessageW(combo, CB_SETITEMDATA, row, i);
        if (resolution.width == selected_width &&
            resolution.height == selected_height) selected = static_cast<int>(row);
    }
    if (selected < 0 && state->resolution_count) {
        uint64_t best_area = 0;
        uint64_t smallest_area = UINT64_MAX;
        int best_row = -1;
        int smallest_row = -1;
        for (uint32_t i = 0; i < state->resolution_count; ++i) {
            const ResolutionItem& candidate = state->resolutions[i];
            const uint64_t area = static_cast<uint64_t>(candidate.width) *
                                  candidate.height;
            const bool fits_saved = candidate.width <= selected_width &&
                                    candidate.height <= selected_height;
            if (area < smallest_area) {
                smallest_area = area;
                smallest_row = static_cast<int>(i);
            }
            if (fits_saved && area > best_area) {
                best_area = area;
                best_row = static_cast<int>(i);
            }
        }
        selected = best_row >= 0 ? best_row : smallest_row;
    }
    if (selected >= 0) SendMessageW(combo, CB_SETCURSEL, selected, 0);
    SetDlgItemTextW(dialog, IDC_RESOLUTION_LABEL,
                    fullscreen ? L"Display resolution" : L"Window size");
    EnableWindow(combo, state->resolution_count > 0);
}

void fill_controls(HWND dialog, DialogState* state) {
    SendDlgItemMessageW(dialog, IDC_MONITOR, CB_RESETCONTENT, 0, 0);
    for (uint32_t i = 0; i < state->monitor_count; ++i) {
        const LRESULT row = SendDlgItemMessageW(
            dialog, IDC_MONITOR, CB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(state->monitors[i].label));
        SendDlgItemMessageW(dialog, IDC_MONITOR, CB_SETITEMDATA, row, i);
    }
    int monitor = find_monitor(state, state->config.platform.monitor_device_name);
    if (monitor < 0) monitor = 0;
    SendDlgItemMessageW(dialog, IDC_MONITOR, CB_SETCURSEL, monitor, 0);

    SendDlgItemMessageW(dialog, IDC_GRAPHICS_DEVICE, CB_RESETCONTENT, 0, 0);
    SendDlgItemMessageW(dialog, IDC_GRAPHICS_DEVICE, CB_ADDSTRING, 0,
                        reinterpret_cast<LPARAM>(L"System default"));
    SendDlgItemMessageW(dialog, IDC_GRAPHICS_DEVICE, CB_SETITEMDATA, 0, 0);
    int adapter_selection = 0;
    for (uint32_t i = 0; i < state->adapter_count; ++i) {
        const LRESULT row = SendDlgItemMessageW(
            dialog, IDC_GRAPHICS_DEVICE, CB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(state->adapters[i].label));
        SendDlgItemMessageW(dialog, IDC_GRAPHICS_DEVICE, CB_SETITEMDATA,
                            row, i + 1);
        if (state->adapters[i].luid_low ==
                state->config.platform.adapter_luid_low &&
            state->adapters[i].luid_high ==
                state->config.platform.adapter_luid_high)
            adapter_selection = static_cast<int>(row);
    }
    if ((state->config.platform.adapter_luid_low != 0 ||
         state->config.platform.adapter_luid_high != 0) &&
        adapter_selection == 0) {
        state->config.platform.adapter_luid_low = 0;
        state->config.platform.adapter_luid_high = 0;
        append_status(state, L"Saved GPU is unavailable; using Windows default.");
    }
    SendDlgItemMessageW(dialog, IDC_GRAPHICS_DEVICE, CB_SETCURSEL,
                        adapter_selection, 0);

    SendDlgItemMessageW(dialog, IDC_AUDIO_DEVICE, CB_RESETCONTENT, 0, 0);
    SendDlgItemMessageW(dialog, IDC_AUDIO_DEVICE, CB_ADDSTRING, 0,
                        reinterpret_cast<LPARAM>(L"System default"));
    SendDlgItemMessageW(dialog, IDC_AUDIO_DEVICE, CB_SETITEMDATA, 0, 0);
    int audio_selection = 0;
    for (uint32_t i = 0; i < state->audio_device_count; ++i) {
        const LRESULT row = SendDlgItemMessageW(
            dialog, IDC_AUDIO_DEVICE, CB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(state->audio_devices[i].label));
        SendDlgItemMessageW(dialog, IDC_AUDIO_DEVICE, CB_SETITEMDATA,
                            row, i + 1);
        if (equal_id(state->audio_devices[i].endpoint_id,
                     state->config.platform.audio_endpoint_id))
            audio_selection = static_cast<int>(row);
    }
    if (state->config.platform.audio_endpoint_id[0] && audio_selection == 0) {
        state->config.platform.audio_endpoint_id[0] = L'\0';
        append_status(state, L"Saved audio output is unavailable; using system default.");
    }
    SendDlgItemMessageW(dialog, IDC_AUDIO_DEVICE, CB_SETCURSEL,
                        audio_selection, 0);

    SendDlgItemMessageW(dialog, IDC_SCALE_MODE, CB_RESETCONTENT, 0, 0);
    SendDlgItemMessageW(dialog, IDC_SCALE_MODE, CB_ADDSTRING, 0,
                        reinterpret_cast<LPARAM>(L"Integer scaling (fit if needed)"));
    SendDlgItemMessageW(dialog, IDC_SCALE_MODE, CB_ADDSTRING, 0,
                        reinterpret_cast<LPARAM>(L"Preserve aspect ratio"));
    SendDlgItemMessageW(dialog, IDC_SCALE_MODE, CB_ADDSTRING, 0,
                        reinterpret_cast<LPARAM>(L"Stretch to fill"));
    SendDlgItemMessageW(dialog, IDC_SCALE_MODE, CB_SETCURSEL,
                        state->config.platform.scale_mode, 0);

    SendDlgItemMessageW(dialog, IDC_FILTER, CB_RESETCONTENT, 0, 0);
    SendDlgItemMessageW(dialog, IDC_FILTER, CB_ADDSTRING, 0,
                        reinterpret_cast<LPARAM>(L"Nearest-neighbor"));
    SendDlgItemMessageW(dialog, IDC_FILTER, CB_ADDSTRING, 0,
                        reinterpret_cast<LPARAM>(L"Bilinear"));
    SendDlgItemMessageW(dialog, IDC_FILTER, CB_SETCURSEL,
                        state->config.platform.filter, 0);

    SendDlgItemMessageW(dialog, IDC_PIXEL_ASPECT, CB_RESETCONTENT, 0, 0);
    SendDlgItemMessageW(dialog, IDC_PIXEL_ASPECT, CB_ADDSTRING, 0,
                        reinterpret_cast<LPARAM>(L"Square (16:10)"));
    SendDlgItemMessageW(dialog, IDC_PIXEL_ASPECT, CB_ADDSTRING, 0,
                        reinterpret_cast<LPARAM>(L"DOS VGA (4:3)"));
    SendDlgItemMessageW(dialog, IDC_PIXEL_ASPECT, CB_SETCURSEL,
                        state->config.platform.pixel_aspect, 0);

    CheckRadioButton(dialog, IDC_DISPLAY_WINDOWED, IDC_DISPLAY_FULLSCREEN,
        state->config.platform.display_mode == ENGINE_WIN32_DISPLAY_FULLSCREEN_V1
            ? IDC_DISPLAY_FULLSCREEN : IDC_DISPLAY_WINDOWED);
    CheckRadioButton(dialog, IDC_RENDER_CLASSIC, IDC_RENDER_ENHANCED,
        state->config.renderer == VOODKA_STARTUP_RENDERER_ENHANCED_V1
            ? IDC_RENDER_ENHANCED : IDC_RENDER_CLASSIC);
    EnableWindow(GetDlgItem(dialog, IDC_RENDER_ENHANCED),
                 state->enhanced_available);
    EnableWindow(GetDlgItem(dialog, IDC_MONITOR), state->monitor_count > 1);
    const bool fullscreen = state->config.platform.display_mode ==
                            ENGINE_WIN32_DISPLAY_FULLSCREEN_V1;
    fill_resolutions(dialog, state, static_cast<uint32_t>(monitor), fullscreen,
                     state->config.platform.display_width,
                     state->config.platform.display_height);
    if (state->show_status)
        SetDlgItemTextW(dialog, IDC_STATUS, state->status);
}

void collect_controls(HWND dialog, DialogState* state) {
    VoodkaStartupConfigV1& config = state->config;
    EngineWin32PlatformSettingsV1& platform = config.platform;
    config.renderer = IsDlgButtonChecked(dialog, IDC_RENDER_ENHANCED) == BST_CHECKED
                          ? VOODKA_STARTUP_RENDERER_ENHANCED_V1
                          : VOODKA_STARTUP_RENDERER_CLASSIC_V1;
    platform.display_mode = IsDlgButtonChecked(dialog, IDC_DISPLAY_FULLSCREEN) ==
                                    BST_CHECKED
                                ? ENGINE_WIN32_DISPLAY_FULLSCREEN_V1
                                : ENGINE_WIN32_DISPLAY_WINDOWED_V1;
    platform.scale_mode = static_cast<uint32_t>(SendDlgItemMessageW(
        dialog, IDC_SCALE_MODE, CB_GETCURSEL, 0, 0));
    platform.filter = static_cast<uint32_t>(SendDlgItemMessageW(
        dialog, IDC_FILTER, CB_GETCURSEL, 0, 0));
    platform.pixel_aspect = static_cast<uint32_t>(SendDlgItemMessageW(
        dialog, IDC_PIXEL_ASPECT, CB_GETCURSEL, 0, 0));

    LRESULT row = SendDlgItemMessageW(dialog, IDC_MONITOR, CB_GETCURSEL, 0, 0);
    uint32_t monitor_index = 0;
    if (row >= 0) monitor_index = static_cast<uint32_t>(
        SendDlgItemMessageW(dialog, IDC_MONITOR, CB_GETITEMDATA, row, 0));
    if (monitor_index < state->monitor_count)
        copy_wide(platform.monitor_device_name, 32,
                  state->monitors[monitor_index].device);

    row = SendDlgItemMessageW(dialog, IDC_RESOLUTION, CB_GETCURSEL, 0, 0);
    if (row >= 0) {
        const LRESULT resolution_index = SendDlgItemMessageW(
            dialog, IDC_RESOLUTION, CB_GETITEMDATA, row, 0);
        if (resolution_index >= 0 &&
            static_cast<uint32_t>(resolution_index) < state->resolution_count) {
            platform.display_width =
                state->resolutions[resolution_index].width;
            platform.display_height =
                state->resolutions[resolution_index].height;
        }
    }

    row = SendDlgItemMessageW(dialog, IDC_GRAPHICS_DEVICE, CB_GETCURSEL, 0, 0);
    const LRESULT adapter_index = row >= 0
        ? SendDlgItemMessageW(dialog, IDC_GRAPHICS_DEVICE, CB_GETITEMDATA, row, 0)
        : 0;
    platform.adapter_luid_low = 0;
    platform.adapter_luid_high = 0;
    if (adapter_index > 0 &&
        static_cast<uint32_t>(adapter_index - 1) < state->adapter_count) {
        const AdapterItem& adapter = state->adapters[adapter_index - 1];
        platform.adapter_luid_low = adapter.luid_low;
        platform.adapter_luid_high = adapter.luid_high;
    }

    row = SendDlgItemMessageW(dialog, IDC_AUDIO_DEVICE, CB_GETCURSEL, 0, 0);
    const LRESULT audio_index = row >= 0
        ? SendDlgItemMessageW(dialog, IDC_AUDIO_DEVICE, CB_GETITEMDATA, row, 0)
        : 0;
    platform.audio_endpoint_id[0] = L'\0';
    if (audio_index > 0 &&
        static_cast<uint32_t>(audio_index - 1) < state->audio_device_count) {
        copy_wide(platform.audio_endpoint_id, 512,
                  state->audio_devices[audio_index - 1].endpoint_id);
    }
    platform.flags = ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1;
}

INT_PTR CALLBACK startup_dialog_proc(HWND dialog, UINT message,
                                     WPARAM wparam, LPARAM lparam) {
    auto* state = reinterpret_cast<DialogState*>(
        GetWindowLongPtrW(dialog, DWLP_USER));
    if (message == WM_INITDIALOG) {
        state = reinterpret_cast<DialogState*>(lparam);
        SetWindowLongPtrW(dialog, DWLP_USER,
                          reinterpret_cast<LONG_PTR>(state));
        const HICON icon = static_cast<HICON>(LoadImageW(
            state->instance, MAKEINTRESOURCEW(IDI_VOODKA_APPLICATION),
            IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
            LR_DEFAULTCOLOR | LR_SHARED));
        if (icon) SendMessageW(dialog, WM_SETICON, ICON_BIG,
                               reinterpret_cast<LPARAM>(icon));
        fill_controls(dialog, state);
        return TRUE;
    }
    if (!state) return FALSE;
    switch (message) {
    case WM_COMMAND:
        switch (LOWORD(wparam)) {
        case IDC_MONITOR:
            if (HIWORD(wparam) == CBN_SELCHANGE) {
                const LRESULT row = SendDlgItemMessageW(
                    dialog, IDC_MONITOR, CB_GETCURSEL, 0, 0);
                if (row >= 0) {
                    const uint32_t index = static_cast<uint32_t>(
                        SendDlgItemMessageW(dialog, IDC_MONITOR,
                                            CB_GETITEMDATA, row, 0));
                    if (index < state->monitor_count)
                        copy_wide(state->config.platform.monitor_device_name, 32,
                                  state->monitors[index].device);
                    fill_resolutions(dialog, state, index,
                        IsDlgButtonChecked(dialog, IDC_DISPLAY_FULLSCREEN) ==
                            BST_CHECKED,
                        state->config.platform.display_width,
                        state->config.platform.display_height);
                }
            }
            return TRUE;
        case IDC_DISPLAY_WINDOWED:
        case IDC_DISPLAY_FULLSCREEN:
            if (HIWORD(wparam) == BN_CLICKED) {
                const LRESULT row = SendDlgItemMessageW(
                    dialog, IDC_MONITOR, CB_GETCURSEL, 0, 0);
                const uint32_t index = row >= 0 ? static_cast<uint32_t>(
                    SendDlgItemMessageW(dialog, IDC_MONITOR,
                                        CB_GETITEMDATA, row, 0)) : 0;
                fill_resolutions(dialog, state, index,
                    IsDlgButtonChecked(dialog, IDC_DISPLAY_FULLSCREEN) ==
                        BST_CHECKED,
                    state->config.platform.display_width,
                    state->config.platform.display_height);
            }
            return TRUE;
        case IDC_RESET_DEFAULTS:
            default_config(state);
            fill_controls(dialog, state);
            return TRUE;
        case IDOK:
            collect_controls(dialog, state);
            if (state->config.renderer == VOODKA_STARTUP_RENDERER_ENHANCED_V1 &&
                !state->enhanced_available) {
                MessageBoxW(dialog,
                    L"The enhanced renderer is available when VOODKA_REFERENCE.exe is installed beside this application.",
                    L"Enhanced renderer unavailable", MB_OK | MB_ICONINFORMATION);
                return TRUE;
            }
            if (vk_engine_win32_platform_settings_set_v1(
                    &state->config.platform) == 0) {
                MessageBoxW(dialog, L"The selected settings are invalid.",
                            L"VOODKA settings", MB_OK | MB_ICONERROR);
                return TRUE;
            }
            save_settings(&state->config);
            copy_bytes(&g_config, &state->config, sizeof(g_config));
            EndDialog(dialog, IDOK);
            return TRUE;
        case IDCANCEL:
            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }
        break;
    case WM_CLOSE:
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

void enumerate_devices(DialogState* state) {
    enumerate_monitors(state);
    enumerate_adapters(state);
    enumerate_audio(state);
}

void validate_saved_devices(DialogState* state) {
    EngineWin32PlatformSettingsV1& p = state->config.platform;
    if (find_monitor(state, p.monitor_device_name) < 0 && p.monitor_device_name[0]) {
        p.monitor_device_name[0] = L'\0';
        append_status(state, L"Saved monitor is disconnected; using the primary display.");
    }
    bool adapter_found = p.adapter_luid_low == 0 && p.adapter_luid_high == 0;
    for (uint32_t i = 0; i < state->adapter_count; ++i) {
        if (state->adapters[i].luid_low == p.adapter_luid_low &&
            state->adapters[i].luid_high == p.adapter_luid_high)
            adapter_found = true;
    }
    if (!adapter_found) {
        p.adapter_luid_low = 0;
        p.adapter_luid_high = 0;
        append_status(state, L"Saved GPU is unavailable; using Windows default.");
    }
    bool audio_found = p.audio_endpoint_id[0] == L'\0';
    for (uint32_t i = 0; i < state->audio_device_count; ++i)
        if (equal_id(state->audio_devices[i].endpoint_id, p.audio_endpoint_id))
            audio_found = true;
    if (!audio_found) {
        p.audio_endpoint_id[0] = L'\0';
        append_status(state, L"Saved audio output is unavailable; using system default.");
    }
}

bool reference_exe_path(WCHAR* path, size_t capacity) {
    if (!path || capacity < 32) return false;
    const DWORD length = GetModuleFileNameW(
        nullptr, path, static_cast<DWORD>(capacity));
    if (length == 0 || length >= capacity) return false;
    WCHAR* file = path + length;
    while (file > path && file[-1] != L'\\' && file[-1] != L'/') --file;
    copy_wide(file, capacity - static_cast<size_t>(file - path),
              L"VOODKA_REFERENCE.exe");
    const DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool launch_reference(HINSTANCE instance) {
    WCHAR application[MAX_PATH];
    constexpr size_t kCommandLineCapacity = 32768;
    application[0] = L'\0';
    if (!reference_exe_path(application,
                            sizeof(application) / sizeof(application[0])))
        return false;
    WCHAR* command_line = static_cast<WCHAR*>(HeapAlloc(
        GetProcessHeap(), HEAP_ZERO_MEMORY,
        kCommandLineCapacity * sizeof(WCHAR)));
    if (!command_line) return false;
    if (!voodka::startup::buildReferenceLaunchCommandLineV1(
            application, GetCommandLineW(), command_line,
            kCommandLineCapacity)) {
        HeapFree(GetProcessHeap(), 0, command_line);
        return false;
    }
    STARTUPINFOW startup;
    zero_bytes(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process;
    zero_bytes(&process, sizeof(process));
    const BOOL created = CreateProcessW(
        application, command_line, nullptr, nullptr, FALSE, 0, nullptr, nullptr,
        &startup, &process);
    HeapFree(GetProcessHeap(), 0, command_line);
    if (!created) {
        MessageBoxW(nullptr,
            L"VOODKA_REFERENCE.exe could not be started. Check that it is beside VOODKA.exe.",
            L"VOODKA", MB_OK | MB_ICONERROR);
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    (void)instance;
    return true;
}

} // namespace

namespace voodka::startup {
namespace {

bool append_command_char(wchar_t* output, size_t capacity, size_t* used,
                         wchar_t value) {
    if (!output || !used || *used + 1 >= capacity) return false;
    output[(*used)++] = value;
    output[*used] = L'\0';
    return true;
}

bool append_command_slashes(wchar_t* output, size_t capacity, size_t* used,
                            size_t count) {
    while (count--) {
        if (!append_command_char(output, capacity, used, L'\\')) return false;
    }
    return true;
}

bool append_quoted_argument(wchar_t* output, size_t capacity, size_t* used,
                            const wchar_t* argument) {
    if (!argument || !append_command_char(output, capacity, used, L'"'))
        return false;
    size_t backslashes = 0;
    for (const wchar_t* cursor = argument; *cursor; ++cursor) {
        if (*cursor == L'\\') {
            ++backslashes;
            continue;
        }
        if (*cursor == L'"') {
            if (!append_command_slashes(output, capacity, used,
                                        backslashes * 2u + 1u) ||
                !append_command_char(output, capacity, used, L'"'))
                return false;
        } else {
            if (!append_command_slashes(output, capacity, used, backslashes) ||
                !append_command_char(output, capacity, used, *cursor))
                return false;
        }
        backslashes = 0;
    }
    return append_command_slashes(output, capacity, used, backslashes * 2u) &&
           append_command_char(output, capacity, used, L'"');
}

bool is_startup_only_argument(const wchar_t* argument) {
    return lstrcmpiW(argument, L"--configure") == 0 ||
           lstrcmpiW(argument, L"--startup-configured") == 0;
}

} // namespace

bool buildReferenceLaunchCommandLineV1(
    const wchar_t* application, const wchar_t* current_command_line,
    wchar_t* output, size_t output_capacity) {
    if (!application || !application[0] || !current_command_line ||
        !output || output_capacity == 0)
        return false;
    output[0] = L'\0';
    size_t used = 0;
    if (!append_quoted_argument(output, output_capacity, &used, application))
        return false;

    int argument_count = 0;
    LPWSTR* arguments = CommandLineToArgvW(current_command_line,
                                           &argument_count);
    if (!arguments || argument_count < 1) {
        if (arguments) LocalFree(arguments);
        output[0] = L'\0';
        return false;
    }
    bool valid = true;
    for (int i = 1; i < argument_count && valid; ++i) {
        if (is_startup_only_argument(arguments[i])) continue;
        valid = append_command_char(output, output_capacity, &used, L' ') &&
                append_quoted_argument(output, output_capacity, &used,
                                       arguments[i]);
    }
    LocalFree(arguments);
    if (valid) {
        valid = append_command_char(output, output_capacity, &used, L' ') &&
                append_quoted_argument(output, output_capacity, &used,
                                       L"--startup-configured");
    }
    if (!valid) output[0] = L'\0';
    return valid;
}

} // namespace voodka::startup

extern "C" int32_t vk_voodka_startup_configure_v1(
    void* instance, uint32_t target_kind) {
    if (!instance || target_kind > VOODKA_STARTUP_TARGET_REFERENCE_EXE_V1)
        return VOODKA_STARTUP_RESULT_ERROR_V1;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    DialogState* state = &g_dialog_state;
    zero_bytes(state, sizeof(*state));
    state->instance = static_cast<HINSTANCE>(instance);
    state->target_kind = target_kind;
    state->enhanced_available =
        target_kind == VOODKA_STARTUP_TARGET_REFERENCE_EXE_V1;
    default_config(state);

    WCHAR reference_path[MAX_PATH];
    reference_path[0] = L'\0';
    if (!state->enhanced_available)
        state->enhanced_available = reference_exe_path(
            reference_path, sizeof(reference_path) / sizeof(reference_path[0]));

    const WCHAR* command_line = GetCommandLineW();
    const bool configured_child = contains_token(
        command_line, kConfiguredLaunchToken);
    const bool no_dialog = contains_token(command_line, kNoDialogToken);
    const bool force_dialog = contains_token(command_line, kConfigureToken);
    const bool show_dialog = force_dialog ||
        (!no_dialog && !configured_child && !command_has_arguments(command_line));

    if (configured_child || show_dialog) {
        load_settings(state);
        enumerate_devices(state);
        validate_saved_devices(state);
        if (!state->enhanced_available &&
            state->config.renderer == VOODKA_STARTUP_RENDERER_ENHANCED_V1) {
            state->config.renderer = VOODKA_STARTUP_RENDERER_CLASSIC_V1;
            append_status(state,
                L"Enhanced renderer unavailable; using the classic renderer.");
        }
        if (show_dialog) {
            const INT_PTR result = DialogBoxParamW(
                state->instance, MAKEINTRESOURCEW(IDD_VOODKA_STARTUP), nullptr,
                startup_dialog_proc, reinterpret_cast<LPARAM>(state));
            if (result == IDCANCEL) return VOODKA_STARTUP_RESULT_CANCEL_V1;
            if (result != IDOK) {
                MessageBoxW(nullptr,
                    L"The startup settings dialog could not be opened.",
                    L"VOODKA", MB_OK | MB_ICONERROR);
                return VOODKA_STARTUP_RESULT_ERROR_V1;
            }
        } else {
            state->config.platform.flags = ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1;
            if (vk_engine_win32_platform_settings_set_v1(
                    &state->config.platform) == 0)
                return VOODKA_STARTUP_RESULT_ERROR_V1;
            copy_bytes(&g_config, &state->config, sizeof(g_config));
        }
    } else {
        state->config.platform.flags = 0;
        if (vk_engine_win32_platform_settings_set_v1(
                &state->config.platform) == 0)
            return VOODKA_STARTUP_RESULT_ERROR_V1;
        copy_bytes(&g_config, &state->config, sizeof(g_config));
        return VOODKA_STARTUP_RESULT_RUN_V1;
    }

    if (target_kind == VOODKA_STARTUP_TARGET_CLASSIC_EXE_V1 &&
        state->config.renderer == VOODKA_STARTUP_RENDERER_ENHANCED_V1) {
        if (!launch_reference(static_cast<HINSTANCE>(instance)))
            return VOODKA_STARTUP_RESULT_ERROR_V1;
        return VOODKA_STARTUP_RESULT_CHILD_STARTED_V1;
    }
    return VOODKA_STARTUP_RESULT_RUN_V1;
}

extern "C" uint32_t vk_voodka_startup_renderer_v1(void) {
    return g_config.renderer;
}

extern "C" int32_t vk_voodka_startup_get_config_v1(
    VoodkaStartupConfigV1* config_out) {
    if (!config_out || config_out->struct_size < sizeof(g_config)) return 0;
    copy_bytes(config_out, &g_config, sizeof(g_config));
    return 1;
}
