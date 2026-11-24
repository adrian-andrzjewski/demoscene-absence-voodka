# Demo-owned embedded asset routing. The generic transform remains in Engine.
add_library(voodka_demo_vpk1 STATIC vpk1_decode.c)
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
    else()
        string(REGEX REPLACE "(^|[ \t])/RTC1([ \t]|$)" "\\1\\2"
            CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    endif()
endif()
