# Engine CMake module: reusable core and Win32 providers. Source lists and ABI dependencies are owned here.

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
    ${CMAKE_SOURCE_DIR}/engine/core/render/software_sprite_blit.asm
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
    ${CMAKE_SOURCE_DIR}/engine/core/render/geometry_pipeline.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/software_sprite_compositor.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/software_sprite_mip_cache.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/sprite_validation.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/sprite_color_q16.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/lighting_math.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/screen_roll_lighting_history.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/area_light_math.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/triangle_bvh.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/environment_lighting.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/ambient_occlusion.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/temporal_lighting.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/quality_controller.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/surface_mapping_math.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/software_sprite_blend_sse2.cpp
    ${CMAKE_SOURCE_DIR}/engine/core/render/software_sprite_blend_avx2.cpp)
target_include_directories(voodka_engine_render_geometry PUBLIC
    "${CMAKE_SOURCE_DIR}/engine/core/render")
target_link_libraries(voodka_engine_render_geometry PUBLIC
    voodka_engine_render)
if(MSVC)
    target_compile_options(voodka_engine_render_geometry PRIVATE /W4)
    set_source_files_properties(
        ${CMAKE_SOURCE_DIR}/engine/core/render/software_sprite_blend_avx2.cpp
        PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(
        ${CMAKE_SOURCE_DIR}/engine/core/render/software_sprite_blend_avx2.cpp
        PROPERTIES COMPILE_OPTIONS "-mavx2")
endif()
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/core/render/texture_triangle_rasterizer.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/render/render_state.inc;${CMAKE_SOURCE_DIR}/engine/core/render/texture_triangle_rasterizer.h")
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/core/render/software_sprite_blit.asm
    PROPERTIES OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/render/software_sprite_compositor.inc;${CMAKE_SOURCE_DIR}/engine/core/render/software_sprite_compositor.h")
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
    ${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_timer_win32.asm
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
    voodka_engine_platform_settings_win32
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
    voodka_engine_platform_settings_win32 d3d11 dxgi d3dcompiler)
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
target_link_libraries(voodka_engine_audio_stream_win32 PUBLIC
    voodka_engine_platform_settings_win32 ole32 kernel32)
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

set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_producer.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_service_abi.inc")
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/core/audio/pcm_timeline_ring.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_transport_abi.inc")
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/platform/win32/audio_ring_worker.asm PROPERTIES
    OBJECT_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/platform/win32/engine_audio_wasapi_abi.inc;${CMAKE_SOURCE_DIR}/engine/core/audio/engine_audio_transport_abi.inc")
