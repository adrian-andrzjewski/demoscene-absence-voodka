// engine_platform_settings_probe.cpp - Engine.Win32 presentation policy ABI.

#include "engine_platform_settings_win32.h"

#include <cstdio>

namespace {

bool expect(bool condition, const char* label) {
    if (condition) return true;
    std::fprintf(stderr, "engine platform settings: %s failed\n", label);
    return false;
}

bool expect_viewport(uint32_t scale, uint32_t pixel_aspect,
                     int32_t output_width, int32_t output_height,
                     int32_t expected_x, int32_t expected_y,
                     int32_t expected_width, int32_t expected_height,
                     const char* label) {
    EngineWin32PlatformSettingsV1 settings{};
    settings.struct_size = sizeof(settings);
    settings.abi_version = ENGINE_WIN32_PLATFORM_SETTINGS_ABI_VERSION_1;
    settings.flags = ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1;
    settings.scale_mode = scale;
    settings.filter = ENGINE_WIN32_FILTER_NEAREST_V1;
    settings.pixel_aspect = pixel_aspect;
    settings.display_mode = ENGINE_WIN32_DISPLAY_WINDOWED_V1;
    settings.display_width = static_cast<uint32_t>(output_width);
    settings.display_height = static_cast<uint32_t>(output_height);
    if (!vk_engine_win32_platform_settings_set_v1(&settings)) return false;

    int32_t x = -1, y = -1, width = -1, height = -1;
    const bool got_layout = vk_engine_win32_presentation_viewport_v1(
        320, 200, output_width, output_height,
        &x, &y, &width, &height) != 0;
    if (got_layout && x == expected_x && y == expected_y &&
        width == expected_width && height == expected_height)
        return true;
    std::fprintf(stderr,
                 "%s: got {%d,%d %dx%d}, expected {%d,%d %dx%d}\n",
                 label, x, y, width, height, expected_x, expected_y,
                 expected_width, expected_height);
    return false;
}

} // namespace

int main() {
    bool ok = true;
    EngineWin32PlatformSettingsV1 settings{};
    settings.struct_size = sizeof(settings);
    settings.abi_version = ENGINE_WIN32_PLATFORM_SETTINGS_ABI_VERSION_1;
    settings.flags = ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1;
    settings.scale_mode = ENGINE_WIN32_SCALE_INTEGER_V1;
    settings.filter = ENGINE_WIN32_FILTER_NEAREST_V1;
    settings.pixel_aspect = ENGINE_WIN32_PIXEL_ASPECT_SQUARE_V1;
    settings.display_mode = ENGINE_WIN32_DISPLAY_WINDOWED_V1;
    settings.display_width = 1280;
    settings.display_height = 800;
    ok &= expect(vk_engine_win32_platform_settings_set_v1(&settings) != 0,
                 "valid settings accepted");

    EngineWin32PlatformSettingsV1 readback{};
    readback.struct_size = sizeof(readback);
    ok &= expect(vk_engine_win32_platform_settings_get_v1(&readback) != 0,
                 "settings readback");
    ok &= expect(readback.scale_mode == ENGINE_WIN32_SCALE_INTEGER_V1 &&
                     readback.filter == ENGINE_WIN32_FILTER_NEAREST_V1 &&
                     readback.display_width == 1280 &&
                     readback.display_height == 800,
                 "settings values preserved");
    ok &= expect(vk_engine_win32_selected_adapter_v1() == nullptr,
                 "system default graphics device");
    ok &= expect(vk_engine_win32_audio_endpoint_id_v1() == nullptr,
                 "system default audio device");

    settings.scale_mode = 99;
    ok &= expect(vk_engine_win32_platform_settings_set_v1(&settings) == 0,
                 "invalid scale mode rejected");
    readback = {};
    readback.struct_size = sizeof(readback);
    ok &= expect(vk_engine_win32_platform_settings_get_v1(&readback) != 0 &&
                     readback.scale_mode == ENGINE_WIN32_SCALE_INTEGER_V1,
                 "invalid update leaves settings intact");

    settings.scale_mode = ENGINE_WIN32_SCALE_INTEGER_V1;
    settings.flags = 2u;
    ok &= expect(vk_engine_win32_platform_settings_set_v1(&settings) == 0,
                 "unknown settings flags rejected");
    readback = {};
    readback.struct_size = sizeof(readback);
    ok &= expect(vk_engine_win32_platform_settings_get_v1(&readback) != 0 &&
                     readback.flags == ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1,
                 "unknown flag rejection leaves settings intact");

    ok &= expect_viewport(ENGINE_WIN32_SCALE_INTEGER_V1,
                          ENGINE_WIN32_PIXEL_ASPECT_SQUARE_V1,
                          1280, 800, 0, 0, 1280, 800,
                          "integer square viewport");
    ok &= expect_viewport(ENGINE_WIN32_SCALE_ASPECT_FIT_V1,
                          ENGINE_WIN32_PIXEL_ASPECT_DOS_VGA_V1,
                          1920, 1080, 240, 0, 1440, 1080,
                          "DOS VGA aspect fit viewport");
    ok &= expect_viewport(ENGINE_WIN32_SCALE_STRETCH_V1,
                          ENGINE_WIN32_PIXEL_ASPECT_DOS_VGA_V1,
                          1024, 768, 0, 0, 1024, 768,
                          "stretch viewport");
    return ok ? 0 : 1;
}
