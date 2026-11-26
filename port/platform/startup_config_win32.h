#ifndef VOODKA_STARTUP_CONFIG_WIN32_H
#define VOODKA_STARTUP_CONFIG_WIN32_H

#include <stdint.h>

#include "../engine/platform/win32/engine_platform_settings_win32.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VOODKA_STARTUP_CONFIG_ABI_VERSION_1 1u

enum VoodkaStartupRendererV1 {
    VOODKA_STARTUP_RENDERER_CLASSIC_V1 = 0u,
    VOODKA_STARTUP_RENDERER_ENHANCED_V1 = 1u,
};

enum VoodkaStartupTargetV1 {
    VOODKA_STARTUP_TARGET_CLASSIC_EXE_V1 = 0u,
    VOODKA_STARTUP_TARGET_REFERENCE_EXE_V1 = 1u,
};

enum VoodkaStartupResultV1 {
    VOODKA_STARTUP_RESULT_CANCEL_V1 = 0,
    VOODKA_STARTUP_RESULT_RUN_V1 = 1,
    VOODKA_STARTUP_RESULT_CHILD_STARTED_V1 = 2,
    VOODKA_STARTUP_RESULT_ERROR_V1 = -1,
};

typedef struct VoodkaStartupConfigV1 {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t renderer;
    uint32_t reserved;
    EngineWin32PlatformSettingsV1 platform;
} VoodkaStartupConfigV1;

int32_t vk_voodka_startup_configure_v1(void* instance,
                                       uint32_t target_kind);
uint32_t vk_voodka_startup_renderer_v1(void);
int32_t vk_voodka_startup_get_config_v1(VoodkaStartupConfigV1* config_out);

#ifdef __cplusplus
}

static_assert(sizeof(VoodkaStartupConfigV1) == 1148,
              "VoodkaStartupConfigV1 ABI size changed");
#endif

#endif
