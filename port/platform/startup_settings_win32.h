#ifndef VOODKA_STARTUP_SETTINGS_WIN32_H
#define VOODKA_STARTUP_SETTINGS_WIN32_H

#include "startup_config_win32.h"

#include <stddef.h>

namespace voodka {
namespace platform {
namespace startup {

constexpr uint32_t kDefaultWindowWidth = 1280;
constexpr uint32_t kDefaultWindowHeight = 800;

void zeroBytes(void* destination, size_t count);
void initializeConfig(VoodkaStartupConfigV1* config, uint32_t targetKind);
void loadSettings(VoodkaStartupConfigV1* config, uint32_t targetKind);
void saveSettings(const VoodkaStartupConfigV1* config);

} // namespace startup
} // namespace platform
} // namespace voodka

#endif
