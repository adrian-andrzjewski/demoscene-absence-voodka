# Freestanding single-call XZ/LZMA2 decoder used by the production asset path
# and the payload validation probe. Keep this target in its own directory so
# Debug-specific MSVC runtime checks can be disabled here without weakening
# checks for the rest of the project.
add_library(voodka_xz_decoder STATIC
    ../eos_replace/xz_decode.c
    ../eos_replace/xz_decoder_runtime.c
    ../eos_replace/xz_crc32_minimal.c
    "${CMAKE_SOURCE_DIR}/../modules/libxmp/src/depackers/xz_dec_lzma2.c"
    "${CMAKE_SOURCE_DIR}/../modules/libxmp/src/depackers/xz_dec_stream.c")
target_compile_definitions(voodka_xz_decoder PRIVATE VOODKA_XZ_MINIMAL=1)
target_include_directories(voodka_xz_decoder PRIVATE
    "${CMAKE_SOURCE_DIR}/../modules/libxmp/src/depackers"
    "${CMAKE_SOURCE_DIR}/../modules/libxmp/include")

if(MSVC)
    # This code supplies its own allocation and byte primitives. Do not emit a
    # CRT selection directive from either configuration.
    set_property(TARGET voodka_xz_decoder PROPERTY MSVC_RUNTIME_LIBRARY "")

    # Keep size optimization for non-Debug builds. Debug builds normally enable
    # /RTC1, which is incompatible with /O1 and adds CRT-only check references.
    # CMake 4+ with CMP0184 NEW can disable checks per target. CMake 3.24-3.31
    # stores /RTC1 in CMAKE_C_FLAGS_DEBUG, so shadow that variable only here.
    target_compile_options(voodka_xz_decoder PRIVATE
        "$<$<NOT:$<CONFIG:Debug>>:/O1>"
        /Oi- /GS- /Zl)
    if(POLICY CMP0184)
        cmake_policy(GET CMP0184 _voodka_cmp0184)
    else()
        set(_voodka_cmp0184 OLD)
    endif()
    if(_voodka_cmp0184 STREQUAL "NEW")
        set_property(TARGET voodka_xz_decoder PROPERTY MSVC_RUNTIME_CHECKS "")
    else()
        string(REGEX REPLACE "(^|[ \t])/RTC1([ \t]|$)" "\\1\\2"
            CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    endif()
endif()
