# Native Engine window lifecycle and message-dispatch provider. Keep this C++
# translation unit isolated so Debug runtime checks can be disabled for its
# freestanding exact-product closure without weakening other Debug targets.
# Launch preferences are Engine-owned, process-wide platform state consumed by
# the window, D3D11, and WASAPI providers. Keep the implementation freestanding
# so the no-CRT production image can use the same settings as the reference.
add_library(voodka_engine_platform_settings_win32 STATIC
    engine_platform_settings_win32.cpp)
target_include_directories(voodka_engine_platform_settings_win32 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_compile_definitions(voodka_engine_platform_settings_win32 PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(voodka_engine_platform_settings_win32 PUBLIC
    dxgi kernel32)
if(MSVC)
    set_property(TARGET voodka_engine_platform_settings_win32 PROPERTY
        MSVC_RUNTIME_LIBRARY "")
    target_compile_options(voodka_engine_platform_settings_win32 PRIVATE
        /W4 /GS- /Zl)
    if(POLICY CMP0184)
        cmake_policy(GET CMP0184 _voodka_settings_cmp0184)
    else()
        set(_voodka_settings_cmp0184 OLD)
    endif()
    if(_voodka_settings_cmp0184 STREQUAL "NEW")
        set_property(TARGET voodka_engine_platform_settings_win32 PROPERTY
            MSVC_RUNTIME_CHECKS "")
    endif()
endif()

add_library(voodka_engine_window_win32 STATIC engine_window_win32.cpp)
target_include_directories(voodka_engine_window_win32 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(voodka_engine_window_win32 PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(voodka_engine_window_win32 PUBLIC
    voodka_engine_platform_settings_win32 user32 gdi32 kernel32)

if(MSVC)
    # The exact executable uses /NODEFAULTLIB and has no CRT dependency.
    set_property(TARGET voodka_engine_window_win32 PROPERTY
        MSVC_RUNTIME_LIBRARY "")
    target_compile_options(voodka_engine_window_win32 PRIVATE
        /W4 /GS- /Zl)

    # CMake 4 exposes per-target runtime checks. Older CMake versions place
    # /RTC1 in CMAKE_CXX_FLAGS_DEBUG, so shadow that flag only in this isolated
    # directory rather than weakening diagnostics for the whole project.
    if(POLICY CMP0184)
        cmake_policy(GET CMP0184 _voodka_cmp0184)
    else()
        set(_voodka_cmp0184 OLD)
    endif()
    if(_voodka_cmp0184 STREQUAL "NEW")
        set_property(TARGET voodka_engine_window_win32 PROPERTY
            MSVC_RUNTIME_CHECKS "")
    else()
        string(REGEX REPLACE "(^|[ \t])/RTC1([ \t]|$)" "\\1\\2"
            CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    endif()
endif()

# Engine input/control state and timed Win32 event injection are separate from
# the window class/WndProc provider but share its freestanding build policy.
add_library(voodka_engine_input_win32 STATIC engine_input_win32.cpp)
target_include_directories(voodka_engine_input_win32 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(voodka_engine_input_win32 PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(voodka_engine_input_win32 PUBLIC kernel32 user32)

if(MSVC)
    set_property(TARGET voodka_engine_input_win32 PROPERTY
        MSVC_RUNTIME_LIBRARY "")
    target_compile_options(voodka_engine_input_win32 PRIVATE /W4 /GS- /Zl)

    if(POLICY CMP0184)
        cmake_policy(GET CMP0184 _voodka_cmp0184)
    else()
        set(_voodka_cmp0184 OLD)
    endif()
    if(_voodka_cmp0184 STREQUAL "NEW")
        set_property(TARGET voodka_engine_input_win32 PROPERTY
            MSVC_RUNTIME_CHECKS "")
    else()
        string(REGEX REPLACE "(^|[ \t])/RTC1([ \t]|$)" "\\1\\2"
            CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    endif()
endif()

# Stateless file operations are an independent Engine provider so diagnostics
# and Toolset viewers can consume file services without linking the demo audio
# or D3D platform archive.
add_library(voodka_engine_file_writer_win32 STATIC engine_file_writer.asm)
target_include_directories(voodka_engine_file_writer_win32
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE "${CMAKE_SOURCE_DIR}/engine/contracts")
target_link_libraries(voodka_engine_file_writer_win32 PUBLIC kernel32)

# Process-wide synchronized logging and generic unhandled-exception forwarding
# depend only on the file writer and kernel32. Products supply the filename,
# formatting, and exception callback.
add_library(voodka_engine_diagnostics_win32 STATIC
    engine_log_sink_win32.asm
    engine_crash_filter_win32.asm)
target_include_directories(voodka_engine_diagnostics_win32
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE "${CMAKE_SOURCE_DIR}/engine/contracts")
target_link_libraries(voodka_engine_diagnostics_win32 PUBLIC
    voodka_engine_file_writer_win32 kernel32)
