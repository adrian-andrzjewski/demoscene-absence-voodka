#include "engine_platform_settings_win32.h"

#include "presentation_layout.h"

#include <windows.h>
#include <dxgi1_2.h>

namespace {

EngineWin32PlatformSettingsV1 g_settings = {
    sizeof(EngineWin32PlatformSettingsV1),
    ENGINE_WIN32_PLATFORM_SETTINGS_ABI_VERSION_1,
    0,
    ENGINE_WIN32_SCALE_INTEGER_V1,
    ENGINE_WIN32_FILTER_NEAREST_V1,
    ENGINE_WIN32_PIXEL_ASPECT_SQUARE_V1,
    ENGINE_WIN32_DISPLAY_WINDOWED_V1,
    1280,
    800,
    0,
    0,
    {},
    {},
};

IDXGIAdapter1* g_selected_adapter = nullptr;

void copy_bytes(void* destination, const void* source, size_t count) {
    auto* out = static_cast<unsigned char*>(destination);
    const auto* in = static_cast<const unsigned char*>(source);
    for (size_t i = 0; i < count; ++i) out[i] = in[i];
}

bool has_terminator(const wchar_t* value, size_t capacity) {
    for (size_t i = 0; i < capacity; ++i) {
        if (value[i] == L'\0') return true;
    }
    return false;
}

bool valid_settings(const EngineWin32PlatformSettingsV1* settings) {
    return settings &&
           settings->struct_size >= sizeof(EngineWin32PlatformSettingsV1) &&
           settings->abi_version ==
               ENGINE_WIN32_PLATFORM_SETTINGS_ABI_VERSION_1 &&
           (settings->flags & ~ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1) == 0 &&
           settings->scale_mode <= ENGINE_WIN32_SCALE_STRETCH_V1 &&
           settings->filter <= ENGINE_WIN32_FILTER_BILINEAR_V1 &&
           settings->pixel_aspect <= ENGINE_WIN32_PIXEL_ASPECT_DOS_VGA_V1 &&
           settings->display_mode <= ENGINE_WIN32_DISPLAY_FULLSCREEN_V1 &&
           has_terminator(settings->monitor_device_name, 32) &&
           has_terminator(settings->audio_endpoint_id, 512) &&
           settings->display_width >= 320 && settings->display_width <= 16384 &&
           settings->display_height >= 200 && settings->display_height <= 16384;
}

} // namespace

extern "C" int32_t vk_engine_win32_platform_settings_set_v1(
    const EngineWin32PlatformSettingsV1* settings) {
    if (!valid_settings(settings)) return 0;
    if (g_selected_adapter) {
        g_selected_adapter->Release();
        g_selected_adapter = nullptr;
    }
    copy_bytes(&g_settings, settings, sizeof(g_settings));
    return 1;
}

extern "C" int32_t vk_engine_win32_platform_settings_get_v1(
    EngineWin32PlatformSettingsV1* settings_out) {
    if (!settings_out || settings_out->struct_size < sizeof(g_settings))
        return 0;
    copy_bytes(settings_out, &g_settings, sizeof(g_settings));
    return 1;
}

extern "C" void* vk_engine_win32_selected_adapter_v1(void) {
    if (g_settings.adapter_luid_low == 0 &&
        g_settings.adapter_luid_high == 0)
        return nullptr;
    if (g_selected_adapter) return g_selected_adapter;

    IDXGIFactory1* factory = nullptr;
    HRESULT result = CreateDXGIFactory1(
        __uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory));
    if (FAILED(result) || !factory) return nullptr;

    for (UINT index = 0;; ++index) {
        IDXGIAdapter1* adapter = nullptr;
        result = factory->EnumAdapters1(index, &adapter);
        if (result == DXGI_ERROR_NOT_FOUND) break;
        if (FAILED(result) || !adapter) break;

        DXGI_ADAPTER_DESC1 description;
        result = adapter->GetDesc1(&description);
        if (SUCCEEDED(result) &&
            description.AdapterLuid.LowPart == g_settings.adapter_luid_low &&
            description.AdapterLuid.HighPart == g_settings.adapter_luid_high) {
            g_selected_adapter = adapter;
            break;
        }
        adapter->Release();
    }

    factory->Release();
    return g_selected_adapter;
}

extern "C" const wchar_t* vk_engine_win32_audio_endpoint_id_v1(void) {
    return g_settings.audio_endpoint_id[0]
               ? g_settings.audio_endpoint_id : nullptr;
}

extern "C" uint32_t vk_engine_win32_presentation_filter_v1(void) {
    return g_settings.filter;
}

extern "C" int32_t vk_engine_win32_presentation_viewport_v1(
    int32_t source_width, int32_t source_height,
    int32_t output_width, int32_t output_height,
    int32_t* x_out, int32_t* y_out,
    int32_t* width_out, int32_t* height_out) {
    if (!x_out || !y_out || !width_out || !height_out) return 0;
    const auto scale_mode =
        static_cast<engine::render::PresentationScaleMode>(g_settings.scale_mode);
    const auto pixel_aspect =
        static_cast<engine::render::PresentationPixelAspect>(g_settings.pixel_aspect);
    const engine::render::IntegerPresentationLayout layout =
        engine::render::computePresentationLayout(
            source_width, source_height, output_width, output_height,
            scale_mode, pixel_aspect);
    if (!layout.valid()) return 0;
    *x_out = layout.x;
    *y_out = layout.y;
    *width_out = layout.width;
    *height_out = layout.height;
    return 1;
}
