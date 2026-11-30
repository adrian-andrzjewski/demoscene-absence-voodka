# platform/CMakeLists.txt - NASM production platform and C++ reference layer.

set(VOODKA_PLATFORM_SOURCES
    voodka_product_entry.asm
    ../demo/voodka/compatibility/enhanced_renderer_stub.asm
)

# The shipped platform entry/root is deliberately assembly-only. Engine.Win32
# may contribute freestanding C++ platform providers; keep every C/C++ object
# in VOODKA.exe free of runtime, STL, exception, and CRT dependencies. The C
# objects are the Engine.XZ transform and Demo.Content VPK1 adapter.
foreach(_voodka_production_source IN LISTS VOODKA_PLATFORM_SOURCES)
    if(_voodka_production_source MATCHES "\\.(c|cc|cpp|cxx)$")
        message(FATAL_ERROR
            "VOODKA platform target must remain assembly-only: ${_voodka_production_source}")
    endif()
endforeach()

set(VOODKA_REFERENCE_ENTRY_SOURCES
    app.cpp
)

set(VOODKA_APP_ICON_RESOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/voodka_app_icon.rc")
set(VOODKA_APP_ICON_FILE
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/voodka_app.ico")
set(VOODKA_APP_ICON_HEADER
    "${CMAKE_CURRENT_SOURCE_DIR}/../engine/platform/win32/engine_window_resource.h")
set_source_files_properties("${VOODKA_APP_ICON_RESOURCE}" PROPERTIES
    OBJECT_DEPENDS
        "${VOODKA_APP_ICON_FILE};${VOODKA_APP_ICON_HEADER};${CMAKE_CURRENT_SOURCE_DIR}/startup_config_resource.h;${CMAKE_CURRENT_SOURCE_DIR}/startup_config_resource.rcinc")

# Native pre-launch configuration dialog and user settings. This provider is
# freestanding too, preserving the classic executable's no-CRT contract.
add_library(voodka_startup_config_win32 STATIC
    startup_config_win32.cpp
    startup_settings_win32.cpp)
target_include_directories(voodka_startup_config_win32 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32")
target_compile_definitions(voodka_startup_config_win32 PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(voodka_startup_config_win32 PUBLIC
    voodka_engine_platform_settings_win32 dxgi ole32 shell32 user32 gdi32 kernel32)
if(MSVC)
    set_property(TARGET voodka_startup_config_win32 PROPERTY
        MSVC_RUNTIME_LIBRARY "")
    target_compile_options(voodka_startup_config_win32 PRIVATE
        /W4 /GS- /Zl)
    if(POLICY CMP0184)
        cmake_policy(GET CMP0184 _voodka_startup_cmp0184)
    else()
        set(_voodka_startup_cmp0184 OLD)
    endif()
    if(_voodka_startup_cmp0184 STREQUAL "NEW")
        set_property(TARGET voodka_startup_config_win32 PROPERTY
            MSVC_RUNTIME_CHECKS "")
    else()
        # CMake versions before CMP0184 encode Debug runtime checks in the
        # directory-wide flags. Remove them in this isolated product-support
        # directory so this no-CRT target does not gain runtime-check helpers.
        string(REGEX REPLACE "(^|[ \t])/RTC1([ \t]|$)" "\\1\\2"
            CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    endif()
endif()

set(VOODKA_REFERENCE_SOURCES
    log.cpp
    ../demo/voodka/compatibility/demo_logging_reference.cpp
    ../demo/voodka/compatibility/demo_crash_report_reference.cpp
    ../demo/voodka/timeline/timeline.cpp
    ../demo/voodka/timeline/timer_reference.cpp
    ../demo/voodka/content/archive_reference.cpp
    ../demo/voodka/content/vodka_archive_view.cpp
    ../demo/voodka/compatibility/demo_input_reference.cpp
    ../demo/voodka/compatibility/demo_pause_reference.cpp
    ../demo/voodka/compatibility/demo_automation_reference.cpp
    ../demo/voodka/timeline/progress.cpp
    ../demo/voodka/compatibility/demo_compatibility_reference.cpp
    bridge.cpp
    enhanced_renderer.cpp
    enhanced_lighting_contract.cpp
    enhanced_shadow_map.cpp
    enhanced_generated_mip_builder.cpp
    enhanced_scene_frame_contract.cpp
    enhanced_palette_quantizer.cpp
    enhanced_generated_mip_cache.cpp
    enhanced_perspective_math.cpp
    enhanced_contract_validation.cpp
    enhanced_frame_budget.cpp
    enhanced_filter_dispatch.cpp
    enhanced_tile_executor.cpp
    water_renderer.cpp
    ../engine/core/water/water_sampler.cpp
    ../engine/core/water/water_shading.cpp
    ../engine/core/water/water_reflection.cpp
    ../engine/core/water/water_caustics.cpp
    ../engine/core/water/water_underwater.cpp
    ../demo/voodka/reference/water_scene_profiles.cpp
    ../demo/voodka/reference/scene_geometry_policy.cpp
    aa_post_filter.cpp
    render_resource_adapter.cpp
    ../demo/voodka/reference/scene_pass_plan.cpp
    ../demo/voodka/reference/scene_mesh_plan.cpp
    ../demo/voodka/reference/projected_scene_profile.cpp
    ../demo/voodka/reference/scene_lighting_profiles.cpp
    ../demo/voodka/reference/scene_indexed_compatibility_profile.cpp
    ../demo/voodka/reference/water_scene_submit.cpp
    enhanced_renderer_avx2.cpp
    ../demo/voodka/reference/d3d11_presenter_coordinator.cpp
    ../demo/voodka/reference/audio_native.cpp
)

# The reference executable owns only its entry/composition root. Host services,
# enhanced rendering, and reference-only scene policy live in this archive; it
# declares the Engine libraries its implementation directly consumes, while the
# product root composes the remaining Demo and Engine dependencies.
add_library(voodka_demo_reference STATIC ${VOODKA_REFERENCE_SOURCES})
target_include_directories(voodka_demo_reference PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_SOURCE_DIR}/demo/voodka/reference"
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline"
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/engine/core/water"
    "${CMAKE_SOURCE_DIR}/engine/core/water"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/engine/core/memory"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32"
    "${CMAKE_BINARY_DIR}/generated")
target_compile_definitions(voodka_demo_reference PRIVATE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    VOODKA_REFERENCE_BUILD=1
    VOODKA_ENHANCED_RENDERER_BENCHMARKING=1
    ${VOODKA_DEBUG_TITLE_DEFINITION})
voodka_enable_repo_root_fallback(voodka_demo_reference)
if(MSVC)
    target_compile_options(voodka_demo_reference PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:/W4>)
endif()
target_link_libraries(voodka_demo_reference PRIVATE
    voodka_engine_asset_views
    voodka_engine_render
    voodka_engine_render_geometry
    voodka_enhanced_lighting_contract
    voodka_engine_win32
    voodka_engine_diagnostics_win32)

add_executable(VOODKA WIN32 ${VOODKA_PLATFORM_SOURCES})
target_sources(VOODKA PRIVATE "${VOODKA_APP_ICON_RESOURCE}")
set_target_properties(VOODKA PROPERTIES LINKER_LANGUAGE ASM_NASM)
target_link_options(VOODKA PRIVATE
    "/ENTRY:asm_voodka_process_entry"
    "/NODEFAULTLIB"
    "/SUBSYSTEM:WINDOWS"
    "/MAP:${CMAKE_BINARY_DIR}/VOODKA-$<CONFIG>.map")

function(configure_voodka_platform_target target)
target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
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
target_link_libraries(VOODKA PRIVATE voodka_startup_config_win32)
target_link_libraries(VOODKA PRIVATE voodka_demo_vpk1)
target_link_libraries(VOODKA PRIVATE voodka_engine_memory_win32_exact)
target_compile_definitions(VOODKA PRIVATE VOODKA_ASSEMBLY_PLATFORM=1)

# Non-shipped enhanced-renderer host. This target is intentionally separate
# from VOODKA; both products share the project-owned tracker audio service.
add_executable(VOODKA_REFERENCE WIN32 ${VOODKA_REFERENCE_ENTRY_SOURCES})
target_sources(VOODKA_REFERENCE PRIVATE "${VOODKA_APP_ICON_RESOURCE}")
target_link_options(VOODKA_REFERENCE PRIVATE
    "/MAP:${CMAKE_BINARY_DIR}/VOODKA_REFERENCE-$<CONFIG>.map")
target_link_libraries(VOODKA_REFERENCE PRIVATE
    voodka_demo_reference
    voodka_engine_memory_win32_reference
    voodka_engine_d3d11_presenter_win32)
target_include_directories(VOODKA_REFERENCE PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32")
configure_voodka_platform_target(VOODKA_REFERENCE)
target_link_libraries(VOODKA_REFERENCE PRIVATE voodka_startup_config_win32)
target_link_libraries(VOODKA_REFERENCE PRIVATE voodka_demo_vpk1)
voodka_enable_repo_root_fallback(VOODKA_REFERENCE)
target_compile_definitions(VOODKA_REFERENCE PRIVATE
    VOODKA_REFERENCE_BUILD=1 VOODKA_ENHANCED_RENDERER_BENCHMARKING=1)
add_custom_command(TARGET VOODKA_REFERENCE POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "$<TARGET_FILE_DIR:VOODKA_REFERENCE>/data"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${VOODKA_DAT}"
            "$<TARGET_FILE_DIR:VOODKA_REFERENCE>/data/vodka.dat"
    COMMENT "Staging the reference archive beside VOODKA_REFERENCE"
    VERBATIM)

# ---- VIRTUAL viewer (standalone VR-engine test shell) -----------------------
add_executable(VIRTUAL WIN32 virtual_main.cpp log.cpp)
target_link_options(VIRTUAL PRIVATE
    "/MAP:${CMAKE_BINARY_DIR}/VIRTUAL-$<CONFIG>.map")
target_include_directories(VIRTUAL PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32")
target_link_libraries(VIRTUAL PRIVATE
    voodka_toolset_world_archive
    voodka_engine_asset_views
    voodka_engine_diagnostics_win32)
if(MSVC)
    target_compile_options(VIRTUAL PRIVATE /W4)
    target_compile_definitions(VIRTUAL PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
voodka_enable_repo_root_fallback(VIRTUAL)
target_link_libraries(VIRTUAL PRIVATE user32)
add_dependencies(VIRTUAL voodka_world)
add_custom_command(TARGET VIRTUAL POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:VIRTUAL>/data"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${VOODKA_WORLD}"
            "$<TARGET_FILE_DIR:VIRTUAL>/data/world"
    VERBATIM
)
add_test(NAME virtual.load COMMAND VIRTUAL --check)
set_property(TEST virtual.load APPEND PROPERTY LABELS "integration;area-viewers")
