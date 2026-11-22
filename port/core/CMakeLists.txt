# core/CMakeLists.txt - the NASM production core and its validated data tables.

set(VOODKA_CORE_ASM
    "${VOODKA_EMBEDDED_ASM}"
    eos_replace/eos_dispatch.asm
    eos_replace/audio_mod.asm
    eos_replace/audio_tracker.asm
    eos_replace/audio_event.asm
    eos_replace/audio_voice.asm
    eos_replace/audio_effects.asm
    eos_replace/audio_pcm.asm
    eos_replace/audio_ring.asm
    # audio_thread_probe.asm is the production WASAPI worker implementation;
    # its historical filename is retained for source/provenance continuity.
    eos_replace/audio_thread_probe.asm
    eos_replace/audio_service.asm
    eos_replace/d3d11_asm_present.asm
    eos_replace/win32_app_wndproc.asm
    eos_replace/win32_app_window.asm
    eos_replace/win32_app_entry.asm
    eos_replace/win32_app_host.asm
    eos_replace/win32_crash.asm
    eos_replace/win32_input.asm
    eos_replace/win32_args.asm
    eos_replace/win32_lifecycle.asm
    eos_replace/win32_shutdown.asm
    eos_replace/win32_log.asm
    eos_replace/win32_log_format.asm
    eos_replace/win32_timeline.asm
    # perf.asm owns the Phase-0 stage timing accumulator and its end-of-run
    # report. Diagnostics only; all state lives in .bss.
    eos_replace/perf.asm
    eos_replace/win32_arena.asm
    eos_replace/win32_paths.asm
    eos_replace/win32_app_modes.asm
    eos_replace/win32_app_startup.asm
    eos_replace/boot.asm
    eos_replace/toonel.asm
    inc/globals.asm
    inc/sin_tables.asm
    engine/engine.asm
    engine/txtr.asm
    engine/persp.asm
    engine/v2d.asm
    engine/mrotate.asm
    engine/simd_dispatch.asm
    engine/vrot.asm
    engine/cammat.asm
    engine/vvis.asm
    engine/normals.asm
    engine/loader.asm
    engine/vprep.asm
    engine/p2path.asm
    engine/p2world.asm
    engine/world_profile.asm
    engine/p2draw.asm
    engine/p2loop.asm
    parts/p1.asm
    parts/p2.asm
    parts/p3.asm
    parts/p4.asm
    parts/p5.asm
    parts/p6.asm
    parts/p7.asm
    parts/p7_mix.asm
    parts/p8.asm
  )

add_library(voodka_core STATIC ${VOODKA_CORE_ASM})
add_dependencies(voodka_core voodka_embedded_payloads)
target_link_libraries(voodka_core PUBLIC voodka_xz_decoder)
set_source_files_properties(engine/p2draw.asm engine/p2loop.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/engine/render_state.inc")
set_source_files_properties("${VOODKA_EMBEDDED_ASM}" PROPERTIES
    OBJECT_DEPENDS "${VOODKA_PAYLOAD};${VOODKA_PAYLOAD_SIZES}")
target_compile_options(voodka_core PRIVATE
    ${VOODKA_DEBUG_TITLE_ASM_OPTION})

# NASM does not emit dependency edges for INCBIN payloads. Keep P4's embedded
# palette inputs visible to the build graph so a palette correction is picked
# up by an incremental build as well as a clean rebuild.
set(_voodka_p4_asm_dependencies
    "${CMAKE_CURRENT_SOURCE_DIR}/parts/sw.pal"
    "${CMAKE_CURRENT_SOURCE_DIR}/parts/v_txr1.pal"
    "${CMAKE_CURRENT_SOURCE_DIR}/parts/proc.pal"
    "${CMAKE_CURRENT_SOURCE_DIR}/parts/metal.pal"
    "${CMAKE_CURRENT_SOURCE_DIR}/parts/p4_mesh_plan.inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/parts/p4_math.inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/render_state.inc")
set_source_files_properties(parts/p4.asm PROPERTIES
    OBJECT_DEPENDS "${_voodka_p4_asm_dependencies}")
set_source_files_properties(parts/p3.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/engine/scanline_setup.inc")
set(_voodka_p8_asm_dependencies
    "${CMAKE_CURRENT_SOURCE_DIR}/parts/p8_more.asm"
    "${CMAKE_CURRENT_SOURCE_DIR}/parts/p8_mesh_plan.inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/render_state.inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/scanline_setup.inc")
set_source_files_properties(parts/p8.asm PROPERTIES
    OBJECT_DEPENDS "${_voodka_p8_asm_dependencies}")
set_source_files_properties(parts/p2.asm parts/p5.asm parts/p7.asm PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/engine/water_ripple_step.inc")

# NASM include paths
target_include_directories(voodka_core PUBLIC
    "${VOODKA_GENERATED_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/eos_replace"
    "${CMAKE_CURRENT_SOURCE_DIR}/inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/parts"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine"
    "${CMAKE_CURRENT_SOURCE_DIR}/data"
)

# sine tables are generated at configure->build time before assembling
add_dependencies(voodka_core voodka_sin)
add_dependencies(voodka_core voodka_shaders)
