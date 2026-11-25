# core/CMakeLists.txt - Engine and VOODKA NASM source ownership at current paths.

set(VOODKA_ENGINE_AUDIO_ASM
    ${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_lower_bound.asm
    ${CMAKE_SOURCE_DIR}/engine/core/audio/module_validate.asm
    ${CMAKE_SOURCE_DIR}/engine/core/audio/audio_runtime_storage.asm
    ${CMAKE_SOURCE_DIR}/engine/core/audio/module_parser.asm
    ${CMAKE_SOURCE_DIR}/engine/core/audio/tracker_sequencer.asm
    ${CMAKE_SOURCE_DIR}/engine/core/audio/tracker_event_decoder.asm
    ${CMAKE_SOURCE_DIR}/engine/core/audio/voice_state.asm
    ${CMAKE_SOURCE_DIR}/engine/core/audio/tracker_effects.asm
    ${CMAKE_SOURCE_DIR}/engine/core/audio/pcm_mixer.asm
    ${CMAKE_SOURCE_DIR}/engine/core/audio/pcm_timeline_ring.asm
)

set(VOODKA_ENGINE_MATH_KERNEL_ASM
    ${CMAKE_SOURCE_DIR}/engine/core/math/fixed_rotation_q15.asm
    ${CMAKE_SOURCE_DIR}/engine/core/math/rotation_q15.asm
    ${CMAKE_SOURCE_DIR}/engine/core/math/camera_matrix_q15.asm
    ${CMAKE_SOURCE_DIR}/engine/core/math/xyz_transform_q15.asm
    ${CMAKE_SOURCE_DIR}/engine/core/math/cpu_dispatch.asm
    ${CMAKE_SOURCE_DIR}/engine/core/math/visibility_q15.asm
    ${CMAKE_SOURCE_DIR}/engine/core/math/stable_depth_sort_q15.asm
    ${CMAKE_SOURCE_DIR}/engine/core/math/stable_radix_sort_u32.asm
    ${CMAKE_SOURCE_DIR}/engine/core/math/sqrt3_u32.asm
    ${CMAKE_SOURCE_DIR}/engine/core/math/vertex_normals_q15.asm
)
set(VOODKA_ENGINE_MATH_ASM
    ${VOODKA_ENGINE_MATH_KERNEL_ASM}
    "${VOODKA_SIN}"
)
set(VOODKA_ENGINE_RENDER_ASM
    ${CMAKE_SOURCE_DIR}/engine/core/render/texture_triangle_rasterizer.asm
)
set(VOODKA_ENGINE_CORE_ASM
    ${VOODKA_ENGINE_AUDIO_ASM}
    ${VOODKA_ENGINE_MATH_ASM}
)

set(VOODKA_ENGINE_WIN32_ASM
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime_state.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime_control.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime_query.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime_seek.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_workers.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_sync.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_seek_transaction.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_producer.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_ring_worker.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/d3d11_asm_present.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_timer_win32.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/window_title.asm
)

# Demo scene progress is policy over the shared Engine clock/audio services.
set(VOODKA_DEMO_TIMELINE_ASM
    ../demo/voodka/timeline/bridge_progress.asm
)

# Demo-bound host/service adapters stay in the Demo closure. Engine owns audio
# runtime lifecycle, worker coordination, transport queries, and seek logic;
# Demo keeps only legacy vk_* adapters and application pause/self-check policy.
set(VOODKA_DEMO_PLATFORM_ASM
    ../platform/audio_controller.asm
    ../platform/audio_lifecycle.asm
    ../platform/audio_seek_controller.asm
    ../demo/voodka/compatibility/demo_arena_services.asm
    ../demo/voodka/compatibility/demo_pause_policy.asm
    ../platform/bridge_application.asm
    ../demo/voodka/timeline/demo_timing_adapter.asm
    ../platform/audio_dispatch.asm
    ../demo/voodka/compatibility/demo_logging_win32.asm
    ../demo/voodka/compatibility/demo_crash_report.asm
    ../demo/voodka/compatibility/demo_window_events.asm
    ../demo/voodka/timeline/timeline_trace_win32.asm
    ../demo/voodka/compatibility/bridge_services.asm
    ../demo/voodka/compatibility/bridge_timing_audio.asm
    ../demo/voodka/compatibility/bridge_file_input.asm
    ../platform/bridge_shutdown.asm
    ../platform/bridge_log.asm
    ../platform/win32_d3d_dispatch.asm
)

# P1-P8 and their shared scene core remain Demo-owned. The object materializer
# and its PHONG helper live in the separate Demo target below. Several of these
# original sources use EOS globals, positional assets, or scene policy; their
# historical `core/engine` directory does not make them Engine sources.
set(VOODKA_DEMO_ASM
    "${VOODKA_EMBEDDED_ASM}"
    ../demo/voodka/compatibility/arena_services.asm
    ../demo/voodka/compatibility/arena_contract.asm
    ../demo/voodka/compatibility/eos_dispatch.asm
    ../demo/voodka/compatibility/voodka_legacy_sort_setup_adapter.asm
    ../demo/voodka/scenes/shared_vr/vr_compatibility_state.asm
    ../demo/voodka/scenes/shared_vr/engine_math_compat.asm
    ../demo/voodka/scenes/shared_vr/vr_visibility_compat.asm
    ../demo/voodka/compatibility/voodka_mesh_normals_adapter.asm
    ../demo/voodka/compatibility/voodka_legacy_rotation_adapter.asm
    ../demo/voodka/compatibility/voodka_legacy_sort_adapter.asm
    ../demo/voodka/application/demo_host_coordinator.asm
    ../demo/voodka/compatibility/demo_input_state.asm
    ../demo/voodka/application/demo_command_line.asm
    ../demo/voodka/compatibility/demo_automation_policy.asm
    ../demo/voodka/application/demo_shutdown.asm
    ../demo/voodka/diagnostics/demo_log_format.asm
    # demo_stage_profiler.asm owns the Phase-0 stage timing accumulator and its end-of-run
    # report. Diagnostics only; all state lives in .bss.
    ../demo/voodka/diagnostics/demo_stage_profiler.asm
    ../demo/voodka/content/embedded_assets.asm
    ../demo/voodka/application/demo_music_path_policy.asm
    ../demo/voodka/application/demo_run_modes.asm
    ../demo/voodka/application/demo_host_startup.asm
    ../demo/voodka/application/demo_scene_orchestrator.asm
    ../demo/voodka/scenes/p3/tunnel_table_generator.asm
    ../demo/voodka/compatibility/demo_runtime_state.asm
    ../demo/voodka/compatibility/voodka_legacy_geometry_state.asm
    ../demo/voodka/scenes/shared_vr/vr_project_vertices.asm
    ../demo/voodka/scenes/shared_vr/vr_object_prepare.asm
    ../demo/voodka/scenes/p2/camera_path.asm
    ../demo/voodka/scenes/p2/temple_city_world_state.asm
    ../demo/voodka/scenes/shared_vr/world_profile.asm
    ../demo/voodka/scenes/shared_vr/object_rasterizer.asm
    ../demo/voodka/scenes/shared_vr/vr_world_render_loop.asm
    ../demo/voodka/scenes/shared_water/water_state.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p1/eye_glass_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2/temple_city_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4/processor_showcase_scene.asm
    ../demo/voodka/scenes/p4/textured_triangle_rasterizer.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5/torus_village_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p6/bump_mapped_face_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p7/water_ripple_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p7/palette_blend.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8/red_lamp_scene.asm
    ${VOODKA_DEMO_TIMELINE_ASM}
    ${VOODKA_DEMO_PLATFORM_ASM}
  )

add_library(voodka_engine_core STATIC ${VOODKA_ENGINE_CORE_ASM})
target_include_directories(voodka_engine_core PUBLIC
    "${CMAKE_SOURCE_DIR}/engine/core/audio"
    "${CMAKE_SOURCE_DIR}/engine/core/math")
add_dependencies(voodka_engine_core voodka_sin)
add_library(voodka_engine_render STATIC ${VOODKA_ENGINE_RENDER_ASM})
target_include_directories(voodka_engine_render PUBLIC
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/render")
add_library(voodka_engine_render_geometry STATIC
    ${CMAKE_SOURCE_DIR}/engine/core/render/geometry_pipeline.cpp)
target_include_directories(voodka_engine_render_geometry PUBLIC
    "${CMAKE_SOURCE_DIR}/engine/core/render")
if(MSVC)
    target_compile_options(voodka_engine_render_geometry PRIVATE /W4)
endif()
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/core/render/texture_triangle_rasterizer.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc;${CMAKE_SOURCE_DIR}/engine/core/render/texture_triangle_rasterizer.h")
set_source_files_properties(${VOODKA_ENGINE_MATH_KERNEL_ASM} PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/math/engine_math_abi.inc")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/engine/core/math/vertex_normals_q15.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/math/vertex_normals_abi.inc")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/engine/core/math/fixed_rotation_q15.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/math/fixed_rotation_abi.inc")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/engine/core/math/stable_radix_sort_u32.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/math/stable_radix_sort_u32_abi.inc")
set_source_files_properties(
    ../demo/voodka/scenes/shared_vr/vr_compatibility_state.asm
    ../demo/voodka/scenes/shared_vr/engine_math_compat.asm
    ../demo/voodka/scenes/shared_vr/vr_visibility_compat.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/math/engine_math_abi.inc")
set_source_files_properties(
    ../demo/voodka/compatibility/voodka_mesh_normals_adapter.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/math/vertex_normals_abi.inc")
set_source_files_properties(
    ../demo/voodka/compatibility/voodka_legacy_rotation_adapter.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/math/fixed_rotation_abi.inc")
set_source_files_properties(
    ../demo/voodka/compatibility/voodka_legacy_sort_adapter.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/math/stable_radix_sort_u32_abi.inc;${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/voodka_legacy_sort_scratch.inc")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_timer_win32.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_timer_abi.inc")
set_source_files_properties(
    ../demo/voodka/timeline/demo_timing_adapter.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_timer_abi.inc")

add_library(voodka_engine_win32 STATIC
    ${VOODKA_ENGINE_WIN32_ASM}
)
target_include_directories(voodka_engine_win32 PRIVATE
    "${VOODKA_GENERATED_DIR}"
    "${CMAKE_SOURCE_DIR}/engine/contracts"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/audio"
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32")
target_include_directories(voodka_engine_win32 PUBLIC
    "${CMAKE_SOURCE_DIR}/engine/core/audio"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32")
target_link_libraries(voodka_engine_win32 PUBLIC
    voodka_engine_core
    voodka_engine_window_win32
    voodka_engine_input_win32
    voodka_engine_file_writer_win32
    d3d11 dxgi ole32 kernel32 user32 gdi32)
add_dependencies(voodka_engine_win32 voodka_shaders)

# C++ reference renderer presentation provider. This reusable Win32 Engine
# service is linked only by VOODKA_REFERENCE; the shipped exact product keeps
# using the independent NASM presenter in voodka_engine_win32.
add_library(voodka_engine_d3d11_presenter_win32 STATIC
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_d3d11_presenter.cpp)
target_include_directories(voodka_engine_d3d11_presenter_win32 PUBLIC
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/render"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32")
target_compile_definitions(voodka_engine_d3d11_presenter_win32 PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(voodka_engine_d3d11_presenter_win32 PUBLIC
    d3d11 dxgi d3dcompiler)
if(MSVC)
    target_compile_options(voodka_engine_d3d11_presenter_win32 PRIVATE /W4)
endif()

# Reusable callback-driven PCM output for reference and future C++ products.
# Keep it separate from the assembly-only exact closure: VOODKA's native audio
# runtime continues to use the Engine-owned NASM WASAPI worker above.
add_library(voodka_engine_audio_stream_win32 STATIC
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_pcm_stream.cpp)
target_include_directories(voodka_engine_audio_stream_win32 PUBLIC
    "${CMAKE_SOURCE_DIR}/engine/platform/win32")
target_compile_definitions(voodka_engine_audio_stream_win32 PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(voodka_engine_audio_stream_win32 PUBLIC ole32 kernel32)
if(MSVC)
    target_compile_options(voodka_engine_audio_stream_win32 PRIVATE /W4)
endif()

# Exact Win32 Engine.Memory provider. It owns only the fixed arena lifetime
# and bounded allocator; Demo content decoding stays in the Demo archive.
add_library(voodka_engine_memory_win32_exact STATIC
    ${CMAKE_SOURCE_DIR}/engine/core/memory/arena_memory_win32.asm)
target_include_directories(voodka_engine_memory_win32_exact PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/memory")
target_include_directories(voodka_engine_memory_win32_exact PUBLIC
    "${CMAKE_SOURCE_DIR}/engine/core/memory")
target_link_libraries(voodka_engine_memory_win32_exact PUBLIC kernel32)
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/core/memory/arena_memory_win32.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/memory/engine_memory_abi.inc")

# C++ provider for reference and Toolset roots. It implements the same
# Engine.Memory contract without Demo content or Toolset runtime dependencies.
add_library(voodka_engine_memory_win32_reference STATIC
    ${CMAKE_SOURCE_DIR}/engine/core/memory/arena_memory_win32_reference.cpp)
target_include_directories(voodka_engine_memory_win32_reference PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/memory")
target_include_directories(voodka_engine_memory_win32_reference PUBLIC
    "${CMAKE_SOURCE_DIR}/engine/core/memory")
target_compile_definitions(voodka_engine_memory_win32_reference PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(voodka_engine_memory_win32_reference PUBLIC kernel32)
if(MSVC)
    target_compile_options(voodka_engine_memory_win32_reference PRIVATE /W4)
endif()

# Bounded, borrowed V3D/V3M format views. This target deliberately has no
# dependency on Demo content, filesystem access, or Toolset presentation code.
add_library(voodka_engine_asset_views STATIC
    ${CMAKE_SOURCE_DIR}/engine/core/assets/v3d_view.cpp)
target_include_directories(voodka_engine_asset_views PUBLIC
    "${CMAKE_SOURCE_DIR}/engine/core/assets")
if(MSVC)
    target_compile_options(voodka_engine_asset_views PRIVATE /W4)
endif()

# The legacy object materializer builds Demo-specific 21-dword records and
# owns its selector table and arena bump state. Keep the implementation and
# its Phong normal kernel in a Demo target; Engine.Assets exposes bounded,
# immutable format views independently.
add_library(voodka_demo_object_loader STATIC
    ../demo/voodka/content/object_loader.asm
    ../demo/voodka/content/object_normals.asm)
target_include_directories(voodka_demo_object_loader PUBLIC
    "${CMAKE_SOURCE_DIR}/demo/voodka/content")

set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/platform/win32/d3d11_asm_present.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/engine/core/audio/module_validate.asm
    ${CMAKE_SOURCE_DIR}/engine/core/audio/audio_runtime_storage.asm
    ${CMAKE_SOURCE_DIR}/engine/core/audio/module_parser.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_abi.inc")
set_property(SOURCE ${CMAKE_SOURCE_DIR}/engine/core/audio/audio_runtime_storage.asm APPEND PROPERTY
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_service_abi.inc")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime_control.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime_query.asm
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime_seek.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_runtime_abi.inc;${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_audio_runtime_state_abi.inc")
set_property(SOURCE ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime.asm APPEND PROPERTY
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_abi.inc;${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_service_abi.inc;${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_transport_abi.inc;${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_audio_wasapi_abi.inc")
set_property(SOURCE ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime_control.asm APPEND PROPERTY
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_transport_abi.inc")
set_property(SOURCE ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime_query.asm APPEND PROPERTY
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_service_abi.inc;${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_transport_abi.inc;${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_audio_wasapi_abi.inc")
set_property(SOURCE ${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime_seek.asm APPEND PROPERTY
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_seek_abi.inc;${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_service_abi.inc;${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_transport_abi.inc")
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_seek_transaction.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_seek_abi.inc")
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_runtime_state.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_audio_runtime_state_abi.inc")
set_source_files_properties(../platform/audio_controller.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_runtime_abi.inc")
set_source_files_properties(../platform/audio_lifecycle.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_abi.inc;${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_runtime_abi.inc")
set_source_files_properties(../platform/audio_seek_controller.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_runtime_abi.inc")
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_producer.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_service_abi.inc")
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/core/audio/pcm_timeline_ring.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_transport_abi.inc")
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_ring_worker.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_audio_wasapi_abi.inc;${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_transport_abi.inc")
set_source_files_properties(../platform/win32_d3d_dispatch.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc")
set_source_files_properties(
    ../demo/voodka/compatibility/bridge_services.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/demo_memory_contract.inc")

add_library(voodka_demo_voodka STATIC ${VOODKA_DEMO_ASM})
add_dependencies(voodka_demo_voodka voodka_embedded_payloads)
target_link_libraries(voodka_demo_voodka PUBLIC
    voodka_engine_core
    voodka_engine_render
    voodka_engine_win32
    voodka_engine_diagnostics_win32
    voodka_demo_object_loader)
set_source_files_properties(
    ../demo/voodka/scenes/shared_vr/object_rasterizer.asm
    ../demo/voodka/scenes/shared_vr/vr_world_render_loop.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc;${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc;${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/voodka_legacy_sort_scratch.inc")
set_source_files_properties(
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/shared_vr/world_profile.asm"
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc")
set_source_files_properties(
    ../demo/voodka/scenes/p2/camera_path.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2/temple_city_camera_track_data.inc;${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2/temple_city_camera_view_data.inc")
set_source_files_properties(
    ../demo/voodka/scenes/p2/temple_city_world_state.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2/temple_city_world_records.inc")
set_source_files_properties("${VOODKA_EMBEDDED_ASM}" PROPERTIES
    OBJECT_DEPENDS "${VOODKA_PAYLOAD};${VOODKA_PAYLOAD_SIZES}")
target_compile_options(voodka_demo_voodka PRIVATE
    ${VOODKA_DEBUG_TITLE_ASM_OPTION})

# NASM does not emit dependency edges for INCBIN payloads. Keep P4's embedded
# palette inputs visible to the build graph so a palette correction is picked
# up by an incremental build as well as a clean rebuild.
set(_voodka_p4_asm_dependencies
    "${CMAKE_SOURCE_DIR}/demo/voodka/content/palettes/processor_surface.rgb6"
    "${CMAKE_SOURCE_DIR}/demo/voodka/content/palettes/processor_texture_grayscale.rgb6"
    "${CMAKE_SOURCE_DIR}/demo/voodka/content/palettes/processor_object.rgb6"
    "${CMAKE_SOURCE_DIR}/demo/voodka/content/palettes/shared_metal.rgb6"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4/processor_mesh_plan.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4/projection_math.inc"
    "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4/processor_showcase_scene.asm PROPERTIES
    OBJECT_DEPENDS "${_voodka_p4_asm_dependencies}")
set(_voodka_demo_shared_scanline_setup
    "${CMAKE_SOURCE_DIR}/demo/voodka/render/shared_raster/scanline_setup.inc")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm PROPERTIES
    OBJECT_DEPENDS "${_voodka_demo_shared_scanline_setup}")
set(_voodka_p8_asm_dependencies
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8/scene_helpers.asm"
    "${CMAKE_SOURCE_DIR}/demo/voodka/content/palettes/red_lamp.rgb6"
    "${CMAKE_SOURCE_DIR}/demo/voodka/content/palettes/shared_metal.rgb6"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8/red_lamp_mesh_plan.inc"
    "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc"
    "${_voodka_demo_shared_scanline_setup}")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8/red_lamp_scene.asm PROPERTIES
    OBJECT_DEPENDS "${_voodka_p8_asm_dependencies}")

# The Demo scene catalog is a shared C++/NASM input. NASM does not reliably
# report nested include dependencies to CMake, so make every exact consumer
# rebuild when catalog rows change.
set_property(SOURCE
    ../demo/voodka/application/demo_scene_orchestrator.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p1/eye_glass_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2/temple_city_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4/processor_showcase_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5/torus_village_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p6/bump_mapped_face_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p7/water_ripple_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8/red_lamp_scene.asm
    APPEND PROPERTY OBJECT_DEPENDS "${VOODKA_ASSET_IDS}")
set(_voodka_scene_catalog
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline/scene_catalog.def")
set(_voodka_demo_scene_ids_inc
    "${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_scene_ids.inc")
set_property(SOURCE
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p1/eye_glass_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2/temple_city_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4/processor_showcase_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5/torus_village_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8/red_lamp_scene.asm
    APPEND PROPERTY OBJECT_DEPENDS
    "${_voodka_demo_scene_ids_inc}"
    "${_voodka_scene_catalog}")
set_source_files_properties(
    ../demo/voodka/application/demo_scene_orchestrator.asm
    ../demo/voodka/application/demo_run_modes.asm
    ../platform/bridge_application.asm
    ../demo/voodka/timeline/bridge_progress.asm
    PROPERTIES OBJECT_DEPENDS "${_voodka_scene_catalog}")
set_property(SOURCE
    ../demo/voodka/application/demo_host_coordinator.asm
    ../demo/voodka/compatibility/demo_window_events.asm
    ../demo/voodka/compatibility/demo_input_state.asm
    ../demo/voodka/compatibility/demo_automation_policy.asm
    ../demo/voodka/timeline/bridge_progress.asm
    APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline/window_title.inc;${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_window_abi.inc;${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_input_abi.inc")
set_source_files_properties(
    ../demo/voodka/application/demo_host_coordinator.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/demo_product_abi.inc;${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/demo_memory_contract.inc")
set_source_files_properties(
    ../demo/voodka/application/demo_host_startup.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/demo_product_abi.inc")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2/temple_city_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5/torus_village_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p7/water_ripple_scene.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/render/water_ripple_step.inc")
set_property(SOURCE
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2/temple_city_scene.asm
    ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5/torus_village_scene.asm
    APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc")
set_property(SOURCE ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2/temple_city_scene.asm APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2/reflective_floor_water.inc;${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2/temple_city_water_drop_table.asm")
set_property(SOURCE ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5/torus_village_scene.asm APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5/torus_village_world_records.inc;${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5/torus_village_camera_track_data.inc;${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5/water_texture_ripple.inc;${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5/torus_village_water_drop_table.asm")
set_source_files_properties(${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p6/bump_mapped_face_scene.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p6/bump_map_table.asm;${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc")
set_property(SOURCE ${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p7/water_ripple_scene.asm APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p7/water_ripple.inc;${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p7/water_phase_table.asm;${CMAKE_SOURCE_DIR}/demo/voodka/render/demo_render_contract.inc")
set_source_files_properties(../demo/voodka/scenes/p4/textured_triangle_rasterizer.asm PROPERTIES
    OBJECT_DEPENDS
        "${_voodka_demo_shared_scanline_setup};${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4/textured_triangle_raster_abi.inc")
set_source_files_properties(../demo/voodka/content/embedded_assets.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/memory/engine_memory_abi.inc")

# NASM include paths
target_include_directories(voodka_demo_voodka PUBLIC
    "${VOODKA_GENERATED_DIR}"
    "${CMAKE_SOURCE_DIR}/engine/core/memory"
    "${CMAKE_SOURCE_DIR}/demo/voodka/application"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility"
    "${CMAKE_SOURCE_DIR}/demo/voodka/content"
    "${CMAKE_SOURCE_DIR}/demo/voodka/diagnostics"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p3"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p1"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p3"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8"
    "${CMAKE_SOURCE_DIR}/demo/voodka/content/palettes"
    "${CMAKE_SOURCE_DIR}/engine/core"
    "${CMAKE_SOURCE_DIR}/engine/core/math"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p4"
)
target_include_directories(voodka_demo_voodka PRIVATE
    "${CMAKE_SOURCE_DIR}/engine/core/audio"
    "${CMAKE_SOURCE_DIR}/engine/platform/win32"
    "${CMAKE_SOURCE_DIR}/demo/voodka/timeline"
    "${CMAKE_SOURCE_DIR}/demo/voodka/render"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p2"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p5"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p6"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p7"
    "${CMAKE_SOURCE_DIR}/demo/voodka/scenes/p8")

# NASM does not consistently report nested include dependencies. These
# compatibility declarations are shared by Demo entry/scene assemblies and
# must rebuild their consumers when the service map changes.
set(_voodka_demo_eos_compat_inputs
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/eos.inc"
    "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/win64_eos_abi.inc")
set(_voodka_demo_eos_compat_consumers ${VOODKA_DEMO_ASM})
list(REMOVE_ITEM _voodka_demo_eos_compat_consumers
    ../demo/voodka/compatibility/voodka_legacy_geometry_state.asm
    ../demo/voodka/compatibility/voodka_legacy_sort_adapter.asm)
set_property(SOURCE ${_voodka_demo_eos_compat_consumers} APPEND PROPERTY OBJECT_DEPENDS
    "${_voodka_demo_eos_compat_inputs}")
set_source_files_properties(
    ../demo/voodka/compatibility/voodka_legacy_sort_setup_adapter.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/demo/voodka/compatibility/voodka_legacy_sort_scratch.inc")

# A convenience link surface for existing cross-subsystem probes only. Product
# targets link their Engine and Demo owners explicitly in platform/CMakeLists.
add_library(voodka_runtime_test_support INTERFACE)
target_link_libraries(voodka_runtime_test_support INTERFACE
    voodka_demo_voodka
    voodka_engine_win32)
