# Demo-owned embedded asset routing. The generic transform remains in Engine.
add_library(voodka_demo_vpk1 STATIC
    vpk1_decode.c
    embedded_audio_module.cpp)
target_include_directories(voodka_demo_vpk1 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(voodka_demo_vpk1 PUBLIC voodka_engine_xz)

if(MSVC)
    # This adapter is part of shipped VOODKA.exe. Keep compiler-generated CRT
    # and security-cookie references out of its freestanding C object.
    set_property(TARGET voodka_demo_vpk1 PROPERTY MSVC_RUNTIME_LIBRARY "")
    target_compile_options(voodka_demo_vpk1 PRIVATE /Oi- /GS- /Zl)
    if(POLICY CMP0184)
        cmake_policy(GET CMP0184 _voodka_cmp0184)
    else()
        set(_voodka_cmp0184 OLD)
    endif()
    if(_voodka_cmp0184 STREQUAL "NEW")
        set_property(TARGET voodka_demo_vpk1 PROPERTY MSVC_RUNTIME_CHECKS "")
    endif()
    # The target now contains both C and C++ objects. Visual Studio can still
    # materialize /RTC1 as BasicRuntimeChecks from the directory-wide Debug
    # flags despite the target property, so remove it in this subdirectory's
    # scope for both languages. The production archive must remain CRT-free.
    string(REGEX REPLACE "(^|[ \t])/RTC1([ \t]|$)" "\\1\\2"
        CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    string(REGEX REPLACE "(^|[ \t])/RTC1([ \t]|$)" "\\1\\2"
        CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
endif()
