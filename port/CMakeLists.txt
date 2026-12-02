cmake_minimum_required(VERSION 3.24)

# =============================================================================
# VOODKA - native Windows x64 port of the 1990s Absence demoscene demo.
# The shipped demo is a no-CRT NASM x64 image plus bounded freestanding C/C++
# providers; C++ runtime policy stays in the reference and tool hosts.
# =============================================================================

project(VOODKA LANGUAGES C CXX ASM_NASM)

# The Windows x64 calling-convention contract is shared by Engine, Demo,
# platform, and Toolset assembly units. Keep its include path explicit as an
# Engine-owned cross-language contract.
add_compile_options("$<$<COMPILE_LANGUAGE:ASM_NASM>:-I${CMAKE_SOURCE_DIR}/engine/contracts/>")

# Host-sensitive timing runs stay opt-in and outside the unit/integration
# suites. They are registered with the dedicated `performance` CTest label.
option(VOODKA_REGISTER_PERFORMANCE_TESTS
       "Register host-sensitive renderer benchmarks as CTest tests" OFF)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build-selected window-title policy shared by the production ASM image and
# the non-shipped reference executable. Release is the implicit default; only
# Debug opts into runtime scene information.
set(VOODKA_DEBUG_TITLE_DEFINITION
    "$<$<CONFIG:Debug>:VOODKA_DEBUG_TITLE=1>")
set(VOODKA_DEBUG_TITLE_ASM_OPTION
    "$<$<AND:$<CONFIG:Debug>,$<COMPILE_LANGUAGE:ASM_NASM>>:-dVOODKA_DEBUG_TITLE=1>")

# Tests are registered throughout this file; enable before the first add_test.
enable_testing()

# Repo root at configure time: used only for reference data and host-side
# cross-check tests. The shipped VOODKA.exe embeds all runtime payloads and
# never needs this path on another machine.
get_filename_component(VOODKA_REPO_ROOT "${CMAKE_SOURCE_DIR}/.." ABSOLUTE)

# Add the checkout fallback only to reference, viewer, and validation targets
# whose sources actually resolve files from the working tree. Keep the path out
# of Engine and the shipped image's compile environments.
function(voodka_enable_repo_root_fallback target)
    target_compile_definitions(${target} PRIVATE
        "VOODKA_REPO_ROOT=\"${VOODKA_REPO_ROOT}\"")
endfunction()

if(NOT WIN32)
    message(FATAL_ERROR "VOODKA port currently targets Windows only (Win32 x64).")
endif()

enable_language(RC)

# ---- vendored toolchain -----------------------------------------------------
set(VOODKA_NASM_BIN "${CMAKE_SOURCE_DIR}/../modules/nasm/nasm.exe")
if(EXISTS "${VOODKA_NASM_BIN}")
    set(CMAKE_ASM_NASM_COMPILER "${VOODKA_NASM_BIN}")
else()
    set(CMAKE_ASM_NASM_COMPILER "nasm" CACHE FILEPATH "NASM executable")
endif()

# ---- output layout ----------------------------------------------------------
# Keep every artifact under this CMake binary tree. The explicit $<CONFIG>
# component prevents multi-config generators from appending a second shared
# output location and isolates Debug/Release as well as independent build trees.
set(VOODKA_CONFIG_OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${VOODKA_CONFIG_OUTPUT_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${VOODKA_CONFIG_OUTPUT_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${VOODKA_CONFIG_OUTPUT_DIR}")

# ---- data asset generation and single-codec embedding -----------------------
set(VOODKA_DANE "${CMAKE_SOURCE_DIR}/../demoscene-absence-voodka-master/CODE/LINKER/DANE")
set(VOODKA_DANE_REF "${CMAKE_SOURCE_DIR}/../reference/source/demoscene-absence-voodka-master/CODE/LINKER/DANE")
set(VOODKA_MANIFEST "${CMAKE_SOURCE_DIR}/../demoscene-absence-voodka-master/CODE/LINKER/VODKA.TXT")
set(VOODKA_DATA_DIR "${CMAKE_BINARY_DIR}/data")
set(VOODKA_DAT "${VOODKA_DATA_DIR}/vodka.dat")
set(VOODKA_MOD "${VOODKA_REPO_ROOT}/music/amnezja2.mod")

# Resolve manifest-listed files at configure time so build tools can schedule
# archive regeneration when a payload changes. The manifest format starts
# with a count; WORLD.TXT also has one non-input output-name line after it.
function(voodka_manifest_inputs output_var manifest base_directory skip_after_count strip_dane_prefix)
    file(STRINGS "${manifest}" _manifest_lines)
    if(NOT _manifest_lines)
        message(FATAL_ERROR "Asset manifest is missing or empty: ${manifest}")
    endif()
    list(POP_FRONT _manifest_lines _declared_count)
    if(NOT _declared_count MATCHES "^[0-9]+$")
        message(FATAL_ERROR "Asset manifest has an invalid entry count: ${manifest}")
    endif()
    if(skip_after_count GREATER 0)
        list(SUBLIST _manifest_lines ${skip_after_count} -1 _manifest_lines)
    endif()
    list(LENGTH _manifest_lines _actual_count)
    if(NOT "${_actual_count}" STREQUAL "${_declared_count}")
        message(FATAL_ERROR
            "Asset manifest ${manifest} declares ${_declared_count} inputs but lists ${_actual_count}")
    endif()

    set(_resolved_inputs)
    foreach(_entry IN LISTS _manifest_lines)
        string(STRIP "${_entry}" _entry)
        string(REPLACE "\\" "/" _entry "${_entry}")
        if(strip_dane_prefix)
            if(NOT _entry MATCHES "^[Dd][Aa][Nn][Ee]/[^/]+$")
                message(FATAL_ERROR
                    "VODKA.TXT entry must be a file under its DANE directory: ${_entry}")
            endif()
            string(REGEX REPLACE "^[Dd][Aa][Nn][Ee]/" "" _entry "${_entry}")
        elseif(_entry MATCHES "(^/|^[A-Za-z]:|(^|/)\.\.(/|$))")
            message(FATAL_ERROR "Asset manifest input must be relative: ${_entry}")
        endif()

        set(_input "${base_directory}/${_entry}")
        if(NOT EXISTS "${_input}")
            message(FATAL_ERROR "Asset manifest input does not exist: ${_input}")
        endif()
        list(APPEND _resolved_inputs "${_input}")
    endforeach()
    set("${output_var}" "${_resolved_inputs}" PARENT_SCOPE)
endfunction()

set(VOODKA_ASSET_IDS_SCRIPT "${CMAKE_SOURCE_DIR}/tools/vodka_pack/vodka_asset_ids.cmake")
set(VOODKA_ASSET_IDS "${CMAKE_BINARY_DIR}/generated/vodka_asset_ids.inc")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${VOODKA_MANIFEST}"
    "${VOODKA_ASSET_IDS_SCRIPT}")
voodka_manifest_inputs(VOODKA_DANE_INPUTS "${VOODKA_MANIFEST}" "${VOODKA_DANE}" 0 TRUE)

# Python is needed only to generate the compressed runtime payload. Keep it
# optional at configure time so Engine, Toolset, and viewer-only builds do not
# acquire an unrelated runtime-packaging prerequisite. Python-driven tests are
# registered only when an interpreter is available.
find_package(Python3 COMPONENTS Interpreter QUIET)
set(VOODKA_COMPRESSOR "${CMAKE_SOURCE_DIR}/tools/compress_assets.py")
set(VOODKA_PAYLOAD "${CMAKE_BINARY_DIR}/generated/voodka_payload.bin")
set(VOODKA_PAYLOAD_SIZES "${CMAKE_BINARY_DIR}/generated/voodka_payload_sizes.inc")
file(TO_CMAKE_PATH "${VOODKA_PAYLOAD}" VOODKA_PAYLOAD_NASM)
file(TO_CMAKE_PATH "${VOODKA_PAYLOAD_SIZES}" VOODKA_PAYLOAD_SIZES_NASM)
set(VOODKA_EMBEDDED_ASM "${CMAKE_BINARY_DIR}/generated/embedded_runtime.asm")
configure_file(
    "${CMAKE_SOURCE_DIR}/demo/voodka/content/embedded_runtime.asm.in"
    "${VOODKA_EMBEDDED_ASM}" @ONLY)

add_executable(vodka_pack tools/vodka_pack/vodka_pack.cpp)
add_executable(tabl2nasm  tools/vodka_pack/tabl2nasm.cpp)
add_executable(frames2img  tools/validate/frames2img.cpp)
add_executable(sin_tables tools/vodka_pack/sin_tables.cpp)
add_executable(world_pack tools/world_pack/world_pack.cpp)
add_executable(d3d11_shader_compile tools/validate/d3d11_shader_compile.cpp)
if(MSVC)
    target_compile_options(vodka_pack PRIVATE /W4)
    target_compile_options(tabl2nasm  PRIVATE /W4)
    target_compile_options(frames2img PRIVATE /W4)
    target_compile_options(sin_tables PRIVATE /W4)
    target_compile_options(world_pack PRIVATE /W4)
    target_compile_options(d3d11_shader_compile PRIVATE /W4)
endif()
target_link_libraries(d3d11_shader_compile PRIVATE d3dcompiler)

set(VOODKA_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(VOODKA_D3D11_VS_CSO "${VOODKA_GENERATED_DIR}/voodka_present_vs.cso")
set(VOODKA_D3D11_PS_CSO "${VOODKA_GENERATED_DIR}/voodka_present_ps.cso")
set(VOODKA_D3D11_PS_LINEAR_CSO
    "${VOODKA_GENERATED_DIR}/voodka_present_ps_linear.cso")
file(MAKE_DIRECTORY "${VOODKA_GENERATED_DIR}" "${VOODKA_DATA_DIR}")
execute_process(
    COMMAND "${CMAKE_COMMAND}"
            "-DVOODKA_ASSET_MANIFEST=${VOODKA_MANIFEST}"
            "-DVOODKA_ASSET_ROOT=${VOODKA_DANE}"
            "-DVOODKA_ASSET_IDS_OUTPUT=${VOODKA_ASSET_IDS}"
            -P "${VOODKA_ASSET_IDS_SCRIPT}"
    RESULT_VARIABLE _voodka_asset_ids_result
    OUTPUT_VARIABLE _voodka_asset_ids_stdout
    ERROR_VARIABLE _voodka_asset_ids_stderr)
if(NOT "${_voodka_asset_ids_result}" STREQUAL "0")
    message(FATAL_ERROR
        "VODKA asset ID generation failed before packaging.\n"
        "${_voodka_asset_ids_stdout}${_voodka_asset_ids_stderr}")
endif()
configure_file(
    "${CMAKE_SOURCE_DIR}/engine/platform/win32/d3d11_shader_paths.inc.in"
    "${VOODKA_GENERATED_DIR}/d3d11_shader_paths.inc" @ONLY)
add_custom_command(
    OUTPUT "${VOODKA_D3D11_VS_CSO}" "${VOODKA_D3D11_PS_CSO}"
           "${VOODKA_D3D11_PS_LINEAR_CSO}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${VOODKA_GENERATED_DIR}"
    COMMAND $<TARGET_FILE:d3d11_shader_compile>
            "${VOODKA_D3D11_VS_CSO}" "${VOODKA_D3D11_PS_CSO}"
            "${VOODKA_D3D11_PS_LINEAR_CSO}"
    DEPENDS d3d11_shader_compile
    COMMENT "Compiling embedded D3D11 presenter shaders"
    VERBATIM)
add_custom_target(voodka_shaders DEPENDS
    "${VOODKA_D3D11_VS_CSO}" "${VOODKA_D3D11_PS_CSO}"
    "${VOODKA_D3D11_PS_LINEAR_CSO}")

add_custom_command(
    OUTPUT "${VOODKA_DAT}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${VOODKA_DATA_DIR}"
    COMMAND vodka_pack "${VOODKA_MANIFEST}" "${VOODKA_DANE}" "${VOODKA_DAT}"
    DEPENDS vodka_pack "${VOODKA_MANIFEST}" ${VOODKA_DANE_INPUTS}
    COMMENT "Packing vodka.dat from reference DANE/ (LINKER.PAS semantics)"
    VERBATIM
)
add_custom_target(voodka_data DEPENDS "${VOODKA_DAT}")
if(Python3_Interpreter_FOUND)
    add_custom_command(
        OUTPUT "${VOODKA_PAYLOAD}" "${VOODKA_PAYLOAD_SIZES}"
        COMMAND "${Python3_EXECUTABLE}" "${VOODKA_COMPRESSOR}"
                --archive "${VOODKA_DAT}"
                --module "${VOODKA_MOD}"
                --output "${VOODKA_PAYLOAD}"
                --inc "${VOODKA_PAYLOAD_SIZES}"
        DEPENDS "${VOODKA_COMPRESSOR}" "${VOODKA_DAT}" "${VOODKA_MOD}"
        COMMENT "Compressing VOODKA runtime payloads with XZ/LZMA2 extreme"
        VERBATIM)
    add_custom_target(voodka_embedded_payloads DEPENDS
        "${VOODKA_PAYLOAD}" "${VOODKA_PAYLOAD_SIZES}")
else()
    # Keep product targets representable in a Python-free configure. If a user
    # explicitly builds a payload consumer outside build.ps1, fail at the
    # consumer edge with a clear prerequisite message.
    add_custom_target(voodka_embedded_payloads
        COMMAND "${CMAKE_COMMAND}" -E echo
                "Python 3 is required to generate the compressed VOODKA runtime payload."
        COMMAND "${CMAKE_COMMAND}" -E false
        COMMENT "Cannot build payload-consuming products without Python 3"
        VERBATIM)
endif()

# ---- VIRTUAL viewer object archive (WORLD.PAS semantics) --------------------
set(VOODKA_WORLD_MANIFEST
    "${CMAKE_SOURCE_DIR}/../demoscene-absence-voodka-master/VIRTUAL/OBJECTS/WORLD.TXT")
set(VOODKA_WORLD_SOURCE_DIR
    "${CMAKE_SOURCE_DIR}/../demoscene-absence-voodka-master/VIRTUAL/OBJECTS")
set(VOODKA_WORLD "${VOODKA_DATA_DIR}/world")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${VOODKA_WORLD_MANIFEST}")
voodka_manifest_inputs(VOODKA_WORLD_INPUTS "${VOODKA_WORLD_MANIFEST}"
    "${VOODKA_WORLD_SOURCE_DIR}" 1 FALSE)
add_custom_command(
    OUTPUT "${VOODKA_WORLD}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${VOODKA_DATA_DIR}"
    COMMAND world_pack "${VOODKA_WORLD_MANIFEST}" "${VOODKA_WORLD}"
    DEPENDS world_pack "${VOODKA_WORLD_MANIFEST}" ${VOODKA_WORLD_INPUTS}
    COMMENT "Packing VIRTUAL objects/world (WORLD.PAS semantics)"
    VERBATIM
)
add_custom_target(voodka_world DEPENDS "${VOODKA_WORLD}")
# golden: the repacked archive must be byte-identical to the shipped one
add_test(NAME virtual.world_golden
         COMMAND "${CMAKE_COMMAND}" -E compare_files "${VOODKA_WORLD}"
 "${CMAKE_SOURCE_DIR}/../reference/source/demoscene-absence-voodka-master/VIRTUAL/OBJECTS/WORLD")
set_property(TEST virtual.world_golden APPEND PROPERTY LABELS "area-viewers")

# ---- Engine.Core sine tables (generated once for both legacy formats) ------
set(VOODKA_SIN "${VOODKA_GENERATED_DIR}/sin_tables.asm")
set(VOODKA_SIN_BASELINE
    "${CMAKE_SOURCE_DIR}/tools/validate/fixtures/sin_tables_baseline.asm")
add_custom_command(
    OUTPUT "${VOODKA_SIN}"
    COMMAND sin_tables
    WORKING_DIRECTORY "${VOODKA_GENERATED_DIR}"
    DEPENDS sin_tables
    COMMENT "Generating sine tables (sin + sinus)"
    VERBATIM
)
set_source_files_properties("${VOODKA_SIN}" PROPERTIES GENERATED TRUE)
add_custom_target(voodka_sin DEPENDS "${VOODKA_SIN}")
add_test(NAME toolset.sin_tables_baseline
    COMMAND "${CMAKE_COMMAND}" -E compare_files
        "${VOODKA_SIN}" "${VOODKA_SIN_BASELINE}")
set_tests_properties(toolset.sin_tables_baseline PROPERTIES TIMEOUT 10)

# ---- Engine/Demo geometry compatibility test -------------------------------
# This Toolset executable cross-checks Engine math and the Demo's legacy
# compatibility adapters. Keep its ABI shim with validation sources and link
# the product owners directly; do not present a test-only archive as Engine.
add_executable(engine_selftest
    tools/validate/engine_selftest.cpp
    tools/validate/voodka_legacy_geometry_test_shim.asm
    demo/voodka/compatibility/voodka_legacy_geometry_state.asm
    demo/voodka/compatibility/voodka_legacy_sort_adapter.asm
    demo/voodka/compatibility/voodka_legacy_rotation_adapter.asm
    demo/voodka/compatibility/voodka_mesh_normals_adapter.asm
)
target_compile_definitions(engine_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(engine_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/math"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
set_source_files_properties("${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/voodka_legacy_rotation_adapter.asm" PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/math/fixed_rotation_abi.inc")
set_source_files_properties("${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/voodka_legacy_sort_adapter.asm" PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/math/stable_radix_sort_u32_abi.inc;${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/voodka_legacy_sort_scratch.inc")
set_source_files_properties("${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/voodka_mesh_normals_adapter.asm" PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/math/vertex_normals_abi.inc")
target_link_libraries(engine_selftest PRIVATE voodka_engine_core)
add_test(NAME engine.crosscheck COMMAND engine_selftest)

# Engine.Core's bounded normal view is cross-checked independently of the
# Demo adapter; the paired C/C++ probe verifies both public language ABIs.
add_executable(engine_vertex_normals_selftest
    tools/validate/engine_vertex_normals_selftest.cpp)
target_include_directories(engine_vertex_normals_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/math")
target_link_libraries(engine_vertex_normals_selftest PRIVATE voodka_engine_core)
add_test(NAME engine.vertex_normals_crosscheck
         COMMAND engine_vertex_normals_selftest)

add_executable(engine_vertex_normals_abi_probe
    tools/validate/engine_vertex_normals_abi_probe.c
    tools/validate/engine_vertex_normals_abi_probe.cpp)
target_include_directories(engine_vertex_normals_abi_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/math")
target_link_libraries(engine_vertex_normals_abi_probe PRIVATE voodka_engine_core)
add_test(NAME abi.engine_vertex_normals COMMAND engine_vertex_normals_abi_probe)

# The signed-word Euler contract is tested directly in Engine.Core and through
# its Demo compatibility ABI, with independent C/C++ view-layout probes.
add_executable(engine_fixed_rotation_selftest
    tools/validate/engine_fixed_rotation_selftest.cpp)
target_include_directories(engine_fixed_rotation_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/math")
target_link_libraries(engine_fixed_rotation_selftest PRIVATE voodka_engine_core)
add_test(NAME engine.fixed_rotation_crosscheck
         COMMAND engine_fixed_rotation_selftest)

add_executable(engine_fixed_rotation_abi_probe
    tools/validate/engine_fixed_rotation_abi_probe.c
    tools/validate/engine_fixed_rotation_abi_probe.cpp)
target_include_directories(engine_fixed_rotation_abi_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/math")
target_link_libraries(engine_fixed_rotation_abi_probe PRIVATE voodka_engine_core)
add_test(NAME abi.engine_fixed_rotation COMMAND engine_fixed_rotation_abi_probe)

# Engine's bounded uint32 sorter is checked directly and through the paired
# C/C++ ABI probe; engine.crosscheck exercises the Demo in-place adapter.
add_executable(engine_radix_sort_selftest
    tools/validate/engine_radix_sort_selftest.cpp)
target_include_directories(engine_radix_sort_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/math")
target_link_libraries(engine_radix_sort_selftest PRIVATE voodka_engine_core)
add_test(NAME engine.radix_sort_crosscheck COMMAND engine_radix_sort_selftest)

add_executable(engine_radix_sort_abi_probe
    tools/validate/engine_radix_sort_abi_probe.c
    tools/validate/engine_radix_sort_abi_probe.cpp)
target_include_directories(engine_radix_sort_abi_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/math")
target_link_libraries(engine_radix_sort_abi_probe PRIVATE voodka_engine_core)
add_test(NAME abi.engine_radix_sort COMMAND engine_radix_sort_abi_probe)

# Compare the production Engine.Render texture mapper against its independent
# C++ oracle; the NASM shim contains only fixture setup and calls the provider.
add_executable(texture_triangle_rasterizer_selftest
    tools/validate/texture_triangle_rasterizer_selftest.cpp
    tools/validate/texture_triangle_rasterizer_test_shim.asm)
target_compile_definitions(texture_triangle_rasterizer_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(texture_triangle_rasterizer_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/engine/core")
set_source_files_properties(
    tools/validate/texture_triangle_rasterizer_test_shim.asm
    PROPERTIES OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc")
target_link_libraries(texture_triangle_rasterizer_selftest PRIVATE
    voodka_engine_render)
add_test(NAME renderer.texture_triangle.crosscheck
    COMMAND texture_triangle_rasterizer_selftest)

# palette_range: CTest validating applyPaletteRange, the logic behind the
# bridge vk_set_palette_range / the `set_pal` macro (palette-range upload).
add_executable(palette_selftest tools/validate/palette_selftest.cpp)
target_compile_definitions(palette_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(palette_selftest PRIVATE "${CMAKE_SOURCE_DIR}/platform")
add_test(NAME palette.crosscheck COMMAND palette_selftest)

# toonel_selftest validates the production Demo implementation of vk_make_toonel,
# the shared 128000-byte tunnel table filler. Checks determinism, non-triviality,
# and spot u/v coordinate cells against the owning Demo archive.
add_executable(toonel_selftest tools/validate/toonel_selftest.cpp)
target_compile_definitions(toonel_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(toonel_selftest PRIVATE "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(toonel_selftest PRIVATE voodka_demo_voodka)
add_test(NAME toonel.crosscheck COMMAND toonel_selftest)

# mrotate_selftest validates the production Engine.Core fixed-point rotation
# API; the Engine source is compiled once and linked from its owning archive.
add_executable(mrotate_selftest tools/validate/mrotate_selftest.cpp)
target_compile_definitions(mrotate_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(mrotate_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/math"
    "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(mrotate_selftest PRIVATE voodka_engine_core)
add_test(NAME mrotate.crosscheck COMMAND mrotate_selftest)

# Camera matrix parity uses Engine.Core's production matrix builder.
add_executable(cammat_selftest tools/validate/cammat_selftest.cpp)
target_compile_definitions(cammat_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(cammat_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/math"
    "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(cammat_selftest PRIVATE voodka_engine_core)
add_test(NAME cammat.crosscheck COMMAND cammat_selftest)

# VR projection selftest: C++ reference vs the Demo.SharedVR projection
# routine ported from the original PERSP.PM. Byte-for-byte over random vertices.
add_library(demo_vr_projection_test_support STATIC
    demo/voodka/scenes/shared_vr/vr_project_vertices.asm
)
add_executable(vr_projection_selftest tools/validate/vr_projection_selftest.cpp)
target_compile_definitions(vr_projection_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(vr_projection_selftest PRIVATE "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(vr_projection_selftest PRIVATE demo_vr_projection_test_support)
add_test(NAME persp.crosscheck COMMAND vr_projection_selftest)

# Legacy 2D primitive cross-check. This historical implementation has no
# product consumers; keep it as a Toolset fixture for the parity test only.
add_library(toolset_legacy_2d_primitives_fixture STATIC
    tools/validate/fixtures/legacy_2d_primitives.asm
)
add_executable(v2d_selftest tools/validate/v2d_selftest.cpp)
target_compile_definitions(v2d_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(v2d_selftest PRIVATE "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(v2d_selftest PRIVATE toolset_legacy_2d_primitives_fixture)
add_test(NAME v2d.crosscheck COMMAND v2d_selftest)

# normals_selftest: C++ reference vs the Demo's Phong normal kernel. The
# production object-loader target supplies the same implementation.
add_executable(normals_selftest tools/validate/normals_selftest.cpp)
target_compile_definitions(normals_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(normals_selftest PRIVATE "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(normals_selftest PRIVATE voodka_demo_object_loader)
add_test(NAME normals.crosscheck COMMAND normals_selftest)

# loader_selftest: Demo object materialization (OBJECTS.PM Load_Object) plus
# its PHONG normal kernel. The production Demo and these checks share the same
# Demo-owned implementation target.
add_executable(loader_selftest tools/validate/loader_selftest.cpp)
target_compile_definitions(loader_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(loader_selftest PRIVATE "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(loader_selftest PRIVATE voodka_demo_object_loader)
add_test(NAME loader.crosscheck COMMAND loader_selftest)

# Transform parity links the production Engine.Core math kernels directly.
add_executable(vrot_selftest tools/validate/vrot_selftest.cpp)
target_compile_definitions(vrot_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(vrot_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/math"
    "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(vrot_selftest PRIVATE voodka_engine_core)
add_test(NAME vrot.crosscheck COMMAND vrot_selftest)

# vvis_selftest exercises the production Demo.SharedVR adapters together with
# their bounded Engine.Core providers; link the production Demo owner.
add_executable(vvis_selftest tools/validate/vvis_selftest.cpp)
target_compile_definitions(vvis_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(vvis_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/math"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/shared_vr"
    "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(vvis_selftest PRIVATE voodka_demo_voodka)
add_test(NAME vvis.crosscheck COMMAND vvis_selftest)

# CPU renderer validation calls the exact scalar and AVX2 NASM entry points.
# The frame replay is test-only and hashes the 64,000 indexed pixels plus the
# 768-byte palette independently for every deterministic frame.
add_executable(cpu_renderer_selftest tools/validate/cpu_renderer_selftest.cpp)
target_include_directories(cpu_renderer_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/math"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/shared_vr"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p7"
    "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(cpu_renderer_selftest PRIVATE voodka_runtime_test_support kernel32)
add_test(NAME cpu_renderer.crosscheck COMMAND cpu_renderer_selftest)
set_tests_properties(cpu_renderer.crosscheck PROPERTIES SKIP_RETURN_CODE 77)

# Enhanced CPU renderer acceptance: near/frustum clipping, edge ownership,
# perspective UVs, depth, palette filtering, supersampling, and worker stability.
add_executable(software_sprite_compositor_selftest
    tools/validate/software_sprite_compositor_selftest.cpp)
target_include_directories(software_sprite_compositor_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(software_sprite_compositor_selftest PRIVATE
    voodka_engine_render_geometry voodka_engine_render)
add_test(NAME software_sprite_compositor.unit
    COMMAND software_sprite_compositor_selftest)

# Paired Release microbenchmark for the bounded indexed sprite kernel. It is
# opt-in/manual because timings are host-specific and never gate correctness.
add_executable(software_sprite_compositor_bench
    tools/validate/software_sprite_compositor_bench.cpp)
target_compile_definitions(software_sprite_compositor_bench PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(software_sprite_compositor_bench PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(software_sprite_compositor_bench PRIVATE
    voodka_engine_render_geometry voodka_engine_render kernel32)

add_executable(enhanced_renderer_selftest
    tools/validate/enhanced_renderer_selftest.cpp
    tools/validate/enhanced_renderer_scene_depth_selftest.cpp
    tools/validate/enhanced_renderer_scene_adapter_selftest.cpp
    tools/validate/enhanced_renderer_sampling_selftest.cpp
    tools/validate/enhanced_renderer_test_support.cpp
    tools/validate/enhanced_renderer_sprite_selftest.cpp
    platform/enhanced_renderer.cpp
    platform/enhanced_shadow_map.cpp
    platform/enhanced_generated_mip_builder.cpp
    platform/enhanced_scene_frame_contract.cpp
    platform/enhanced_palette_quantizer.cpp
    platform/enhanced_generated_mip_cache.cpp
    platform/enhanced_perspective_math.cpp
    platform/enhanced_contract_validation.cpp
    platform/enhanced_frame_budget.cpp
    platform/enhanced_filter_dispatch.cpp
    platform/enhanced_tile_executor.cpp
    platform/water_renderer.cpp
    engine/core/water/water_sampler.cpp
    engine/core/water/water_shading.cpp
    engine/core/water/water_reflection.cpp
    engine/core/water/water_caustics.cpp
    engine/core/water/water_underwater.cpp
    demo/voodka/reference/water_scene_profiles.cpp
    demo/voodka/reference/scene_geometry_policy.cpp
    demo/voodka/reference/scene_lighting_profiles.cpp
    platform/aa_post_filter.cpp
    demo/voodka/reference/projected_scene_profile.cpp
    platform/render_resource_adapter.cpp
    platform/enhanced_renderer_avx2.cpp
    demo/voodka/scenes/shared_vr/exact_scene_callbacks.asm
    tools/validate/scene_exact_replay_kernel_test_support.asm
    demo/voodka/scenes/shared_vr/world_profile.asm)
target_compile_definitions(enhanced_renderer_selftest PRIVATE
    VOODKA_ENHANCED_RENDERER_TESTING
    "VOODKA_P2_TORUS_FIXTURE_PATH=\"${CMAKE_SOURCE_DIR}/../demoscene-absence-voodka-master/CODE/LINKER/DANE/TORUS.V3D\"")
target_include_directories(enhanced_renderer_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/demo/voodka/reference"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/memory"
    "${CMAKE_SOURCE_DIR}/engine/core/water"
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p3"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8")
target_link_libraries(enhanced_renderer_selftest PRIVATE
    voodka_engine_render_geometry voodka_engine_render
    voodka_enhanced_lighting_contract)
add_test(NAME enhanced_renderer.unit COMMAND enhanced_renderer_selftest --serial)
add_test(NAME enhanced_renderer.parallel
    COMMAND enhanced_renderer_selftest --parallel)

set(_voodka_scene_exact_replay_kernel_test_dependencies
    "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc"
    "${CMAKE_SOURCE_DIR}/engine/core/render/texture_triangle_rasterizer.asm"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render/shared_raster/scanline_setup.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p3/p3_exact_face_kernel.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4/textured_triangle_rasterizer.asm"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4/textured_triangle_raster_abi.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8/p8_exact_face_kernel.inc")
set_property(SOURCE tools/validate/scene_exact_replay_kernel_test_support.asm
    APPEND PROPERTY OBJECT_DEPENDS
    "${_voodka_scene_exact_replay_kernel_test_dependencies}")

# Exercise the exact production P1/P3/P4/P8 palette-replay callbacks. The
# callback module is linked directly with observation stubs at the raster
# boundary, keeping unrelated scene entrypoints out of this ABI test.
add_executable(scene_exact_callback_selftest
    tools/validate/scene_exact_callback_selftest.cpp
    demo/voodka/scenes/shared_vr/exact_scene_callbacks.asm)
target_include_directories(scene_exact_callback_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
add_test(NAME renderer.scene_exact_callback_abi
    COMMAND scene_exact_callback_selftest)

# Compare P1 and P4 production callback output against direct exact kernel
# calls, including guards and immutable input-record checks.
add_executable(scene_exact_callback_raster_selftest
    tools/validate/scene_exact_callback_raster_selftest.cpp
    demo/voodka/scenes/shared_vr/exact_scene_callbacks.asm
    tools/validate/scene_exact_kernel_test_support.asm
    demo/voodka/scenes/p4/textured_triangle_rasterizer.asm)
target_include_directories(scene_exact_callback_raster_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p3"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8")
target_link_libraries(scene_exact_callback_raster_selftest PRIVATE
    voodka_engine_render)
set_property(SOURCE demo/voodka/scenes/p4/textured_triangle_rasterizer.asm
    APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/demo/voodka/render/shared_raster/scanline_setup.inc")
set(_voodka_exact_kernel_test_dependencies
    "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render/shared_raster/scanline_setup.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p3/p3_exact_face_kernel.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8/p8_exact_face_kernel.inc")
set_property(SOURCE tools/validate/scene_exact_kernel_test_support.asm
    APPEND PROPERTY OBJECT_DEPENDS "${_voodka_exact_kernel_test_dependencies}")
add_test(NAME renderer.scene_exact_callback_raster
    COMMAND scene_exact_callback_raster_selftest)

# Independent high-sample geometry oracle and ownership fixtures for AA work.
add_executable(aa_geometry_selftest
    tools/validate/aa_geometry_selftest.cpp
    platform/enhanced_renderer.cpp
    platform/enhanced_shadow_map.cpp
    platform/enhanced_generated_mip_builder.cpp
    platform/enhanced_scene_frame_contract.cpp
    platform/enhanced_palette_quantizer.cpp
    platform/enhanced_generated_mip_cache.cpp
    platform/enhanced_perspective_math.cpp
    platform/enhanced_contract_validation.cpp
    platform/enhanced_frame_budget.cpp
    platform/enhanced_filter_dispatch.cpp
    platform/enhanced_tile_executor.cpp
    platform/water_renderer.cpp
    engine/core/water/water_sampler.cpp
    engine/core/water/water_shading.cpp
    engine/core/water/water_reflection.cpp
    engine/core/water/water_caustics.cpp
    demo/voodka/reference/water_scene_profiles.cpp
    demo/voodka/reference/scene_geometry_policy.cpp
    demo/voodka/reference/scene_lighting_profiles.cpp
    platform/aa_post_filter.cpp
    demo/voodka/reference/projected_scene_profile.cpp
    platform/render_resource_adapter.cpp
    platform/enhanced_renderer_avx2.cpp)
target_compile_definitions(aa_geometry_selftest PRIVATE
    VOODKA_ENHANCED_RENDERER_TESTING)
target_include_directories(aa_geometry_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/demo/voodka/reference"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/water"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(aa_geometry_selftest PRIVATE
    voodka_engine_render_geometry voodka_engine_render
    voodka_enhanced_lighting_contract)
add_test(NAME enhanced_renderer.geometry_quality COMMAND aa_geometry_selftest)

# Release benchmark for enhanced tiled rasterization; run manually because
# timing varies by host and should not gate correctness tests.
add_executable(enhanced_renderer_bench
    tools/validate/enhanced_renderer_bench.cpp
    platform/enhanced_renderer.cpp
    platform/enhanced_shadow_map.cpp
    platform/enhanced_generated_mip_builder.cpp
    platform/enhanced_scene_frame_contract.cpp
    platform/enhanced_palette_quantizer.cpp
    platform/enhanced_generated_mip_cache.cpp
    platform/enhanced_perspective_math.cpp
    platform/enhanced_contract_validation.cpp
    platform/enhanced_frame_budget.cpp
    platform/enhanced_filter_dispatch.cpp
    platform/enhanced_tile_executor.cpp
    platform/water_renderer.cpp
    engine/core/water/water_sampler.cpp
    engine/core/water/water_shading.cpp
    engine/core/water/water_reflection.cpp
    engine/core/water/water_caustics.cpp
    demo/voodka/reference/water_scene_profiles.cpp
    demo/voodka/reference/scene_geometry_policy.cpp
    demo/voodka/reference/scene_lighting_profiles.cpp
    platform/aa_post_filter.cpp
    platform/render_resource_adapter.cpp
    platform/enhanced_renderer_avx2.cpp)
target_compile_definitions(enhanced_renderer_bench PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN VOODKA_ENHANCED_RENDERER_BENCHMARKING)
target_include_directories(enhanced_renderer_bench PRIVATE
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/demo/voodka/reference"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/water"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")

# Truecolor-only post-filter oracle: diagonal edge quality, pixel-art
# preservation, alpha/stride guards, and frame-to-frame statelessness.
add_executable(aa_post_filter_selftest
    tools/validate/aa_post_filter_selftest.cpp
    platform/aa_post_filter.cpp)
target_include_directories(aa_post_filter_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(aa_post_filter_selftest PRIVATE
    voodka_engine_render_geometry)
add_test(NAME enhanced_renderer.post_filter COMMAND aa_post_filter_selftest)
target_link_libraries(enhanced_renderer_bench PRIVATE
    voodka_engine_render_geometry voodka_engine_render
    voodka_enhanced_lighting_contract kernel32)

# Keep AVX2 code in its own object so baseline dispatch and scalar fallbacks
# cannot acquire AVX instructions through compiler auto-vectorization.
if(MSVC)
    set_source_files_properties(platform/enhanced_renderer_avx2.cpp
        PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(platform/enhanced_renderer_avx2.cpp
        PROPERTIES COMPILE_OPTIONS "-mavx2")
endif()

# QPC microbenchmark for paired scalar/AVX2 timings. Run in Release after build;
# it does not gate correctness tests or change backend policy automatically.
add_executable(cpu_renderer_bench tools/validate/cpu_renderer_bench.cpp)
target_include_directories(cpu_renderer_bench PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/math"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/shared_vr"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p7")
target_link_libraries(cpu_renderer_bench PRIVATE voodka_runtime_test_support kernel32)

# QPC pass-level baseline for the existing P2/P5/P7 water workloads. It models
# the exact loop bounds and arithmetic in source order; it is opt-in and never
# gates correctness tests.
add_executable(water_pass_bench tools/validate/water_pass_bench.cpp)
target_compile_definitions(water_pass_bench PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)

# VR object-prepare selftest: Demo.SharedVR object preparation over the
# verified Engine rotate/transform primitives. Verifies copy,
# angle setup, rotation, world/camera offset, transform sequencing.
add_library(demo_vr_object_prepare_test_support STATIC
    demo/voodka/scenes/shared_vr/vr_object_prepare.asm
    demo/voodka/scenes/shared_vr/vr_compatibility_state.asm
    demo/voodka/scenes/shared_vr/engine_math_compat.asm
)
target_include_directories(demo_vr_object_prepare_test_support PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/engine/core/math"
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
)
target_link_libraries(demo_vr_object_prepare_test_support PUBLIC voodka_engine_core)
add_executable(vr_object_prepare_selftest
    tools/validate/vr_object_prepare_selftest.cpp)
target_compile_definitions(vr_object_prepare_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(vr_object_prepare_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/shared_vr"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
    "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(vr_object_prepare_selftest PRIVATE
    demo_vr_object_prepare_test_support)
add_test(NAME vprep.crosscheck COMMAND vr_object_prepare_selftest)

# Geometry SIMD layout trial: exact production transform oracle, P2/P5 mesh
# cardinalities, packing/transform/outcode/face-read cost, and edge-mask kernels.
# AVX2 code is isolated from baseline dispatch in its own TU.
add_executable(geometry_simd_probe
    tools/validate/geometry_simd_probe.cpp
    tools/validate/geometry_simd_avx2.cpp)
target_compile_definitions(geometry_simd_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(geometry_simd_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/tools/validate"
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/math"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/shared_vr")
target_link_libraries(geometry_simd_probe PRIVATE
    voodka_engine_render_geometry demo_vr_object_prepare_test_support kernel32)
add_test(NAME geometry.simd_candidates COMMAND geometry_simd_probe)
if(MSVC)
    set_source_files_properties(tools/validate/geometry_simd_avx2.cpp
        PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(tools/validate/geometry_simd_avx2.cpp
        PROPERTIES COMPILE_OPTIONS "-mavx2")
endif()

# Perspective division and guarded 2/4/8-pixel quotient-plane trials. The
# executable remains a validation/benchmark candidate and is not in renderer
# dispatch; its oracle checks the declared UV error and nearest-index contract.
add_executable(geometry_perspective_probe
    tools/validate/geometry_perspective_probe.cpp)
target_compile_definitions(geometry_perspective_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
add_test(NAME geometry.perspective_candidates
    COMMAND geometry_perspective_probe)

# swiatynia_city_path_selftest checks camera-path data and selection logic
# against the production Demo archive and reference text tables.
add_executable(swiatynia_city_path_selftest tools/validate/p2path_selftest.cpp)
target_compile_definitions(swiatynia_city_path_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
voodka_enable_repo_root_fallback(swiatynia_city_path_selftest)
target_include_directories(swiatynia_city_path_selftest PRIVATE "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(swiatynia_city_path_selftest PRIVATE voodka_demo_voodka)
add_test(NAME swiatynia_city.path.crosscheck COMMAND swiatynia_city_path_selftest)

# swiatynia_city_world_selftest checks production P2 world data and drives
# records through Demo.SharedVR visibility against an independent reference.
set_source_files_properties(tools/validate/torus_village_world_test.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5/torus_village_world_records.inc")
add_executable(swiatynia_city_world_selftest tools/validate/p2world_selftest.cpp)
target_compile_definitions(swiatynia_city_world_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
voodka_enable_repo_root_fallback(swiatynia_city_world_selftest)
target_include_directories(swiatynia_city_world_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/shared_vr"
    "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(swiatynia_city_world_selftest PRIVATE voodka_demo_voodka)
add_test(NAME swiatynia_city.world.crosscheck COMMAND swiatynia_city_world_selftest)

# vr_object_draw_selftest: shared VR object rasterizer (object_rasterizer.asm DrawObject /
# DrawZielonyLudek, the per-object face walk + cull + texel math). Drives
# vk_draw_object_trace over synthetic TEXTURE/PHONG objects and cross-checks
# every record {drawn,x1..y3,p1..p3} against a C++ reference.
add_library(demo_vr_object_draw_test_support STATIC
    demo/voodka/compatibility/enhanced_renderer_stub.asm
    demo/voodka/scenes/shared_vr/object_rasterizer.asm
    tools/validate/p2draw_selftest.asm
    demo/voodka/scenes/shared_vr/vr_project_vertices.asm
)
target_include_directories(demo_vr_object_draw_test_support PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
)
set_source_files_properties(demo/voodka/scenes/shared_vr/object_rasterizer.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc;${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc;${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/voodka_legacy_sort_scratch.inc")
set_source_files_properties(tools/validate/p2draw_selftest.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/voodka_legacy_sort_scratch.inc")
add_executable(vr_object_draw_selftest tools/validate/p2draw_selftest.cpp)
target_compile_definitions(vr_object_draw_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(vr_object_draw_selftest PRIVATE "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(vr_object_draw_selftest PRIVATE
    demo_vr_object_draw_test_support voodka_engine_render)
add_test(NAME vr_object_draw.crosscheck COMMAND vr_object_draw_selftest)

# vr_world_loop_selftest: shared VR-world render loop (vr_world_render_loop.asm
# vk_vr_world_render_frame =
# CalculateVisiblating -> VirSort -> WorldKol walk -> prepare/draw dispatch).
# Cross-checks real P2/P5 world tables, synthetic compatibility inputs, and a
# custom profiled layout in TRACE mode, independently of raster output.
# (Real-render path links the full prepare/draw dependency set for scene use.)
add_library(demo_vr_world_loop_test_support STATIC
    demo/voodka/compatibility/enhanced_renderer_stub.asm
    demo/voodka/scenes/shared_vr/vr_world_render_loop.asm
    demo/voodka/scenes/p2/temple_city_world_state.asm
    tools/validate/torus_village_world_test.asm
    demo/voodka/scenes/shared_vr/world_profile.asm
    demo/voodka/scenes/shared_vr/vr_object_prepare.asm
    demo/voodka/scenes/shared_vr/vr_compatibility_state.asm
    demo/voodka/scenes/shared_vr/engine_math_compat.asm
    demo/voodka/scenes/shared_vr/vr_visibility_compat.asm
    demo/voodka/scenes/shared_vr/object_rasterizer.asm
    tools/validate/p2draw_selftest.asm
    demo/voodka/scenes/shared_vr/vr_project_vertices.asm
)
set_source_files_properties(
    demo/voodka/scenes/shared_vr/object_rasterizer.asm
    demo/voodka/scenes/shared_vr/vr_world_render_loop.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc;${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc")
set_source_files_properties(demo/voodka/scenes/shared_vr/world_profile.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc")
target_include_directories(demo_vr_world_loop_test_support PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/engine/core/math"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/shared_vr"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline"
)
add_executable(vr_world_loop_selftest tools/validate/p2loop_selftest.cpp)
target_compile_definitions(vr_world_loop_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(vr_world_loop_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/shared_vr"
    "${CMAKE_SOURCE_DIR}/platform")
target_link_libraries(vr_world_loop_selftest PRIVATE
    demo_vr_world_loop_test_support voodka_engine_core voodka_engine_render)
add_test(NAME vr_world_loop.crosscheck COMMAND vr_world_loop_selftest)

# Toolset validation: compare Engine and Demo render ABI layouts/IDs against
# the generic and Demo-owned NASM contracts.
add_executable(renderer_contract_layout_selftest
    tools/validate/render_contract_layout_selftest.cpp
    tools/validate/render_contract_abi.asm
)
set_source_files_properties(tools/validate/render_contract_abi.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc;${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_scene_ids.inc;${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc;${CMAKE_SOURCE_DIR}/demo/voodka/timeline/scene_catalog.def")
target_compile_definitions(renderer_contract_layout_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(renderer_contract_layout_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline"
)
add_test(NAME renderer_contract.layout COMMAND renderer_contract_layout_selftest)

# Enhanced lighting ABI validation is reference-only; do not link this contract
# into the assembly-only shipped platform target.
add_library(voodka_enhanced_lighting_contract STATIC
    platform/enhanced_lighting_contract.cpp)
target_include_directories(voodka_enhanced_lighting_contract PUBLIC
    "${CMAKE_SOURCE_DIR}/platform")
add_executable(enhanced_lighting_contract_selftest
    tools/validate/enhanced_lighting_contract_selftest.cpp)
target_compile_definitions(enhanced_lighting_contract_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(enhanced_lighting_contract_selftest PRIVATE
    voodka_enhanced_lighting_contract)
add_test(NAME renderer_contract.lighting COMMAND enhanced_lighting_contract_selftest)

# Scalar lighting math is the correctness oracle for later SIMD/render kernels.
add_executable(lighting_math_selftest
    tools/validate/lighting_math_selftest.cpp)
target_include_directories(lighting_math_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(lighting_math_selftest PRIVATE
    voodka_engine_render_geometry voodka_engine_render)
add_test(NAME renderer_lighting.math COMMAND lighting_math_selftest)

# P3's indexed screen-roll history keeps row selection and live-palette
# response semantics outside the renderer's raster hot path.
add_executable(screen_roll_lighting_history_selftest
    tools/validate/screen_roll_lighting_history_selftest.cpp)
target_include_directories(screen_roll_lighting_history_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(screen_roll_lighting_history_selftest PRIVATE
    voodka_engine_render_geometry)
add_test(NAME renderer_lighting.screen_roll_history
    COMMAND screen_roll_lighting_history_selftest)

# LTC rectangle lights and tangent-space surface maps stay in the scalar
# renderer core and are checked against deterministic integration oracles.
add_executable(lighting_advanced_math_selftest
    tools/validate/lighting_advanced_math_selftest.cpp)
target_include_directories(lighting_advanced_math_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(lighting_advanced_math_selftest PRIVATE
    voodka_engine_render_geometry voodka_engine_render)
add_test(NAME renderer_lighting.advanced_math
    COMMAND lighting_advanced_math_selftest)

# Environment projection, CPU GGX prefiltering, split-sum error, and monotonic
# roughness selection are checked independently of renderer integration.
add_executable(environment_lighting_selftest
    tools/validate/environment_lighting_selftest.cpp)
target_include_directories(environment_lighting_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(environment_lighting_selftest PRIVATE
    voodka_engine_render_geometry voodka_engine_render)
add_test(NAME renderer_lighting.environment
    COMMAND environment_lighting_selftest)
add_executable(lighting_environment_bench
    tools/validate/lighting_environment_bench.cpp)
target_include_directories(lighting_environment_bench PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(lighting_environment_bench PRIVATE
    voodka_engine_render_geometry voodka_engine_render)

# Half-resolution horizon AO has scalar flat-surface and bilateral edge oracles.
add_executable(ambient_occlusion_selftest
    tools/validate/ambient_occlusion_selftest.cpp)
target_include_directories(ambient_occlusion_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(ambient_occlusion_selftest PRIVATE
    voodka_engine_render_geometry voodka_engine_render)
add_test(NAME renderer_lighting.ao COMMAND ambient_occlusion_selftest)

# Temporal HDR history validates motion reprojection, stable primitive
# identity, disocclusion rejection, revision resets and range parity.
add_executable(temporal_lighting_selftest
    tools/validate/temporal_lighting_selftest.cpp)
target_include_directories(temporal_lighting_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(temporal_lighting_selftest PRIVATE
    voodka_engine_render_geometry voodka_engine_render)
add_test(NAME renderer_lighting.temporal COMMAND temporal_lighting_selftest)
add_executable(temporal_lighting_bench
    tools/validate/temporal_lighting_bench.cpp)
target_include_directories(temporal_lighting_bench PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(temporal_lighting_bench PRIVATE
    voodka_engine_render_geometry voodka_engine_render)

# The quality controller has bounded storage and deterministic window logic;
# no worker or platform dependency is needed for its policy oracle.
add_executable(quality_controller_selftest
    tools/validate/quality_controller_selftest.cpp)
target_include_directories(quality_controller_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(quality_controller_selftest PRIVATE
    voodka_engine_render_geometry voodka_engine_render)
add_test(NAME renderer_quality.controller COMMAND quality_controller_selftest)
add_executable(quality_controller_bench
    tools/validate/quality_controller_bench.cpp)
target_include_directories(quality_controller_bench PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(quality_controller_bench PRIVATE
    voodka_engine_render_geometry voodka_engine_render)

# CPU triangle visibility acceleration is validated against its scalar
# brute-force oracle, including static reuse and dynamic refit transitions.
add_executable(triangle_bvh_selftest
    tools/validate/triangle_bvh_selftest.cpp)
target_include_directories(triangle_bvh_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(triangle_bvh_selftest PRIVATE
    voodka_engine_render_geometry voodka_engine_render)
add_test(NAME renderer_lighting.bvh COMMAND triangle_bvh_selftest)

# Reproducible kernel benchmark for deterministic build, refit, reuse, and
# visibility-query comparisons. This is opt-in and never a pass/fail test.
add_executable(triangle_bvh_bench
    tools/validate/triangle_bvh_bench.cpp)
target_include_directories(triangle_bvh_bench PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(triangle_bvh_bench PRIVATE
    voodka_engine_render_geometry voodka_engine_render)

# Optional reproducible throughput sample for scalar lighting oracle kernels.
add_executable(lighting_math_bench
    tools/validate/lighting_math_bench.cpp)
target_include_directories(lighting_math_bench PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(lighting_math_bench PRIVATE
    voodka_engine_render_geometry voodka_engine_render)

# Toolset validation: keep Demo arena overlays synchronized across the paired
# C++ and NASM compatibility contracts.
add_executable(demo_memory_contract_probe
    tools/validate/demo_memory_contract_probe.cpp
    tools/validate/demo_memory_contract_abi.asm)
set_source_files_properties(tools/validate/demo_memory_contract_abi.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/demo_memory_contract.inc")
target_compile_definitions(demo_memory_contract_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(demo_memory_contract_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
add_test(NAME demo.memory_contract COMMAND demo_memory_contract_probe)
set_tests_properties(demo.memory_contract PROPERTIES TIMEOUT 10)

# Ordered, immutable descriptions of the current scene-owned pass sequences.
add_executable(renderer_scene_pass_plan_selftest
    tools/validate/renderer_scene_pass_plan_selftest.cpp
    demo/voodka/reference/scene_pass_plan.cpp
)
target_compile_definitions(renderer_scene_pass_plan_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(renderer_scene_pass_plan_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/demo/voodka/reference"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
)
add_test(NAME renderer_contract.pass_plan COMMAND renderer_scene_pass_plan_selftest)

# Descriptive output adapters for legacy indexed effects. Their profile masks
# are cross-checked against the corresponding ordered scene pass plans.
add_executable(renderer_indexed_compatibility_profile_selftest
    tools/validate/renderer_indexed_compatibility_profile_selftest.cpp
    demo/voodka/reference/scene_indexed_compatibility_profile.cpp
    demo/voodka/reference/scene_pass_plan.cpp
)
target_compile_definitions(renderer_indexed_compatibility_profile_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(renderer_indexed_compatibility_profile_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/demo/voodka/reference"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
)
add_test(NAME renderer_contract.compatibility_profile
    COMMAND renderer_indexed_compatibility_profile_selftest)

# Immutable P4/P8 mesh-group and material adapters. The NASM manifest uses the
# same source includes as the scene modules so layout and mappings stay paired.
add_executable(renderer_scene_mesh_plan_selftest
    tools/validate/renderer_scene_mesh_plan_selftest.cpp
    demo/voodka/reference/scene_mesh_plan.cpp
    tools/validate/scene_mesh_plan_manifest.asm
)
set(_mesh_plan_manifest_dependencies
    "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4/processor_mesh_plan.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8/red_lamp_mesh_plan.inc")
set_source_files_properties(tools/validate/scene_mesh_plan_manifest.asm PROPERTIES
    OBJECT_DEPENDS "${_mesh_plan_manifest_dependencies}")
target_compile_definitions(renderer_scene_mesh_plan_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(renderer_scene_mesh_plan_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8"
    "${CMAKE_SOURCE_DIR}/demo/voodka/reference"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
)
add_test(NAME renderer_contract.mesh_plan COMMAND renderer_scene_mesh_plan_selftest)


# ---- golden test: packed archive must match release EXE archive exactly -----
add_executable(golden_hash_test tools/vodka_pack/golden_hash_test.cpp)
add_test(
    NAME vodka.golden_hash
    COMMAND golden_hash_test "${VOODKA_DAT}"
)

# Named Demo asset IDs are generated and identity-checked at configure time.
# This Toolset check covers the complete index map and rejects reordered,
# duplicate, missing, and absent-file manifest inputs before archive packing.
set(_voodka_asset_ids_test_dir "${CMAKE_BINARY_DIR}/tests/vodka_asset_ids")
add_test(NAME vodka.asset_ids
    COMMAND "${CMAKE_COMMAND}"
            "-DVOODKA_ASSET_MANIFEST=${VOODKA_MANIFEST}"
            "-DVOODKA_ASSET_ROOT=${VOODKA_DANE}"
            "-DVOODKA_ASSET_IDS_SCRIPT=${VOODKA_ASSET_IDS_SCRIPT}"
            "-DVOODKA_PORT_ROOT=${CMAKE_SOURCE_DIR}"
            "-DVOODKA_ASSET_IDS_TEST_DIR=${_voodka_asset_ids_test_dir}"
            -P "${CMAKE_SOURCE_DIR}/tools/validate/vodka_asset_ids_selftest.cmake")

# ---- v3d.crosscheck: real .V3D/.V3M assets decoded by the ported loader -----
add_executable(v3d_crosscheck tools/validate/v3d_crosscheck.cpp)
target_compile_definitions(v3d_crosscheck PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
voodka_enable_repo_root_fallback(v3d_crosscheck)
target_link_libraries(v3d_crosscheck PRIVATE voodka_demo_object_loader)
add_test(NAME v3d.crosscheck COMMAND v3d_crosscheck)

# ---- tablica3.crosscheck: generated NASM tables vs original TASM tables ----
add_executable(tablica3_crosscheck tools/validate/tablica3_crosscheck.cpp)
set_source_files_properties(
    tools/validate/fixtures/p2_tablica3_reference.asm
    PROPERTIES HEADER_FILE_ONLY TRUE)
target_sources(tablica3_crosscheck PRIVATE
    tools/validate/fixtures/p2_tablica3_reference.asm)
voodka_enable_repo_root_fallback(tablica3_crosscheck)
add_test(NAME tablica3.crosscheck COMMAND tablica3_crosscheck)

# ---- pal.integrity: recovered palettes identical + 6-bit clean --------------
add_executable(pal_integrity tools/validate/pal_integrity.cpp)
voodka_enable_repo_root_fallback(pal_integrity)
add_test(NAME pal.integrity COMMAND pal_integrity)

# ---- python-based checks (skipped when no interpreter is available) ---------
if(Python3_Interpreter_FOUND)
    # palette recovery reproducibility (OBJ LEDATA -> committed .pal)
    add_test(NAME pal.repro
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_SOURCE_DIR}/tools/validate/pal_repro_check.py"
                     "${CMAKE_BINARY_DIR}/tests/pal_extract")
    set_tests_properties(pal.repro PROPERTIES SKIP_RETURN_CODE 77)
    # swiatynia city (P2) world-palette provenance: jjdj.pal == original CODE/P2/WORLD.P!
    # (guards the swiatynia city (P2) palette fix: swiatynia city (P2) must install jjdj, not vodka-37 2WORLD.PAL)
    add_test(NAME jjdj.repro
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_SOURCE_DIR}/tools/validate/pal_jjdj_check.py")
    # build hygiene: 0 ADDR32 relocations in Engine/Demo NASM objects
    add_test(NAME build.addr32
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_SOURCE_DIR}/tools/validate/audit_addr32.py"
             "${CMAKE_BINARY_DIR}/demo/voodka_demo_voodka.dir/$<CONFIG>"
             "${CMAKE_BINARY_DIR}/engine/voodka_engine_core.dir/$<CONFIG>"
             "${CMAKE_BINARY_DIR}/engine/voodka_engine_render.dir/$<CONFIG>"
             "${CMAKE_BINARY_DIR}/engine/voodka_engine_render_geometry.dir/$<CONFIG>"
             "${CMAKE_BINARY_DIR}/engine/voodka_engine_win32.dir/$<CONFIG>"
             "${CMAKE_BINARY_DIR}/engine/platform/win32/voodka_engine_file_writer_win32.dir/$<CONFIG>"
             "${CMAKE_BINARY_DIR}/engine/platform/win32/voodka_engine_diagnostics_win32.dir/$<CONFIG>")
    # C/ASM contract hygiene: every production-language vk_*/voodka_* import
    # must have a shared header declaration, and decorated names are forbidden.
    add_test(NAME abi.asm_symbols
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_SOURCE_DIR}/tools/validate/check_asm_abi.py"
                     --root "${CMAKE_SOURCE_DIR}/..")
    set_tests_properties(abi.asm_symbols PROPERTIES TIMEOUT 10)
    if(MSVC)
        get_filename_component(_voodka_linker_directory "${CMAKE_LINKER}" DIRECTORY)
        set(_voodka_dumpbin "${_voodka_linker_directory}/dumpbin.exe")
        add_test(NAME abi.demo_compatibility_providers
                 COMMAND "${Python3_EXECUTABLE}"
                         "${CMAKE_SOURCE_DIR}/tools/validate/check_demo_compatibility_providers.py"
                         --dumpbin "${_voodka_dumpbin}"
                         --exact-objects "${CMAKE_BINARY_DIR}/demo/voodka_demo_voodka.dir/$<CONFIG>"
                         --reference-objects "${CMAKE_BINARY_DIR}/platform/voodka_demo_reference.dir/$<CONFIG>"
                         --reference-entry-objects "${CMAKE_BINARY_DIR}/platform/VOODKA_REFERENCE.dir/$<CONFIG>"
                         --engine-objects "${CMAKE_BINARY_DIR}/engine/voodka_engine_core.dir/$<CONFIG>"
                         --engine-objects "${CMAKE_BINARY_DIR}/engine/voodka_engine_render.dir/$<CONFIG>"
                         --engine-objects "${CMAKE_BINARY_DIR}/engine/voodka_engine_render_geometry.dir/$<CONFIG>"
                         --engine-objects "${CMAKE_BINARY_DIR}/engine/voodka_engine_win32.dir/$<CONFIG>"
                         --engine-objects "${CMAKE_BINARY_DIR}/engine/platform/win32/voodka_engine_window_win32.dir/$<CONFIG>"
                         --engine-objects "${CMAKE_BINARY_DIR}/engine/platform/win32/voodka_engine_input_win32.dir/$<CONFIG>"
                         --engine-objects "${CMAKE_BINARY_DIR}/engine/platform/win32/voodka_engine_file_writer_win32.dir/$<CONFIG>"
                         --engine-objects "${CMAKE_BINARY_DIR}/engine/platform/win32/voodka_engine_diagnostics_win32.dir/$<CONFIG>"
                         --engine-objects "${CMAKE_BINARY_DIR}/engine/platform/win32/voodka_engine_platform_settings_win32.dir/$<CONFIG>"
                         --engine-objects "${CMAKE_BINARY_DIR}/engine/voodka_engine_memory_win32_exact.dir/$<CONFIG>"
                         --engine-objects "${CMAKE_BINARY_DIR}/engine/voodka_engine_memory_win32_reference.dir/$<CONFIG>"
                         --exact-map "${CMAKE_BINARY_DIR}/VOODKA-$<CONFIG>.map"
                         --reference-map "${CMAKE_BINARY_DIR}/VOODKA_REFERENCE-$<CONFIG>.map"
                         --virtual-map "${CMAKE_BINARY_DIR}/VIRTUAL-$<CONFIG>.map")
        set_tests_properties(abi.demo_compatibility_providers PROPERTIES TIMEOUT 30)
        add_test(NAME abi.demo_reference_isolation
                 COMMAND "${Python3_EXECUTABLE}"
                         "${CMAKE_SOURCE_DIR}/tools/validate/check_demo_reference_isolation.py"
                         --dumpbin "${_voodka_dumpbin}"
                         --engine-pcm-stream-archive
                         "$<TARGET_FILE:voodka_engine_audio_stream_win32>"
                         --engine-d3d11-presenter-archive
                         "$<TARGET_FILE:voodka_engine_d3d11_presenter_win32>"
                         --exact-map "${CMAKE_BINARY_DIR}/VOODKA-$<CONFIG>.map"
                         --reference-map "${CMAKE_BINARY_DIR}/VOODKA_REFERENCE-$<CONFIG>.map")
        set_tests_properties(abi.demo_reference_isolation PROPERTIES TIMEOUT 10)
        add_test(NAME abi.engine_memory_selection
                 COMMAND "${Python3_EXECUTABLE}"
                         "${CMAKE_SOURCE_DIR}/tools/validate/check_engine_memory_selection.py"
                         --exact-map "${CMAKE_BINARY_DIR}/VOODKA-$<CONFIG>.map"
                         --reference-map "${CMAKE_BINARY_DIR}/VOODKA_REFERENCE-$<CONFIG>.map"
                         --virtual-map "${CMAKE_BINARY_DIR}/VIRTUAL-$<CONFIG>.map")
        set_tests_properties(abi.engine_memory_selection PROPERTIES TIMEOUT 10)
        add_test(NAME abi.engine_audio_worker_boundary
                 COMMAND "${Python3_EXECUTABLE}"
                         "${CMAKE_SOURCE_DIR}/tools/validate/check_engine_audio_worker_boundary.py"
                         --dumpbin "${_voodka_dumpbin}"
                         --engine-archive "$<TARGET_FILE:voodka_engine_win32>"
                         --engine-core-archive "$<TARGET_FILE:voodka_engine_core>"
                         --exact-map "${CMAKE_BINARY_DIR}/VOODKA-$<CONFIG>.map")
        set_tests_properties(abi.engine_audio_worker_boundary
                             PROPERTIES TIMEOUT 20)
    endif()
    # exact indexed frame, palette, preview, and per-present timing fixtures
    add_test(NAME renderer_contract_baseline.integrity
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_SOURCE_DIR}/tools/validate/renderer_contract_baseline.py")
    add_test(NAME water.frame_parity
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_SOURCE_DIR}/tools/validate/water_frame_parity.py")
    set_tests_properties(water.frame_parity PROPERTIES
        TIMEOUT 30
        LABELS "unit;indexed-frame-equality;palette-timing-equality")
endif()

# Check the project-owned playback engine against its frozen output hashes.
# The report was recorded after all live differential probes against libxmp
# passed; the regression gate itself has no third-party dependency.
add_executable(audio_native_golden_probe
    tools/validate/audio_native_golden_probe.cpp)
target_include_directories(audio_native_golden_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/tools/validate")
target_link_libraries(audio_native_golden_probe PRIVATE voodka_engine_core)
add_test(NAME audio.native_golden
         COMMAND audio_native_golden_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod"
                 "${CMAKE_SOURCE_DIR}/tools/validate/golden/audio_native_golden.txt")
if(Python3_Interpreter_FOUND)
    add_test(NAME audio.golden_manifest
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_SOURCE_DIR}/tools/validate/verify_audio_golden.py")
    set_tests_properties(audio.golden_manifest PROPERTIES LABELS "unit;audio")
endif()

add_executable(audio_native_bench tools/validate/audio_native_bench.cpp)
target_include_directories(audio_native_bench PRIVATE
    "${CMAKE_SOURCE_DIR}/tools/validate")
target_link_libraries(audio_native_bench PRIVATE voodka_engine_core psapi)

add_executable(audio_native_conformance_probe
    tools/validate/audio_native_conformance_probe.cpp)
target_include_directories(audio_native_conformance_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/tools/validate")
target_link_libraries(audio_native_conformance_probe PRIVATE voodka_engine_core)
add_test(NAME audio.native_conformance
         COMMAND audio_native_conformance_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod")
set_tests_properties(audio.native_conformance PROPERTIES
    LABELS "unit;audio;robustness"
    TIMEOUT 30)

add_executable(engine_audio_module_contract_probe
    tools/validate/engine_audio_module_contract_probe.cpp)
target_link_libraries(engine_audio_module_contract_probe PRIVATE
    voodka_engine_core)
add_test(NAME engine.audio_module_contract
         COMMAND engine_audio_module_contract_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod")

add_executable(engine_audio_storage_probe
    tools/validate/engine_audio_storage_probe.cpp)
target_include_directories(engine_audio_storage_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/tools/validate")
target_link_libraries(engine_audio_storage_probe PRIVATE voodka_engine_core)
add_test(NAME engine.audio_storage
         COMMAND engine_audio_storage_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod")

add_executable(engine_audio_pcm_stream_probe
    tools/validate/engine_audio_pcm_stream_probe.cpp)
target_link_libraries(engine_audio_pcm_stream_probe PRIVATE
    voodka_engine_audio_stream_win32)
add_test(NAME engine.audio_pcm_stream_contract
         COMMAND engine_audio_pcm_stream_probe)
add_test(NAME engine.audio_pcm_stream_live
         COMMAND engine_audio_pcm_stream_probe --live)
set_tests_properties(engine.audio_pcm_stream_live PROPERTIES
    RUN_SERIAL TRUE
    TIMEOUT 20)

add_executable(engine_audio_runtime_abi_probe
    tools/validate/engine_audio_runtime_abi_probe.cpp
    tools/validate/engine_audio_runtime_abi_probe.asm)
target_include_directories(engine_audio_runtime_abi_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/audio")
set_source_files_properties(tools/validate/engine_audio_runtime_abi_probe.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_runtime_abi.inc")
add_test(NAME abi.engine_audio_runtime
         COMMAND engine_audio_runtime_abi_probe)

# Preserve the assembly mixer's anti-click/ramp history across deliberately
# irregular bounded calls while the live tracker/ring producer is in use.
add_executable(audio_mod_stream_probe
    tools/validate/audio_mod_stream_probe.cpp)
target_compile_definitions(audio_mod_stream_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_mod_stream_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/tools/validate")
target_link_libraries(audio_mod_stream_probe PRIVATE voodka_runtime_test_support)
add_test(NAME audio.mod_stream
         COMMAND audio_mod_stream_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod")

# Initialize one persistent NASM tracker context, emit one tick at a time,
# compare each live state with the offline NASM trace, then mix those states.
add_executable(audio_live_tracker_probe
    tools/validate/audio_live_tracker_probe.cpp)
target_compile_definitions(audio_live_tracker_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_live_tracker_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/tools/validate")
target_link_libraries(audio_live_tracker_probe PRIVATE voodka_engine_core)
add_test(NAME audio.live_tracker
         COMMAND audio_live_tracker_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod")

# Run the persistent assembly tracker and continuous mixer in one thread,
# hand PCM plus ModPos markers through a bounded SPSC ring, and verify
# concurrent consumption without loss.
add_executable(audio_live_ring_probe
    tools/validate/audio_live_ring_probe.cpp)
target_compile_definitions(audio_live_ring_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_live_ring_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/tools/validate")
target_link_libraries(audio_live_ring_probe PRIVATE voodka_engine_core)
add_test(NAME audio.live_ring
         COMMAND audio_live_ring_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod")

# ---- platform providers + Engine/Demo/Toolset source owners -----------------
add_subdirectory(engine/core/assets/xz)
add_subdirectory(engine/platform/win32)
add_subdirectory(demo/voodka/content)
add_subdirectory(engine)
add_subdirectory(demo)
add_subdirectory(tools/validate)
target_link_libraries(v3d_crosscheck PRIVATE voodka_engine_asset_views)
target_include_directories(v3d_crosscheck PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/assets")

# Toolset WORLD archive parsing shares Engine's generic borrowed byte-span
# contract while keeping WORLD.PAS container policy outside Engine and Demo.
add_subdirectory(tools/world_archive)

# ---- V3D asset viewer (standalone validation tool) ---------------------------
add_subdirectory(tools/asset_viewer)

add_subdirectory(platform)

# Validate that the final PE contains one exact copy of each canonical
# runtime payload, rather than merely checking the build inputs.
add_executable(embedded_payload_check
    tools/validate/embedded_payload_check.cpp)
if(MSVC)
    target_compile_options(embedded_payload_check PRIVATE /W4)
endif()
add_test(NAME embedded.payload
         COMMAND embedded_payload_check
                 "$<TARGET_FILE:VOODKA>"
                 "${VOODKA_DAT}"
                 "${VOODKA_MOD}"
                 "${VOODKA_PAYLOAD}")
set_tests_properties(embedded.payload PROPERTIES LABELS unit TIMEOUT 30)
target_link_libraries(embedded_payload_check PRIVATE voodka_engine_xz)
add_dependencies(embedded_payload_check VOODKA voodka_embedded_payloads)

# The Engine transform has a tiny independent fixture so its bounded stream
# behavior stays verifiable without Demo container policy.
add_executable(engine_xz_decode_probe
    tools/validate/engine_xz_decode_probe.cpp)
target_link_libraries(engine_xz_decode_probe PRIVATE voodka_engine_xz)
add_test(NAME engine.xz_decode COMMAND engine_xz_decode_probe)
set_tests_properties(engine.xz_decode PROPERTIES TIMEOUT 10)

# Exercise the production Demo VPK1 router against both valid and malformed
# fixed-container fixtures, independently of executable startup.
add_executable(vpk1_decode_probe
    tools/validate/vpk1_decode_probe.cpp)
target_link_libraries(vpk1_decode_probe PRIVATE voodka_demo_vpk1)
add_test(NAME demo.vpk1_decode COMMAND vpk1_decode_probe)
set_tests_properties(demo.vpk1_decode PROPERTIES TIMEOUT 10)

# Standalone no-CRT validation probe for the native x64 Win32/thread substrate.
add_executable(win32_runtime_probe WIN32
    tools/validate/fixtures/win32_runtime_probe.asm)
target_include_directories(win32_runtime_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/contracts")
set_target_properties(win32_runtime_probe PROPERTIES
    LINKER_LANGUAGE ASM_NASM)
target_link_options(win32_runtime_probe PRIVATE
    "/ENTRY:asm_runtime_probe_entry"
    "/NODEFAULTLIB")
target_link_libraries(win32_runtime_probe PRIVATE kernel32 user32)
add_test(NAME win32.runtime_probe COMMAND win32_runtime_probe)
set_tests_properties(win32.runtime_probe PROPERTIES TIMEOUT 10)

# Validation witness: invoke the production NASM exception
# filter with synthetic EXCEPTION_POINTERS and verify all varargs register
# values, including the fifth/sixth Win64 stack arguments.
add_executable(win32_crash_probe
    tools/validate/win32_crash_probe.cpp)
target_compile_definitions(win32_crash_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(win32_crash_probe PRIVATE
    demo/voodka/compatibility engine/platform/win32)
target_link_libraries(win32_crash_probe PRIVATE voodka_runtime_test_support kernel32)
add_test(NAME win32.crash_report COMMAND win32_crash_probe)
set_tests_properties(win32.crash_report PROPERTIES TIMEOUT 10)

# Validate the independently compiled reference Demo crash callback against
# the same Engine filter and sink, without linking the renderer or audio.
add_executable(demo_reference_crash_probe
    tools/validate/demo_reference_crash_probe.cpp
    platform/log.cpp
    demo/voodka/compatibility/demo_logging_reference.cpp
    demo/voodka/compatibility/demo_crash_report_reference.cpp)
target_include_directories(demo_reference_crash_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_compile_definitions(demo_reference_crash_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(demo_reference_crash_probe PRIVATE
    voodka_engine_diagnostics_win32 kernel32)
add_test(NAME demo.crash_report_reference COMMAND demo_reference_crash_probe)
set_tests_properties(demo.crash_report_reference PROPERTIES TIMEOUT 10)

# Validation witness: exercise the synchronized Engine sidecar sink, concurrent
# complete-message writes, close/flush idempotence, and the actual on-disk bytes.
add_executable(win32_log_probe tools/validate/win32_log_probe.cpp)
target_compile_definitions(win32_log_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(win32_log_probe PRIVATE
    voodka_engine_diagnostics_win32 kernel32)
add_test(NAME win32.log_sink COMMAND win32_log_probe)
set_tests_properties(win32.log_sink PROPERTIES TIMEOUT 10)

# Validation witness: compare the NASM integer/string
# formatter against the MSVC printf oracle, including Win64 va_list slots.
add_executable(win32_log_format_probe tools/validate/win32_log_format_probe.cpp)
target_compile_definitions(win32_log_format_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(win32_log_format_probe PRIVATE voodka_runtime_test_support)
add_test(NAME win32.log_format COMMAND win32_log_format_probe)
set_tests_properties(win32.log_format PROPERTIES TIMEOUT 10)

# Integration witness: exercise the C++ wrapper over the production
# wrapper, its va_start boundary, NASM formatter, and NASM sink together.
add_executable(win32_log_api_probe
    tools/validate/win32_log_api_probe.cpp
    platform/log.cpp)
target_compile_definitions(win32_log_api_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN VOODKA_ASSEMBLY_PLATFORM=1)
target_include_directories(win32_log_api_probe PRIVATE platform)
target_link_libraries(win32_log_api_probe PRIVATE voodka_runtime_test_support kernel32)
add_test(NAME win32.log_api COMMAND win32_log_api_probe)
set_tests_properties(win32.log_api PROPERTIES TIMEOUT 10)

# Validation witness: exercise the production NASM timeline
# formatter and Win32 file handle/write/flush/close boundary byte-for-byte.
add_executable(win32_timeline_probe
    tools/validate/win32_timeline_probe.cpp
    demo/voodka/timeline/timeline.cpp)
target_compile_definitions(win32_timeline_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN VOODKA_ASSEMBLY_PLATFORM=1)
target_include_directories(win32_timeline_probe PRIVATE
    platform
    engine/platform/win32
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline")
target_link_libraries(win32_timeline_probe PRIVATE voodka_runtime_test_support kernel32)
add_test(NAME win32.timeline_sink COMMAND win32_timeline_probe)
set_tests_properties(win32.timeline_sink PROPERTIES TIMEOUT 10)

# Reference-only unit witness for bounded recording/replay of every ModPos
# query made inside a scene frame, beyond the frame-boundary timeline sample.
add_executable(timeline_modpos_read_trace_selftest
    tools/validate/timeline_modpos_read_trace_selftest.cpp
    demo/voodka/timeline/timeline.cpp)
target_compile_definitions(timeline_modpos_read_trace_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN VOODKA_REFERENCE_BUILD=1)
target_include_directories(timeline_modpos_read_trace_selftest PRIVATE
    platform
    engine/platform/win32
    demo/voodka/compatibility
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline")
add_test(NAME demo.timeline_modpos_read_trace
    COMMAND timeline_modpos_read_trace_selftest)
set_tests_properties(demo.timeline_modpos_read_trace PROPERTIES TIMEOUT 10)

# Unit witness for the production Engine file-writer ABI with deterministic
# Win32 API fakes, including short writes and close-failure cleanup.
add_executable(engine_file_writer_probe
    tools/validate/engine_file_writer_probe.cpp)
target_include_directories(engine_file_writer_probe PRIVATE engine/contracts)
target_link_libraries(engine_file_writer_probe PRIVATE
    voodka_engine_file_writer_win32 kernel32)
add_test(NAME engine.win32_file_writer COMMAND engine_file_writer_probe)
set_tests_properties(engine.win32_file_writer PROPERTIES TIMEOUT 10)

# Deterministically reenter the Engine filter from inside a sink write to prove
# crash reporting does not block on the logger lock held by the faulting call.
add_executable(engine_diagnostics_reentrancy_probe
    tools/validate/engine_diagnostics_reentrancy_probe.cpp
    engine/platform/win32/engine_log_sink_win32.asm
    engine/platform/win32/engine_crash_filter_win32.asm)
target_include_directories(engine_diagnostics_reentrancy_probe PRIVATE
    engine/contracts engine/platform/win32)
target_link_libraries(engine_diagnostics_reentrancy_probe PRIVATE kernel32)
add_test(NAME engine.win32_crash_lock
         COMMAND engine_diagnostics_reentrancy_probe)
set_tests_properties(engine.win32_crash_lock PROPERTIES TIMEOUT 10)

# Exercise Engine-owned registration, geometry, message forwarding, and teardown
# with a hidden real HWND; no renderer or audio endpoint is involved.
add_executable(engine_window_probe tools/validate/engine_window_probe.cpp)
target_include_directories(engine_window_probe PRIVATE
    engine/platform/win32)
target_compile_definitions(engine_window_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(engine_window_probe PRIVATE
    voodka_engine_window_win32 user32 kernel32)
add_test(NAME engine.win32_window COMMAND engine_window_probe)
set_tests_properties(engine.win32_window PROPERTIES TIMEOUT 15)

# Engine input/control workers and timed event injection run without Demo
# policy. This probe covers worker lifetime, atomic pause state, and the normal
# message path through a hidden real HWND.
add_executable(engine_input_probe tools/validate/engine_input_probe.cpp)
target_include_directories(engine_input_probe PRIVATE
    engine/platform/win32)
target_compile_definitions(engine_input_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(engine_input_probe PRIVATE
    voodka_engine_input_win32 voodka_engine_window_win32 user32 kernel32)
add_test(NAME engine.win32_input COMMAND engine_input_probe)
set_tests_properties(engine.win32_input PROPERTIES TIMEOUT 10)

# Validation witness: exercise the production NASM arena,
# archive discovery/loading, zeroed bump allocation, and teardown boundary.
add_executable(win32_arena_probe
    tools/validate/win32_arena_probe.cpp
    demo/voodka/compatibility/demo_arena_services.asm)
target_compile_definitions(win32_arena_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN VOODKA_ASSEMBLY_PLATFORM=1)
target_include_directories(win32_arena_probe PRIVATE platform)
target_include_directories(win32_arena_probe PRIVATE
    "${CMAKE_BINARY_DIR}/generated"
    "${CMAKE_SOURCE_DIR}/engine/core/memory"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(win32_arena_probe PRIVATE
    voodka_runtime_test_support
    voodka_demo_vpk1
    voodka_engine_memory_win32_exact
    kernel32 user32)
add_test(NAME win32.arena_service COMMAND win32_arena_probe)
set_tests_properties(win32.arena_service PROPERTIES TIMEOUT 10)

# Exercise the reference C++ arena with explicit product-selected prefixes,
# active-init idempotence/conflict handling, and shutdown/reinitialization.
add_executable(win32_arena_prefix_probe
    tools/validate/arena_prefix_probe.cpp
    demo/voodka/content/archive_reference.cpp
    demo/voodka/content/vodka_archive_view.cpp)
target_compile_definitions(win32_arena_prefix_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(win32_arena_prefix_probe PRIVATE
    platform
    "${CMAKE_SOURCE_DIR}/engine/core/memory"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(win32_arena_prefix_probe PRIVATE
    voodka_engine_memory_win32_reference
    voodka_engine_asset_views
    kernel32 user32)
add_dependencies(win32_arena_prefix_probe voodka_data)
add_custom_command(TARGET win32_arena_prefix_probe POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "$<TARGET_FILE_DIR:win32_arena_prefix_probe>/data"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${VOODKA_DAT}"
            "$<TARGET_FILE_DIR:win32_arena_prefix_probe>/data/vodka.dat"
    COMMENT "Staging the reference archive beside the arena prefix probe"
    VERBATIM)
add_test(NAME win32.arena_prefix COMMAND win32_arena_prefix_probe)
set_tests_properties(win32.arena_prefix PROPERTIES TIMEOUT 10)

# Exercise Engine.Memory directly without a Demo or Toolset runtime link. This
# verifies the exact NASM provider's status/output contract in isolation.
add_executable(engine_memory_exact_probe
    tools/validate/engine_memory_provider_probe.cpp)
target_include_directories(engine_memory_exact_probe PRIVATE engine/core/memory)
target_compile_definitions(engine_memory_exact_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(engine_memory_exact_probe PRIVATE
    voodka_engine_memory_win32_exact)
add_test(NAME engine.memory_exact COMMAND engine_memory_exact_probe)
set_tests_properties(engine.memory_exact PROPERTIES TIMEOUT 10)

# Run the same provider contract probe against the C++ reference implementation.
add_executable(engine_memory_reference_probe
    tools/validate/engine_memory_provider_probe.cpp)
target_include_directories(engine_memory_reference_probe PRIVATE engine/core/memory)
target_compile_definitions(engine_memory_reference_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(engine_memory_reference_probe PRIVATE
    voodka_engine_memory_win32_reference)
add_test(NAME engine.memory_reference COMMAND engine_memory_reference_probe)
set_tests_properties(engine.memory_reference PROPERTIES TIMEOUT 10)

# Engine.Assets format views are exercised without linking the Demo loader or
# Toolset parser so the borrowed, non-mutating boundary stays independently
# verifiable.
add_executable(engine_asset_views_probe
    tools/validate/engine_asset_views_probe.cpp)
target_link_libraries(engine_asset_views_probe PRIVATE
    voodka_engine_asset_views)
add_test(NAME engine.asset_views COMMAND engine_asset_views_probe)
set_tests_properties(engine.asset_views PROPERTIES TIMEOUT 10)

# Demo.Content's VODKA table view validates all defined archive entries while
# sharing only Engine's generic borrowed byte span.
add_executable(vodka_archive_view_probe
    tools/validate/vodka_archive_view_probe.cpp
    demo/voodka/content/vodka_archive_view.cpp)
target_include_directories(vodka_archive_view_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/content")
target_link_libraries(vodka_archive_view_probe PRIVATE
    voodka_engine_asset_views)
add_test(NAME vodka.archive_view COMMAND vodka_archive_view_probe)
set_tests_properties(vodka.archive_view PROPERTIES TIMEOUT 10)

# The Toolset WORLD reader is tested with malformed and valid synthetic tables.
add_executable(world_archive_view_probe
    tools/validate/world_archive_view_probe.cpp)
target_link_libraries(world_archive_view_probe PRIVATE
    voodka_toolset_world_archive)
add_test(NAME toolset.world_archive COMMAND world_archive_view_probe)
set_tests_properties(toolset.world_archive PROPERTIES
    TIMEOUT 10
    LABELS "area-viewers")

# Validation witness: exercise the Demo compatibility ABI over the Engine
# input worker and Demo-owned EOS scancode map.
add_executable(win32_input_abi_probe
    tools/validate/win32_input_abi_probe.cpp)
target_compile_definitions(win32_input_abi_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(win32_input_abi_probe PRIVATE platform)
target_link_libraries(win32_input_abi_probe PRIVATE voodka_runtime_test_support kernel32 user32)
add_test(NAME win32.input_abi COMMAND win32_input_abi_probe)
set_tests_properties(win32.input_abi PROPERTIES TIMEOUT 10)

# Validation witness: verify atomic pause state transitions,
# exact formatted diagnostics, and the audio-pump handoff through NASM.
add_executable(win32_pause_abi_probe
    tools/validate/win32_pause_abi_probe.cpp
    demo/voodka/compatibility/demo_pause_policy.asm)
target_compile_definitions(win32_pause_abi_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(win32_pause_abi_probe PRIVATE
    platform engine/contracts engine/platform/win32
    demo/voodka/compatibility)
target_link_libraries(win32_pause_abi_probe PRIVATE
    voodka_engine_input_win32 kernel32)
add_test(NAME win32.pause_abi COMMAND win32_pause_abi_probe)
set_tests_properties(win32.pause_abi PROPERTIES TIMEOUT 10)

# The reference Demo adapter shares Engine's atomic pause state but retains its
# own diagnostics and audio-pump response. Verify both transitions directly.
add_executable(demo_pause_reference_probe
    tools/validate/demo_pause_reference_probe.cpp
    demo/voodka/compatibility/demo_pause_reference.cpp)
target_compile_definitions(demo_pause_reference_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(demo_pause_reference_probe PRIVATE
    platform engine/contracts engine/platform/win32
    demo/voodka/compatibility)
target_link_libraries(demo_pause_reference_probe PRIVATE
    voodka_engine_input_win32 kernel32 user32)
add_test(NAME demo.pause_reference COMMAND demo_pause_reference_probe)
set_tests_properties(demo.pause_reference PROPERTIES TIMEOUT 10)

# Validation witness: validate scene boundaries,
# per-frame timeline calls, elapsed formatting, and transition-only logging.
add_executable(win32_progress_abi_probe
    tools/validate/win32_progress_abi_probe.cpp
    demo/voodka/timeline/progress.cpp
    demo/voodka/timeline/bridge_progress.asm
    engine/platform/win32/window_title.asm
    demo/voodka/diagnostics/demo_log_format.asm)
target_compile_definitions(win32_progress_abi_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN VOODKA_REFERENCE_BUILD=1
    ${VOODKA_DEBUG_TITLE_DEFINITION})
target_compile_options(win32_progress_abi_probe PRIVATE
    ${VOODKA_DEBUG_TITLE_ASM_OPTION})
target_include_directories(win32_progress_abi_probe PRIVATE
    platform engine/contracts
    demo/voodka/compatibility
    engine/platform/win32
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline")
target_link_libraries(win32_progress_abi_probe PRIVATE kernel32)
add_test(NAME win32.progress_abi COMMAND win32_progress_abi_probe)
set_tests_properties(win32.progress_abi PROPERTIES TIMEOUT 10)

# Validation witness: exercise the complete shipped NASM application
# bridge against namespace-vk stubs.  This covers scene parsing, seek/log
# adapters, startup forwarding, WndProc forwarding, and the path resolver.
add_executable(win32_application_abi_probe
    tools/validate/win32_application_abi_probe.cpp
    platform/bridge_application.asm)
target_compile_definitions(win32_application_abi_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(win32_application_abi_probe PRIVATE
    platform engine/contracts
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline"
    "${CMAKE_BINARY_DIR}/generated")
target_link_libraries(win32_application_abi_probe PRIVATE kernel32)
add_test(NAME win32.application_abi COMMAND win32_application_abi_probe)
set_tests_properties(win32.application_abi PROPERTIES TIMEOUT 10)

# Validation witness: exercise the production NASM soundtrack-path
# resolver, including override identity and the embedded-module identity.
add_executable(win32_music_path_probe tools/validate/win32_music_path_probe.cpp)
target_compile_definitions(win32_music_path_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
voodka_enable_repo_root_fallback(win32_music_path_probe)
target_link_libraries(win32_music_path_probe PRIVATE voodka_runtime_test_support kernel32)
add_test(NAME win32.music_path COMMAND win32_music_path_probe)
set_tests_properties(win32.music_path PROPERTIES TIMEOUT 10)

# Validation witness: exercise NASM seek precedence, scene-start table,
# self-test loop, audio-check default, and product callback propagation with C ABI
# service stubs; no window, GPU, or audio device is required.
add_executable(win32_app_modes_probe
    tools/validate/win32_app_modes_probe.cpp)
target_include_directories(win32_app_modes_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline")
target_compile_definitions(win32_app_modes_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(win32_app_modes_probe PRIVATE voodka_runtime_test_support kernel32)
add_test(NAME win32.app_modes COMMAND win32_app_modes_probe)
set_tests_properties(win32.app_modes PROPERTIES TIMEOUT 10)

# Validation witness: verify the production NASM subsystem-startup
# coordinator's service order, argument ABI, quit checkpoints, and rollback
# branches with platform/audio/GPU-free C ABI stubs.
add_executable(win32_app_startup_probe
    tools/validate/win32_app_startup_probe.cpp)
target_compile_definitions(win32_app_startup_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(win32_app_startup_probe PRIVATE platform)
target_link_libraries(win32_app_startup_probe PRIVATE voodka_runtime_test_support kernel32)
add_test(NAME win32.app_startup COMMAND win32_app_startup_probe)
set_tests_properties(win32.app_startup PROPERTIES TIMEOUT 10)

add_executable(shared_abi_header_probe
    tools/validate/shared_abi_headers_c.c
    tools/validate/demo_compatibility_abi_header_cpp.cpp)
target_include_directories(shared_abi_header_probe PRIVATE
    engine/core engine/core/memory engine/core/audio engine/core/render engine/platform/win32
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4")
add_test(NAME abi.header_c COMMAND shared_abi_header_probe)

# Compare every NASM-owned shared ABI constant and record offset against C
# sizeof/offsetof values. This guards the cross-language contract when its
# owning headers and includes evolve independently.
add_executable(shared_abi_layout_probe
    tools/validate/shared_abi_layout_probe.cpp
    tools/validate/shared_abi_layout_constants.asm)
target_include_directories(shared_abi_layout_probe PRIVATE
    engine/core/memory engine/platform/win32
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4")
add_test(NAME abi.shared_layout COMMAND shared_abi_layout_probe)
set_tests_properties(abi.shared_layout PROPERTIES TIMEOUT 10)

# Validation witness: exercise the shipped NASM host's logging,
# configuration-record construction, window failure, startup failure, seek,
# callback forwarding, arena-size, and final-shutdown order with ABI stubs.
add_executable(win32_app_host_probe
    tools/validate/win32_app_host_probe.cpp)
target_compile_definitions(win32_app_host_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(win32_app_host_probe PRIVATE
    platform
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32")
target_link_libraries(win32_app_host_probe PRIVATE voodka_runtime_test_support kernel32)
add_test(NAME win32.app_host COMMAND win32_app_host_probe)
set_tests_properties(win32.app_host PROPERTIES TIMEOUT 10)

# Validation witness: link the production NASM-decorated vk namespace
# symbols directly and verify logger/timeline sink and formatter contracts.
add_executable(win32_platform_abi_probe
    tools/validate/win32_platform_abi_probe.cpp
    demo/voodka/compatibility/demo_logging_win32.asm
    demo/voodka/timeline/timeline_trace_win32.asm)
target_compile_definitions(win32_platform_abi_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(win32_platform_abi_probe PRIVATE
    platform "${CMAKE_SOURCE_DIR}/engine/contracts"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32"
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(win32_platform_abi_probe PRIVATE kernel32)
add_test(NAME win32.platform_abi COMMAND win32_platform_abi_probe)
set_tests_properties(win32.platform_abi PROPERTIES TIMEOUT 10)

# Validation witness: compare the production NASM processorek Nevosolek
# scan converter
# against the C++ reference algorithm on deterministic triangle cases.
add_executable(processorek_nevosolek_raster_probe
    tools/validate/p4_raster_probe.cpp
    demo/voodka/scenes/p4/textured_triangle_rasterizer.asm)
target_compile_definitions(processorek_nevosolek_raster_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(processorek_nevosolek_raster_probe PRIVATE
    platform "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4")
set_property(SOURCE demo/voodka/scenes/p4/textured_triangle_rasterizer.asm APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/demo/voodka/render/shared_raster/scanline_setup.inc")
add_test(NAME processorek_nevosolek.raster COMMAND processorek_nevosolek_raster_probe)
set_tests_properties(processorek_nevosolek.raster PROPERTIES TIMEOUT 10)

# Exhaustively verify P4's exact unsigned 16-bit divide-by-six reduction and
# expose a reproducible two-IDIV versus MUL/SHR kernel benchmark.
add_executable(processorek_nevosolek_math_probe
    tools/validate/p4_math_probe.cpp
    tools/validate/p4_math_probe.asm)
target_include_directories(processorek_nevosolek_math_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4")
add_test(NAME processorek_nevosolek.math
    COMMAND processorek_nevosolek_math_probe)
set_tests_properties(processorek_nevosolek.math PROPERTIES TIMEOUT 10)

# Compile the production shared scanline setup macros in a leaf ABI wrapper and
# compare their single/dual-UV outputs against an independent integer model.
add_executable(renderer_scanline_setup_selftest
    tools/validate/scanline_setup_selftest.cpp
    tools/validate/scanline_setup_probe.asm)
target_compile_definitions(renderer_scanline_setup_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(renderer_scanline_setup_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
    "${CMAKE_SOURCE_DIR}/tools/validate")
set_source_files_properties(tools/validate/scanline_setup_probe.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/demo/voodka/render/shared_raster/scanline_setup.inc")
add_test(NAME renderer.scanline_setup COMMAND renderer_scanline_setup_selftest)
set_tests_properties(renderer.scanline_setup PROPERTIES TIMEOUT 10)

# Compile the exact signed-16 ripple step used by P2/P5/P7 and compare each
# stride/damping specialization with an independent arithmetic model.
add_executable(renderer_water_ripple_step_selftest
    tools/validate/water_ripple_step_selftest.cpp
    tools/validate/water_ripple_step_probe.asm)
target_compile_definitions(renderer_water_ripple_step_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(renderer_water_ripple_step_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render")
set_source_files_properties(tools/validate/water_ripple_step_probe.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/render/water_ripple_step.inc")
add_test(NAME renderer.water_ripple_step
         COMMAND renderer_water_ripple_step_selftest)
set_tests_properties(renderer.water_ripple_step PROPERTIES TIMEOUT 10)

# Prove the current P5 water texture/page addressing defects with canary-backed
# buffers and verify that a guarded traversal stays inside declared extents.
add_executable(water_p5_bounds_selftest tools/validate/water_p5_bounds_selftest.cpp)
target_compile_definitions(water_p5_bounds_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
add_test(NAME water.p5_bounds COMMAND water_p5_bounds_selftest)
set_tests_properties(water.p5_bounds PROPERTIES TIMEOUT 10)

# Name the exact wrapped-picture addressing policies and measure how often
# they leave their source assets; the enhanced policy must stay in range.
add_executable(water_edge_policy_selftest
    tools/validate/water_edge_policy_selftest.cpp)
target_compile_definitions(water_edge_policy_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
add_test(NAME water.edge_policy COMMAND water_edge_policy_selftest)
set_tests_properties(water.edge_policy PROPERTIES TIMEOUT 10)

# Compare the versioned C water records with their NASM sidecar and validate
# the declared P2/P5/P7 view extents.
add_executable(water_profile_bounds_selftest
    tools/validate/water_profile_bounds_selftest.cpp
    tools/validate/water_types_abi.asm)
target_compile_definitions(water_profile_bounds_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_profile_bounds_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
set_source_files_properties(tools/validate/water_types_abi.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/water/water_types.inc")
add_test(NAME water.profile_bounds COMMAND water_profile_bounds_selftest)
set_tests_properties(water.profile_bounds PROPERTIES TIMEOUT 10)

# Profile-keyed parity wrapper around the production signed-16 ripple oracle.
add_executable(water_ripple_oracle_selftest
    tools/validate/water_ripple_oracle_selftest.cpp
    tools/validate/water_ripple_oracle_probe.asm
    demo/voodka/reference/water_scene_profiles.cpp)
target_compile_definitions(water_ripple_oracle_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_ripple_oracle_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/engine/core/water"
    "${CMAKE_SOURCE_DIR}/demo/voodka/reference")
set_source_files_properties(tools/validate/water_ripple_oracle_probe.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/render/water_ripple_step.inc;${CMAKE_SOURCE_DIR}/engine/core/water/water_types.inc")
add_test(NAME water.ripple_oracle COMMAND water_ripple_oracle_selftest)
set_tests_properties(water.ripple_oracle PROPERTIES TIMEOUT 10)

# Deterministic float height field with explicit halo, ping-pong, drops, and
# fixed-step accumulator. No runtime coupling to scene code.
add_executable(water_field_selftest
    tools/validate/water_field_selftest.cpp
    engine/core/water/water_field.cpp)
target_compile_definitions(water_field_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_field_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.field_step COMMAND water_field_selftest)
set_tests_properties(water.field_step PROPERTIES TIMEOUT 30)

# Analytic Gerstner superposition with explicit steepness and Jacobian guards.
add_executable(water_gerstner_selftest
    tools/validate/water_gerstner_selftest.cpp
    engine/core/water/water_gerstner.cpp)
target_compile_definitions(water_gerstner_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_gerstner_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.gerstner COMMAND water_gerstner_selftest)
set_tests_properties(water.gerstner PROPERTIES TIMEOUT 30)

# INDEX8 water sampler that resolves palette colors before filtering.
add_executable(water_sampler_selftest
    tools/validate/water_sampler_selftest.cpp
    engine/core/water/water_sampler.cpp)
target_compile_definitions(water_sampler_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_sampler_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.sampler COMMAND water_sampler_selftest)
set_tests_properties(water.sampler PROPERTIES TIMEOUT 10)

# Physical shading kernels used by the enhanced water command path.
add_executable(water_shading_selftest
    tools/validate/water_shading_selftest.cpp
    engine/core/water/water_shading.cpp)
target_compile_definitions(water_shading_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_shading_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.shading COMMAND water_shading_selftest)
set_tests_properties(water.shading PROPERTIES TIMEOUT 10)

# Half-resolution planar reflection adapter for enhanced water.
add_executable(water_reflection_selftest
    tools/validate/water_reflection_selftest.cpp
    engine/core/water/water_reflection.cpp)
target_compile_definitions(water_reflection_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_reflection_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.reflection COMMAND water_reflection_selftest)
set_tests_properties(water.reflection PROPERTIES TIMEOUT 10)

# Deterministic quadtree LOD with 2:1 balance and crack-hiding skirts.
add_executable(water_lod_selftest
    tools/validate/water_lod_selftest.cpp
    engine/core/water/water_lod.cpp)
target_compile_definitions(water_lod_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_lod_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.lod COMMAND water_lod_selftest)
set_tests_properties(water.lod PROPERTIES TIMEOUT 10)

# Amortized temporal caustic field for enhanced water shading.
add_executable(water_caustics_selftest
    tools/validate/water_caustics_selftest.cpp
    engine/core/water/water_caustics.cpp)
target_compile_definitions(water_caustics_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_caustics_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.caustics COMMAND water_caustics_selftest)
set_tests_properties(water.caustics PROPERTIES TIMEOUT 10)

# Hysteretic above/below-surface transition state.
add_executable(water_underwater_selftest
    tools/validate/water_underwater_selftest.cpp
    engine/core/water/water_underwater.cpp)
target_compile_definitions(water_underwater_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_underwater_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.underwater COMMAND water_underwater_selftest)
set_tests_properties(water.underwater PROPERTIES TIMEOUT 10)

# Optional FFT spectrum provider with spectral derivatives.
add_executable(water_spectrum_selftest
    tools/validate/water_spectrum_selftest.cpp
    engine/core/water/water_spectrum.cpp)
target_compile_definitions(water_spectrum_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_spectrum_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.spectrum COMMAND water_spectrum_selftest)
set_tests_properties(water.spectrum PROPERTIES TIMEOUT 30)

# Scalar/SSE2/AVX2 row kernels with bit-exact parity gates.
add_executable(water_simd_selftest
    tools/validate/water_simd_selftest.cpp
    engine/core/water/water_simd.cpp
    engine/core/water/water_simd_sse2.cpp
    engine/core/water/water_simd_avx2.cpp)
target_compile_definitions(water_simd_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_simd_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.simd COMMAND water_simd_selftest)
set_tests_properties(water.simd PROPERTIES TIMEOUT 10)

# Deterministic row partitioning across worker counts.
add_executable(water_determinism_selftest
    tools/validate/water_determinism_selftest.cpp
    engine/core/water/water_field.cpp)
target_compile_definitions(water_determinism_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_determinism_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.determinism COMMAND water_determinism_selftest)
set_tests_properties(water.determinism PROPERTIES TIMEOUT 10)

# Cache-aligned field layout and bandwidth accounting.
add_executable(water_cache_selftest
    tools/validate/water_cache_selftest.cpp
    engine/core/water/water_field.cpp)
target_compile_definitions(water_cache_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_cache_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
target_link_libraries(water_cache_selftest PRIVATE kernel32)
add_test(NAME water.cache COMMAND water_cache_selftest)
set_tests_properties(water.cache PROPERTIES TIMEOUT 30)

# Measured tier defaults and explicit per-tier budgets.
add_executable(water_tiers_selftest
    tools/validate/water_tiers_selftest.cpp
    engine/core/water/water_tiers.cpp)
target_compile_definitions(water_tiers_selftest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_tiers_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.tiers COMMAND water_tiers_selftest)
set_tests_properties(water.tiers PROPERTIES TIMEOUT 10)

# First enhanced-renderer integration: typed P5 water surface command.
add_executable(water_surface_command_selftest
    tools/validate/water_surface_command_selftest.cpp
    platform/enhanced_renderer.cpp
    platform/enhanced_shadow_map.cpp
    platform/enhanced_generated_mip_builder.cpp
    platform/enhanced_scene_frame_contract.cpp
    platform/enhanced_palette_quantizer.cpp
    platform/enhanced_generated_mip_cache.cpp
    platform/enhanced_perspective_math.cpp
    platform/enhanced_contract_validation.cpp
    platform/enhanced_frame_budget.cpp
    platform/enhanced_filter_dispatch.cpp
    platform/enhanced_tile_executor.cpp
    platform/water_renderer.cpp
    engine/core/water/water_sampler.cpp
    engine/core/water/water_shading.cpp
    engine/core/water/water_reflection.cpp
    engine/core/water/water_caustics.cpp
    engine/core/water/water_underwater.cpp
    demo/voodka/reference/water_scene_profiles.cpp
    demo/voodka/reference/scene_indexed_compatibility_profile.cpp
    demo/voodka/reference/scene_geometry_policy.cpp
    demo/voodka/reference/scene_lighting_profiles.cpp
    platform/aa_post_filter.cpp
    demo/voodka/reference/projected_scene_profile.cpp
    platform/render_resource_adapter.cpp
    platform/enhanced_renderer_avx2.cpp)
target_compile_definitions(water_surface_command_selftest PRIVATE
    VOODKA_ENHANCED_RENDERER_TESTING NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_surface_command_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/platform"
    "${CMAKE_SOURCE_DIR}/demo/voodka/reference"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/water"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(water_surface_command_selftest PRIVATE
    voodka_engine_render_geometry voodka_engine_render
    voodka_enhanced_lighting_contract)
add_test(NAME water.surface_command COMMAND water_surface_command_selftest)
set_tests_properties(water.surface_command PROPERTIES TIMEOUT 30)
add_test(NAME water.enhanced_captures
         COMMAND water_surface_command_selftest --captures)
set_tests_properties(water.enhanced_captures PROPERTIES TIMEOUT 30)
add_test(NAME water.presentation_route
         COMMAND water_surface_command_selftest --routing)
set_tests_properties(water.presentation_route PROPERTIES TIMEOUT 30)
add_test(NAME water.exact_fallback
         COMMAND water_surface_command_selftest --fault)
set_tests_properties(water.exact_fallback PROPERTIES TIMEOUT 30)

# Immutable P2/P5/P7 water scene profiles with authored extents and drop rules.
add_executable(water_scene_profiles_selftest
    tools/validate/water_scene_profiles_selftest.cpp
    demo/voodka/reference/water_scene_profiles.cpp)
target_compile_definitions(water_scene_profiles_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_scene_profiles_selftest PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water"
    "${CMAKE_SOURCE_DIR}/demo/voodka/reference")
add_test(NAME water.scene_profiles COMMAND water_scene_profiles_selftest)
set_tests_properties(water.scene_profiles PROPERTIES TIMEOUT 10)

# Record the P5 mirror/water texture sequence and classify the exact OR rule.
add_executable(water_p5_mirror_sequence_selftest
    tools/validate/water_p5_mirror_sequence_selftest.cpp)
target_compile_definitions(water_p5_mirror_sequence_selftest PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
add_test(NAME water.p5_mirror_sequence COMMAND water_p5_mirror_sequence_selftest)
set_tests_properties(water.p5_mirror_sequence PROPERTIES TIMEOUT 10)

# Validation witness: validate the production NASM D3D11 service ABI,
# palette/frame recording, readback diagnostics, and lifecycle state.
add_executable(win32_d3d_dispatch_probe
    tools/validate/win32_d3d_dispatch_probe.cpp
    platform/win32_d3d_dispatch.asm
    demo/voodka/diagnostics/demo_stage_profiler.asm
    demo/voodka/diagnostics/demo_log_format.asm)
set_source_files_properties(platform/win32_d3d_dispatch.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc")
target_compile_definitions(win32_d3d_dispatch_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(win32_d3d_dispatch_probe PRIVATE
    platform "${CMAKE_SOURCE_DIR}/engine/contracts" "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32"
    "${CMAKE_SOURCE_DIR}/demo/voodka/diagnostics"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(win32_d3d_dispatch_probe PRIVATE kernel32)
add_test(NAME win32.d3d_dispatch COMMAND win32_d3d_dispatch_probe)
set_tests_properties(win32.d3d_dispatch PROPERTIES TIMEOUT 10)

# Validation witness: the shipped namespace-vk audio dispatch and dedicated
# player are NASM. The probe supplies player stubs and verifies every forward,
# disabled-mode default, variadic log call, and unconditional shutdown path.
add_executable(audio_dispatch_probe
    tools/validate/audio_dispatch_probe.cpp
    platform/audio_dispatch.asm)
target_compile_definitions(audio_dispatch_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_dispatch_probe PRIVATE
    platform "${CMAKE_SOURCE_DIR}/engine/contracts"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(audio_dispatch_probe PRIVATE kernel32)
add_test(NAME audio.dispatch COMMAND audio_dispatch_probe)
set_tests_properties(audio.dispatch PROPERTIES TIMEOUT 10)

# Phase 3B.6.7B.9.1 witness: compare the production seek lower_bound primitive
# against std::lower_bound over empty, duplicate, boundary, and randomized
# sorted tick tables before the live audio orchestration consumes it.
add_executable(audio_lookup_probe
    tools/validate/audio_lookup_probe.cpp
    engine/core/audio/engine_audio_lower_bound.asm)
target_compile_definitions(audio_lookup_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(audio_lookup_probe PRIVATE kernel32)
add_test(NAME audio.lookup COMMAND audio_lookup_probe)
set_tests_properties(audio.lookup PROPERTIES TIMEOUT 10)

# Phase 3B.6.7B.9.3 first synchronization slice: exercise the NASM state
# publish/increment/acknowledgement loop with a real Win32 helper thread.
add_executable(audio_sync_probe
    tools/validate/audio_sync_probe.cpp
    engine/platform/win32/audio_sync.asm)
target_compile_definitions(audio_sync_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_sync_probe PRIVATE platform engine/core/audio)
target_link_libraries(audio_sync_probe PRIVATE kernel32)
add_test(NAME audio.sync COMMAND audio_sync_probe)
set_tests_properties(audio.sync PROPERTIES TIMEOUT 10)

# Phase 3B.6.7B.9.6 seek gate: exercise assembly pause/ack, producer seek
# acknowledgement, ring flush, prebuffer, and resume across real Win32 workers.
add_executable(audio_seek_probe
    tools/validate/audio_seek_probe.cpp
    engine/platform/win32/audio_seek_transaction.asm
    engine/platform/win32/audio_sync.asm)
target_compile_definitions(audio_seek_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_seek_probe PRIVATE engine/core/audio)
target_link_libraries(audio_seek_probe PRIVATE kernel32)
add_test(NAME audio.seek COMMAND audio_seek_probe)
set_tests_properties(audio.seek PROPERTIES TIMEOUT 10)

# Phase 3B.6.7B.9.7 controller gate: exercise NASM ModPos/length/elapsed
# queries, pause/resume pump transitions, and self-check reporting.
add_executable(audio_controller_probe
    tools/validate/audio_controller_probe.cpp
    platform/audio_controller.asm)
target_compile_definitions(audio_controller_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_controller_probe PRIVATE
    engine/core/audio engine/platform/win32)
target_link_libraries(audio_controller_probe PRIVATE kernel32)
add_test(NAME audio.controller COMMAND audio_controller_probe)
set_tests_properties(audio.controller PROPERTIES TIMEOUT 10)

# Phase 3B.6.7B.9.8 lifecycle gate: exercise NASM audio initialization,
# record construction, rollback, play/stop publication, and teardown.
add_executable(audio_lifecycle_probe
    tools/validate/audio_lifecycle_probe.cpp
    platform/audio_lifecycle.asm)
target_compile_definitions(audio_lifecycle_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_lifecycle_probe PRIVATE
    engine/core/audio engine/platform/win32)
target_link_libraries(audio_lifecycle_probe PRIVATE kernel32)
add_test(NAME audio.lifecycle COMMAND audio_lifecycle_probe)
set_tests_properties(audio.lifecycle PROPERTIES TIMEOUT 10)

# Phase 3B.6.7B.9.8.2 seek-controller gate: exercise the public NASM
# ModPos/millisecond/order wrappers and metadata commit status contract.
add_executable(audio_seek_controller_probe
    tools/validate/audio_seek_controller_probe.cpp
    platform/audio_seek_controller.asm)
target_compile_definitions(audio_seek_controller_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_seek_controller_probe PRIVATE
    engine/core/audio engine/platform/win32)
target_link_libraries(audio_seek_controller_probe PRIVATE kernel32)
add_test(NAME audio.seek_controller COMMAND audio_seek_controller_probe)
set_tests_properties(audio.seek_controller PROPERTIES TIMEOUT 10)

# E03c3 Engine runtime contract: execute the real runtime/state/control/query/
# seek assembly with deterministic Toolset service fakes. The real Win32
# worker coordinator and cross-thread transaction are covered by separate
# probes.
add_executable(engine_audio_runtime_probe
    tools/validate/engine_audio_runtime_probe.cpp
    engine/platform/win32/audio_runtime_state.asm
    engine/platform/win32/audio_runtime.asm
    engine/platform/win32/audio_runtime_control.asm
    engine/platform/win32/audio_runtime_query.asm
    engine/platform/win32/audio_runtime_seek.asm
    engine/core/audio/engine_audio_lower_bound.asm)
target_compile_definitions(engine_audio_runtime_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(engine_audio_runtime_probe PRIVATE
    engine/core/audio engine/platform/win32)
target_link_libraries(engine_audio_runtime_probe PRIVATE kernel32)
add_test(NAME audio.engine_runtime COMMAND engine_audio_runtime_probe)
set_tests_properties(audio.engine_runtime PROPERTIES TIMEOUT 10)

# E07 timer gates cover the shared Engine clock and Demo exact/reference policy:
# pacing, pause/input response, cancellation, fast replay, and frame counters.
add_executable(demo_timing_adapter_probe
    tools/validate/demo_timing_adapter_probe.cpp
    demo/voodka/timeline/demo_timing_adapter.asm
    engine/platform/win32/engine_timer_win32.asm)
set_source_files_properties(
    demo/voodka/timeline/demo_timing_adapter.asm
    engine/platform/win32/engine_timer_win32.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_timer_abi.inc")
target_compile_definitions(demo_timing_adapter_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(demo_timing_adapter_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/contracts"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline")
target_link_libraries(demo_timing_adapter_probe PRIVATE kernel32)
add_test(NAME timer.asm_probe COMMAND demo_timing_adapter_probe)
set_tests_properties(timer.asm_probe PROPERTIES TIMEOUT 10)

add_executable(engine_timer_probe
    tools/validate/engine_timer_probe.cpp
    engine/platform/win32/engine_timer_win32.asm)
set_source_files_properties(
    engine/platform/win32/engine_timer_win32.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_timer_abi.inc")
target_include_directories(engine_timer_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/platform/win32")
target_compile_definitions(engine_timer_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(engine_timer_probe PRIVATE kernel32)
add_test(NAME engine.win32_timer COMMAND engine_timer_probe)
set_tests_properties(engine.win32_timer PROPERTIES TIMEOUT 10)

add_executable(demo_timer_reference_probe
    tools/validate/demo_timer_reference_probe.cpp
    demo/voodka/timeline/timer_reference.cpp
    engine/platform/win32/engine_timer_win32.asm)
set_source_files_properties(
    engine/platform/win32/engine_timer_win32.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_timer_abi.inc")
target_include_directories(demo_timer_reference_probe PRIVATE
    platform
    "${CMAKE_SOURCE_DIR}/engine/contracts"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline")
target_compile_definitions(demo_timer_reference_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN VOODKA_REFERENCE_BUILD=1)
target_link_libraries(demo_timer_reference_probe PRIVATE kernel32)
add_test(NAME demo.timer_reference COMMAND demo_timer_reference_probe)
set_tests_properties(demo.timer_reference PROPERTIES TIMEOUT 10)

# Phase 3B.6.7C.2 bridge gate: exercise NASM selector, palette, present, and
# fixed-arena-pointer and capacity C ABI services.
add_executable(bridge_services_probe
    tools/validate/bridge_services_probe.cpp
    demo/voodka/compatibility/bridge_services.asm)
set_source_files_properties(demo/voodka/compatibility/bridge_services.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/demo_memory_contract.inc")
target_compile_definitions(bridge_services_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(bridge_services_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(bridge_services_probe PRIVATE kernel32)
add_test(NAME bridge.services COMMAND bridge_services_probe)
set_tests_properties(bridge.services PROPERTIES TIMEOUT 10)

# Validation witness: exercise the C++ Demo compatibility providers directly
# against namespace-vk platform fakes, without creating a window or audio device.
add_executable(bridge_reference_services_probe
    tools/validate/bridge_reference_services_probe.cpp
    demo/voodka/compatibility/demo_compatibility_reference.cpp)
target_compile_definitions(bridge_reference_services_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN VOODKA_REFERENCE_BUILD=1)
target_include_directories(bridge_reference_services_probe PRIVATE
    platform "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(bridge_reference_services_probe PRIVATE kernel32)
add_test(NAME bridge.reference_services COMMAND bridge_reference_services_probe)
set_tests_properties(bridge.reference_services PROPERTIES TIMEOUT 10)

# Phase 3B.6.7C.3 bridge gate: exercise NASM wait-vbl delta, ModPos, elapsed
# audio time, playback, and seek forwarding adapters.
add_executable(bridge_timing_audio_probe
    tools/validate/bridge_timing_audio_probe.cpp
    demo/voodka/compatibility/bridge_timing_audio.asm)
target_compile_definitions(bridge_timing_audio_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(bridge_timing_audio_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline")
target_link_libraries(bridge_timing_audio_probe PRIVATE kernel32)
add_test(NAME bridge.timing_audio COMMAND bridge_timing_audio_probe)
set_tests_properties(bridge.timing_audio PROPERTIES TIMEOUT 10)

# Phase 3B.6.7C.4 file/key-map bridge gates: exercise NASM forwarding to the
# existing arena/input owners and preserve the 128-byte normalization contract.
add_executable(bridge_file_probe
    tools/validate/bridge_file_probe.cpp
    demo/voodka/compatibility/bridge_file_input.asm)
target_compile_definitions(bridge_file_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(bridge_file_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(bridge_file_probe PRIVATE kernel32)
add_test(NAME bridge.file COMMAND bridge_file_probe)
set_tests_properties(bridge.file PROPERTIES TIMEOUT 10)

add_executable(bridge_input_probe
    tools/validate/bridge_input_probe.cpp
    demo/voodka/compatibility/bridge_file_input.asm)
target_compile_definitions(bridge_input_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(bridge_input_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(bridge_input_probe PRIVATE kernel32)
add_test(NAME bridge.input COMMAND bridge_input_probe)
set_tests_properties(bridge.input PROPERTIES TIMEOUT 10)

# Phase 3B.6.7C.5 shutdown/logging bridge gates: exercise direct teardown
# service dispatch and the production variadic formatter/sink boundary.
add_executable(bridge_shutdown_probe
    tools/validate/bridge_shutdown_probe.cpp
    platform/bridge_shutdown.asm)
target_compile_definitions(bridge_shutdown_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(bridge_shutdown_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility")
target_link_libraries(bridge_shutdown_probe PRIVATE kernel32)
add_test(NAME bridge.shutdown COMMAND bridge_shutdown_probe)
set_tests_properties(bridge.shutdown PROPERTIES TIMEOUT 10)

add_executable(bridge_log_probe
    tools/validate/bridge_log_probe.cpp
    platform/bridge_log.asm
    demo/voodka/diagnostics/demo_log_format.asm)
target_compile_definitions(bridge_log_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(bridge_log_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/contracts")
target_link_libraries(bridge_log_probe PRIVATE kernel32)
add_test(NAME bridge.log COMMAND bridge_log_probe)
set_tests_properties(bridge.log PROPERTIES TIMEOUT 10)

# Phase 3B.6.7B.9.5 lifecycle gate: exercise NASM startup, rollback, join,
# and Win32 CreateThread/WaitForSingleObject/CloseHandle ownership.
add_executable(audio_workers_probe
    tools/validate/audio_workers_probe.cpp
    engine/platform/win32/audio_workers.asm)
target_compile_definitions(audio_workers_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_workers_probe PRIVATE engine/core/audio)
target_link_libraries(audio_workers_probe PRIVATE kernel32)
add_test(NAME audio.workers COMMAND audio_workers_probe)
set_tests_properties(audio.workers PROPERTIES TIMEOUT 10)

# Phase 1 feasibility gate: the host creates only a hidden HWND and COM
# apartment; the D3D11 device, COM vtable calls, GPU readback, Present, and
# Release sequence are implemented directly in NASM.
add_executable(d3d11_asm_probe
    tools/validate/d3d11_asm_probe.cpp
    tools/validate/fixtures/d3d11_asm_probe.asm)
target_compile_definitions(d3d11_asm_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(d3d11_asm_probe PRIVATE
    voodka_runtime_test_support d3d11 dxgi ole32 user32 gdi32
)
add_test(NAME d3d11.asm_probe COMMAND d3d11_asm_probe)

add_executable(d3d11_asm_present_probe tools/validate/d3d11_asm_present_probe.cpp)
target_compile_definitions(d3d11_asm_present_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(d3d11_asm_present_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32")
target_link_libraries(d3d11_asm_present_probe PRIVATE
    voodka_runtime_test_support d3d11 dxgi ole32 user32 gdi32
)
add_test(NAME d3d11.asm_present_probe COMMAND d3d11_asm_present_probe)

add_executable(engine_d3d11_presenter_abi_probe
    tools/validate/engine_d3d11_presenter_abi_probe.c
    tools/validate/engine_d3d11_presenter_abi_probe.cpp)
target_include_directories(engine_d3d11_presenter_abi_probe PRIVATE
    engine/core engine/core/render
    engine/platform/win32)
add_test(NAME engine.d3d11_presenter_abi
    COMMAND engine_d3d11_presenter_abi_probe)
set_tests_properties(engine.d3d11_presenter_abi PROPERTIES TIMEOUT 10)

# Live Toolset witness for the Engine C++ provider: invalid views, padded rows,
# RGB6/indexed output, optional RGBA output, readback layout, bars and scaling.
add_executable(engine_d3d11_presenter_probe
    tools/validate/engine_d3d11_presenter_probe.cpp)
target_compile_definitions(engine_d3d11_presenter_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(engine_d3d11_presenter_probe PRIVATE
    engine/core
    engine/platform/win32)
target_link_libraries(engine_d3d11_presenter_probe PRIVATE
    voodka_engine_d3d11_presenter_win32 ole32 user32)
add_test(NAME engine.d3d11_presenter_live
    COMMAND engine_d3d11_presenter_probe)
set_tests_properties(engine.d3d11_presenter_live PROPERTIES TIMEOUT 120)

add_executable(presentation_layout_test
    tools/validate/presentation_layout_test.cpp)
target_compile_definitions(presentation_layout_test PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(presentation_layout_test PRIVATE
    engine/core/render)
add_test(NAME presentation.layout COMMAND presentation_layout_test)
set_tests_properties(presentation.layout PROPERTIES TIMEOUT 10)

add_executable(engine_platform_settings_probe
    tools/validate/engine_platform_settings_probe.cpp)
target_compile_definitions(engine_platform_settings_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(engine_platform_settings_probe PRIVATE
    engine/platform/win32)
target_link_libraries(engine_platform_settings_probe PRIVATE
    voodka_engine_platform_settings_win32 dxgi kernel32)
add_test(NAME engine.platform_settings
    COMMAND engine_platform_settings_probe)
set_tests_properties(engine.platform_settings PROPERTIES TIMEOUT 10)

add_executable(startup_config_dialog_probe
    tools/validate/startup_config_dialog_probe.cpp
    "${CMAKE_SOURCE_DIR}/platform/voodka_app_icon.rc")
target_compile_definitions(startup_config_dialog_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(startup_config_dialog_probe PRIVATE
    platform
    engine/platform/win32)
target_link_libraries(startup_config_dialog_probe PRIVATE
    voodka_startup_config_win32 voodka_engine_window_win32
    user32 gdi32 ole32 dxgi kernel32)
add_test(NAME win32.startup_dialog
    COMMAND startup_config_dialog_probe --configure)
set_tests_properties(win32.startup_dialog PROPERTIES TIMEOUT 30)

# Phase 2G feasibility gate: the C++ host only prints the report. NASM owns
# COM initialization, WASAPI endpoint activation, event-driven client setup,
# render-buffer acquisition/release, and ordered teardown.
add_executable(audio_wasapi_asm_probe
    tools/validate/audio_wasapi_asm_probe.cpp
    tools/validate/fixtures/audio_wasapi_probe.asm)
target_compile_definitions(audio_wasapi_asm_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_wasapi_asm_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/contracts")
target_link_libraries(audio_wasapi_asm_probe PRIVATE
    voodka_engine_win32 ole32 kernel32)
add_test(NAME audio.wasapi_asm_probe COMMAND audio_wasapi_asm_probe)

# Toolset timed harness around the production Engine.Platform.Win32 worker.
# Engine owns COM/WASAPI and the ring consumer; validation owns duration,
# synthetic silence/PCM modes, reports, and the optional borrowed-buffer tap.
add_executable(audio_thread_asm_probe
    tools/validate/audio_thread_asm_probe.cpp
    tools/validate/audio_thread_probe_host.cpp)
target_compile_definitions(audio_thread_asm_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_thread_asm_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/tools/validate"
    engine/core/audio engine/platform/win32)
target_link_libraries(audio_thread_asm_probe PRIVATE
    voodka_engine_win32 ole32 kernel32)
add_test(NAME audio.thread_asm_probe COMMAND audio_thread_asm_probe)

# The host pre-renders the exact native assembly tracker/mixer stream, then
# passes immutable PCM and tick/ModPos timing arrays to the assembly worker.
# NASM performs the signed-16 stereo device copy and publishes the post-copy
# timeline snapshot. The probe checks consumed PCM against the native stream.
add_executable(audio_pcm_thread_probe
    tools/validate/audio_pcm_thread_probe.cpp
    tools/validate/audio_thread_probe_host.cpp)
target_compile_definitions(audio_pcm_thread_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_pcm_thread_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/tools/validate"
    engine/core/audio engine/platform/win32)
target_link_libraries(audio_pcm_thread_probe PRIVATE
    voodka_engine_win32 ole32 kernel32)
add_test(NAME audio.pcm_thread_probe
         COMMAND audio_pcm_thread_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod")

# Phase 2Q feasibility gate: a live NASM tracker/mixer producer feeds the
# bounded PCM/ModPos ring while the assembly-owned WASAPI worker consumes it
# under the real device clock.  The control modes additionally exercise
# ordered pause/resume and a coordinated tracker/mixer seek with a ring flush.
# The production executable uses the same project-owned tracker/mixer service;
# these probes remain long-run synchronization and transport gates.
add_executable(audio_live_wasapi_probe
    tools/validate/audio_live_wasapi_probe.cpp
    tools/validate/audio_thread_probe_host.cpp)
target_compile_definitions(audio_live_wasapi_probe PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(audio_live_wasapi_probe PRIVATE
    "${CMAKE_SOURCE_DIR}/tools/validate"
    engine/core/audio engine/platform/win32)
target_link_libraries(audio_live_wasapi_probe PRIVATE
    voodka_engine_win32 ole32 kernel32)
add_test(NAME audio.live_wasapi_probe
         COMMAND audio_live_wasapi_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod")
add_test(NAME audio.live_wasapi_control
         COMMAND audio_live_wasapi_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod" --control)
add_test(NAME audio.live_wasapi_seek
         COMMAND audio_live_wasapi_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod" --seek)
add_test(NAME audio.live_wasapi_stress
         COMMAND audio_live_wasapi_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod" --stress)
add_test(NAME audio.live_wasapi_longrun
         COMMAND audio_live_wasapi_probe
                 "${VOODKA_REPO_ROOT}/music/amnezja2.mod" --longrun)
add_test(NAME audio.assembly_demo_oko_szklo
         COMMAND VOODKA --scene oko-szklo)
set_tests_properties(audio.assembly_demo_oko_szklo PROPERTIES TIMEOUT 90)
# The raster primitive cross-check does not exercise the live P4 face loop;
# keep a short scene-level smoke gate so saved-register/local-stack regressions
# fail before the unrestricted production run.
add_test(NAME render.assembly_p4_scene
         COMMAND VOODKA --part 4 --auto-close-ms 3000)
set_tests_properties(render.assembly_p4_scene PROPERTIES TIMEOUT 30)
# Exact-path object loading must remain live in both scenes that consume the
# shared Demo materializer. These scene smokes catch link/initialization
# regressions that the isolated loader format cross-check cannot observe.
add_test(NAME render.assembly_p2_scene
         COMMAND VOODKA --part 2 --auto-close-ms 2500)
set_tests_properties(render.assembly_p2_scene PROPERTIES TIMEOUT 30)
add_test(NAME render.assembly_p5_scene
         COMMAND VOODKA --part 5 --auto-close-ms 2500)
set_tests_properties(render.assembly_p5_scene PROPERTIES TIMEOUT 30)
if(Python3_Interpreter_FOUND)
    add_test(NAME render.assembly_p4_fullframe
        COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/tools/validate/p4_production_frame_parity.py"
                "$<TARGET_FILE:VOODKA>")
    set_tests_properties(render.assembly_p4_fullframe PROPERTIES
        TIMEOUT 90
        LABELS "requires-desktop;requires-d3d11")
endif()
add_test(NAME audio.assembly_demo_pause
         COMMAND VOODKA --scene oko-szklo --auto-pause-ms 1000)
set_tests_properties(audio.assembly_demo_pause PROPERTIES TIMEOUT 90)
add_test(NAME audio.assembly_demo_close
         COMMAND VOODKA --scene oko-szklo --auto-close-ms 2000)
set_tests_properties(audio.assembly_demo_close PROPERTIES TIMEOUT 30)
# Phase 3B.6.7C.6.6: the shipped image must enter and exit through the native
# NASM process entry, not the CRT WinMain transfer that preceded it.
add_test(NAME win32.production_entry
         COMMAND VOODKA --scene oko-szklo --auto-close-ms 2000)
set_tests_properties(win32.production_entry PROPERTIES TIMEOUT 30)
add_test(NAME audio.assembly_audio_fail_device
         COMMAND VOODKA --scene oko-szklo)
set_tests_properties(audio.assembly_audio_fail_device PROPERTIES
    TIMEOUT 30
    WILL_FAIL TRUE
    ENVIRONMENT "VOODKA_ASM_AUDIO_FAIL_DEVICE=1"
    PASS_REGULAR_EXPRESSION "forced device failure injection;assembly audio initialization failed")

add_test(NAME audio.reference_demo_close
         COMMAND VOODKA_REFERENCE --scene oko-szklo --auto-close-ms 2000)
set_tests_properties(audio.reference_demo_close PROPERTIES TIMEOUT 30)
add_test(NAME audio.reference_native_selfcheck
         COMMAND VOODKA_REFERENCE --audiocheck 3)
set_tests_properties(audio.reference_native_selfcheck PROPERTIES TIMEOUT 30)
add_test(NAME audio.reference_native_headless_selfcheck
         COMMAND VOODKA_REFERENCE --audiocheck 3)
set_tests_properties(audio.reference_native_headless_selfcheck PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "VOODKA_NOAUDIO=1")
add_test(NAME render.enhanced_p2_scene
         COMMAND VOODKA_REFERENCE --part 2 --auto-close-ms 2500)
set_tests_properties(render.enhanced_p2_scene PROPERTIES TIMEOUT 30)
add_test(NAME render.enhanced_p5_scene
         COMMAND VOODKA_REFERENCE --part 5 --auto-close-ms 2500)
set_tests_properties(render.enhanced_p5_scene PROPERTIES TIMEOUT 30)
add_test(NAME render.enhanced_p5_exit
         COMMAND VOODKA_REFERENCE --part 5 --auto-close-ms 80000)
set_tests_properties(render.enhanced_p5_exit PROPERTIES TIMEOUT 100)
foreach(part RANGE 1 8)
    if(part EQUAL 2 OR part EQUAL 5)
        continue()
    endif()
    add_test(NAME render.enhanced_p${part}_scene
             COMMAND VOODKA_REFERENCE --part ${part} --auto-close-ms 2500)
    set_tests_properties(render.enhanced_p${part}_scene PROPERTIES TIMEOUT 30)
endforeach()
foreach(part RANGE 1 8)
    add_test(NAME render.reference_assembly_p${part}_scene
             COMMAND VOODKA_REFERENCE --asm-present
                     --part ${part} --auto-close-ms 2500)
    set_tests_properties(render.reference_assembly_p${part}_scene PROPERTIES
        TIMEOUT 30)
endforeach()
add_test(NAME render.exact_opt_out
         COMMAND VOODKA_REFERENCE --renderer=exact
                 --part 1 --auto-close-ms 1500)
set_tests_properties(render.exact_opt_out PROPERTIES
    TIMEOUT 30)
add_test(NAME render.enhanced_fxaa_post_filter
         COMMAND VOODKA_REFERENCE --part 1
                 --renderer=enhanced --aa=coverage4 --enhanced-scale=1
                 --post-aa=fxaa --enhanced-output=rgba
                 --auto-close-ms=2500)
set_tests_properties(render.enhanced_fxaa_post_filter PROPERTIES TIMEOUT 30)

# ---- test-suite classification ---------------------------------------------
# The default suite is the portable unit layer.  These tests use deterministic
# inputs and C ABI fakes for platform services; they do not open files, create
# windows, activate D3D11/WASAPI, or run the production executable.  Keep this
# list explicit: adding a new test requires an intentional suite decision.
set(VOODKA_UNIT_TESTS
    vodka.asset_ids
    vodka.archive_view
    toolset.world_archive
    engine.xz_decode
    engine.win32_file_writer
    engine.win32_crash_lock
    demo.vpk1_decode
    engine.audio_module_contract
    engine.audio_storage
    audio.native_golden
    audio.native_conformance
    audio.golden_manifest
    engine.audio_pcm_stream_contract
    audio.engine_runtime
    abi.engine_audio_runtime
    engine.crosscheck
    engine.vertex_normals_crosscheck
    abi.engine_vertex_normals
    engine.fixed_rotation_crosscheck
    abi.engine_fixed_rotation
    engine.radix_sort_crosscheck
    abi.engine_radix_sort
    engine.asset_views
    renderer.texture_triangle.crosscheck
    palette.crosscheck
    toonel.crosscheck
    mrotate.crosscheck
    cammat.crosscheck
    persp.crosscheck
    v2d.crosscheck
    normals.crosscheck
    loader.crosscheck
    vrot.crosscheck
    vvis.crosscheck
    cpu_renderer.crosscheck
    software_sprite_compositor.unit
    demo.timeline_modpos_read_trace
    enhanced_renderer.unit
    renderer.scene_exact_callback_abi
    renderer.scene_exact_callback_raster
    enhanced_renderer.geometry_quality
    enhanced_renderer.post_filter
    vprep.crosscheck
    geometry.simd_candidates
    geometry.perspective_candidates
    vr_object_draw.crosscheck
    vr_world_loop.crosscheck
    renderer_contract.layout
    presentation.layout
    engine.platform_settings
    engine.d3d11_presenter_abi
    renderer_contract.pass_plan
    renderer_contract.mesh_plan
    renderer_contract.compatibility_profile
    renderer.scanline_setup
    renderer.water_ripple_step
    water.p5_bounds
    water.edge_policy
    water.profile_bounds
    water.ripple_oracle
    water.field_step
    water.gerstner
    water.sampler
    water.shading
    water.reflection
    water.lod
    water.caustics
    water.underwater
    water.spectrum
    water.simd
    water.determinism
    water.cache
    water.tiers
    water.surface_command
    water.enhanced_captures
    water.presentation_route
    water.exact_fallback
    win32.log_format


    win32.pause_abi
    demo.pause_reference
    win32.progress_abi
    win32.application_abi
    win32.app_modes
    win32.app_startup
    abi.header_c
    abi.shared_layout
    win32.app_host
    win32.platform_abi
    demo.memory_contract
    processorek_nevosolek.raster
    processorek_nevosolek.math
    audio.dispatch
    audio.lookup
    audio.seek_controller
    bridge.services
    bridge.reference_services
    bridge.timing_audio
    bridge.file
    bridge.input
    bridge.shutdown
    bridge.log)
if(Python3_Interpreter_FOUND)
    list(APPEND VOODKA_UNIT_TESTS
        abi.asm_symbols
        renderer_contract_baseline.integrity)
    if(MSVC)
        list(APPEND VOODKA_UNIT_TESTS
            abi.demo_compatibility_providers
            abi.demo_reference_isolation)
    endif()
endif()

# Everything below crosses a machine, filesystem, archive, real-time, Win32,
# graphics, audio, or packaged-runtime boundary.  These remain in the build
# and are available with -TestSuite Integration or the voodka_integration_tests
# target; they are deliberately not part of the release CI unit gate.
set(VOODKA_INTEGRATION_TESTS
    virtual.world_golden
    enhanced_renderer.parallel
    swiatynia_city.path.crosscheck
    swiatynia_city.world.crosscheck
    vodka.golden_hash
    toolset.sin_tables_baseline
    v3d.crosscheck
    tablica3.crosscheck
    pal.integrity
    audio.mod_stream
    audio.live_tracker
    audio.live_ring
    win32.runtime_probe
    win32.startup_dialog
    engine.win32_window
    engine.win32_input
    win32.crash_report
    demo.crash_report_reference
    win32.log_sink
    win32.log_api
    win32.timeline_sink
    win32.arena_service
    win32.arena_prefix
    engine.memory_exact
    engine.memory_reference
    abi.engine_memory_selection
    abi.engine_audio_worker_boundary
    win32.input_abi
    win32.music_path
    win32.d3d_dispatch
    audio.sync
    audio.seek
    audio.controller
    audio.lifecycle
    timer.asm_probe
    engine.win32_timer
    demo.timer_reference
    audio.workers
    d3d11.asm_probe
    d3d11.asm_present_probe
    engine.d3d11_presenter_live
    audio.wasapi_asm_probe
    audio.thread_asm_probe
    audio.pcm_thread_probe
    audio.live_wasapi_probe
    audio.live_wasapi_control
    audio.live_wasapi_seek
    audio.live_wasapi_stress
    audio.live_wasapi_longrun
    audio.assembly_demo_oko_szklo
    render.assembly_p4_scene
    render.assembly_p2_scene
    render.assembly_p5_scene
    audio.assembly_demo_pause
    audio.assembly_demo_close
    win32.production_entry
    audio.assembly_audio_fail_device
    audio.reference_demo_close
    audio.reference_native_selfcheck
    audio.reference_native_headless_selfcheck
    engine.audio_pcm_stream_live
    render.enhanced_p2_scene
    render.enhanced_p5_scene
    render.enhanced_p5_exit
    render.enhanced_p1_scene
    render.enhanced_p3_scene
    render.enhanced_p4_scene
    render.enhanced_p6_scene
    render.enhanced_p7_scene
    render.enhanced_p8_scene
    render.reference_assembly_p1_scene
    render.reference_assembly_p2_scene
    render.reference_assembly_p3_scene
    render.reference_assembly_p4_scene
    render.reference_assembly_p5_scene
    render.reference_assembly_p6_scene
    render.reference_assembly_p7_scene
    render.reference_assembly_p8_scene
    render.enhanced_fxaa_post_filter
    render.exact_opt_out
    audio.native_golden
    audio.native_conformance)
if(Python3_Interpreter_FOUND)
    list(APPEND VOODKA_INTEGRATION_TESTS
        pal.repro jjdj.repro build.addr32 render.assembly_p4_fullframe)
endif()

set_property(TEST ${VOODKA_UNIT_TESTS} APPEND PROPERTY LABELS "unit")
set_property(TEST ${VOODKA_INTEGRATION_TESTS} APPEND PROPERTY LABELS "integration")

# Acceptance labels are orthogonal to unit/integration and environment labels.
# Each test is assigned only to dimensions its oracle actually exercises.
function(voodka_label_acceptance label)
    set_property(TEST ${ARGN} APPEND PROPERTY LABELS "${label}")
endfunction()

voodka_label_acceptance(math-kernel-equality
    engine.crosscheck
    engine.vertex_normals_crosscheck
    engine.fixed_rotation_crosscheck
    renderer.texture_triangle.crosscheck
    toonel.crosscheck
    mrotate.crosscheck
    cammat.crosscheck
    persp.crosscheck
    v2d.crosscheck
    normals.crosscheck
    vrot.crosscheck
    vvis.crosscheck
    cpu_renderer.crosscheck
    vprep.crosscheck
    vr_object_draw.crosscheck
    vr_world_loop.crosscheck
    swiatynia_city.path.crosscheck
    swiatynia_city.world.crosscheck
    processorek_nevosolek.raster
    renderer.water_ripple_step
    water.p5_bounds
    water.edge_policy
    water.p5_mirror_sequence
    water.profile_bounds
    water.scene_profiles
    water.ripple_oracle
    water.field_step
    water.gerstner
    water.sampler
    water.shading
    water.reflection
    water.lod
    water.caustics
    water.underwater
    water.spectrum
    water.simd
    water.determinism
    water.cache
    water.tiers
    water.surface_command
    water.enhanced_captures
    water.presentation_route
    water.exact_fallback)

# These tests compare complete indexed outputs across implementations or worker
# schedules, including production P4 frames against the trace-paired C++ model.
voodka_label_acceptance(indexed-frame-equality
    cpu_renderer.crosscheck
    enhanced_renderer.parallel)
if(Python3_Interpreter_FOUND)
    voodka_label_acceptance(indexed-frame-equality
        render.assembly_p4_fullframe)
endif()

set(VOODKA_PALETTE_TIMING_EQUALITY_TESTS
    palette.crosscheck
    pal.integrity
    audio.native_golden
    timer.asm_probe
    bridge.timing_audio)
if(Python3_Interpreter_FOUND)
    list(APPEND VOODKA_PALETTE_TIMING_EQUALITY_TESTS pal.repro jjdj.repro)
endif()
voodka_label_acceptance(palette-timing-equality
    ${VOODKA_PALETTE_TIMING_EQUALITY_TESTS})
if(Python3_Interpreter_FOUND)
    voodka_label_acceptance(palette-timing-equality
        render.assembly_p4_fullframe)
endif()

voodka_label_acceptance(enhanced-visual-quality
    enhanced_renderer.unit)
voodka_label_acceptance(enhanced-visual-quality
    enhanced_renderer.post_filter
    render.enhanced_fxaa_post_filter)

voodka_label_acceptance(runtime-stability
    win32.runtime_probe
    win32.app_startup
    win32.app_host
    win32.startup_dialog
    win32.production_entry
    enhanced_renderer.parallel
    audio.workers
    audio.lifecycle
    audio.live_wasapi_stress
    audio.live_wasapi_longrun
    audio.assembly_demo_oko_szklo
    render.assembly_p4_scene
    render.assembly_p2_scene
    render.assembly_p5_scene
    audio.assembly_demo_pause
    audio.assembly_demo_close
    audio.assembly_audio_fail_device
    audio.reference_demo_close
    render.enhanced_p1_scene
    render.enhanced_p2_scene
    render.enhanced_p3_scene
    render.enhanced_p4_scene
    render.enhanced_p5_scene
    render.enhanced_p6_scene
    render.enhanced_p7_scene
    render.enhanced_p8_scene
    audio.reference_native_selfcheck)
if(Python3_Interpreter_FOUND)
    voodka_label_acceptance(runtime-stability
        render.assembly_p4_fullframe)
endif()

if(VOODKA_REGISTER_PERFORMANCE_TESTS)
    add_test(NAME vr_world_loop.performance
        COMMAND vr_world_loop_selftest --benchmark)
    set_tests_properties(vr_world_loop.performance PROPERTIES
        LABELS "performance"
        RUN_SERIAL TRUE
        TIMEOUT 600)
    add_test(NAME cpu_renderer.performance COMMAND cpu_renderer_bench)
    set_tests_properties(cpu_renderer.performance PROPERTIES
        LABELS "performance"
        RUN_SERIAL TRUE
        SKIP_RETURN_CODE 77
        TIMEOUT 600)
    add_test(NAME enhanced_renderer.performance COMMAND enhanced_renderer_bench)
    set_tests_properties(enhanced_renderer.performance PROPERTIES
        LABELS "performance"
        RUN_SERIAL TRUE
        TIMEOUT 900)
    add_executable(water_enhanced_bench
    tools/validate/water_enhanced_bench.cpp
    engine/core/water/water_field.cpp
    engine/core/water/water_gerstner.cpp
    engine/core/water/water_sampler.cpp
    engine/core/water/water_spectrum.cpp)
target_compile_definitions(water_enhanced_bench PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(water_enhanced_bench PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/water")
add_test(NAME water.enhanced.performance COMMAND water_enhanced_bench)

    add_test(NAME water.performance COMMAND water_pass_bench)
    set_tests_properties(water.performance PROPERTIES
        LABELS "performance"
        RUN_SERIAL TRUE
        TIMEOUT 600)
    set_tests_properties(water.enhanced.performance PROPERTIES
        LABELS "performance"
        RUN_SERIAL TRUE
        TIMEOUT 600)

endif()

# Sub-suite targets keep local invocation discoverable for IDEs and command
# line users.  The build script builds the project first, then invokes the same
# filters; raw ctest without a label remains the complete local matrix.
add_custom_target(voodka_unit_tests
    COMMAND "${CMAKE_CTEST_COMMAND}"
            --test-dir "${CMAKE_BINARY_DIR}"
            -C "$<CONFIG>"
            --output-on-failure
            --label-regex "^unit$"
    USES_TERMINAL)
add_custom_target(voodka_integration_tests
    COMMAND "${CMAKE_CTEST_COMMAND}"
            --test-dir "${CMAKE_BINARY_DIR}"
            -C "$<CONFIG>"
            --output-on-failure
            --label-regex "^integration$"
    USES_TERMINAL)
add_custom_target(voodka_all_tests
    COMMAND "${CMAKE_CTEST_COMMAND}"
            --test-dir "${CMAKE_BINARY_DIR}"
            -C "$<CONFIG>"
            --output-on-failure
    USES_TERMINAL)

# ---- environment-dependent integration capabilities -----------------------
# requires-desktop: creates a real HWND/message-pump window. The D3D11 probes
# additionally need a D3D11-capable device and GPU readback.
set_property(TEST
    win32.runtime_probe
    win32.startup_dialog
    engine.win32_window
    engine.win32_input
    d3d11.asm_probe
    d3d11.asm_present_probe
    engine.d3d11_presenter_live
    audio.assembly_demo_oko_szklo
    render.assembly_p4_scene
    render.assembly_p2_scene
    render.assembly_p5_scene
    audio.assembly_demo_pause
    audio.assembly_demo_close
    win32.production_entry
    audio.assembly_audio_fail_device
    audio.reference_demo_close
    audio.reference_native_selfcheck
    render.enhanced_p2_scene
    render.enhanced_p5_scene
    render.enhanced_p5_exit
    render.enhanced_p1_scene
    render.enhanced_p3_scene
    render.enhanced_p4_scene
    render.enhanced_p6_scene
    render.enhanced_p7_scene
    render.enhanced_p8_scene
    render.reference_assembly_p1_scene
    render.reference_assembly_p2_scene
    render.reference_assembly_p3_scene
    render.reference_assembly_p4_scene
    render.reference_assembly_p5_scene
    render.reference_assembly_p6_scene
    render.reference_assembly_p7_scene
    render.reference_assembly_p8_scene
    APPEND PROPERTY LABELS "requires-desktop")

set_property(TEST
    d3d11.asm_probe
    d3d11.asm_present_probe
    engine.d3d11_presenter_live
    audio.assembly_demo_oko_szklo
    render.assembly_p4_scene
    render.assembly_p2_scene
    render.assembly_p5_scene
    audio.assembly_demo_pause
    audio.assembly_demo_close
    win32.production_entry
    audio.reference_demo_close
    audio.reference_native_selfcheck
    render.enhanced_p2_scene
    render.enhanced_p5_scene
    render.enhanced_p1_scene
    render.enhanced_p3_scene
    render.enhanced_p4_scene
    render.enhanced_p6_scene
    render.enhanced_p7_scene
    render.enhanced_p8_scene
    render.reference_assembly_p1_scene
    render.reference_assembly_p2_scene
    render.reference_assembly_p3_scene
    render.reference_assembly_p4_scene
    render.reference_assembly_p5_scene
    render.reference_assembly_p6_scene
    render.reference_assembly_p7_scene
    render.reference_assembly_p8_scene
    render.exact_opt_out
    APPEND PROPERTY LABELS "requires-d3d11")

# The explicit VOODKA_NOAUDIO case exercises the Demo headless clock without
# requiring an audio endpoint while retaining the normal D3D window lifecycle.
set_property(TEST audio.reference_native_headless_selfcheck
    APPEND PROPERTY LABELS "requires-desktop;requires-d3d11")

# These probes activate the machine's default WASAPI render endpoint and
# validate real event-driven buffer service. They cannot be replaced by a
# deterministic mock without ceasing to test the WASAPI boundary itself.
set_property(TEST
    audio.wasapi_asm_probe
    engine.audio_pcm_stream_live
    audio.thread_asm_probe
    audio.pcm_thread_probe
    audio.live_wasapi_probe
    audio.live_wasapi_control
    audio.live_wasapi_seek
    audio.live_wasapi_stress
    audio.live_wasapi_longrun
    audio.assembly_demo_oko_szklo
    render.assembly_p4_scene
    audio.assembly_demo_pause
    audio.assembly_demo_close
    audio.reference_native_selfcheck
    win32.production_entry
    audio.reference_demo_close
    render.enhanced_p2_scene
    render.enhanced_p5_scene
    render.enhanced_p5_exit
    APPEND PROPERTY LABELS "requires-wasapi")

# CTest remains complete for every configure because the CMake target graph is
# deliberately stable. Add orthogonal ownership labels so area-specific build
# profiles can select only tests whose executables/artifacts they build. The
# root-level executable probes are the Validation area's responsibility; the
# generated WORLD golden, Toolset archive probe, and viewer checks are consumed
# by the Viewers profile.
get_property(_voodka_root_tests DIRECTORY PROPERTY TESTS)
set(_voodka_viewer_tests virtual.world_golden)
foreach(_voodka_test IN LISTS _voodka_root_tests)
    if(_voodka_test IN_LIST _voodka_viewer_tests)
        continue()
    endif()
    set_property(TEST "${_voodka_test}" APPEND PROPERTY LABELS "area-validation")
endforeach()

# Named build areas keep the existing source tree and shared full-build
# workflow while allowing developers to build one product or utility layer at
# a time. The generator executables are normal Toolset targets; product targets
# pull only the generators they need through explicit custom-command edges.
add_custom_target(voodka_area_engine
    DEPENDS voodka_engine_core voodka_engine_render
            voodka_engine_render_geometry voodka_engine_win32
            voodka_engine_input_win32
            voodka_engine_file_writer_win32
            voodka_engine_diagnostics_win32
            voodka_engine_d3d11_presenter_win32
            voodka_engine_audio_stream_win32
            voodka_engine_memory_win32_exact
            voodka_engine_memory_win32_reference
            voodka_engine_asset_views
            voodka_engine_xz)
add_custom_target(voodka_area_exact DEPENDS VOODKA)
add_custom_target(voodka_area_reference DEPENDS VOODKA_REFERENCE)
add_custom_target(voodka_area_viewers
    DEPENDS VIRTUAL asset_viewer asset_viewer_selftest
            world_archive_view_probe)

set(_voodka_toolset_cli_targets
    vodka_pack
    tabl2nasm
    frames2img
    sin_tables
    world_pack
    d3d11_shader_compile)
add_custom_target(voodka_area_toolset
    DEPENDS ${_voodka_toolset_cli_targets}
            voodka_toolset_world_archive)

# Every other executable in this directory is a probe, self-test, renderer
# check, or benchmark. Derive that group from actual target declarations so a
# new validation executable joins the Validation area automatically.
get_property(_voodka_root_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
set(_voodka_validation_targets)
foreach(_voodka_target IN LISTS _voodka_root_targets)
    get_target_property(_voodka_target_type "${_voodka_target}" TYPE)
    if(_voodka_target_type STREQUAL "EXECUTABLE"
       AND NOT _voodka_target IN_LIST _voodka_toolset_cli_targets)
        list(APPEND _voodka_validation_targets "${_voodka_target}")
    endif()
endforeach()
add_custom_target(voodka_area_validation
    DEPENDS ${_voodka_validation_targets} voodka_sin)

message(STATUS "VOODKA x64 port configured. NASM: ${CMAKE_ASM_NASM_COMPILER}")
