// startup_config_dialog_probe.cpp - native startup dialog workflow probe.

#include "startup_config_win32.h"
#include "startup_config_command_line.h"
#include "startup_config_resource.h"
#include "engine_window.h"

#include <windows.h>
#include <shellapi.h>
#include <dxgi1_2.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <cstdio>

namespace {

constexpr UINT_PTR kProbeTimer = 0x564f;
constexpr uint32_t kFirstDialog = 1;
constexpr uint32_t kRestoredDialog = 2;
constexpr wchar_t kDialogTitle[] = L"VOODKA - Startup Settings";

uint32_t g_dialog_stage = 0;
uint32_t g_timer_ticks = 0;
bool g_dialog_action_done = false;
bool g_dialog_checks_passed = true;
LRESULT g_expected_monitor = 0;
LRESULT g_expected_graphics_device = 0;
LRESULT g_expected_audio_device = 0;

bool combo_has_items(HWND dialog, int control, LRESULT minimum) {
    return SendDlgItemMessageW(dialog, control, CB_GETCOUNT, 0, 0) >= minimum;
}

void close_dialog(HWND dialog, int button) {
    const HWND control = GetDlgItem(dialog, button);
    if (control) SendMessageW(control, BM_CLICK, 0, 0);
}

VOID CALLBACK inspect_dialog(HWND, UINT, UINT_PTR, DWORD) {
    if (!g_dialog_stage || g_dialog_action_done) return;
    HWND dialog = FindWindowW(L"#32770", kDialogTitle);
    if (!dialog) {
        if (++g_timer_ticks > 300) {
            std::fprintf(stderr, "startup dialog probe: timed out waiting for dialog stage %lu\n",
                         static_cast<unsigned long>(g_dialog_stage));
            g_dialog_checks_passed = false;
            g_dialog_action_done = true;
            PostQuitMessage(2);
        }
        return;
    }

    const bool controls_available =
        combo_has_items(dialog, IDC_MONITOR, 1) &&
        combo_has_items(dialog, IDC_RESOLUTION, 1) &&
        combo_has_items(dialog, IDC_GRAPHICS_DEVICE, 1) &&
        combo_has_items(dialog, IDC_AUDIO_DEVICE, 1) &&
        combo_has_items(dialog, IDC_SCALE_MODE, 3) &&
        combo_has_items(dialog, IDC_FILTER, 2) &&
        combo_has_items(dialog, IDC_PIXEL_ASPECT, 2) &&
        GetDlgItem(dialog, IDC_RENDER_CLASSIC) != nullptr &&
        GetDlgItem(dialog, IDC_RENDER_ENHANCED) != nullptr &&
        IsWindowEnabled(GetDlgItem(dialog, IDC_RENDER_ENHANCED));
    if (!controls_available) {
        std::fprintf(stderr, "startup dialog probe: incomplete controls\n");
        g_dialog_checks_passed = false;
        close_dialog(dialog, IDCANCEL);
        g_dialog_action_done = true;
        return;
    }

    if (g_dialog_stage == kFirstDialog) {
        g_dialog_checks_passed &=
            IsDlgButtonChecked(dialog, IDC_RENDER_ENHANCED) == BST_CHECKED;
        SendMessageW(GetDlgItem(dialog, IDC_RENDER_CLASSIC), BM_CLICK, 0, 0);
        const LRESULT monitor_count = SendDlgItemMessageW(
            dialog, IDC_MONITOR, CB_GETCOUNT, 0, 0);
        const LRESULT graphics_count = SendDlgItemMessageW(
            dialog, IDC_GRAPHICS_DEVICE, CB_GETCOUNT, 0, 0);
        const LRESULT audio_count = SendDlgItemMessageW(
            dialog, IDC_AUDIO_DEVICE, CB_GETCOUNT, 0, 0);
        g_expected_monitor = monitor_count > 1 ? 1 : 0;
        g_expected_graphics_device = graphics_count > 1 ? 1 : 0;
        g_expected_audio_device = audio_count > 1 ? 1 : 0;
        std::fprintf(stdout,
                     "startup dialog devices: monitors=%ld GPUs=%ld audio=%ld\n",
                     static_cast<long>(monitor_count),
                     static_cast<long>(graphics_count - 1),
                     static_cast<long>(audio_count - 1));
        SendDlgItemMessageW(dialog, IDC_MONITOR, CB_SETCURSEL,
                            g_expected_monitor, 0);
        SendMessageW(dialog, WM_COMMAND,
                     MAKEWPARAM(IDC_MONITOR, CBN_SELCHANGE),
                     reinterpret_cast<LPARAM>(GetDlgItem(dialog, IDC_MONITOR)));
        SendDlgItemMessageW(dialog, IDC_GRAPHICS_DEVICE, CB_SETCURSEL,
                            g_expected_graphics_device, 0);
        SendDlgItemMessageW(dialog, IDC_AUDIO_DEVICE, CB_SETCURSEL,
                            g_expected_audio_device, 0);
        SendDlgItemMessageW(dialog, IDC_SCALE_MODE, CB_SETCURSEL, 1, 0);
        SendDlgItemMessageW(dialog, IDC_FILTER, CB_SETCURSEL, 1, 0);
        SendDlgItemMessageW(dialog, IDC_PIXEL_ASPECT, CB_SETCURSEL, 1, 0);
        close_dialog(dialog, IDOK);
    } else {
        const bool restored =
            SendDlgItemMessageW(dialog, IDC_MONITOR, CB_GETCURSEL, 0, 0) ==
                g_expected_monitor &&
            SendDlgItemMessageW(dialog, IDC_GRAPHICS_DEVICE, CB_GETCURSEL,
                                0, 0) == g_expected_graphics_device &&
            SendDlgItemMessageW(dialog, IDC_AUDIO_DEVICE, CB_GETCURSEL,
                                0, 0) == g_expected_audio_device &&
            SendDlgItemMessageW(dialog, IDC_SCALE_MODE, CB_GETCURSEL, 0, 0) == 1 &&
            SendDlgItemMessageW(dialog, IDC_FILTER, CB_GETCURSEL, 0, 0) == 1 &&
            SendDlgItemMessageW(dialog, IDC_PIXEL_ASPECT, CB_GETCURSEL, 0, 0) == 1;
        const bool classic_restored =
            IsDlgButtonChecked(dialog, IDC_RENDER_CLASSIC) == BST_CHECKED;
        if (!restored)
            std::fprintf(stderr, "startup dialog probe: selections were not restored\n");
        if (!classic_restored)
            std::fprintf(stderr, "startup dialog probe: renderer selection was not restored\n");
        g_dialog_checks_passed &= restored && classic_restored;
        close_dialog(dialog, IDCANCEL);
    }
    g_dialog_action_done = true;
}

bool make_settings_root(wchar_t* root, size_t capacity) {
    const DWORD length = GetTempPathW(static_cast<DWORD>(capacity), root);
    if (length == 0 || length >= capacity) return false;
    const size_t used = lstrlenW(root);
    if (used + 48 >= capacity) return false;
    wsprintfW(root + used, L"voodka-startup-%lu", GetCurrentProcessId());
    return CreateDirectoryW(root, nullptr) != FALSE;
}

void cleanup_settings_root(const wchar_t* root) {
    wchar_t path[MAX_PATH];
    const size_t length = lstrlenW(root);
    if (length + 64 >= MAX_PATH) return;
    lstrcpyW(path, root);
    lstrcatW(path, L"\\Absence\\VOODKA\\settings.ini");
    DeleteFileW(path);
    path[length] = L'\0';
    lstrcatW(path, L"\\Absence\\VOODKA");
    RemoveDirectoryW(path);
    path[length] = L'\0';
    lstrcatW(path, L"\\Absence");
    RemoveDirectoryW(path);
    RemoveDirectoryW(root);
}

bool configure_with_probe(uint32_t stage, int32_t expected_result) {
    g_dialog_stage = stage;
    g_timer_ticks = 0;
    g_dialog_action_done = false;
    const UINT_PTR timer = SetTimer(nullptr, kProbeTimer, 50, inspect_dialog);
    if (!timer) return false;
    const int32_t result = vk_voodka_startup_configure_v1(
        GetModuleHandleW(nullptr), VOODKA_STARTUP_TARGET_REFERENCE_EXE_V1);
    KillTimer(nullptr, timer);
    g_dialog_stage = 0;
    const bool passed = result == expected_result && g_dialog_action_done;
    if (!passed)
        std::fprintf(stderr,
                     "startup dialog probe: stage %lu got result %ld, expected %ld, action=%u\n",
                     static_cast<unsigned long>(stage), static_cast<long>(result),
                     static_cast<long>(expected_result),
                     g_dialog_action_done ? 1u : 0u);
    return passed;
}

bool validate_selected_graphics_device(
    const VoodkaStartupConfigV1& config) {
    IDXGIAdapter1* adapter = static_cast<IDXGIAdapter1*>(
        vk_engine_win32_selected_adapter_v1());
    const bool selected = config.platform.adapter_luid_low != 0 ||
                          config.platform.adapter_luid_high != 0;
    if (!selected) return adapter == nullptr;
    if (!adapter) return false;
    DXGI_ADAPTER_DESC1 description{};
    return SUCCEEDED(adapter->GetDesc1(&description)) &&
           description.AdapterLuid.LowPart ==
               config.platform.adapter_luid_low &&
           description.AdapterLuid.HighPart ==
               config.platform.adapter_luid_high;
}

bool validate_selected_audio_device(
    const VoodkaStartupConfigV1& config) {
    const wchar_t* endpoint_id = vk_engine_win32_audio_endpoint_id_v1();
    if (config.platform.audio_endpoint_id[0] == L'\0')
        return endpoint_id == nullptr;
    if (!endpoint_id ||
        lstrcmpW(endpoint_id, config.platform.audio_endpoint_id) != 0)
        return false;

    const HRESULT init_result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(init_result) && init_result != RPC_E_CHANGED_MODE) return false;
    const bool uninitialize = SUCCEEDED(init_result);
    static const CLSID device_enumerator_class =
        {0xBCDE0395, 0xE52F, 0x467C,
         {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
    IMMDeviceEnumerator* enumerator = nullptr;
    HRESULT result = CoCreateInstance(
        device_enumerator_class, nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator),
        reinterpret_cast<void**>(&enumerator));
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    if (SUCCEEDED(result))
        result = enumerator->GetDevice(endpoint_id, &device);
    if (SUCCEEDED(result))
        result = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                  reinterpret_cast<void**>(&client));
    if (client) client->Release();
    if (device) device->Release();
    if (enumerator) enumerator->Release();
    if (uninitialize) CoUninitialize();
    return SUCCEEDED(result);
}

bool validate_configured_window(const VoodkaStartupConfigV1& config) {
    if (config.platform.display_mode != ENGINE_WIN32_DISPLAY_WINDOWED_V1)
        return false;
    EngineWindowCreateInfoV1 create_info{};
    create_info.struct_size = sizeof(create_info);
    create_info.layout = ENGINE_WINDOW_LAYOUT_CENTERED_WORK_AREA_V1;
    create_info.instance = GetModuleHandleW(nullptr);
    create_info.title = L"VOODKA startup configuration probe";
    create_info.client_width = static_cast<int32_t>(config.platform.display_width);
    create_info.client_height = static_cast<int32_t>(config.platform.display_height);
    create_info.window_style = WS_OVERLAPPEDWINDOW;

    EngineWindowHandle handle = nullptr;
    EngineWindowGeometryV1 geometry{};
    uint32_t error = ENGINE_WINDOW_CREATE_ERROR_NONE_V1;
    if (!vk_engine_win32_window_create_configured_v1(
            &create_info, &handle, &geometry, &error)) {
        std::fprintf(stderr, "startup dialog probe: configured window failed (%u)\n",
                     error);
        return false;
    }

    HWND window = static_cast<HWND>(handle);
    RECT client{};
    MONITORINFOEXW monitor{};
    monitor.cbSize = sizeof(monitor);
    const HMONITOR hmonitor = MonitorFromWindow(window, MONITOR_DEFAULTTONULL);
    bool valid = GetClientRect(window, &client) != FALSE &&
                 client.right - client.left ==
                     static_cast<LONG>(config.platform.display_width) &&
                 client.bottom - client.top ==
                     static_cast<LONG>(config.platform.display_height) &&
                 hmonitor != nullptr && GetMonitorInfoW(hmonitor, &monitor);
    if (valid && config.platform.monitor_device_name[0])
        valid = lstrcmpiW(monitor.szDevice,
                          config.platform.monitor_device_name) == 0;
    if (!valid)
        std::fprintf(stderr,
                     "startup dialog probe: Engine window did not apply the selected monitor/size\n");
    valid = vk_engine_win32_window_destroy_v1(handle) != 0 && valid;
    return valid;
}

bool validate_fullscreen_window_at_current_mode(
    const VoodkaStartupConfigV1& config) {
    const wchar_t* device = config.platform.monitor_device_name[0]
        ? config.platform.monitor_device_name : nullptr;
    DEVMODEW current_mode{};
    current_mode.dmSize = sizeof(current_mode);
    if (!EnumDisplaySettingsW(device, ENUM_CURRENT_SETTINGS, &current_mode))
        return false;

    EngineWin32PlatformSettingsV1 settings = config.platform;
    settings.display_mode = ENGINE_WIN32_DISPLAY_FULLSCREEN_V1;
    settings.display_width = current_mode.dmPelsWidth;
    settings.display_height = current_mode.dmPelsHeight;
    if (!vk_engine_win32_platform_settings_set_v1(&settings)) return false;

    EngineWindowCreateInfoV1 create_info{};
    create_info.struct_size = sizeof(create_info);
    create_info.layout = ENGINE_WINDOW_LAYOUT_PRIMARY_MONITOR_V1;
    create_info.instance = GetModuleHandleW(nullptr);
    create_info.title = L"VOODKA fullscreen startup probe";
    create_info.client_width = static_cast<int32_t>(current_mode.dmPelsWidth);
    create_info.client_height = static_cast<int32_t>(current_mode.dmPelsHeight);
    create_info.window_style = WS_POPUP;
    EngineWindowHandle handle = nullptr;
    EngineWindowGeometryV1 geometry{};
    uint32_t error = ENGINE_WINDOW_CREATE_ERROR_NONE_V1;
    if (!vk_engine_win32_window_create_configured_v1(
            &create_info, &handle, &geometry, &error)) {
        std::fprintf(stderr,
                     "startup dialog probe: fullscreen window failed (%u)\n",
                     error);
        return false;
    }

    HWND window = static_cast<HWND>(handle);
    RECT client{};
    MONITORINFOEXW monitor{};
    monitor.cbSize = sizeof(monitor);
    const HMONITOR hmonitor = MonitorFromWindow(window, MONITOR_DEFAULTTONULL);
    bool valid = GetClientRect(window, &client) != FALSE &&
                 client.right - client.left ==
                     static_cast<LONG>(current_mode.dmPelsWidth) &&
                 client.bottom - client.top ==
                     static_cast<LONG>(current_mode.dmPelsHeight) &&
                 hmonitor != nullptr && GetMonitorInfoW(hmonitor, &monitor);
    if (valid && device)
        valid = lstrcmpiW(monitor.szDevice, device) == 0;
    if (!valid)
        std::fprintf(stderr,
                     "startup dialog probe: fullscreen mode/monitor mismatch\n");
    valid = vk_engine_win32_window_destroy_v1(handle) != 0 && valid;
    return valid;
}

bool validate_reference_handoff_arguments() {
    constexpr wchar_t raw_command_line[] =
        L"\"C:\\VOODKA.exe\" --configure --part 5 --record "
        L"\"D:\\captured frames\" --startup-configured";
    constexpr wchar_t reference_application[] =
        L"C:\\Program Files\\VOODKA_REFERENCE.exe";
    wchar_t command_line[32768]{};
    if (!voodka::startup::buildReferenceLaunchCommandLineV1(
            reference_application, raw_command_line, command_line,
            sizeof(command_line) / sizeof(command_line[0])))
        return false;

    int argument_count = 0;
    LPWSTR* arguments = CommandLineToArgvW(command_line, &argument_count);
    if (!arguments) return false;
    const bool valid = argument_count == 6 &&
        lstrcmpW(arguments[0], reference_application) == 0 &&
        lstrcmpW(arguments[1], L"--part") == 0 &&
        lstrcmpW(arguments[2], L"5") == 0 &&
        lstrcmpW(arguments[3], L"--record") == 0 &&
        lstrcmpW(arguments[4], L"D:\\captured frames") == 0 &&
        lstrcmpW(arguments[5], L"--startup-configured") == 0;
    LocalFree(arguments);
    if (!valid)
        std::fprintf(stderr,
                     "startup dialog probe: configured handoff lost or altered arguments\n");
    return valid;
}

} // namespace

int wmain() {
    bool ok = validate_reference_handoff_arguments();
    wchar_t settings_root[MAX_PATH];
    wchar_t previous_local_app_data[MAX_PATH];
    const DWORD old_length = GetEnvironmentVariableW(
        L"LOCALAPPDATA", previous_local_app_data, MAX_PATH);
    const bool had_previous = old_length != 0 && old_length < MAX_PATH;
    if (!make_settings_root(settings_root, MAX_PATH) ||
        !SetEnvironmentVariableW(L"LOCALAPPDATA", settings_root))
        return 1;

    ok &= configure_with_probe(kFirstDialog, VOODKA_STARTUP_RESULT_RUN_V1);
    VoodkaStartupConfigV1 config{};
    config.struct_size = sizeof(config);
    ok &= vk_voodka_startup_get_config_v1(&config) != 0;
    ok &= config.platform.scale_mode == ENGINE_WIN32_SCALE_ASPECT_FIT_V1;
    ok &= config.platform.filter == ENGINE_WIN32_FILTER_BILINEAR_V1;
    ok &= config.platform.pixel_aspect == ENGINE_WIN32_PIXEL_ASPECT_DOS_VGA_V1;
    ok &= config.renderer == VOODKA_STARTUP_RENDERER_CLASSIC_V1;
    ok &= validate_selected_graphics_device(config);
    ok &= validate_selected_audio_device(config);
    ok &= validate_configured_window(config);
    ok &= validate_fullscreen_window_at_current_mode(config);

    ok &= configure_with_probe(kRestoredDialog,
                               VOODKA_STARTUP_RESULT_CANCEL_V1);
    ok &= g_dialog_checks_passed;

    wchar_t settings_file[MAX_PATH];
    lstrcpyW(settings_file, settings_root);
    lstrcatW(settings_file, L"\\Absence\\VOODKA\\settings.ini");
    ok &= GetFileAttributesW(settings_file) != INVALID_FILE_ATTRIBUTES;

    if (had_previous)
        SetEnvironmentVariableW(L"LOCALAPPDATA", previous_local_app_data);
    else
        SetEnvironmentVariableW(L"LOCALAPPDATA", nullptr);
    cleanup_settings_root(settings_root);
    return ok ? 0 : 2;
}
