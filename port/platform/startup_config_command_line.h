#ifndef VOODKA_STARTUP_CONFIG_COMMAND_LINE_H
#define VOODKA_STARTUP_CONFIG_COMMAND_LINE_H

#include <stddef.h>

namespace voodka::startup {

// Build the configured reference launch command while preserving user options.
// Startup-only switches are removed so the child does not reopen the dialog.
bool buildReferenceLaunchCommandLineV1(
    const wchar_t* application, const wchar_t* current_command_line,
    wchar_t* output, size_t output_capacity);

} // namespace voodka::startup

#endif
