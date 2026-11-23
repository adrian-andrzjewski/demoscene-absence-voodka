# platform/CMakeLists.txt - NASM production platform and C++ reference layer.

set(VOODKA_PLATFORM_COMMON_SOURCES
    audio_controller.asm
    audio_lifecycle.asm
    audio_lookup.asm
    audio_seek_controller.asm
    audio_seek.asm
    audio_runtime_state.asm
    audio_sync.asm
    audio_workers.asm
)

set(VOODKA_PLATFORM_SOURCES
    ${VOODKA_PLATFORM_COMMON_SOURCES}
    voodka_product_entry.asm
    bridge_arena.asm
    bridge_pause.asm
    bridge_progress.asm
    bridge_application.asm
    timer.asm
    audio_dispatch.asm
    win32_platform_abi.asm
    bridge_services.asm
    bridge_timing_audio.asm
    bridge_file_input.asm
    bridge_shutdown.asm
    bridge_log.asm
    p4_raster.asm
    win32_d3d_dispatch.asm
    ../core/engine/enhanced_renderer_stub.asm
)

set_source_files_properties(p4_raster.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../core/engine/scanline_setup.inc")

# The shipped platform is deliberately assembly-only. Keep this invariant at
# configure time so an accidental C/C++ source addition cannot silently put
# runtime, STL, exception, or CRT code back into the platform target. The
# separately linked freestanding XZ decoder is the sole C code in VOODKA.exe.
foreach(_voodka_production_source IN LISTS VOODKA_PLATFORM_SOURCES)
    if(_voodka_production_source MATCHES "\\.(c|cc|cpp|cxx)$")
        message(FATAL_ERROR
            "VOODKA platform target must remain assembly-only: ${_voodka_production_source}")
    endif()
endforeach()

set(VOODKA_REFERENCE_SOURCES
    app.cpp
    log.cpp
    timeline.cpp
    timer.cpp
    arena.cpp
    input.cpp
    pause.cpp
    progress.cpp
    bridge.cpp
    enhanced_renderer.cpp
    enhanced_geometry_math.cpp
    aa_post_filter.cpp
    render_resource_adapter.cpp
    scene_pass_plan.cpp
    scene_mesh_plan.cpp
    projected_scene_profile.cpp
    scene_indexed_compatibility_profile.cpp
    enhanced_renderer_avx2.cpp
    ${VOODKA_PLATFORM_COMMON_SOURCES}
    d3d11_present.cpp
    audio.cpp
)

add_executable(VOODKA WIN32 ${VOODKA_PLATFORM_SOURCES})
set_target_properties(VOODKA PROPERTIES LINKER_LANGUAGE ASM_NASM)
target_link_options(VOODKA PRIVATE
    "/ENTRY:asm_voodka_process_entry"
    "/NODEFAULTLIB"
    "/SUBSYSTEM:WINDOWS")

function(configure_voodka_platform_target target)
target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/tools/validate")
target_include_directories(${target} PRIVATE "${CMAKE_BINARY_DIR}/generated")
target_link_libraries(${target} PRIVATE
    voodka_demo_voodka
    voodka_engine_win32)

if(MSVC)
    # Keep C++ warning flags off NASM sources.  CMake otherwise appends /W4
    # to the NASM command line, where it is parsed as another input file.
    target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4>)
    target_compile_options(${target} PRIVATE
        ${VOODKA_DEBUG_TITLE_ASM_OPTION})
    target_compile_definitions(${target} PRIVATE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        # This is intentionally a positive Debug-only opt-in.  All other
        # configurations, including Release, compile the production title.
        ${VOODKA_DEBUG_TITLE_DEFINITION})
endif()

# Win32 subsystem + link libs
set_target_properties(${target} PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/.."
)
target_link_libraries(${target} PRIVATE
    d3d11 d3dcompiler dxgi
    winmm ole32 oleaut32 uuid avrt kernel32 user32 gdi32
)

# Ensure the canonical payloads are generated before assembling the app.
# They are linked into VOODKA.exe; no runtime data is staged beside it.
add_dependencies(${target} voodka_data)
add_dependencies(${target} voodka_embedded_payloads)
endfunction()

configure_voodka_platform_target(VOODKA)
target_compile_definitions(VOODKA PRIVATE VOODKA_ASSEMBLY_PLATFORM=1)

# Non-shipped behavioral oracle. This target is intentionally separate from
# VOODKA so C++, the CRT, and libxmp cannot enter the production graph.
add_executable(VOODKA_REFERENCE WIN32 ${VOODKA_REFERENCE_SOURCES})
configure_voodka_platform_target(VOODKA_REFERENCE)
target_compile_definitions(VOODKA_REFERENCE PRIVATE
    VOODKA_REFERENCE_BUILD=1 VOODKA_ENHANCED_RENDERER_BENCHMARKING=1)
target_link_libraries(VOODKA_REFERENCE PRIVATE xmp_static)

# ---- VIRTUAL viewer (standalone VR-engine test shell) -----------------------
add_executable(VIRTUAL WIN32 virtual_main.cpp arena.cpp log.cpp)
target_include_directories(VIRTUAL PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../core/inc")
target_link_libraries(VIRTUAL PRIVATE loader_core_objects)
if(MSVC)
    target_compile_options(VIRTUAL PRIVATE /W4)
    target_compile_definitions(VIRTUAL PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
target_link_libraries(VIRTUAL PRIVATE user32)
add_dependencies(VIRTUAL voodka_world)
add_custom_command(TARGET VIRTUAL POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${VOODKA_WORLD}"
            "$<TARGET_FILE_DIR:VIRTUAL>/data/world"
)
add_test(NAME virtual.load COMMAND VIRTUAL --check)
set_property(TEST virtual.load APPEND PROPERTY LABELS "integration")
