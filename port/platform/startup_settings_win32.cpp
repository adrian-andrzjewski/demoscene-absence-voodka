#include "startup_settings_win32.h"

#include <windows.h>

namespace voodka {
namespace platform {
namespace startup {

void zeroBytes(void* destination, size_t count) {
    volatile unsigned char* out = static_cast<volatile unsigned char*>(destination);
    for (size_t i = 0; i < count; ++i) out[i] = 0;
}

namespace {

constexpr wchar_t kSettingsSection[] = L"Startup";
WCHAR g_settings_path[1200];

bool appendWide(WCHAR* destination, size_t capacity, const WCHAR* suffix) {
    if (!destination || !suffix || capacity == 0) return false;
    const size_t used = lstrlenW(destination);
    const size_t add = lstrlenW(suffix);
    if (used + add + 1 > capacity) return false;
    for (size_t i = 0; i <= add; ++i) destination[used + i] = suffix[i];
    return true;
}

bool settingsPath() {
    const size_t capacity = sizeof(g_settings_path) / sizeof(g_settings_path[0]);
    g_settings_path[0] = L'\0';
    const DWORD length = GetEnvironmentVariableW(
        L"LOCALAPPDATA", g_settings_path, static_cast<DWORD>(capacity));
    if (length == 0 || length >= capacity) return false;
    if (!appendWide(g_settings_path, capacity, L"\\Absence")) return false;
    CreateDirectoryW(g_settings_path, nullptr);
    if (!appendWide(g_settings_path, capacity, L"\\VOODKA")) return false;
    CreateDirectoryW(g_settings_path, nullptr);
    return appendWide(g_settings_path, capacity, L"\\settings.ini");
}

} // namespace

void initializeConfig(VoodkaStartupConfigV1* config, uint32_t targetKind) {
    if (!config) return;
    zeroBytes(config, sizeof(*config));
    config->struct_size = sizeof(*config);
    config->abi_version = VOODKA_STARTUP_CONFIG_ABI_VERSION_1;
    config->renderer = targetKind == VOODKA_STARTUP_TARGET_REFERENCE_EXE_V1
                           ? VOODKA_STARTUP_RENDERER_ENHANCED_V1
                           : VOODKA_STARTUP_RENDERER_CLASSIC_V1;
    EngineWin32PlatformSettingsV1& platform = config->platform;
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

void loadSettings(VoodkaStartupConfigV1* config, uint32_t targetKind) {
    if (!config || !settingsPath()) return;
    const WCHAR* path = g_settings_path;
    EngineWin32PlatformSettingsV1& p = config->platform;
    config->renderer = GetPrivateProfileIntW(
        kSettingsSection, L"Renderer", config->renderer, path);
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
    if (config->renderer > VOODKA_STARTUP_RENDERER_ENHANCED_V1)
        config->renderer = targetKind == VOODKA_STARTUP_TARGET_REFERENCE_EXE_V1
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

void saveSettings(const VoodkaStartupConfigV1* config) {
    if (!config || !settingsPath()) return;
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

} // namespace startup
} // namespace platform
} // namespace voodka
