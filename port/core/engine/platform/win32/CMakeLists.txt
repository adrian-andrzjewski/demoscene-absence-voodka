# Native Engine window lifecycle and message-dispatch provider. Keep this C++
# translation unit isolated so Debug runtime checks can be disabled for its
# freestanding exact-product closure without weakening other Debug targets.
add_library(voodka_engine_window_win32 STATIC engine_window_win32.cpp)
target_include_directories(voodka_engine_window_win32 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(voodka_engine_window_win32 PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(voodka_engine_window_win32 PUBLIC
    user32 gdi32 kernel32)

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
