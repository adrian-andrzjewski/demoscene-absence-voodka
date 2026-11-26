#ifndef VOODKA_ENGINE_PLATFORM_SETTINGS_WIN32_H
#define VOODKA_ENGINE_PLATFORM_SETTINGS_WIN32_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ENGINE_WIN32_PLATFORM_SETTINGS_ABI_VERSION_1 1u
#define ENGINE_WIN32_PLATFORM_SETTINGS_V1_SIZE 1132u

enum EngineWin32ScaleModeV1 {
    ENGINE_WIN32_SCALE_INTEGER_V1 = 0u,
    ENGINE_WIN32_SCALE_ASPECT_FIT_V1 = 1u,
    ENGINE_WIN32_SCALE_STRETCH_V1 = 2u,
};

enum EngineWin32FilterV1 {
    ENGINE_WIN32_FILTER_NEAREST_V1 = 0u,
    ENGINE_WIN32_FILTER_BILINEAR_V1 = 1u,
};

enum EngineWin32PixelAspectV1 {
    ENGINE_WIN32_PIXEL_ASPECT_SQUARE_V1 = 0u,
    ENGINE_WIN32_PIXEL_ASPECT_DOS_VGA_V1 = 1u,
};

enum EngineWin32DisplayModeV1 {
    ENGINE_WIN32_DISPLAY_WINDOWED_V1 = 0u,
    ENGINE_WIN32_DISPLAY_FULLSCREEN_V1 = 1u,
};

enum EngineWin32PlatformSettingsFlagsV1 {
    ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1 = 1u << 0,
};

typedef struct EngineWin32PlatformSettingsV1 {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t flags;
    uint32_t scale_mode;
    uint32_t filter;
    uint32_t pixel_aspect;
    uint32_t display_mode;
    uint32_t display_width;
    uint32_t display_height;
    uint32_t adapter_luid_low;
    int32_t adapter_luid_high;
    wchar_t monitor_device_name[32];
    wchar_t audio_endpoint_id[512];
} EngineWin32PlatformSettingsV1;

int32_t vk_engine_win32_platform_settings_set_v1(
    const EngineWin32PlatformSettingsV1* settings);
int32_t vk_engine_win32_platform_settings_get_v1(
    EngineWin32PlatformSettingsV1* settings_out);

/* The returned adapter and endpoint identifier are borrowed for process life.
 * A null adapter or empty endpoint selects the Windows system default. */
void* vk_engine_win32_selected_adapter_v1(void);
const wchar_t* vk_engine_win32_audio_endpoint_id_v1(void);
uint32_t vk_engine_win32_presentation_filter_v1(void);
int32_t vk_engine_win32_presentation_viewport_v1(
    int32_t source_width, int32_t source_height,
    int32_t output_width, int32_t output_height,
    int32_t* x_out, int32_t* y_out,
    int32_t* width_out, int32_t* height_out);

#ifdef __cplusplus
}

static_assert(sizeof(EngineWin32PlatformSettingsV1) ==
                  ENGINE_WIN32_PLATFORM_SETTINGS_V1_SIZE,
              "Engine Win32 platform settings V1 size changed");
static_assert(offsetof(EngineWin32PlatformSettingsV1, monitor_device_name) == 44,
              "Engine Win32 monitor name offset changed");
static_assert(offsetof(EngineWin32PlatformSettingsV1, audio_endpoint_id) == 108,
              "Engine Win32 endpoint id offset changed");
#endif

#endif
