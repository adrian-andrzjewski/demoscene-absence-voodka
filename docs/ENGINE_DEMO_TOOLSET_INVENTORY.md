# Configured CMake and CTest Inventory

**Snapshot:** 2026-11-29 09:30 UTC

**Configuration:** Release

**CMake:** 4.3.1-msvc1; generator Visual Studio 18 2026 (x64)

**Source root:** <code>&lt;source&gt;</code>

**Build root:** <code>&lt;build&gt;</code>
**Configured targets:** 197; **target source entries:** 590; **registered tests:** 197

This is a generated baseline snapshot of the configured Release graph. It includes CMake utility/internal targets because they are part of the configured graph. Generated CMake rule files listed as target sources are build-system entries, not hand-maintained project source files.

## Refresh procedure

1. Create <code>&lt;build&gt;/.cmake/api/v1/query/codemodel-v2</code> before the next configure.
2. From the repository root, configure with the vendored NASM compiler: <code>cmake -S port -B port/build/Release -DCMAKE_ASM_NASM_COMPILER=modules/nasm/nasm.exe</code>.
3. Save the registered-test inventory: <code>ctest --test-dir port/build/Release -C Release --show-only=json-v1 &gt; port/build/Release/ctest-inventory.json</code>.
4. Run <code>python port/tools/validate/export_cmake_inventory.py --build-dir port/build/Release --ctest-json port/build/Release/ctest-inventory.json --output docs/ENGINE_DEMO_TOOLSET_INVENTORY.md --configuration Release</code>.

Paths under the CMake source/build roots are rendered as <code>&lt;source&gt;</code> and <code>&lt;build&gt;</code> where absolute paths are available. Compile groups report effective language, include directories, definitions, and command fragments from the configured Release codemodel.

## Targets

### <code>aa_geometry_selftest</code> - <code>aa_geometry_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>aa_geometry_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/aa_geometry_selftest.exe</code>, <code>bin/Release/aa_geometry_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (22):**
  - <code>tools/validate/aa_geometry_selftest.cpp</code>
  - <code>platform/enhanced_renderer.cpp</code>
  - <code>platform/enhanced_generated_mip_builder.cpp</code>
  - <code>platform/enhanced_scene_frame_contract.cpp</code>
  - <code>platform/enhanced_palette_quantizer.cpp</code>
  - <code>platform/enhanced_generated_mip_cache.cpp</code>
  - <code>platform/enhanced_perspective_math.cpp</code>
  - <code>platform/enhanced_contract_validation.cpp</code>
  - <code>platform/enhanced_frame_budget.cpp</code>
  - <code>platform/enhanced_filter_dispatch.cpp</code>
  - <code>platform/enhanced_tile_executor.cpp</code>
  - <code>platform/water_renderer.cpp</code>
  - <code>engine/core/water/water_sampler.cpp</code>
  - <code>engine/core/water/water_shading.cpp</code>
  - <code>engine/core/water/water_reflection.cpp</code>
  - <code>engine/core/water/water_caustics.cpp</code>
  - <code>demo/voodka/reference/water_scene_profiles.cpp</code>
  - <code>demo/voodka/reference/scene_geometry_policy.cpp</code>
  - <code>platform/aa_post_filter.cpp</code>
  - <code>demo/voodka/reference/projected_scene_profile.cpp</code>
  - <code>platform/render_resource_adapter.cpp</code>
  - <code>platform/enhanced_renderer_avx2.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>VOODKA_ENHANCED_RENDERER_TESTING</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>VOODKA_ENHANCED_RENDERER_TESTING</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/arch:AVX2</code>]

### <code>aa_post_filter_selftest</code> - <code>aa_post_filter_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>aa_post_filter_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/aa_post_filter_selftest.exe</code>, <code>bin/Release/aa_post_filter_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/aa_post_filter_selftest.cpp</code>
  - <code>platform/aa_post_filter.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/core</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>ALL_BUILD</code> - <code>ALL_BUILD::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>ALL_BUILD::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>aa_geometry_selftest [aa_geometry_selftest::@6890427a1f51a3e7e1df]</code>, <code>aa_post_filter_selftest [aa_post_filter_selftest::@6890427a1f51a3e7e1df]</code>, <code>asset_viewer [asset_viewer::@3bf89540d9951d3a2f39]</code>, <code>asset_viewer_selftest [asset_viewer_selftest::@3bf89540d9951d3a2f39]</code>, <code>audio_controller_probe [audio_controller_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_dispatch_probe [audio_dispatch_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_lifecycle_probe [audio_lifecycle_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_live_ring_probe [audio_live_ring_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_live_tracker_probe [audio_live_tracker_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_live_wasapi_probe [audio_live_wasapi_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_lookup_probe [audio_lookup_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_mod_stream_probe [audio_mod_stream_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_native_bench [audio_native_bench::@6890427a1f51a3e7e1df]</code>, <code>audio_native_conformance_probe [audio_native_conformance_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_native_golden_probe [audio_native_golden_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_pcm_thread_probe [audio_pcm_thread_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_seek_controller_probe [audio_seek_controller_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_seek_probe [audio_seek_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_sync_probe [audio_sync_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_thread_asm_probe [audio_thread_asm_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_wasapi_asm_probe [audio_wasapi_asm_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_workers_probe [audio_workers_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_file_probe [bridge_file_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_input_probe [bridge_input_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_log_probe [bridge_log_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_reference_services_probe [bridge_reference_services_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_services_probe [bridge_services_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_shutdown_probe [bridge_shutdown_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_timing_audio_probe [bridge_timing_audio_probe::@6890427a1f51a3e7e1df]</code>, <code>cammat_selftest [cammat_selftest::@6890427a1f51a3e7e1df]</code>, <code>cpu_renderer_bench [cpu_renderer_bench::@6890427a1f51a3e7e1df]</code>, <code>cpu_renderer_selftest [cpu_renderer_selftest::@6890427a1f51a3e7e1df]</code>, <code>d3d11_asm_present_probe [d3d11_asm_present_probe::@6890427a1f51a3e7e1df]</code>, <code>d3d11_asm_probe [d3d11_asm_probe::@6890427a1f51a3e7e1df]</code>, <code>d3d11_shader_compile [d3d11_shader_compile::@6890427a1f51a3e7e1df]</code>, <code>demo_memory_contract_probe [demo_memory_contract_probe::@6890427a1f51a3e7e1df]</code>, <code>demo_pause_reference_probe [demo_pause_reference_probe::@6890427a1f51a3e7e1df]</code>, <code>demo_reference_crash_probe [demo_reference_crash_probe::@6890427a1f51a3e7e1df]</code>, <code>demo_timer_reference_probe [demo_timer_reference_probe::@6890427a1f51a3e7e1df]</code>, <code>demo_timing_adapter_probe [demo_timing_adapter_probe::@6890427a1f51a3e7e1df]</code>, <code>demo_vr_object_draw_test_support [demo_vr_object_draw_test_support::@6890427a1f51a3e7e1df]</code>, <code>demo_vr_object_prepare_test_support [demo_vr_object_prepare_test_support::@6890427a1f51a3e7e1df]</code>, <code>demo_vr_projection_test_support [demo_vr_projection_test_support::@6890427a1f51a3e7e1df]</code>, <code>demo_vr_world_loop_test_support [demo_vr_world_loop_test_support::@6890427a1f51a3e7e1df]</code>, <code>embedded_payload_check [embedded_payload_check::@6890427a1f51a3e7e1df]</code>, <code>engine_asset_views_probe [engine_asset_views_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_audio_module_contract_probe [engine_audio_module_contract_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_audio_pcm_stream_probe [engine_audio_pcm_stream_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_audio_runtime_abi_probe [engine_audio_runtime_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_audio_runtime_probe [engine_audio_runtime_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_audio_storage_probe [engine_audio_storage_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_d3d11_presenter_abi_probe [engine_d3d11_presenter_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_d3d11_presenter_probe [engine_d3d11_presenter_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_diagnostics_reentrancy_probe [engine_diagnostics_reentrancy_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_file_writer_probe [engine_file_writer_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_fixed_rotation_abi_probe [engine_fixed_rotation_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_fixed_rotation_selftest [engine_fixed_rotation_selftest::@6890427a1f51a3e7e1df]</code>, <code>engine_input_probe [engine_input_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_memory_exact_probe [engine_memory_exact_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_memory_reference_probe [engine_memory_reference_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_platform_settings_probe [engine_platform_settings_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_radix_sort_abi_probe [engine_radix_sort_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_radix_sort_selftest [engine_radix_sort_selftest::@6890427a1f51a3e7e1df]</code>, <code>engine_selftest [engine_selftest::@6890427a1f51a3e7e1df]</code>, <code>engine_timer_probe [engine_timer_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_vertex_normals_abi_probe [engine_vertex_normals_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_vertex_normals_selftest [engine_vertex_normals_selftest::@6890427a1f51a3e7e1df]</code>, <code>engine_window_probe [engine_window_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_xz_decode_probe [engine_xz_decode_probe::@6890427a1f51a3e7e1df]</code>, <code>enhanced_renderer_bench [enhanced_renderer_bench::@6890427a1f51a3e7e1df]</code>, <code>enhanced_renderer_selftest [enhanced_renderer_selftest::@6890427a1f51a3e7e1df]</code>, <code>extract_v3d [extract_v3d::@3bf89540d9951d3a2f39]</code>, <code>frames2img [frames2img::@6890427a1f51a3e7e1df]</code>, <code>geometry_perspective_probe [geometry_perspective_probe::@6890427a1f51a3e7e1df]</code>, <code>geometry_simd_probe [geometry_simd_probe::@6890427a1f51a3e7e1df]</code>, <code>golden_hash_test [golden_hash_test::@6890427a1f51a3e7e1df]</code>, <code>loader_selftest [loader_selftest::@6890427a1f51a3e7e1df]</code>, <code>mrotate_selftest [mrotate_selftest::@6890427a1f51a3e7e1df]</code>, <code>normals_selftest [normals_selftest::@6890427a1f51a3e7e1df]</code>, <code>pal_integrity [pal_integrity::@6890427a1f51a3e7e1df]</code>, <code>palette_selftest [palette_selftest::@6890427a1f51a3e7e1df]</code>, <code>presentation_layout_test [presentation_layout_test::@6890427a1f51a3e7e1df]</code>, <code>processorek_nevosolek_math_probe [processorek_nevosolek_math_probe::@6890427a1f51a3e7e1df]</code>, <code>processorek_nevosolek_raster_probe [processorek_nevosolek_raster_probe::@6890427a1f51a3e7e1df]</code>, <code>renderer_contract_layout_selftest [renderer_contract_layout_selftest::@6890427a1f51a3e7e1df]</code>, <code>renderer_indexed_compatibility_profile_selftest [renderer_indexed_compatibility_profile_selftest::@6890427a1f51a3e7e1df]</code>, <code>renderer_scanline_setup_selftest [renderer_scanline_setup_selftest::@6890427a1f51a3e7e1df]</code>, <code>renderer_scene_mesh_plan_selftest [renderer_scene_mesh_plan_selftest::@6890427a1f51a3e7e1df]</code>, <code>renderer_scene_pass_plan_selftest [renderer_scene_pass_plan_selftest::@6890427a1f51a3e7e1df]</code>, <code>renderer_water_ripple_step_selftest [renderer_water_ripple_step_selftest::@6890427a1f51a3e7e1df]</code>, <code>shared_abi_header_probe [shared_abi_header_probe::@6890427a1f51a3e7e1df]</code>, <code>shared_abi_layout_probe [shared_abi_layout_probe::@6890427a1f51a3e7e1df]</code>, <code>sin_tables [sin_tables::@6890427a1f51a3e7e1df]</code>, <code>software_sprite_compositor_bench [software_sprite_compositor_bench::@6890427a1f51a3e7e1df]</code>, <code>software_sprite_compositor_selftest [software_sprite_compositor_selftest::@6890427a1f51a3e7e1df]</code>, <code>startup_config_dialog_probe [startup_config_dialog_probe::@6890427a1f51a3e7e1df]</code>, <code>swiatynia_city_path_selftest [swiatynia_city_path_selftest::@6890427a1f51a3e7e1df]</code>, <code>swiatynia_city_world_selftest [swiatynia_city_world_selftest::@6890427a1f51a3e7e1df]</code>, <code>tabl2nasm [tabl2nasm::@6890427a1f51a3e7e1df]</code>, <code>tablica3_crosscheck [tablica3_crosscheck::@6890427a1f51a3e7e1df]</code>, <code>texture_triangle_rasterizer_selftest [texture_triangle_rasterizer_selftest::@6890427a1f51a3e7e1df]</code>, <code>toolset_legacy_2d_primitives_fixture [toolset_legacy_2d_primitives_fixture::@6890427a1f51a3e7e1df]</code>, <code>toonel_selftest [toonel_selftest::@6890427a1f51a3e7e1df]</code>, <code>v2d_selftest [v2d_selftest::@6890427a1f51a3e7e1df]</code>, <code>v3d_crosscheck [v3d_crosscheck::@6890427a1f51a3e7e1df]</code>, <code>VIRTUAL [VIRTUAL::@06522778d3acbe1b37c9]</code>, <code>vodka_archive_view_probe [vodka_archive_view_probe::@6890427a1f51a3e7e1df]</code>, <code>vodka_pack [vodka_pack::@6890427a1f51a3e7e1df]</code>, <code>VOODKA [VOODKA::@06522778d3acbe1b37c9]</code>, <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_reference [voodka_demo_reference::@06522778d3acbe1b37c9]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_vpk1 [voodka_demo_vpk1::@1c5cef048d0f28f01b79]</code>, <code>voodka_engine_asset_views [voodka_engine_asset_views::@4088515cb4035b412499]</code>, <code>voodka_engine_audio_stream_win32 [voodka_engine_audio_stream_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_d3d11_presenter_win32 [voodka_engine_d3d11_presenter_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_memory_win32_exact [voodka_engine_memory_win32_exact::@4088515cb4035b412499]</code>, <code>voodka_engine_memory_win32_reference [voodka_engine_memory_win32_reference::@4088515cb4035b412499]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_xz [voodka_engine_xz::@c0833d7f5177165df14d]</code>, <code>VOODKA_REFERENCE [VOODKA_REFERENCE::@06522778d3acbe1b37c9]</code>, <code>voodka_startup_config_win32 [voodka_startup_config_win32::@06522778d3acbe1b37c9]</code>, <code>voodka_toolset_world_archive [voodka_toolset_world_archive::@43407a966724017f325b]</code>, <code>vpk1_decode_probe [vpk1_decode_probe::@6890427a1f51a3e7e1df]</code>, <code>vr_object_draw_selftest [vr_object_draw_selftest::@6890427a1f51a3e7e1df]</code>, <code>vr_object_prepare_selftest [vr_object_prepare_selftest::@6890427a1f51a3e7e1df]</code>, <code>vr_projection_selftest [vr_projection_selftest::@6890427a1f51a3e7e1df]</code>, <code>vr_world_loop_selftest [vr_world_loop_selftest::@6890427a1f51a3e7e1df]</code>, <code>vrot_selftest [vrot_selftest::@6890427a1f51a3e7e1df]</code>, <code>vvis_selftest [vvis_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_cache_selftest [water_cache_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_caustics_selftest [water_caustics_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_determinism_selftest [water_determinism_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_edge_policy_selftest [water_edge_policy_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_enhanced_bench [water_enhanced_bench::@6890427a1f51a3e7e1df]</code>, <code>water_field_selftest [water_field_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_gerstner_selftest [water_gerstner_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_lod_selftest [water_lod_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_p5_bounds_selftest [water_p5_bounds_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_p5_mirror_sequence_selftest [water_p5_mirror_sequence_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_pass_bench [water_pass_bench::@6890427a1f51a3e7e1df]</code>, <code>water_profile_bounds_selftest [water_profile_bounds_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_reflection_selftest [water_reflection_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_ripple_oracle_selftest [water_ripple_oracle_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_sampler_selftest [water_sampler_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_scene_profiles_selftest [water_scene_profiles_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_shading_selftest [water_shading_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_simd_selftest [water_simd_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_spectrum_selftest [water_spectrum_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_surface_command_selftest [water_surface_command_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_tiers_selftest [water_tiers_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_underwater_selftest [water_underwater_selftest::@6890427a1f51a3e7e1df]</code>, <code>win32_app_host_probe [win32_app_host_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_app_modes_probe [win32_app_modes_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_app_startup_probe [win32_app_startup_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_application_abi_probe [win32_application_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_arena_prefix_probe [win32_arena_prefix_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_arena_probe [win32_arena_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_crash_probe [win32_crash_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_d3d_dispatch_probe [win32_d3d_dispatch_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_input_abi_probe [win32_input_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_log_api_probe [win32_log_api_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_log_format_probe [win32_log_format_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_log_probe [win32_log_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_music_path_probe [win32_music_path_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_pause_abi_probe [win32_pause_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_platform_abi_probe [win32_platform_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_progress_abi_probe [win32_progress_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_runtime_probe [win32_runtime_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_timeline_probe [win32_timeline_probe::@6890427a1f51a3e7e1df]</code>, <code>world_archive_view_probe [world_archive_view_probe::@6890427a1f51a3e7e1df]</code>, <code>world_pack [world_pack::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (0):**
  - none
- **Compile groups:**
  - none

### <code>asset_viewer</code> - <code>asset_viewer::@3bf89540d9951d3a2f39</code>

- **Target ID:** <code>asset_viewer::@3bf89540d9951d3a2f39</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/asset_viewer.exe</code>, <code>bin/Release/asset_viewer.pdb</code>
- **Direct target dependencies:** <code>extract_v3d_assets [extract_v3d_assets::@3bf89540d9951d3a2f39]</code>, <code>voodka_toolset_world_archive [voodka_toolset_world_archive::@43407a966724017f325b]</code>, <code>voodka_world [voodka_world::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (4):**
  - <code>tools/asset_viewer/viewer_main.cpp</code>
  - <code>tools/asset_viewer/v3d_parser.cpp</code>
  - <code>tools/asset_viewer/datas_parser.cpp</code>
  - <code>tools/asset_viewer/renderer.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/world_archive</code>, <code>&lt;source&gt;/engine/core/assets</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>asset_viewer_selftest</code> - <code>asset_viewer_selftest::@3bf89540d9951d3a2f39</code>

- **Target ID:** <code>asset_viewer_selftest::@3bf89540d9951d3a2f39</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/asset_viewer_selftest.exe</code>, <code>bin/Release/asset_viewer_selftest.pdb</code>
- **Direct target dependencies:** <code>extract_v3d_assets [extract_v3d_assets::@3bf89540d9951d3a2f39]</code>, <code>voodka_toolset_world_archive [voodka_toolset_world_archive::@43407a966724017f325b]</code>, <code>voodka_world [voodka_world::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>tools/asset_viewer/selftest.cpp</code>
  - <code>tools/asset_viewer/v3d_parser.cpp</code>
  - <code>tools/asset_viewer/datas_parser.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/world_archive</code>, <code>&lt;source&gt;/engine/core/assets</code>]; definitions [<code>ASSET_VIEWER_DATA_DIR="D:/Project/voodka2/port/build/Release/tools/asset_viewer/data"</code>, <code>ASSET_VIEWER_WORLD_ARCHIVE="D:/Project/voodka2/port/build/Release/data/world"</code>, <code>NOMINMAX</code>, <code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>audio_controller_probe</code> - <code>audio_controller_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_controller_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_controller_probe.exe</code>, <code>bin/Release/audio_controller_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/audio_controller_probe.cpp</code>
  - <code>platform/audio_controller.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>audio_dispatch_probe</code> - <code>audio_dispatch_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_dispatch_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_dispatch_probe.exe</code>, <code>bin/Release/audio_dispatch_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/audio_dispatch_probe.cpp</code>
  - <code>platform/audio_dispatch.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>audio_lifecycle_probe</code> - <code>audio_lifecycle_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_lifecycle_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_lifecycle_probe.exe</code>, <code>bin/Release/audio_lifecycle_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/audio_lifecycle_probe.cpp</code>
  - <code>platform/audio_lifecycle.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>audio_live_ring_probe</code> - <code>audio_live_ring_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_live_ring_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_live_ring_probe.exe</code>, <code>bin/Release/audio_live_ring_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/audio_live_ring_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/math</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>audio_live_tracker_probe</code> - <code>audio_live_tracker_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_live_tracker_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_live_tracker_probe.exe</code>, <code>bin/Release/audio_live_tracker_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/audio_live_tracker_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/math</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>audio_live_wasapi_probe</code> - <code>audio_live_wasapi_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_live_wasapi_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_live_wasapi_probe.exe</code>, <code>bin/Release/audio_live_wasapi_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/audio_live_wasapi_probe.cpp</code>
  - <code>tools/validate/audio_thread_probe_host.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>audio_lookup_probe</code> - <code>audio_lookup_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_lookup_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_lookup_probe.exe</code>, <code>bin/Release/audio_lookup_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/audio_lookup_probe.cpp</code>
  - <code>engine/core/audio/engine_audio_lower_bound.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [none]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>audio_mod_stream_probe</code> - <code>audio_mod_stream_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_mod_stream_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_mod_stream_probe.exe</code>, <code>bin/Release/audio_mod_stream_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/audio_mod_stream_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>audio_native_bench</code> - <code>audio_native_bench::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_native_bench::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_native_bench.exe</code>, <code>bin/Release/audio_native_bench.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/audio_native_bench.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/math</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>audio_native_conformance_probe</code> - <code>audio_native_conformance_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_native_conformance_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_native_conformance_probe.exe</code>, <code>bin/Release/audio_native_conformance_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/audio_native_conformance_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/math</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>audio_native_golden_probe</code> - <code>audio_native_golden_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_native_golden_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_native_golden_probe.exe</code>, <code>bin/Release/audio_native_golden_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/audio_native_golden_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/math</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>audio_pcm_thread_probe</code> - <code>audio_pcm_thread_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_pcm_thread_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_pcm_thread_probe.exe</code>, <code>bin/Release/audio_pcm_thread_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/audio_pcm_thread_probe.cpp</code>
  - <code>tools/validate/audio_thread_probe_host.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>audio_seek_controller_probe</code> - <code>audio_seek_controller_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_seek_controller_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_seek_controller_probe.exe</code>, <code>bin/Release/audio_seek_controller_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/audio_seek_controller_probe.cpp</code>
  - <code>platform/audio_seek_controller.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>audio_seek_probe</code> - <code>audio_seek_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_seek_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_seek_probe.exe</code>, <code>bin/Release/audio_seek_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>tools/validate/audio_seek_probe.cpp</code>
  - <code>engine/platform/win32/audio_seek_transaction.asm</code>
  - <code>engine/platform/win32/audio_sync.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>audio_sync_probe</code> - <code>audio_sync_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_sync_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_sync_probe.exe</code>, <code>bin/Release/audio_sync_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/audio_sync_probe.cpp</code>
  - <code>engine/platform/win32/audio_sync.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>audio_thread_asm_probe</code> - <code>audio_thread_asm_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_thread_asm_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_thread_asm_probe.exe</code>, <code>bin/Release/audio_thread_asm_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/audio_thread_asm_probe.cpp</code>
  - <code>tools/validate/audio_thread_probe_host.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>audio_wasapi_asm_probe</code> - <code>audio_wasapi_asm_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_wasapi_asm_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_wasapi_asm_probe.exe</code>, <code>bin/Release/audio_wasapi_asm_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/audio_wasapi_asm_probe.cpp</code>
  - <code>tools/validate/fixtures/audio_wasapi_probe.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>audio_workers_probe</code> - <code>audio_workers_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>audio_workers_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/audio_workers_probe.exe</code>, <code>bin/Release/audio_workers_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/audio_workers_probe.cpp</code>
  - <code>engine/platform/win32/audio_workers.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>bridge_file_probe</code> - <code>bridge_file_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>bridge_file_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/bridge_file_probe.exe</code>, <code>bin/Release/bridge_file_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/bridge_file_probe.cpp</code>
  - <code>demo/voodka/compatibility/bridge_file_input.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>bridge_input_probe</code> - <code>bridge_input_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>bridge_input_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/bridge_input_probe.exe</code>, <code>bin/Release/bridge_input_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/bridge_input_probe.cpp</code>
  - <code>demo/voodka/compatibility/bridge_file_input.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>bridge_log_probe</code> - <code>bridge_log_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>bridge_log_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/bridge_log_probe.exe</code>, <code>bin/Release/bridge_log_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>tools/validate/bridge_log_probe.cpp</code>
  - <code>platform/bridge_log.asm</code>
  - <code>demo/voodka/diagnostics/demo_log_format.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/contracts</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/contracts</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>bridge_reference_services_probe</code> - <code>bridge_reference_services_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>bridge_reference_services_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/bridge_reference_services_probe.exe</code>, <code>bin/Release/bridge_reference_services_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/bridge_reference_services_probe.cpp</code>
  - <code>demo/voodka/compatibility/demo_compatibility_reference.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_REFERENCE_BUILD=1</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>bridge_services_probe</code> - <code>bridge_services_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>bridge_services_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/bridge_services_probe.exe</code>, <code>bin/Release/bridge_services_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/bridge_services_probe.cpp</code>
  - <code>demo/voodka/compatibility/bridge_services.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>bridge_shutdown_probe</code> - <code>bridge_shutdown_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>bridge_shutdown_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/bridge_shutdown_probe.exe</code>, <code>bin/Release/bridge_shutdown_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/bridge_shutdown_probe.cpp</code>
  - <code>platform/bridge_shutdown.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>bridge_timing_audio_probe</code> - <code>bridge_timing_audio_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>bridge_timing_audio_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/bridge_timing_audio_probe.exe</code>, <code>bin/Release/bridge_timing_audio_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/bridge_timing_audio_probe.cpp</code>
  - <code>demo/voodka/compatibility/bridge_timing_audio.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>cammat_selftest</code> - <code>cammat_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>cammat_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/cammat_selftest.exe</code>, <code>bin/Release/cammat_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/cammat_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>cpu_renderer_bench</code> - <code>cpu_renderer_bench::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>cpu_renderer_bench::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/cpu_renderer_bench.exe</code>, <code>bin/Release/cpu_renderer_bench.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/cpu_renderer_bench.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/demo/voodka/scenes/shared_vr</code>, <code>&lt;source&gt;/demo/voodka/scenes/p7</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>cpu_renderer_selftest</code> - <code>cpu_renderer_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>cpu_renderer_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/cpu_renderer_selftest.exe</code>, <code>bin/Release/cpu_renderer_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/cpu_renderer_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/demo/voodka/scenes/shared_vr</code>, <code>&lt;source&gt;/demo/voodka/scenes/p7</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>d3d11_asm_present_probe</code> - <code>d3d11_asm_present_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>d3d11_asm_present_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/d3d11_asm_present_probe.exe</code>, <code>bin/Release/d3d11_asm_present_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/d3d11_asm_present_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>d3d11_asm_probe</code> - <code>d3d11_asm_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>d3d11_asm_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/d3d11_asm_probe.exe</code>, <code>bin/Release/d3d11_asm_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/d3d11_asm_probe.cpp</code>
  - <code>tools/validate/fixtures/d3d11_asm_probe.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>d3d11_shader_compile</code> - <code>d3d11_shader_compile::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>d3d11_shader_compile::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/d3d11_shader_compile.exe</code>, <code>bin/Release/d3d11_shader_compile.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/d3d11_shader_compile.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>demo_memory_contract_probe</code> - <code>demo_memory_contract_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>demo_memory_contract_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/demo_memory_contract_probe.exe</code>, <code>bin/Release/demo_memory_contract_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/demo_memory_contract_probe.cpp</code>
  - <code>tools/validate/demo_memory_contract_abi.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>demo_pause_reference_probe</code> - <code>demo_pause_reference_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>demo_pause_reference_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/demo_pause_reference_probe.exe</code>, <code>bin/Release/demo_pause_reference_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/demo_pause_reference_probe.cpp</code>
  - <code>demo/voodka/compatibility/demo_pause_reference.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>demo_reference_crash_probe</code> - <code>demo_reference_crash_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>demo_reference_crash_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/demo_reference_crash_probe.exe</code>, <code>bin/Release/demo_reference_crash_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (4):**
  - <code>tools/validate/demo_reference_crash_probe.cpp</code>
  - <code>platform/log.cpp</code>
  - <code>demo/voodka/compatibility/demo_logging_reference.cpp</code>
  - <code>demo/voodka/compatibility/demo_crash_report_reference.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>demo_timer_reference_probe</code> - <code>demo_timer_reference_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>demo_timer_reference_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/demo_timer_reference_probe.exe</code>, <code>bin/Release/demo_timer_reference_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>tools/validate/demo_timer_reference_probe.cpp</code>
  - <code>demo/voodka/timeline/timer_reference.cpp</code>
  - <code>engine/platform/win32/engine_timer_win32.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_REFERENCE_BUILD=1</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_REFERENCE_BUILD=1</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>demo_timing_adapter_probe</code> - <code>demo_timing_adapter_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>demo_timing_adapter_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/demo_timing_adapter_probe.exe</code>, <code>bin/Release/demo_timing_adapter_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>tools/validate/demo_timing_adapter_probe.cpp</code>
  - <code>demo/voodka/timeline/demo_timing_adapter.asm</code>
  - <code>engine/platform/win32/engine_timer_win32.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>demo_vr_object_draw_test_support</code> - <code>demo_vr_object_draw_test_support::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>demo_vr_object_draw_test_support::@6890427a1f51a3e7e1df</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/demo_vr_object_draw_test_support.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (4):**
  - <code>demo/voodka/compatibility/enhanced_renderer_stub.asm</code>
  - <code>demo/voodka/scenes/shared_vr/object_rasterizer.asm</code>
  - <code>tools/validate/p2draw_selftest.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_project_vertices.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/demo/voodka/render</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>demo_vr_object_prepare_test_support</code> - <code>demo_vr_object_prepare_test_support::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>demo_vr_object_prepare_test_support::@6890427a1f51a3e7e1df</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/demo_vr_object_prepare_test_support.lib</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>demo/voodka/scenes/shared_vr/vr_object_prepare.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_compatibility_state.asm</code>
  - <code>demo/voodka/scenes/shared_vr/engine_math_compat.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>demo_vr_projection_test_support</code> - <code>demo_vr_projection_test_support::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>demo_vr_projection_test_support::@6890427a1f51a3e7e1df</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/demo_vr_projection_test_support.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>demo/voodka/scenes/shared_vr/vr_project_vertices.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [none]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>demo_vr_world_loop_test_support</code> - <code>demo_vr_world_loop_test_support::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>demo_vr_world_loop_test_support::@6890427a1f51a3e7e1df</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/demo_vr_world_loop_test_support.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (12):**
  - <code>demo/voodka/compatibility/enhanced_renderer_stub.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_world_render_loop.asm</code>
  - <code>demo/voodka/scenes/p2/temple_city_world_state.asm</code>
  - <code>tools/validate/torus_village_world_test.asm</code>
  - <code>demo/voodka/scenes/shared_vr/world_profile.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_object_prepare.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_compatibility_state.asm</code>
  - <code>demo/voodka/scenes/shared_vr/engine_math_compat.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_visibility_compat.asm</code>
  - <code>demo/voodka/scenes/shared_vr/object_rasterizer.asm</code>
  - <code>tools/validate/p2draw_selftest.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_project_vertices.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/demo/voodka/scenes/shared_vr</code>, <code>&lt;source&gt;/demo/voodka/scenes/p2</code>, <code>&lt;source&gt;/demo/voodka/scenes/p5</code>, <code>&lt;source&gt;/demo/voodka/render</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>embedded_payload_check</code> - <code>embedded_payload_check::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>embedded_payload_check::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/embedded_payload_check.exe</code>, <code>bin/Release/embedded_payload_check.pdb</code>
- **Direct target dependencies:** <code>VOODKA [VOODKA::@06522778d3acbe1b37c9]</code>, <code>voodka_embedded_payloads [voodka_embedded_payloads::@6890427a1f51a3e7e1df]</code>, <code>voodka_engine_xz [voodka_engine_xz::@c0833d7f5177165df14d]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/embedded_payload_check.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>engine_asset_views_probe</code> - <code>engine_asset_views_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_asset_views_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_asset_views_probe.exe</code>, <code>bin/Release/engine_asset_views_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_asset_views [voodka_engine_asset_views::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_asset_views_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/assets</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_audio_module_contract_probe</code> - <code>engine_audio_module_contract_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_audio_module_contract_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_audio_module_contract_probe.exe</code>, <code>bin/Release/engine_audio_module_contract_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_audio_module_contract_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/math</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_audio_pcm_stream_probe</code> - <code>engine_audio_pcm_stream_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_audio_pcm_stream_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_audio_pcm_stream_probe.exe</code>, <code>bin/Release/engine_audio_pcm_stream_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_audio_stream_win32 [voodka_engine_audio_stream_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_audio_pcm_stream_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_audio_runtime_abi_probe</code> - <code>engine_audio_runtime_abi_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_audio_runtime_abi_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_audio_runtime_abi_probe.exe</code>, <code>bin/Release/engine_audio_runtime_abi_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/engine_audio_runtime_abi_probe.cpp</code>
  - <code>tools/validate/engine_audio_runtime_abi_probe.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>engine_audio_runtime_probe</code> - <code>engine_audio_runtime_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_audio_runtime_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_audio_runtime_probe.exe</code>, <code>bin/Release/engine_audio_runtime_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (7):**
  - <code>tools/validate/engine_audio_runtime_probe.cpp</code>
  - <code>engine/platform/win32/audio_runtime_state.asm</code>
  - <code>engine/platform/win32/audio_runtime.asm</code>
  - <code>engine/platform/win32/audio_runtime_control.asm</code>
  - <code>engine/platform/win32/audio_runtime_query.asm</code>
  - <code>engine/platform/win32/audio_runtime_seek.asm</code>
  - <code>engine/core/audio/engine_audio_lower_bound.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>engine_audio_storage_probe</code> - <code>engine_audio_storage_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_audio_storage_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_audio_storage_probe.exe</code>, <code>bin/Release/engine_audio_storage_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_audio_storage_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/math</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_d3d11_presenter_abi_probe</code> - <code>engine_d3d11_presenter_abi_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_d3d11_presenter_abi_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_d3d11_presenter_abi_probe.exe</code>, <code>bin/Release/engine_d3d11_presenter_abi_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/engine_d3d11_presenter_abi_probe.c</code>
  - <code>tools/validate/engine_d3d11_presenter_abi_probe.cpp</code>
- **Compile groups:**
  - <code>C</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /O2 /Ob2 /DNDEBUG -std:c11 -MD</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_d3d11_presenter_probe</code> - <code>engine_d3d11_presenter_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_d3d11_presenter_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_d3d11_presenter_probe.exe</code>, <code>bin/Release/engine_d3d11_presenter_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_d3d11_presenter_win32 [voodka_engine_d3d11_presenter_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_d3d11_presenter_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_diagnostics_reentrancy_probe</code> - <code>engine_diagnostics_reentrancy_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_diagnostics_reentrancy_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_diagnostics_reentrancy_probe.exe</code>, <code>bin/Release/engine_diagnostics_reentrancy_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>tools/validate/engine_diagnostics_reentrancy_probe.cpp</code>
  - <code>engine/platform/win32/engine_log_sink_win32.asm</code>
  - <code>engine/platform/win32/engine_crash_filter_win32.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>engine_file_writer_probe</code> - <code>engine_file_writer_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_file_writer_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_file_writer_probe.exe</code>, <code>bin/Release/engine_file_writer_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_file_writer_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_fixed_rotation_abi_probe</code> - <code>engine_fixed_rotation_abi_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_fixed_rotation_abi_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_fixed_rotation_abi_probe.exe</code>, <code>bin/Release/engine_fixed_rotation_abi_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/engine_fixed_rotation_abi_probe.c</code>
  - <code>tools/validate/engine_fixed_rotation_abi_probe.cpp</code>
- **Compile groups:**
  - <code>C</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /O2 /Ob2 /DNDEBUG -std:c11 -MD</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_fixed_rotation_selftest</code> - <code>engine_fixed_rotation_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_fixed_rotation_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_fixed_rotation_selftest.exe</code>, <code>bin/Release/engine_fixed_rotation_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_fixed_rotation_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_input_probe</code> - <code>engine_input_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_input_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_input_probe.exe</code>, <code>bin/Release/engine_input_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_input_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_memory_exact_probe</code> - <code>engine_memory_exact_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_memory_exact_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_memory_exact_probe.exe</code>, <code>bin/Release/engine_memory_exact_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_memory_win32_exact [voodka_engine_memory_win32_exact::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_memory_provider_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/memory</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_memory_reference_probe</code> - <code>engine_memory_reference_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_memory_reference_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_memory_reference_probe.exe</code>, <code>bin/Release/engine_memory_reference_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_memory_win32_reference [voodka_engine_memory_win32_reference::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_memory_provider_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/memory</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_platform_settings_probe</code> - <code>engine_platform_settings_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_platform_settings_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_platform_settings_probe.exe</code>, <code>bin/Release/engine_platform_settings_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_platform_settings_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_radix_sort_abi_probe</code> - <code>engine_radix_sort_abi_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_radix_sort_abi_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_radix_sort_abi_probe.exe</code>, <code>bin/Release/engine_radix_sort_abi_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/engine_radix_sort_abi_probe.c</code>
  - <code>tools/validate/engine_radix_sort_abi_probe.cpp</code>
- **Compile groups:**
  - <code>C</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /O2 /Ob2 /DNDEBUG -std:c11 -MD</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_radix_sort_selftest</code> - <code>engine_radix_sort_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_radix_sort_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_radix_sort_selftest.exe</code>, <code>bin/Release/engine_radix_sort_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_radix_sort_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_selftest</code> - <code>engine_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_selftest.exe</code>, <code>bin/Release/engine_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (6):**
  - <code>tools/validate/engine_selftest.cpp</code>
  - <code>tools/validate/voodka_legacy_geometry_test_shim.asm</code>
  - <code>demo/voodka/compatibility/voodka_legacy_geometry_state.asm</code>
  - <code>demo/voodka/compatibility/voodka_legacy_sort_adapter.asm</code>
  - <code>demo/voodka/compatibility/voodka_legacy_rotation_adapter.asm</code>
  - <code>demo/voodka/compatibility/voodka_mesh_normals_adapter.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>engine_timer_probe</code> - <code>engine_timer_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_timer_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_timer_probe.exe</code>, <code>bin/Release/engine_timer_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/engine_timer_probe.cpp</code>
  - <code>engine/platform/win32/engine_timer_win32.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>engine_vertex_normals_abi_probe</code> - <code>engine_vertex_normals_abi_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_vertex_normals_abi_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_vertex_normals_abi_probe.exe</code>, <code>bin/Release/engine_vertex_normals_abi_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/engine_vertex_normals_abi_probe.c</code>
  - <code>tools/validate/engine_vertex_normals_abi_probe.cpp</code>
- **Compile groups:**
  - <code>C</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /O2 /Ob2 /DNDEBUG -std:c11 -MD</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_vertex_normals_selftest</code> - <code>engine_vertex_normals_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_vertex_normals_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_vertex_normals_selftest.exe</code>, <code>bin/Release/engine_vertex_normals_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_vertex_normals_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_window_probe</code> - <code>engine_window_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_window_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_window_probe.exe</code>, <code>bin/Release/engine_window_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_window_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>engine_xz_decode_probe</code> - <code>engine_xz_decode_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>engine_xz_decode_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/engine_xz_decode_probe.exe</code>, <code>bin/Release/engine_xz_decode_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_xz [voodka_engine_xz::@c0833d7f5177165df14d]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/engine_xz_decode_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>enhanced_renderer_bench</code> - <code>enhanced_renderer_bench::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>enhanced_renderer_bench::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/enhanced_renderer_bench.exe</code>, <code>bin/Release/enhanced_renderer_bench.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (21):**
  - <code>tools/validate/enhanced_renderer_bench.cpp</code>
  - <code>platform/enhanced_renderer.cpp</code>
  - <code>platform/enhanced_generated_mip_builder.cpp</code>
  - <code>platform/enhanced_scene_frame_contract.cpp</code>
  - <code>platform/enhanced_palette_quantizer.cpp</code>
  - <code>platform/enhanced_generated_mip_cache.cpp</code>
  - <code>platform/enhanced_perspective_math.cpp</code>
  - <code>platform/enhanced_contract_validation.cpp</code>
  - <code>platform/enhanced_frame_budget.cpp</code>
  - <code>platform/enhanced_filter_dispatch.cpp</code>
  - <code>platform/enhanced_tile_executor.cpp</code>
  - <code>platform/water_renderer.cpp</code>
  - <code>engine/core/water/water_sampler.cpp</code>
  - <code>engine/core/water/water_shading.cpp</code>
  - <code>engine/core/water/water_reflection.cpp</code>
  - <code>engine/core/water/water_caustics.cpp</code>
  - <code>demo/voodka/reference/water_scene_profiles.cpp</code>
  - <code>demo/voodka/reference/scene_geometry_policy.cpp</code>
  - <code>platform/aa_post_filter.cpp</code>
  - <code>platform/render_resource_adapter.cpp</code>
  - <code>platform/enhanced_renderer_avx2.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ENHANCED_RENDERER_BENCHMARKING</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ENHANCED_RENDERER_BENCHMARKING</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/arch:AVX2</code>]

### <code>enhanced_renderer_selftest</code> - <code>enhanced_renderer_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>enhanced_renderer_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/enhanced_renderer_selftest.exe</code>, <code>bin/Release/enhanced_renderer_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (28):**
  - <code>tools/validate/enhanced_renderer_selftest.cpp</code>
  - <code>tools/validate/enhanced_renderer_scene_depth_selftest.cpp</code>
  - <code>tools/validate/enhanced_renderer_scene_adapter_selftest.cpp</code>
  - <code>tools/validate/enhanced_renderer_sampling_selftest.cpp</code>
  - <code>tools/validate/enhanced_renderer_test_support.cpp</code>
  - <code>tools/validate/enhanced_renderer_sprite_selftest.cpp</code>
  - <code>platform/enhanced_renderer.cpp</code>
  - <code>platform/enhanced_generated_mip_builder.cpp</code>
  - <code>platform/enhanced_scene_frame_contract.cpp</code>
  - <code>platform/enhanced_palette_quantizer.cpp</code>
  - <code>platform/enhanced_generated_mip_cache.cpp</code>
  - <code>platform/enhanced_perspective_math.cpp</code>
  - <code>platform/enhanced_contract_validation.cpp</code>
  - <code>platform/enhanced_frame_budget.cpp</code>
  - <code>platform/enhanced_filter_dispatch.cpp</code>
  - <code>platform/enhanced_tile_executor.cpp</code>
  - <code>platform/water_renderer.cpp</code>
  - <code>engine/core/water/water_sampler.cpp</code>
  - <code>engine/core/water/water_shading.cpp</code>
  - <code>engine/core/water/water_reflection.cpp</code>
  - <code>engine/core/water/water_caustics.cpp</code>
  - <code>engine/core/water/water_underwater.cpp</code>
  - <code>demo/voodka/reference/water_scene_profiles.cpp</code>
  - <code>demo/voodka/reference/scene_geometry_policy.cpp</code>
  - <code>platform/aa_post_filter.cpp</code>
  - <code>demo/voodka/reference/projected_scene_profile.cpp</code>
  - <code>platform/render_resource_adapter.cpp</code>
  - <code>platform/enhanced_renderer_avx2.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>VOODKA_ENHANCED_RENDERER_TESTING</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>VOODKA_ENHANCED_RENDERER_TESTING</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/arch:AVX2</code>]

### <code>extract_v3d</code> - <code>extract_v3d::@3bf89540d9951d3a2f39</code>

- **Target ID:** <code>extract_v3d::@3bf89540d9951d3a2f39</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/extract_v3d.exe</code>, <code>bin/Release/extract_v3d.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/asset_viewer/extract_v3d.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>extract_v3d_assets</code> - <code>extract_v3d_assets::@3bf89540d9951d3a2f39</code>

- **Target ID:** <code>extract_v3d_assets::@3bf89540d9951d3a2f39</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>extract_v3d [extract_v3d::@3bf89540d9951d3a2f39]</code>, <code>voodka_data [voodka_data::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>&lt;build&gt;/tools/asset_viewer/CMakeFiles/extract_v3d_assets</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/3005b25f91aeceed2ca29d0162875fc8/extract_v3d_assets.rule</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/342e763d79d8768e3903da7f526cd4d4/.stamp.rule</code> (generated)
- **Compile groups:**
  - none

### <code>frames2img</code> - <code>frames2img::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>frames2img::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/frames2img.exe</code>, <code>bin/Release/frames2img.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/frames2img.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>geometry_perspective_probe</code> - <code>geometry_perspective_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>geometry_perspective_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/geometry_perspective_probe.exe</code>, <code>bin/Release/geometry_perspective_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/geometry_perspective_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>geometry_simd_probe</code> - <code>geometry_simd_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>geometry_simd_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/geometry_simd_probe.exe</code>, <code>bin/Release/geometry_simd_probe.pdb</code>
- **Direct target dependencies:** <code>demo_vr_object_prepare_test_support [demo_vr_object_prepare_test_support::@6890427a1f51a3e7e1df]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/geometry_simd_probe.cpp</code>
  - <code>tools/validate/geometry_simd_avx2.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/demo/voodka/scenes/shared_vr</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/validate</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/demo/voodka/scenes/shared_vr</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/arch:AVX2</code>]

### <code>golden_hash_test</code> - <code>golden_hash_test::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>golden_hash_test::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/golden_hash_test.exe</code>, <code>bin/Release/golden_hash_test.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/vodka_pack/golden_hash_test.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>loader_selftest</code> - <code>loader_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>loader_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/loader_selftest.exe</code>, <code>bin/Release/loader_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/loader_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/content</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>mrotate_selftest</code> - <code>mrotate_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>mrotate_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/mrotate_selftest.exe</code>, <code>bin/Release/mrotate_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/mrotate_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>normals_selftest</code> - <code>normals_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>normals_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/normals_selftest.exe</code>, <code>bin/Release/normals_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/normals_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/content</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>pal_integrity</code> - <code>pal_integrity::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>pal_integrity::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/pal_integrity.exe</code>, <code>bin/Release/pal_integrity.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/pal_integrity.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [<code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>palette_selftest</code> - <code>palette_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>palette_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/palette_selftest.exe</code>, <code>bin/Release/palette_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/palette_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>presentation_layout_test</code> - <code>presentation_layout_test::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>presentation_layout_test::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/presentation_layout_test.exe</code>, <code>bin/Release/presentation_layout_test.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/presentation_layout_test.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>processorek_nevosolek_math_probe</code> - <code>processorek_nevosolek_math_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>processorek_nevosolek_math_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/processorek_nevosolek_math_probe.exe</code>, <code>bin/Release/processorek_nevosolek_math_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/p4_math_probe.cpp</code>
  - <code>tools/validate/p4_math_probe.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/scenes/p4</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/scenes/p4</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>processorek_nevosolek_raster_probe</code> - <code>processorek_nevosolek_raster_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>processorek_nevosolek_raster_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/processorek_nevosolek_raster_probe.exe</code>, <code>bin/Release/processorek_nevosolek_raster_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/p4_raster_probe.cpp</code>
  - <code>demo/voodka/scenes/p4/textured_triangle_rasterizer.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>renderer_contract_layout_selftest</code> - <code>renderer_contract_layout_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>renderer_contract_layout_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/renderer_contract_layout_selftest.exe</code>, <code>bin/Release/renderer_contract_layout_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/render_contract_layout_selftest.cpp</code>
  - <code>tools/validate/render_contract_abi.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>renderer_indexed_compatibility_profile_selftest</code> - <code>renderer_indexed_compatibility_profile_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>renderer_indexed_compatibility_profile_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/renderer_indexed_compatibility_profile_selftest.exe</code>, <code>bin/Release/renderer_indexed_compatibility_profile_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>tools/validate/renderer_indexed_compatibility_profile_selftest.cpp</code>
  - <code>demo/voodka/reference/scene_indexed_compatibility_profile.cpp</code>
  - <code>demo/voodka/reference/scene_pass_plan.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/demo/voodka/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>renderer_scanline_setup_selftest</code> - <code>renderer_scanline_setup_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>renderer_scanline_setup_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/renderer_scanline_setup_selftest.exe</code>, <code>bin/Release/renderer_scanline_setup_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/scanline_setup_selftest.cpp</code>
  - <code>tools/validate/scanline_setup_probe.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/tools/validate</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/tools/validate</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>renderer_scene_mesh_plan_selftest</code> - <code>renderer_scene_mesh_plan_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>renderer_scene_mesh_plan_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/renderer_scene_mesh_plan_selftest.exe</code>, <code>bin/Release/renderer_scene_mesh_plan_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>tools/validate/renderer_scene_mesh_plan_selftest.cpp</code>
  - <code>demo/voodka/reference/scene_mesh_plan.cpp</code>
  - <code>tools/validate/scene_mesh_plan_manifest.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/demo/voodka/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/demo/voodka/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>renderer_scene_pass_plan_selftest</code> - <code>renderer_scene_pass_plan_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>renderer_scene_pass_plan_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/renderer_scene_pass_plan_selftest.exe</code>, <code>bin/Release/renderer_scene_pass_plan_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/renderer_scene_pass_plan_selftest.cpp</code>
  - <code>demo/voodka/reference/scene_pass_plan.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/demo/voodka/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>renderer_water_ripple_step_selftest</code> - <code>renderer_water_ripple_step_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>renderer_water_ripple_step_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/renderer_water_ripple_step_selftest.exe</code>, <code>bin/Release/renderer_water_ripple_step_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_ripple_step_selftest.cpp</code>
  - <code>tools/validate/water_ripple_step_probe.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>shared_abi_header_probe</code> - <code>shared_abi_header_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>shared_abi_header_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/shared_abi_header_probe.exe</code>, <code>bin/Release/shared_abi_header_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/shared_abi_headers_c.c</code>
  - <code>tools/validate/demo_compatibility_abi_header_cpp.cpp</code>
- **Compile groups:**
  - <code>C</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /O2 /Ob2 /DNDEBUG -std:c11 -MD</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>shared_abi_layout_probe</code> - <code>shared_abi_layout_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>shared_abi_layout_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/shared_abi_layout_probe.exe</code>, <code>bin/Release/shared_abi_layout_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/shared_abi_layout_probe.cpp</code>
  - <code>tools/validate/shared_abi_layout_constants.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>sin_tables</code> - <code>sin_tables::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>sin_tables::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/sin_tables.exe</code>, <code>bin/Release/sin_tables.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/vodka_pack/sin_tables.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>software_sprite_compositor_bench</code> - <code>software_sprite_compositor_bench::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>software_sprite_compositor_bench::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/software_sprite_compositor_bench.exe</code>, <code>bin/Release/software_sprite_compositor_bench.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/software_sprite_compositor_bench.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>software_sprite_compositor_selftest</code> - <code>software_sprite_compositor_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>software_sprite_compositor_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/software_sprite_compositor_selftest.exe</code>, <code>bin/Release/software_sprite_compositor_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/software_sprite_compositor_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/core</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>startup_config_dialog_probe</code> - <code>startup_config_dialog_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>startup_config_dialog_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/startup_config_dialog_probe.exe</code>, <code>bin/Release/startup_config_dialog_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>voodka_startup_config_win32 [voodka_startup_config_win32::@06522778d3acbe1b37c9]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/startup_config_dialog_probe.cpp</code>
  - <code>platform/voodka_app_icon.rc</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>RC</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-DWIN32</code>]

### <code>swiatynia_city_path_selftest</code> - <code>swiatynia_city_path_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>swiatynia_city_path_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/swiatynia_city_path_selftest.exe</code>, <code>bin/Release/swiatynia_city_path_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/p2path_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>swiatynia_city_world_selftest</code> - <code>swiatynia_city_world_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>swiatynia_city_world_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/swiatynia_city_world_selftest.exe</code>, <code>bin/Release/swiatynia_city_world_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/p2world_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/scenes/shared_vr</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>tabl2nasm</code> - <code>tabl2nasm::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>tabl2nasm::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/tabl2nasm.exe</code>, <code>bin/Release/tabl2nasm.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/vodka_pack/tabl2nasm.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>tablica3_crosscheck</code> - <code>tablica3_crosscheck::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>tablica3_crosscheck::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/tablica3_crosscheck.exe</code>, <code>bin/Release/tablica3_crosscheck.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/tablica3_crosscheck.cpp</code>
  - <code>tools/validate/fixtures/p2_tablica3_reference.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [<code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>texture_triangle_rasterizer_selftest</code> - <code>texture_triangle_rasterizer_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>texture_triangle_rasterizer_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/texture_triangle_rasterizer_selftest.exe</code>, <code>bin/Release/texture_triangle_rasterizer_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/texture_triangle_rasterizer_selftest.cpp</code>
  - <code>tools/validate/texture_triangle_rasterizer_test_shim.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>toolset_legacy_2d_primitives_fixture</code> - <code>toolset_legacy_2d_primitives_fixture::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>toolset_legacy_2d_primitives_fixture::@6890427a1f51a3e7e1df</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/toolset_legacy_2d_primitives_fixture.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/fixtures/legacy_2d_primitives.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [none]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>toonel_selftest</code> - <code>toonel_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>toonel_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/toonel_selftest.exe</code>, <code>bin/Release/toonel_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/toonel_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>v2d_selftest</code> - <code>v2d_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>v2d_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/v2d_selftest.exe</code>, <code>bin/Release/v2d_selftest.pdb</code>
- **Direct target dependencies:** <code>toolset_legacy_2d_primitives_fixture [toolset_legacy_2d_primitives_fixture::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/v2d_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>v3d_crosscheck</code> - <code>v3d_crosscheck::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>v3d_crosscheck::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/v3d_crosscheck.exe</code>, <code>bin/Release/v3d_crosscheck.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_asset_views [voodka_engine_asset_views::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/v3d_crosscheck.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/assets</code>, <code>&lt;source&gt;/demo/voodka/content</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>VIRTUAL</code> - <code>VIRTUAL::@06522778d3acbe1b37c9</code>

- **Target ID:** <code>VIRTUAL::@06522778d3acbe1b37c9</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/VIRTUAL.exe</code>, <code>bin/Release/VIRTUAL.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_asset_views [voodka_engine_asset_views::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_toolset_world_archive [voodka_toolset_world_archive::@43407a966724017f325b]</code>, <code>voodka_world [voodka_world::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>platform/virtual_main.cpp</code>
  - <code>platform/log.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/tools/world_archive</code>, <code>&lt;source&gt;/engine/core/assets</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>vodka_archive_view_probe</code> - <code>vodka_archive_view_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>vodka_archive_view_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/vodka_archive_view_probe.exe</code>, <code>bin/Release/vodka_archive_view_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_asset_views [voodka_engine_asset_views::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/vodka_archive_view_probe.cpp</code>
  - <code>demo/voodka/content/vodka_archive_view.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/engine/core/assets</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>vodka_pack</code> - <code>vodka_pack::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>vodka_pack::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/vodka_pack.exe</code>, <code>bin/Release/vodka_pack.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/vodka_pack/vodka_pack.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>VOODKA</code> - <code>VOODKA::@06522778d3acbe1b37c9</code>

- **Target ID:** <code>VOODKA::@06522778d3acbe1b37c9</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/VOODKA.exe</code>, <code>bin/Release/VOODKA.pdb</code>
- **Direct target dependencies:** <code>voodka_data [voodka_data::@6890427a1f51a3e7e1df]</code>, <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_vpk1 [voodka_demo_vpk1::@1c5cef048d0f28f01b79]</code>, <code>voodka_embedded_payloads [voodka_embedded_payloads::@6890427a1f51a3e7e1df]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_memory_win32_exact [voodka_engine_memory_win32_exact::@4088515cb4035b412499]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_xz [voodka_engine_xz::@c0833d7f5177165df14d]</code>, <code>voodka_startup_config_win32 [voodka_startup_config_win32::@06522778d3acbe1b37c9]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>platform/voodka_product_entry.asm</code>
  - <code>demo/voodka/compatibility/enhanced_renderer_stub.asm</code>
  - <code>platform/voodka_app_icon.rc</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ASSEMBLY_PLATFORM=1</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]
  - <code>RC</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ASSEMBLY_PLATFORM=1</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-DWIN32</code>]

### <code>voodka_all_tests</code> - <code>voodka_all_tests::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_all_tests::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_all_tests</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_all_tests.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_area_engine</code> - <code>voodka_area_engine::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_area_engine::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>voodka_engine_asset_views [voodka_engine_asset_views::@4088515cb4035b412499]</code>, <code>voodka_engine_audio_stream_win32 [voodka_engine_audio_stream_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_d3d11_presenter_win32 [voodka_engine_d3d11_presenter_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_memory_win32_exact [voodka_engine_memory_win32_exact::@4088515cb4035b412499]</code>, <code>voodka_engine_memory_win32_reference [voodka_engine_memory_win32_reference::@4088515cb4035b412499]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_xz [voodka_engine_xz::@c0833d7f5177165df14d]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_area_engine</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_area_engine.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_area_exact</code> - <code>voodka_area_exact::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_area_exact::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>VOODKA [VOODKA::@06522778d3acbe1b37c9]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_area_exact</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_area_exact.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_area_reference</code> - <code>voodka_area_reference::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_area_reference::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>VOODKA_REFERENCE [VOODKA_REFERENCE::@06522778d3acbe1b37c9]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_area_reference</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_area_reference.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_area_toolset</code> - <code>voodka_area_toolset::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_area_toolset::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>d3d11_shader_compile [d3d11_shader_compile::@6890427a1f51a3e7e1df]</code>, <code>frames2img [frames2img::@6890427a1f51a3e7e1df]</code>, <code>sin_tables [sin_tables::@6890427a1f51a3e7e1df]</code>, <code>tabl2nasm [tabl2nasm::@6890427a1f51a3e7e1df]</code>, <code>vodka_pack [vodka_pack::@6890427a1f51a3e7e1df]</code>, <code>voodka_toolset_world_archive [voodka_toolset_world_archive::@43407a966724017f325b]</code>, <code>world_pack [world_pack::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_area_toolset</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_area_toolset.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_area_validation</code> - <code>voodka_area_validation::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_area_validation::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>aa_geometry_selftest [aa_geometry_selftest::@6890427a1f51a3e7e1df]</code>, <code>aa_post_filter_selftest [aa_post_filter_selftest::@6890427a1f51a3e7e1df]</code>, <code>audio_controller_probe [audio_controller_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_dispatch_probe [audio_dispatch_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_lifecycle_probe [audio_lifecycle_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_live_ring_probe [audio_live_ring_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_live_tracker_probe [audio_live_tracker_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_live_wasapi_probe [audio_live_wasapi_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_lookup_probe [audio_lookup_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_mod_stream_probe [audio_mod_stream_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_native_bench [audio_native_bench::@6890427a1f51a3e7e1df]</code>, <code>audio_native_conformance_probe [audio_native_conformance_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_native_golden_probe [audio_native_golden_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_pcm_thread_probe [audio_pcm_thread_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_seek_controller_probe [audio_seek_controller_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_seek_probe [audio_seek_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_sync_probe [audio_sync_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_thread_asm_probe [audio_thread_asm_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_wasapi_asm_probe [audio_wasapi_asm_probe::@6890427a1f51a3e7e1df]</code>, <code>audio_workers_probe [audio_workers_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_file_probe [bridge_file_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_input_probe [bridge_input_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_log_probe [bridge_log_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_reference_services_probe [bridge_reference_services_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_services_probe [bridge_services_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_shutdown_probe [bridge_shutdown_probe::@6890427a1f51a3e7e1df]</code>, <code>bridge_timing_audio_probe [bridge_timing_audio_probe::@6890427a1f51a3e7e1df]</code>, <code>cammat_selftest [cammat_selftest::@6890427a1f51a3e7e1df]</code>, <code>cpu_renderer_bench [cpu_renderer_bench::@6890427a1f51a3e7e1df]</code>, <code>cpu_renderer_selftest [cpu_renderer_selftest::@6890427a1f51a3e7e1df]</code>, <code>d3d11_asm_present_probe [d3d11_asm_present_probe::@6890427a1f51a3e7e1df]</code>, <code>d3d11_asm_probe [d3d11_asm_probe::@6890427a1f51a3e7e1df]</code>, <code>demo_memory_contract_probe [demo_memory_contract_probe::@6890427a1f51a3e7e1df]</code>, <code>demo_pause_reference_probe [demo_pause_reference_probe::@6890427a1f51a3e7e1df]</code>, <code>demo_reference_crash_probe [demo_reference_crash_probe::@6890427a1f51a3e7e1df]</code>, <code>demo_timer_reference_probe [demo_timer_reference_probe::@6890427a1f51a3e7e1df]</code>, <code>demo_timing_adapter_probe [demo_timing_adapter_probe::@6890427a1f51a3e7e1df]</code>, <code>embedded_payload_check [embedded_payload_check::@6890427a1f51a3e7e1df]</code>, <code>engine_asset_views_probe [engine_asset_views_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_audio_module_contract_probe [engine_audio_module_contract_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_audio_pcm_stream_probe [engine_audio_pcm_stream_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_audio_runtime_abi_probe [engine_audio_runtime_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_audio_runtime_probe [engine_audio_runtime_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_audio_storage_probe [engine_audio_storage_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_d3d11_presenter_abi_probe [engine_d3d11_presenter_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_d3d11_presenter_probe [engine_d3d11_presenter_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_diagnostics_reentrancy_probe [engine_diagnostics_reentrancy_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_file_writer_probe [engine_file_writer_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_fixed_rotation_abi_probe [engine_fixed_rotation_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_fixed_rotation_selftest [engine_fixed_rotation_selftest::@6890427a1f51a3e7e1df]</code>, <code>engine_input_probe [engine_input_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_memory_exact_probe [engine_memory_exact_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_memory_reference_probe [engine_memory_reference_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_platform_settings_probe [engine_platform_settings_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_radix_sort_abi_probe [engine_radix_sort_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_radix_sort_selftest [engine_radix_sort_selftest::@6890427a1f51a3e7e1df]</code>, <code>engine_selftest [engine_selftest::@6890427a1f51a3e7e1df]</code>, <code>engine_timer_probe [engine_timer_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_vertex_normals_abi_probe [engine_vertex_normals_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_vertex_normals_selftest [engine_vertex_normals_selftest::@6890427a1f51a3e7e1df]</code>, <code>engine_window_probe [engine_window_probe::@6890427a1f51a3e7e1df]</code>, <code>engine_xz_decode_probe [engine_xz_decode_probe::@6890427a1f51a3e7e1df]</code>, <code>enhanced_renderer_bench [enhanced_renderer_bench::@6890427a1f51a3e7e1df]</code>, <code>enhanced_renderer_selftest [enhanced_renderer_selftest::@6890427a1f51a3e7e1df]</code>, <code>geometry_perspective_probe [geometry_perspective_probe::@6890427a1f51a3e7e1df]</code>, <code>geometry_simd_probe [geometry_simd_probe::@6890427a1f51a3e7e1df]</code>, <code>golden_hash_test [golden_hash_test::@6890427a1f51a3e7e1df]</code>, <code>loader_selftest [loader_selftest::@6890427a1f51a3e7e1df]</code>, <code>mrotate_selftest [mrotate_selftest::@6890427a1f51a3e7e1df]</code>, <code>normals_selftest [normals_selftest::@6890427a1f51a3e7e1df]</code>, <code>pal_integrity [pal_integrity::@6890427a1f51a3e7e1df]</code>, <code>palette_selftest [palette_selftest::@6890427a1f51a3e7e1df]</code>, <code>presentation_layout_test [presentation_layout_test::@6890427a1f51a3e7e1df]</code>, <code>processorek_nevosolek_math_probe [processorek_nevosolek_math_probe::@6890427a1f51a3e7e1df]</code>, <code>processorek_nevosolek_raster_probe [processorek_nevosolek_raster_probe::@6890427a1f51a3e7e1df]</code>, <code>renderer_contract_layout_selftest [renderer_contract_layout_selftest::@6890427a1f51a3e7e1df]</code>, <code>renderer_indexed_compatibility_profile_selftest [renderer_indexed_compatibility_profile_selftest::@6890427a1f51a3e7e1df]</code>, <code>renderer_scanline_setup_selftest [renderer_scanline_setup_selftest::@6890427a1f51a3e7e1df]</code>, <code>renderer_scene_mesh_plan_selftest [renderer_scene_mesh_plan_selftest::@6890427a1f51a3e7e1df]</code>, <code>renderer_scene_pass_plan_selftest [renderer_scene_pass_plan_selftest::@6890427a1f51a3e7e1df]</code>, <code>renderer_water_ripple_step_selftest [renderer_water_ripple_step_selftest::@6890427a1f51a3e7e1df]</code>, <code>shared_abi_header_probe [shared_abi_header_probe::@6890427a1f51a3e7e1df]</code>, <code>shared_abi_layout_probe [shared_abi_layout_probe::@6890427a1f51a3e7e1df]</code>, <code>software_sprite_compositor_bench [software_sprite_compositor_bench::@6890427a1f51a3e7e1df]</code>, <code>software_sprite_compositor_selftest [software_sprite_compositor_selftest::@6890427a1f51a3e7e1df]</code>, <code>startup_config_dialog_probe [startup_config_dialog_probe::@6890427a1f51a3e7e1df]</code>, <code>swiatynia_city_path_selftest [swiatynia_city_path_selftest::@6890427a1f51a3e7e1df]</code>, <code>swiatynia_city_world_selftest [swiatynia_city_world_selftest::@6890427a1f51a3e7e1df]</code>, <code>tablica3_crosscheck [tablica3_crosscheck::@6890427a1f51a3e7e1df]</code>, <code>texture_triangle_rasterizer_selftest [texture_triangle_rasterizer_selftest::@6890427a1f51a3e7e1df]</code>, <code>toonel_selftest [toonel_selftest::@6890427a1f51a3e7e1df]</code>, <code>v2d_selftest [v2d_selftest::@6890427a1f51a3e7e1df]</code>, <code>v3d_crosscheck [v3d_crosscheck::@6890427a1f51a3e7e1df]</code>, <code>vodka_archive_view_probe [vodka_archive_view_probe::@6890427a1f51a3e7e1df]</code>, <code>voodka_sin [voodka_sin::@6890427a1f51a3e7e1df]</code>, <code>vpk1_decode_probe [vpk1_decode_probe::@6890427a1f51a3e7e1df]</code>, <code>vr_object_draw_selftest [vr_object_draw_selftest::@6890427a1f51a3e7e1df]</code>, <code>vr_object_prepare_selftest [vr_object_prepare_selftest::@6890427a1f51a3e7e1df]</code>, <code>vr_projection_selftest [vr_projection_selftest::@6890427a1f51a3e7e1df]</code>, <code>vr_world_loop_selftest [vr_world_loop_selftest::@6890427a1f51a3e7e1df]</code>, <code>vrot_selftest [vrot_selftest::@6890427a1f51a3e7e1df]</code>, <code>vvis_selftest [vvis_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_cache_selftest [water_cache_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_caustics_selftest [water_caustics_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_determinism_selftest [water_determinism_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_edge_policy_selftest [water_edge_policy_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_enhanced_bench [water_enhanced_bench::@6890427a1f51a3e7e1df]</code>, <code>water_field_selftest [water_field_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_gerstner_selftest [water_gerstner_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_lod_selftest [water_lod_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_p5_bounds_selftest [water_p5_bounds_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_p5_mirror_sequence_selftest [water_p5_mirror_sequence_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_pass_bench [water_pass_bench::@6890427a1f51a3e7e1df]</code>, <code>water_profile_bounds_selftest [water_profile_bounds_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_reflection_selftest [water_reflection_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_ripple_oracle_selftest [water_ripple_oracle_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_sampler_selftest [water_sampler_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_scene_profiles_selftest [water_scene_profiles_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_shading_selftest [water_shading_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_simd_selftest [water_simd_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_spectrum_selftest [water_spectrum_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_surface_command_selftest [water_surface_command_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_tiers_selftest [water_tiers_selftest::@6890427a1f51a3e7e1df]</code>, <code>water_underwater_selftest [water_underwater_selftest::@6890427a1f51a3e7e1df]</code>, <code>win32_app_host_probe [win32_app_host_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_app_modes_probe [win32_app_modes_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_app_startup_probe [win32_app_startup_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_application_abi_probe [win32_application_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_arena_prefix_probe [win32_arena_prefix_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_arena_probe [win32_arena_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_crash_probe [win32_crash_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_d3d_dispatch_probe [win32_d3d_dispatch_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_input_abi_probe [win32_input_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_log_api_probe [win32_log_api_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_log_format_probe [win32_log_format_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_log_probe [win32_log_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_music_path_probe [win32_music_path_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_pause_abi_probe [win32_pause_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_platform_abi_probe [win32_platform_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_progress_abi_probe [win32_progress_abi_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_runtime_probe [win32_runtime_probe::@6890427a1f51a3e7e1df]</code>, <code>win32_timeline_probe [win32_timeline_probe::@6890427a1f51a3e7e1df]</code>, <code>world_archive_view_probe [world_archive_view_probe::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_area_validation</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_area_validation.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_area_viewers</code> - <code>voodka_area_viewers::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_area_viewers::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>asset_viewer [asset_viewer::@3bf89540d9951d3a2f39]</code>, <code>asset_viewer_selftest [asset_viewer_selftest::@3bf89540d9951d3a2f39]</code>, <code>VIRTUAL [VIRTUAL::@06522778d3acbe1b37c9]</code>, <code>world_archive_view_probe [world_archive_view_probe::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_area_viewers</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_area_viewers.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_data</code> - <code>voodka_data::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_data::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>vodka_pack [vodka_pack::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_data</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_data.rule</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/0757a09749672a50ff0b2cc60ed78355/vodka.dat.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_demo_object_loader</code> - <code>voodka_demo_object_loader::@7f23e6ca181cc91d5724</code>

- **Target ID:** <code>voodka_demo_object_loader::@7f23e6ca181cc91d5724</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_demo_object_loader.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>demo/voodka/content/object_loader.asm</code>
  - <code>demo/voodka/content/object_normals.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/demo/voodka/content</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>voodka_demo_reference</code> - <code>voodka_demo_reference::@06522778d3acbe1b37c9</code>

- **Target ID:** <code>voodka_demo_reference::@06522778d3acbe1b37c9</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_demo_reference.lib</code>
- **Direct target dependencies:** <code>voodka_engine_asset_views [voodka_engine_asset_views::@4088515cb4035b412499]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (41):**
  - <code>platform/log.cpp</code>
  - <code>demo/voodka/compatibility/demo_logging_reference.cpp</code>
  - <code>demo/voodka/compatibility/demo_crash_report_reference.cpp</code>
  - <code>demo/voodka/timeline/timeline.cpp</code>
  - <code>demo/voodka/timeline/timer_reference.cpp</code>
  - <code>demo/voodka/content/archive_reference.cpp</code>
  - <code>demo/voodka/content/vodka_archive_view.cpp</code>
  - <code>demo/voodka/compatibility/demo_input_reference.cpp</code>
  - <code>demo/voodka/compatibility/demo_pause_reference.cpp</code>
  - <code>demo/voodka/compatibility/demo_automation_reference.cpp</code>
  - <code>demo/voodka/timeline/progress.cpp</code>
  - <code>demo/voodka/compatibility/demo_compatibility_reference.cpp</code>
  - <code>platform/bridge.cpp</code>
  - <code>platform/enhanced_renderer.cpp</code>
  - <code>platform/enhanced_generated_mip_builder.cpp</code>
  - <code>platform/enhanced_scene_frame_contract.cpp</code>
  - <code>platform/enhanced_palette_quantizer.cpp</code>
  - <code>platform/enhanced_generated_mip_cache.cpp</code>
  - <code>platform/enhanced_perspective_math.cpp</code>
  - <code>platform/enhanced_contract_validation.cpp</code>
  - <code>platform/enhanced_frame_budget.cpp</code>
  - <code>platform/enhanced_filter_dispatch.cpp</code>
  - <code>platform/enhanced_tile_executor.cpp</code>
  - <code>platform/water_renderer.cpp</code>
  - <code>engine/core/water/water_sampler.cpp</code>
  - <code>engine/core/water/water_shading.cpp</code>
  - <code>engine/core/water/water_reflection.cpp</code>
  - <code>engine/core/water/water_caustics.cpp</code>
  - <code>engine/core/water/water_underwater.cpp</code>
  - <code>demo/voodka/reference/water_scene_profiles.cpp</code>
  - <code>demo/voodka/reference/scene_geometry_policy.cpp</code>
  - <code>platform/aa_post_filter.cpp</code>
  - <code>platform/render_resource_adapter.cpp</code>
  - <code>demo/voodka/reference/scene_pass_plan.cpp</code>
  - <code>demo/voodka/reference/scene_mesh_plan.cpp</code>
  - <code>demo/voodka/reference/projected_scene_profile.cpp</code>
  - <code>demo/voodka/reference/scene_indexed_compatibility_profile.cpp</code>
  - <code>demo/voodka/reference/water_scene_submit.cpp</code>
  - <code>platform/enhanced_renderer_avx2.cpp</code>
  - <code>demo/voodka/reference/d3d11_presenter_coordinator.cpp</code>
  - <code>demo/voodka/reference/audio_native.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/assets</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/math</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ENHANCED_RENDERER_BENCHMARKING=1</code>, <code>VOODKA_REFERENCE_BUILD=1</code>, <code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>voodka_demo_voodka</code> - <code>voodka_demo_voodka::@7f23e6ca181cc91d5724</code>

- **Target ID:** <code>voodka_demo_voodka::@7f23e6ca181cc91d5724</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_demo_voodka.lib</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_embedded_payloads [voodka_embedded_payloads::@6890427a1f51a3e7e1df]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (63):**
  - <code>&lt;build&gt;/generated/embedded_runtime.asm</code>
  - <code>demo/voodka/compatibility/arena_services.asm</code>
  - <code>demo/voodka/compatibility/arena_contract.asm</code>
  - <code>demo/voodka/compatibility/eos_dispatch.asm</code>
  - <code>demo/voodka/compatibility/voodka_legacy_sort_setup_adapter.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_compatibility_state.asm</code>
  - <code>demo/voodka/scenes/shared_vr/engine_math_compat.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_visibility_compat.asm</code>
  - <code>demo/voodka/compatibility/voodka_mesh_normals_adapter.asm</code>
  - <code>demo/voodka/compatibility/voodka_legacy_rotation_adapter.asm</code>
  - <code>demo/voodka/compatibility/voodka_legacy_sort_adapter.asm</code>
  - <code>demo/voodka/application/demo_host_coordinator.asm</code>
  - <code>demo/voodka/compatibility/demo_input_state.asm</code>
  - <code>demo/voodka/application/demo_command_line.asm</code>
  - <code>demo/voodka/compatibility/demo_automation_policy.asm</code>
  - <code>demo/voodka/application/demo_shutdown.asm</code>
  - <code>demo/voodka/diagnostics/demo_log_format.asm</code>
  - <code>demo/voodka/diagnostics/demo_stage_profiler.asm</code>
  - <code>demo/voodka/content/embedded_assets.asm</code>
  - <code>demo/voodka/application/demo_music_path_policy.asm</code>
  - <code>demo/voodka/application/demo_run_modes.asm</code>
  - <code>demo/voodka/application/demo_host_startup.asm</code>
  - <code>demo/voodka/application/demo_scene_orchestrator.asm</code>
  - <code>demo/voodka/scenes/p3/tunnel_table_generator.asm</code>
  - <code>demo/voodka/compatibility/demo_runtime_state.asm</code>
  - <code>demo/voodka/compatibility/voodka_legacy_geometry_state.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_project_vertices.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_object_prepare.asm</code>
  - <code>demo/voodka/scenes/p2/camera_path.asm</code>
  - <code>demo/voodka/scenes/p2/temple_city_world_state.asm</code>
  - <code>demo/voodka/scenes/shared_vr/world_profile.asm</code>
  - <code>demo/voodka/scenes/shared_vr/object_rasterizer.asm</code>
  - <code>demo/voodka/scenes/shared_vr/vr_world_render_loop.asm</code>
  - <code>demo/voodka/scenes/shared_water/water_state.asm</code>
  - <code>demo/voodka/scenes/p1/eye_glass_scene.asm</code>
  - <code>demo/voodka/scenes/p2/temple_city_scene.asm</code>
  - <code>demo/voodka/scenes/p3/tunnel_wiggles_scene.asm</code>
  - <code>demo/voodka/scenes/p4/processor_showcase_scene.asm</code>
  - <code>demo/voodka/scenes/p4/textured_triangle_rasterizer.asm</code>
  - <code>demo/voodka/scenes/p5/torus_village_scene.asm</code>
  - <code>demo/voodka/scenes/p6/bump_mapped_face_scene.asm</code>
  - <code>demo/voodka/scenes/p7/water_ripple_scene.asm</code>
  - <code>demo/voodka/scenes/p7/palette_blend.asm</code>
  - <code>demo/voodka/scenes/p8/red_lamp_scene.asm</code>
  - <code>demo/voodka/timeline/bridge_progress.asm</code>
  - <code>platform/audio_controller.asm</code>
  - <code>platform/audio_lifecycle.asm</code>
  - <code>platform/audio_seek_controller.asm</code>
  - <code>demo/voodka/compatibility/demo_arena_services.asm</code>
  - <code>demo/voodka/compatibility/demo_pause_policy.asm</code>
  - <code>platform/bridge_application.asm</code>
  - <code>demo/voodka/timeline/demo_timing_adapter.asm</code>
  - <code>platform/audio_dispatch.asm</code>
  - <code>demo/voodka/compatibility/demo_logging_win32.asm</code>
  - <code>demo/voodka/compatibility/demo_crash_report.asm</code>
  - <code>demo/voodka/compatibility/demo_window_events.asm</code>
  - <code>demo/voodka/timeline/timeline_trace_win32.asm</code>
  - <code>demo/voodka/compatibility/bridge_services.asm</code>
  - <code>demo/voodka/compatibility/bridge_timing_audio.asm</code>
  - <code>demo/voodka/compatibility/bridge_file_input.asm</code>
  - <code>platform/bridge_shutdown.asm</code>
  - <code>platform/bridge_log.asm</code>
  - <code>platform/win32_d3d_dispatch.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/scenes/p2</code>, <code>&lt;source&gt;/demo/voodka/scenes/p5</code>, <code>&lt;source&gt;/demo/voodka/scenes/p6</code>, <code>&lt;source&gt;/demo/voodka/scenes/p7</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>voodka_demo_vpk1</code> - <code>voodka_demo_vpk1::@1c5cef048d0f28f01b79</code>

- **Target ID:** <code>voodka_demo_vpk1::@1c5cef048d0f28f01b79</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_demo_vpk1.lib</code>
- **Direct target dependencies:** <code>voodka_engine_xz [voodka_engine_xz::@c0833d7f5177165df14d]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>demo/voodka/content/vpk1_decode.c</code>
  - <code>demo/voodka/content/embedded_audio_module.cpp</code>
- **Compile groups:**
  - <code>C</code>: includes [<code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /O2 /Ob2 /DNDEBUG -std:c11</code>, <code>/Oi-</code>, <code>/GS-</code>, <code>/Zl</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17</code>, <code>/Oi-</code>, <code>/GS-</code>, <code>/Zl</code>]

### <code>voodka_embedded_payloads</code> - <code>voodka_embedded_payloads::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_embedded_payloads::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>vodka_pack [vodka_pack::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (4):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_embedded_payloads</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_embedded_payloads.rule</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/56a2606a3581659d5309ac5f3a67be39/voodka_payload.bin.rule</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/0757a09749672a50ff0b2cc60ed78355/vodka.dat.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_engine_asset_views</code> - <code>voodka_engine_asset_views::@4088515cb4035b412499</code>

- **Target ID:** <code>voodka_engine_asset_views::@4088515cb4035b412499</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_asset_views.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>engine/core/assets/v3d_view.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/assets</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>voodka_engine_audio_stream_win32</code> - <code>voodka_engine_audio_stream_win32::@4088515cb4035b412499</code>

- **Target ID:** <code>voodka_engine_audio_stream_win32::@4088515cb4035b412499</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_audio_stream_win32.lib</code>
- **Direct target dependencies:** <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>engine/platform/win32/audio_pcm_stream.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>voodka_engine_core</code> - <code>voodka_engine_core::@4088515cb4035b412499</code>

- **Target ID:** <code>voodka_engine_core::@4088515cb4035b412499</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_core.lib</code>
- **Direct target dependencies:** <code>voodka_sin [voodka_sin::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (21):**
  - <code>engine/core/audio/engine_audio_lower_bound.asm</code>
  - <code>engine/core/audio/module_validate.asm</code>
  - <code>engine/core/audio/audio_runtime_storage.asm</code>
  - <code>engine/core/audio/module_parser.asm</code>
  - <code>engine/core/audio/tracker_sequencer.asm</code>
  - <code>engine/core/audio/tracker_event_decoder.asm</code>
  - <code>engine/core/audio/voice_state.asm</code>
  - <code>engine/core/audio/tracker_effects.asm</code>
  - <code>engine/core/audio/pcm_mixer.asm</code>
  - <code>engine/core/audio/pcm_timeline_ring.asm</code>
  - <code>engine/core/math/fixed_rotation_q15.asm</code>
  - <code>engine/core/math/rotation_q15.asm</code>
  - <code>engine/core/math/camera_matrix_q15.asm</code>
  - <code>engine/core/math/xyz_transform_q15.asm</code>
  - <code>engine/core/math/cpu_dispatch.asm</code>
  - <code>engine/core/math/visibility_q15.asm</code>
  - <code>engine/core/math/stable_depth_sort_q15.asm</code>
  - <code>engine/core/math/stable_radix_sort_u32.asm</code>
  - <code>engine/core/math/sqrt3_u32.asm</code>
  - <code>engine/core/math/vertex_normals_q15.asm</code>
  - <code>&lt;build&gt;/generated/sin_tables.asm</code> (generated)
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/math</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>voodka_engine_d3d11_presenter_win32</code> - <code>voodka_engine_d3d11_presenter_win32::@4088515cb4035b412499</code>

- **Target ID:** <code>voodka_engine_d3d11_presenter_win32::@4088515cb4035b412499</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_d3d11_presenter_win32.lib</code>
- **Direct target dependencies:** <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>engine/platform/win32/engine_d3d11_presenter.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>voodka_engine_diagnostics_win32</code> - <code>voodka_engine_diagnostics_win32::@b453ac6ace2302756c41</code>

- **Target ID:** <code>voodka_engine_diagnostics_win32::@b453ac6ace2302756c41</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_diagnostics_win32.lib</code>
- **Direct target dependencies:** <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>engine/platform/win32/engine_log_sink_win32.asm</code>
  - <code>engine/platform/win32/engine_crash_filter_win32.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/contracts</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>voodka_engine_file_writer_win32</code> - <code>voodka_engine_file_writer_win32::@b453ac6ace2302756c41</code>

- **Target ID:** <code>voodka_engine_file_writer_win32::@b453ac6ace2302756c41</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_file_writer_win32.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>engine/platform/win32/engine_file_writer.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/contracts</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>voodka_engine_input_win32</code> - <code>voodka_engine_input_win32::@b453ac6ace2302756c41</code>

- **Target ID:** <code>voodka_engine_input_win32::@b453ac6ace2302756c41</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_input_win32.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>engine/platform/win32/engine_input_win32.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17</code>, <code>/W4</code>, <code>/GS-</code>, <code>/Zl</code>]

### <code>voodka_engine_memory_win32_exact</code> - <code>voodka_engine_memory_win32_exact::@4088515cb4035b412499</code>

- **Target ID:** <code>voodka_engine_memory_win32_exact::@4088515cb4035b412499</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_memory_win32_exact.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>engine/core/memory/arena_memory_win32.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/memory</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>voodka_engine_memory_win32_reference</code> - <code>voodka_engine_memory_win32_reference::@4088515cb4035b412499</code>

- **Target ID:** <code>voodka_engine_memory_win32_reference::@4088515cb4035b412499</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_memory_win32_reference.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>engine/core/memory/arena_memory_win32_reference.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/memory</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>voodka_engine_platform_settings_win32</code> - <code>voodka_engine_platform_settings_win32::@b453ac6ace2302756c41</code>

- **Target ID:** <code>voodka_engine_platform_settings_win32::@b453ac6ace2302756c41</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_platform_settings_win32.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>engine/platform/win32/engine_platform_settings_win32.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17</code>, <code>/W4</code>, <code>/GS-</code>, <code>/Zl</code>]

### <code>voodka_engine_render</code> - <code>voodka_engine_render::@4088515cb4035b412499</code>

- **Target ID:** <code>voodka_engine_render::@4088515cb4035b412499</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_render.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>engine/core/render/texture_triangle_rasterizer.asm</code>
  - <code>engine/core/render/software_sprite_blit.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>voodka_engine_render_geometry</code> - <code>voodka_engine_render_geometry::@4088515cb4035b412499</code>

- **Target ID:** <code>voodka_engine_render_geometry::@4088515cb4035b412499</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_render_geometry.lib</code>
- **Direct target dependencies:** <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (7):**
  - <code>engine/core/render/geometry_pipeline.cpp</code>
  - <code>engine/core/render/software_sprite_compositor.cpp</code>
  - <code>engine/core/render/software_sprite_mip_cache.cpp</code>
  - <code>engine/core/render/sprite_validation.cpp</code>
  - <code>engine/core/render/sprite_color_q16.cpp</code>
  - <code>engine/core/render/software_sprite_blend_sse2.cpp</code>
  - <code>engine/core/render/software_sprite_blend_avx2.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/core</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/core</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>, <code>/arch:AVX2</code>]

### <code>voodka_engine_win32</code> - <code>voodka_engine_win32::@4088515cb4035b412499</code>

- **Target ID:** <code>voodka_engine_win32::@4088515cb4035b412499</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_win32.lib</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>voodka_shaders [voodka_shaders::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (13):**
  - <code>engine/platform/win32/audio_runtime_state.asm</code>
  - <code>engine/platform/win32/audio_runtime.asm</code>
  - <code>engine/platform/win32/audio_runtime_control.asm</code>
  - <code>engine/platform/win32/audio_runtime_query.asm</code>
  - <code>engine/platform/win32/audio_runtime_seek.asm</code>
  - <code>engine/platform/win32/audio_workers.asm</code>
  - <code>engine/platform/win32/audio_sync.asm</code>
  - <code>engine/platform/win32/audio_seek_transaction.asm</code>
  - <code>engine/platform/win32/audio_producer.asm</code>
  - <code>engine/platform/win32/audio_ring_worker.asm</code>
  - <code>engine/platform/win32/d3d11_asm_present.asm</code>
  - <code>engine/platform/win32/engine_timer_win32.asm</code>
  - <code>engine/platform/win32/window_title.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/math</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>voodka_engine_window_win32</code> - <code>voodka_engine_window_win32::@b453ac6ace2302756c41</code>

- **Target ID:** <code>voodka_engine_window_win32::@b453ac6ace2302756c41</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_window_win32.lib</code>
- **Direct target dependencies:** <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>engine/platform/win32/engine_window_win32.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17</code>, <code>/W4</code>, <code>/GS-</code>, <code>/Zl</code>]

### <code>voodka_engine_xz</code> - <code>voodka_engine_xz::@c0833d7f5177165df14d</code>

- **Target ID:** <code>voodka_engine_xz::@c0833d7f5177165df14d</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_engine_xz.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (5):**
  - <code>engine/core/assets/xz/xz_decode.c</code>
  - <code>engine/core/assets/xz/xz_decoder_runtime.c</code>
  - <code>engine/core/assets/xz/xz_crc32_minimal.c</code>
  - <code>engine/core/assets/xz/xz_dec_lzma2.c</code>
  - <code>engine/core/assets/xz/xz_dec_stream.c</code>
- **Compile groups:**
  - <code>C</code>: includes [<code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [<code>VOODKA_XZ_MINIMAL=1</code>]; options [<code>/DWIN32 /D_WINDOWS /O2 /Ob2 /DNDEBUG -std:c11</code>, <code>/O1</code>, <code>/Oi-</code>, <code>/GS-</code>, <code>/Zl</code>]

### <code>voodka_integration_tests</code> - <code>voodka_integration_tests::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_integration_tests::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_integration_tests</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_integration_tests.rule</code> (generated)
- **Compile groups:**
  - none

### <code>VOODKA_REFERENCE</code> - <code>VOODKA_REFERENCE::@06522778d3acbe1b37c9</code>

- **Target ID:** <code>VOODKA_REFERENCE::@06522778d3acbe1b37c9</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/VOODKA_REFERENCE.exe</code>, <code>bin/Release/VOODKA_REFERENCE.pdb</code>
- **Direct target dependencies:** <code>voodka_data [voodka_data::@6890427a1f51a3e7e1df]</code>, <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_reference [voodka_demo_reference::@06522778d3acbe1b37c9]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_vpk1 [voodka_demo_vpk1::@1c5cef048d0f28f01b79]</code>, <code>voodka_embedded_payloads [voodka_embedded_payloads::@6890427a1f51a3e7e1df]</code>, <code>voodka_engine_asset_views [voodka_engine_asset_views::@4088515cb4035b412499]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_d3d11_presenter_win32 [voodka_engine_d3d11_presenter_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_memory_win32_reference [voodka_engine_memory_win32_reference::@4088515cb4035b412499]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_xz [voodka_engine_xz::@c0833d7f5177165df14d]</code>, <code>voodka_startup_config_win32 [voodka_startup_config_win32::@06522778d3acbe1b37c9]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>platform/app.cpp</code>
  - <code>platform/voodka_app_icon.rc</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ENHANCED_RENDERER_BENCHMARKING=1</code>, <code>VOODKA_REFERENCE_BUILD=1</code>, <code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]
  - <code>RC</code>: includes [<code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ENHANCED_RENDERER_BENCHMARKING=1</code>, <code>VOODKA_REFERENCE_BUILD=1</code>, <code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-DWIN32</code>]

### <code>voodka_shaders</code> - <code>voodka_shaders::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_shaders::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>d3d11_shader_compile [d3d11_shader_compile::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_shaders</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_shaders.rule</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/56a2606a3581659d5309ac5f3a67be39/voodka_present_vs.cso.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_sin</code> - <code>voodka_sin::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_sin::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>sin_tables [sin_tables::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_sin</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_sin.rule</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/56a2606a3581659d5309ac5f3a67be39/sin_tables.asm.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_startup_config_win32</code> - <code>voodka_startup_config_win32::@06522778d3acbe1b37c9</code>

- **Target ID:** <code>voodka_startup_config_win32::@06522778d3acbe1b37c9</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_startup_config_win32.lib</code>
- **Direct target dependencies:** <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>platform/startup_config_win32.cpp</code>
  - <code>platform/startup_settings_win32.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17</code>, <code>/W4</code>, <code>/GS-</code>, <code>/Zl</code>]

### <code>voodka_toolset_world_archive</code> - <code>voodka_toolset_world_archive::@43407a966724017f325b</code>

- **Target ID:** <code>voodka_toolset_world_archive::@43407a966724017f325b</code>
- **Type:** <code>STATIC_LIBRARY</code>
- **Artifacts:** <code>bin/Release/voodka_toolset_world_archive.lib</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/world_archive/world_archive_view.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/world_archive</code>, <code>&lt;source&gt;/engine/core/assets</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>voodka_unit_tests</code> - <code>voodka_unit_tests::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_unit_tests::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_unit_tests</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_unit_tests.rule</code> (generated)
- **Compile groups:**
  - none

### <code>voodka_world</code> - <code>voodka_world::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>voodka_world::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** <code>world_pack [world_pack::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>&lt;build&gt;/CMakeFiles/voodka_world</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/voodka_world.rule</code> (generated)
  - <code>&lt;build&gt;/CMakeFiles/0757a09749672a50ff0b2cc60ed78355/world.rule</code> (generated)
- **Compile groups:**
  - none

### <code>vpk1_decode_probe</code> - <code>vpk1_decode_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>vpk1_decode_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/vpk1_decode_probe.exe</code>, <code>bin/Release/vpk1_decode_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_vpk1 [voodka_demo_vpk1::@1c5cef048d0f28f01b79]</code>, <code>voodka_engine_xz [voodka_engine_xz::@c0833d7f5177165df14d]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/vpk1_decode_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>vr_object_draw_selftest</code> - <code>vr_object_draw_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>vr_object_draw_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/vr_object_draw_selftest.exe</code>, <code>bin/Release/vr_object_draw_selftest.pdb</code>
- **Direct target dependencies:** <code>demo_vr_object_draw_test_support [demo_vr_object_draw_test_support::@6890427a1f51a3e7e1df]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/p2draw_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>vr_object_prepare_selftest</code> - <code>vr_object_prepare_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>vr_object_prepare_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/vr_object_prepare_selftest.exe</code>, <code>bin/Release/vr_object_prepare_selftest.pdb</code>
- **Direct target dependencies:** <code>demo_vr_object_prepare_test_support [demo_vr_object_prepare_test_support::@6890427a1f51a3e7e1df]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/vr_object_prepare_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/scenes/shared_vr</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/math</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>vr_projection_selftest</code> - <code>vr_projection_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>vr_projection_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/vr_projection_selftest.exe</code>, <code>bin/Release/vr_projection_selftest.pdb</code>
- **Direct target dependencies:** <code>demo_vr_projection_test_support [demo_vr_projection_test_support::@6890427a1f51a3e7e1df]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/vr_projection_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>vr_world_loop_selftest</code> - <code>vr_world_loop_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>vr_world_loop_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/vr_world_loop_selftest.exe</code>, <code>bin/Release/vr_world_loop_selftest.pdb</code>
- **Direct target dependencies:** <code>demo_vr_world_loop_test_support [demo_vr_world_loop_test_support::@6890427a1f51a3e7e1df]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/p2loop_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/scenes/shared_vr</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>vrot_selftest</code> - <code>vrot_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>vrot_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/vrot_selftest.exe</code>, <code>bin/Release/vrot_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/vrot_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core/audio</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>vvis_selftest</code> - <code>vvis_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>vvis_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/vvis_selftest.exe</code>, <code>bin/Release/vvis_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/vvis_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/demo/voodka/scenes/shared_vr</code>, <code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_cache_selftest</code> - <code>water_cache_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_cache_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_cache_selftest.exe</code>, <code>bin/Release/water_cache_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_cache_selftest.cpp</code>
  - <code>engine/core/water/water_field.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_caustics_selftest</code> - <code>water_caustics_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_caustics_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_caustics_selftest.exe</code>, <code>bin/Release/water_caustics_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_caustics_selftest.cpp</code>
  - <code>engine/core/water/water_caustics.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_determinism_selftest</code> - <code>water_determinism_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_determinism_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_determinism_selftest.exe</code>, <code>bin/Release/water_determinism_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_determinism_selftest.cpp</code>
  - <code>engine/core/water/water_field.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_edge_policy_selftest</code> - <code>water_edge_policy_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_edge_policy_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_edge_policy_selftest.exe</code>, <code>bin/Release/water_edge_policy_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/water_edge_policy_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_enhanced_bench</code> - <code>water_enhanced_bench::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_enhanced_bench::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_enhanced_bench.exe</code>, <code>bin/Release/water_enhanced_bench.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (5):**
  - <code>tools/validate/water_enhanced_bench.cpp</code>
  - <code>engine/core/water/water_field.cpp</code>
  - <code>engine/core/water/water_gerstner.cpp</code>
  - <code>engine/core/water/water_sampler.cpp</code>
  - <code>engine/core/water/water_spectrum.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_field_selftest</code> - <code>water_field_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_field_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_field_selftest.exe</code>, <code>bin/Release/water_field_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_field_selftest.cpp</code>
  - <code>engine/core/water/water_field.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_gerstner_selftest</code> - <code>water_gerstner_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_gerstner_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_gerstner_selftest.exe</code>, <code>bin/Release/water_gerstner_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_gerstner_selftest.cpp</code>
  - <code>engine/core/water/water_gerstner.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_lod_selftest</code> - <code>water_lod_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_lod_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_lod_selftest.exe</code>, <code>bin/Release/water_lod_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_lod_selftest.cpp</code>
  - <code>engine/core/water/water_lod.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_p5_bounds_selftest</code> - <code>water_p5_bounds_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_p5_bounds_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_p5_bounds_selftest.exe</code>, <code>bin/Release/water_p5_bounds_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/water_p5_bounds_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_p5_mirror_sequence_selftest</code> - <code>water_p5_mirror_sequence_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_p5_mirror_sequence_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_p5_mirror_sequence_selftest.exe</code>, <code>bin/Release/water_p5_mirror_sequence_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/water_p5_mirror_sequence_selftest.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_pass_bench</code> - <code>water_pass_bench::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_pass_bench::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_pass_bench.exe</code>, <code>bin/Release/water_pass_bench.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/water_pass_bench.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_profile_bounds_selftest</code> - <code>water_profile_bounds_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_profile_bounds_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_profile_bounds_selftest.exe</code>, <code>bin/Release/water_profile_bounds_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_profile_bounds_selftest.cpp</code>
  - <code>tools/validate/water_types_abi.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>water_reflection_selftest</code> - <code>water_reflection_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_reflection_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_reflection_selftest.exe</code>, <code>bin/Release/water_reflection_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_reflection_selftest.cpp</code>
  - <code>engine/core/water/water_reflection.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_ripple_oracle_selftest</code> - <code>water_ripple_oracle_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_ripple_oracle_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_ripple_oracle_selftest.exe</code>, <code>bin/Release/water_ripple_oracle_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>tools/validate/water_ripple_oracle_selftest.cpp</code>
  - <code>tools/validate/water_ripple_oracle_probe.asm</code>
  - <code>demo/voodka/reference/water_scene_profiles.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/reference</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/reference</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>water_sampler_selftest</code> - <code>water_sampler_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_sampler_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_sampler_selftest.exe</code>, <code>bin/Release/water_sampler_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_sampler_selftest.cpp</code>
  - <code>engine/core/water/water_sampler.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_scene_profiles_selftest</code> - <code>water_scene_profiles_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_scene_profiles_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_scene_profiles_selftest.exe</code>, <code>bin/Release/water_scene_profiles_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_scene_profiles_selftest.cpp</code>
  - <code>demo/voodka/reference/water_scene_profiles.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/reference</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_shading_selftest</code> - <code>water_shading_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_shading_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_shading_selftest.exe</code>, <code>bin/Release/water_shading_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_shading_selftest.cpp</code>
  - <code>engine/core/water/water_shading.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_simd_selftest</code> - <code>water_simd_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_simd_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_simd_selftest.exe</code>, <code>bin/Release/water_simd_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (4):**
  - <code>tools/validate/water_simd_selftest.cpp</code>
  - <code>engine/core/water/water_simd.cpp</code>
  - <code>engine/core/water/water_simd_sse2.cpp</code>
  - <code>engine/core/water/water_simd_avx2.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_spectrum_selftest</code> - <code>water_spectrum_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_spectrum_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_spectrum_selftest.exe</code>, <code>bin/Release/water_spectrum_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_spectrum_selftest.cpp</code>
  - <code>engine/core/water/water_spectrum.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_surface_command_selftest</code> - <code>water_surface_command_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_surface_command_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_surface_command_selftest.exe</code>, <code>bin/Release/water_surface_command_selftest.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_render_geometry [voodka_engine_render_geometry::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (24):**
  - <code>tools/validate/water_surface_command_selftest.cpp</code>
  - <code>platform/enhanced_renderer.cpp</code>
  - <code>platform/enhanced_generated_mip_builder.cpp</code>
  - <code>platform/enhanced_scene_frame_contract.cpp</code>
  - <code>platform/enhanced_palette_quantizer.cpp</code>
  - <code>platform/enhanced_generated_mip_cache.cpp</code>
  - <code>platform/enhanced_perspective_math.cpp</code>
  - <code>platform/enhanced_contract_validation.cpp</code>
  - <code>platform/enhanced_frame_budget.cpp</code>
  - <code>platform/enhanced_filter_dispatch.cpp</code>
  - <code>platform/enhanced_tile_executor.cpp</code>
  - <code>platform/water_renderer.cpp</code>
  - <code>engine/core/water/water_sampler.cpp</code>
  - <code>engine/core/water/water_shading.cpp</code>
  - <code>engine/core/water/water_reflection.cpp</code>
  - <code>engine/core/water/water_caustics.cpp</code>
  - <code>engine/core/water/water_underwater.cpp</code>
  - <code>demo/voodka/reference/water_scene_profiles.cpp</code>
  - <code>demo/voodka/reference/scene_indexed_compatibility_profile.cpp</code>
  - <code>demo/voodka/reference/scene_geometry_policy.cpp</code>
  - <code>platform/aa_post_filter.cpp</code>
  - <code>demo/voodka/reference/projected_scene_profile.cpp</code>
  - <code>platform/render_resource_adapter.cpp</code>
  - <code>platform/enhanced_renderer_avx2.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ENHANCED_RENDERER_TESTING</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/reference</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/demo/voodka/render</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ENHANCED_RENDERER_TESTING</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/arch:AVX2</code>]

### <code>water_tiers_selftest</code> - <code>water_tiers_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_tiers_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_tiers_selftest.exe</code>, <code>bin/Release/water_tiers_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_tiers_selftest.cpp</code>
  - <code>engine/core/water/water_tiers.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>water_underwater_selftest</code> - <code>water_underwater_selftest::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>water_underwater_selftest::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/water_underwater_selftest.exe</code>, <code>bin/Release/water_underwater_selftest.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/water_underwater_selftest.cpp</code>
  - <code>engine/core/water/water_underwater.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/core/water</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>win32_app_host_probe</code> - <code>win32_app_host_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_app_host_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_app_host_probe.exe</code>, <code>bin/Release/win32_app_host_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/win32_app_host_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>win32_app_modes_probe</code> - <code>win32_app_modes_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_app_modes_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_app_modes_probe.exe</code>, <code>bin/Release/win32_app_modes_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/win32_app_modes_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>win32_app_startup_probe</code> - <code>win32_app_startup_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_app_startup_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_app_startup_probe.exe</code>, <code>bin/Release/win32_app_startup_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/win32_app_startup_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>win32_application_abi_probe</code> - <code>win32_application_abi_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_application_abi_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_application_abi_probe.exe</code>, <code>bin/Release/win32_application_abi_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/win32_application_abi_probe.cpp</code>
  - <code>platform/bridge_application.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;build&gt;/generated</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;build&gt;/generated</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>win32_arena_prefix_probe</code> - <code>win32_arena_prefix_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_arena_prefix_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_arena_prefix_probe.exe</code>, <code>bin/Release/win32_arena_prefix_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_data [voodka_data::@6890427a1f51a3e7e1df]</code>, <code>voodka_engine_asset_views [voodka_engine_asset_views::@4088515cb4035b412499]</code>, <code>voodka_engine_memory_win32_reference [voodka_engine_memory_win32_reference::@4088515cb4035b412499]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>tools/validate/arena_prefix_probe.cpp</code>
  - <code>demo/voodka/content/archive_reference.cpp</code>
  - <code>demo/voodka/content/vodka_archive_view.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/core/assets</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>win32_arena_probe</code> - <code>win32_arena_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_arena_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_arena_probe.exe</code>, <code>bin/Release/win32_arena_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_vpk1 [voodka_demo_vpk1::@1c5cef048d0f28f01b79]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_memory_win32_exact [voodka_engine_memory_win32_exact::@4088515cb4035b412499]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_xz [voodka_engine_xz::@c0833d7f5177165df14d]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/win32_arena_probe.cpp</code>
  - <code>demo/voodka/compatibility/demo_arena_services.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ASSEMBLY_PLATFORM=1</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/engine/core/assets/xz</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ASSEMBLY_PLATFORM=1</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>win32_crash_probe</code> - <code>win32_crash_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_crash_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_crash_probe.exe</code>, <code>bin/Release/win32_crash_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/win32_crash_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>win32_d3d_dispatch_probe</code> - <code>win32_d3d_dispatch_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_d3d_dispatch_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_d3d_dispatch_probe.exe</code>, <code>bin/Release/win32_d3d_dispatch_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (4):**
  - <code>tools/validate/win32_d3d_dispatch_probe.cpp</code>
  - <code>platform/win32_d3d_dispatch.asm</code>
  - <code>demo/voodka/diagnostics/demo_stage_profiler.asm</code>
  - <code>demo/voodka/diagnostics/demo_log_format.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>win32_input_abi_probe</code> - <code>win32_input_abi_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_input_abi_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_input_abi_probe.exe</code>, <code>bin/Release/win32_input_abi_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/win32_input_abi_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>win32_log_api_probe</code> - <code>win32_log_api_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_log_api_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_log_api_probe.exe</code>, <code>bin/Release/win32_log_api_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/win32_log_api_probe.cpp</code>
  - <code>platform/log.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ASSEMBLY_PLATFORM=1</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>win32_log_format_probe</code> - <code>win32_log_format_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_log_format_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_log_format_probe.exe</code>, <code>bin/Release/win32_log_format_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/win32_log_format_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>win32_log_probe</code> - <code>win32_log_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_log_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_log_probe.exe</code>, <code>bin/Release/win32_log_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/win32_log_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>win32_music_path_probe</code> - <code>win32_music_path_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_music_path_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_music_path_probe.exe</code>, <code>bin/Release/win32_music_path_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/win32_music_path_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>, <code>&lt;source&gt;/engine/platform/win32</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_REPO_ROOT="D:/Project/voodka2"</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>win32_pause_abi_probe</code> - <code>win32_pause_abi_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_pause_abi_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_pause_abi_probe.exe</code>, <code>bin/Release/win32_pause_abi_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/win32_pause_abi_probe.cpp</code>
  - <code>demo/voodka/compatibility/demo_pause_policy.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>win32_platform_abi_probe</code> - <code>win32_platform_abi_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_platform_abi_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_platform_abi_probe.exe</code>, <code>bin/Release/win32_platform_abi_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (3):**
  - <code>tools/validate/win32_platform_abi_probe.cpp</code>
  - <code>demo/voodka/compatibility/demo_logging_win32.asm</code>
  - <code>demo/voodka/timeline/timeline_trace_win32.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>]; definitions [<code>NOMINMAX</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>win32_progress_abi_probe</code> - <code>win32_progress_abi_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_progress_abi_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_progress_abi_probe.exe</code>, <code>bin/Release/win32_progress_abi_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (5):**
  - <code>tools/validate/win32_progress_abi_probe.cpp</code>
  - <code>demo/voodka/timeline/progress.cpp</code>
  - <code>demo/voodka/timeline/bridge_progress.asm</code>
  - <code>engine/platform/win32/window_title.asm</code>
  - <code>demo/voodka/diagnostics/demo_log_format.asm</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_REFERENCE_BUILD=1</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/contracts</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_REFERENCE_BUILD=1</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>win32_runtime_probe</code> - <code>win32_runtime_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_runtime_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_runtime_probe.exe</code>, <code>bin/Release/win32_runtime_probe.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/fixtures/win32_runtime_probe.asm</code>
- **Compile groups:**
  - <code>ASM_NASM</code>: includes [<code>&lt;source&gt;/engine/contracts</code>]; definitions [none]; options [<code>-ID:/Project/voodka2/port/engine/contracts/</code>]

### <code>win32_timeline_probe</code> - <code>win32_timeline_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>win32_timeline_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/win32_timeline_probe.exe</code>, <code>bin/Release/win32_timeline_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_demo_object_loader [voodka_demo_object_loader::@7f23e6ca181cc91d5724]</code>, <code>voodka_demo_voodka [voodka_demo_voodka::@7f23e6ca181cc91d5724]</code>, <code>voodka_engine_core [voodka_engine_core::@4088515cb4035b412499]</code>, <code>voodka_engine_diagnostics_win32 [voodka_engine_diagnostics_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_file_writer_win32 [voodka_engine_file_writer_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_input_win32 [voodka_engine_input_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_platform_settings_win32 [voodka_engine_platform_settings_win32::@b453ac6ace2302756c41]</code>, <code>voodka_engine_render [voodka_engine_render::@4088515cb4035b412499]</code>, <code>voodka_engine_win32 [voodka_engine_win32::@4088515cb4035b412499]</code>, <code>voodka_engine_window_win32 [voodka_engine_window_win32::@b453ac6ace2302756c41]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (2):**
  - <code>tools/validate/win32_timeline_probe.cpp</code>
  - <code>demo/voodka/timeline/timeline.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/platform</code>, <code>&lt;source&gt;/engine/platform/win32</code>, <code>&lt;source&gt;/demo/voodka/timeline</code>, <code>&lt;build&gt;/generated</code>, <code>&lt;source&gt;/engine/core/memory</code>, <code>&lt;source&gt;/demo/voodka/application</code>, <code>&lt;source&gt;/demo/voodka/compatibility</code>, <code>&lt;source&gt;/demo/voodka/content</code>, <code>&lt;source&gt;/demo/voodka/diagnostics</code>, <code>&lt;source&gt;/demo/voodka/scenes/p3</code>, <code>&lt;source&gt;/demo/voodka/scenes/p1</code>, <code>&lt;source&gt;/demo/voodka/scenes/p4</code>, <code>&lt;source&gt;/demo/voodka/scenes/p8</code>, <code>&lt;source&gt;/demo/voodka/content/palettes</code>, <code>&lt;source&gt;/engine/core</code>, <code>&lt;source&gt;/engine/core/math</code>, <code>&lt;source&gt;/engine/core/water</code>, <code>&lt;source&gt;/engine/core/audio</code>, <code>&lt;source&gt;/engine/core/render</code>]; definitions [<code>NOMINMAX</code>, <code>VOODKA_ASSEMBLY_PLATFORM=1</code>, <code>WIN32_LEAN_AND_MEAN</code>]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>world_archive_view_probe</code> - <code>world_archive_view_probe::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>world_archive_view_probe::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/world_archive_view_probe.exe</code>, <code>bin/Release/world_archive_view_probe.pdb</code>
- **Direct target dependencies:** <code>voodka_toolset_world_archive [voodka_toolset_world_archive::@43407a966724017f325b]</code>, <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/validate/world_archive_view_probe.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [<code>&lt;source&gt;/tools/world_archive</code>, <code>&lt;source&gt;/engine/core/assets</code>]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>]

### <code>world_pack</code> - <code>world_pack::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>world_pack::@6890427a1f51a3e7e1df</code>
- **Type:** <code>EXECUTABLE</code>
- **Artifacts:** <code>bin/Release/world_pack.exe</code>, <code>bin/Release/world_pack.pdb</code>
- **Direct target dependencies:** <code>ZERO_CHECK [ZERO_CHECK::@6890427a1f51a3e7e1df]</code>
- **Sources (1):**
  - <code>tools/world_pack/world_pack.cpp</code>
- **Compile groups:**
  - <code>CXX</code>: includes [none]; definitions [none]; options [<code>/DWIN32 /D_WINDOWS /EHsc /O2 /Ob2 /DNDEBUG -std:c++17 -MD</code>, <code>/W4</code>]

### <code>ZERO_CHECK</code> - <code>ZERO_CHECK::@6890427a1f51a3e7e1df</code>

- **Target ID:** <code>ZERO_CHECK::@6890427a1f51a3e7e1df</code>
- **Type:** <code>UTILITY</code>
- **Artifacts:** none
- **Direct target dependencies:** none
- **Sources (1):**
  - <code>&lt;build&gt;/CMakeFiles/43a60c57188550d6e894e96d28377fc0/generate.stamp.rule</code> (generated)
- **Compile groups:**
  - none

## Source-defined generated artifact pipeline

These outputs and producer/consumer edges were checked in the project's CMake files.
Paths reflect the configured source/build roots above.

- **voodka_data / vodka_pack:** canonical VODKA.TXT and all 76 listed DANE files produce `<build>/data/vodka.dat`, isolated to the CMake binary tree. The manifest is a configure dependency and every listed asset is a file dependency. Product/reference/viewer closures request this generator explicitly; it is not an unconditional ALL dependency. See port/CMakeLists.txt and port/tools/vodka_pack/vodka_pack.cpp.
- **voodka_embedded_payloads / compress_assets.py:** vodka.dat and music/amnezja2.mod produce generated/voodka_payload.bin and generated/voodka_payload_sizes.inc in the CMake binary tree; embedded_runtime.asm is configured from demo/voodka/content/embedded_runtime.asm.in.
- **voodka_shaders / d3d11_shader_compile:** the shader compiler source emits generated/voodka_present_vs.cso and generated/voodka_present_ps.cso; d3d11_shader_paths.inc is configured from its template and consumed by assembly.
- **voodka_world / world_pack:** WORLD.TXT and both listed V3D inputs are configure/file dependencies for `<build>/data/world`; VIRTUAL and the asset viewer stage it next to their executables.
- **voodka_sin / sin_tables:** generates `<build>/generated/sin_tables.asm`; the Toolset-only `tools/validate/fixtures/sin_tables_baseline.asm` is checked by `toolset.sin_tables_baseline` and is not a runtime input.
- **extract_v3d_assets / extract_v3d:** vodka.dat is extracted into the asset-viewer binary directory and a .stamp gates the viewer and parser selftest.
- **Runtime binaries:** runtime, library, and archive outputs are rooted at the CMake binary tree's `bin/<CONFIG>` directory. The explicit config path also keeps independent binary trees separate.

**Incremental dependency contract:** changing a manifest reconfigures CMake; changing a listed DANE or V3D file rebuilds only its owning archive. Unlisted files do not trigger these packers. The configure step validates each manifest count and every resolved input path.

## Registered CTest tests

Commands and properties are taken from CTest's show-only JSON output; no test is run by this exporter.

### <code>abi.asm_symbols</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/check_asm_abi.py</code>, <code>--root</code>, <code>&lt;source&gt;/..</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>abi.demo_compatibility_providers</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/check_demo_compatibility_providers.py</code>, <code>--dumpbin</code>, <code>C:/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/MSVC/14.52.37025/bin/Hostx64/x64/dumpbin.exe</code>, <code>--exact-objects</code>, <code>&lt;build&gt;/demo/voodka_demo_voodka.dir/Release</code>, <code>--reference-objects</code>, <code>&lt;build&gt;/platform/voodka_demo_reference.dir/Release</code>, <code>--reference-entry-objects</code>, <code>&lt;build&gt;/platform/VOODKA_REFERENCE.dir/Release</code>, <code>--engine-objects</code>, <code>&lt;build&gt;/engine/voodka_engine_core.dir/Release</code>, <code>--engine-objects</code>, <code>&lt;build&gt;/engine/voodka_engine_render.dir/Release</code>, <code>--engine-objects</code>, <code>&lt;build&gt;/engine/voodka_engine_render_geometry.dir/Release</code>, <code>--engine-objects</code>, <code>&lt;build&gt;/engine/voodka_engine_win32.dir/Release</code>, <code>--engine-objects</code>, <code>&lt;build&gt;/engine/platform/win32/voodka_engine_window_win32.dir/Release</code>, <code>--engine-objects</code>, <code>&lt;build&gt;/engine/platform/win32/voodka_engine_input_win32.dir/Release</code>, <code>--engine-objects</code>, <code>&lt;build&gt;/engine/platform/win32/voodka_engine_file_writer_win32.dir/Release</code>, <code>--engine-objects</code>, <code>&lt;build&gt;/engine/platform/win32/voodka_engine_diagnostics_win32.dir/Release</code>, <code>--engine-objects</code>, <code>&lt;build&gt;/engine/platform/win32/voodka_engine_platform_settings_win32.dir/Release</code>, <code>--engine-objects</code>, <code>&lt;build&gt;/engine/voodka_engine_memory_win32_exact.dir/Release</code>, <code>--engine-objects</code>, <code>&lt;build&gt;/engine/voodka_engine_memory_win32_reference.dir/Release</code>, <code>--exact-map</code>, <code>&lt;build&gt;/VOODKA-Release.map</code>, <code>--reference-map</code>, <code>&lt;build&gt;/VOODKA_REFERENCE-Release.map</code>, <code>--virtual-map</code>, <code>&lt;build&gt;/VIRTUAL-Release.map</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>abi.demo_reference_isolation</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/check_demo_reference_isolation.py</code>, <code>--dumpbin</code>, <code>C:/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/MSVC/14.52.37025/bin/Hostx64/x64/dumpbin.exe</code>, <code>--engine-pcm-stream-archive</code>, <code>&lt;build&gt;/bin/Release/voodka_engine_audio_stream_win32.lib</code>, <code>--engine-d3d11-presenter-archive</code>, <code>&lt;build&gt;/bin/Release/voodka_engine_d3d11_presenter_win32.lib</code>, <code>--exact-map</code>, <code>&lt;build&gt;/VOODKA-Release.map</code>, <code>--reference-map</code>, <code>&lt;build&gt;/VOODKA_REFERENCE-Release.map</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>abi.engine_audio_runtime</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_audio_runtime_abi_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>abi.engine_audio_worker_boundary</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/check_engine_audio_worker_boundary.py</code>, <code>--dumpbin</code>, <code>C:/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/MSVC/14.52.37025/bin/Hostx64/x64/dumpbin.exe</code>, <code>--engine-archive</code>, <code>&lt;build&gt;/bin/Release/voodka_engine_win32.lib</code>, <code>--engine-core-archive</code>, <code>&lt;build&gt;/bin/Release/voodka_engine_core.lib</code>, <code>--exact-map</code>, <code>&lt;build&gt;/VOODKA-Release.map</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>20.0</code>

### <code>abi.engine_fixed_rotation</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_fixed_rotation_abi_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>abi.engine_memory_selection</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/check_engine_memory_selection.py</code>, <code>--exact-map</code>, <code>&lt;build&gt;/VOODKA-Release.map</code>, <code>--reference-map</code>, <code>&lt;build&gt;/VOODKA_REFERENCE-Release.map</code>, <code>--virtual-map</code>, <code>&lt;build&gt;/VIRTUAL-Release.map</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>abi.engine_radix_sort</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_radix_sort_abi_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>abi.engine_vertex_normals</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_vertex_normals_abi_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>abi.header_c</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/shared_abi_header_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>abi.shared_layout</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/shared_abi_layout_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>audio.assembly_audio_fail_device</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA.exe</code>, <code>--scene</code>, <code>oko-szklo</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>audio.assembly_demo_close</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>requires-wasapi</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA.exe</code>, <code>--scene</code>, <code>oko-szklo</code>, <code>--auto-close-ms</code>, <code>2000</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>audio.assembly_demo_oko_szklo</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>requires-wasapi</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA.exe</code>, <code>--scene</code>, <code>oko-szklo</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>90.0</code>

### <code>audio.assembly_demo_pause</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>requires-wasapi</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA.exe</code>, <code>--scene</code>, <code>oko-szklo</code>, <code>--auto-pause-ms</code>, <code>1000</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>90.0</code>

### <code>audio.controller</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_controller_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>audio.dispatch</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_dispatch_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>audio.engine_runtime</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_audio_runtime_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>audio.golden_manifest</code>
- **Labels:** <code>area-validation</code>, <code>audio</code>, <code>unit</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/verify_audio_golden.py</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.lifecycle</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_lifecycle_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>audio.live_ring</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_live_ring_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.live_tracker</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_live_tracker_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.live_wasapi_control</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-wasapi</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_live_wasapi_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>, <code>--control</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.live_wasapi_longrun</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-wasapi</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_live_wasapi_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>, <code>--longrun</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.live_wasapi_probe</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-wasapi</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_live_wasapi_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.live_wasapi_seek</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-wasapi</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_live_wasapi_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>, <code>--seek</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.live_wasapi_stress</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-wasapi</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_live_wasapi_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>, <code>--stress</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.lookup</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_lookup_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>audio.mod_stream</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_mod_stream_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.native_conformance</code>
- **Labels:** <code>area-validation</code>, <code>audio</code>, <code>integration</code>, <code>robustness</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_native_conformance_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>audio.native_golden</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>palette-timing-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_native_golden_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>, <code>&lt;source&gt;/tools/validate/golden/audio_native_golden.txt</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.pcm_thread_probe</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-wasapi</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_pcm_thread_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.reference_demo_close</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>requires-wasapi</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--scene</code>, <code>oko-szklo</code>, <code>--auto-close-ms</code>, <code>2000</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>audio.reference_native_headless_selfcheck</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--audiocheck</code>, <code>3</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>audio.reference_native_selfcheck</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>requires-wasapi</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--audiocheck</code>, <code>3</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>audio.seek</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_seek_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>audio.seek_controller</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_seek_controller_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>audio.sync</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_sync_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>audio.thread_asm_probe</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-wasapi</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_thread_asm_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.wasapi_asm_probe</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-wasapi</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_wasapi_asm_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>audio.workers</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/audio_workers_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>bridge.file</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/bridge_file_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>bridge.input</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/bridge_input_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>bridge.log</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/bridge_log_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>bridge.reference_services</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/bridge_reference_services_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>bridge.services</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/bridge_services_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>bridge.shutdown</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/bridge_shutdown_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>bridge.timing_audio</code>
- **Labels:** <code>area-validation</code>, <code>palette-timing-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/bridge_timing_audio_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>build.addr32</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/audit_addr32.py</code>, <code>&lt;build&gt;/demo/voodka_demo_voodka.dir/Release</code>, <code>&lt;build&gt;/engine/voodka_engine_core.dir/Release</code>, <code>&lt;build&gt;/engine/voodka_engine_render.dir/Release</code>, <code>&lt;build&gt;/engine/voodka_engine_render_geometry.dir/Release</code>, <code>&lt;build&gt;/engine/voodka_engine_win32.dir/Release</code>, <code>&lt;build&gt;/engine/platform/win32/voodka_engine_file_writer_win32.dir/Release</code>, <code>&lt;build&gt;/engine/platform/win32/voodka_engine_diagnostics_win32.dir/Release</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>cammat.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/cammat_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>cpu_renderer.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>indexed-frame-equality</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/cpu_renderer_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **SKIP_RETURN_CODE:** <code>77</code>

### <code>cpu_renderer.performance</code>
- **Labels:** <code>area-validation</code>, <code>performance</code>
- **Command:** <code>&lt;build&gt;/bin/Release/cpu_renderer_bench.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>600.0</code>
- **SKIP_RETURN_CODE:** <code>77</code>

### <code>d3d11.asm_present_probe</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/d3d11_asm_present_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>d3d11.asm_probe</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/d3d11_asm_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>demo.crash_report_reference</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/demo_reference_crash_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>demo.memory_contract</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/demo_memory_contract_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>demo.pause_reference</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/demo_pause_reference_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>demo.timer_reference</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/demo_timer_reference_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>demo.vpk1_decode</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/vpk1_decode_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>embedded.payload</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/embedded_payload_check.exe</code>, <code>&lt;build&gt;/bin/Release/VOODKA.exe</code>, <code>&lt;build&gt;/data/vodka.dat</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>, <code>&lt;build&gt;/generated/voodka_payload.bin</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>engine.asset_views</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_asset_views_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>engine.audio_module_contract</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_audio_module_contract_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>engine.audio_pcm_stream_contract</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_audio_pcm_stream_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>engine.audio_pcm_stream_live</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-wasapi</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_audio_pcm_stream_probe.exe</code>, <code>--live</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>20.0</code>

### <code>engine.audio_storage</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_audio_storage_probe.exe</code>, <code>D:/Project/voodka2/music/amnezja2.mod</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>engine.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>engine.d3d11_presenter_abi</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_d3d11_presenter_abi_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>engine.d3d11_presenter_live</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_d3d11_presenter_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>120.0</code>

### <code>engine.fixed_rotation_crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_fixed_rotation_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>engine.memory_exact</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_memory_exact_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>engine.memory_reference</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_memory_reference_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>engine.platform_settings</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_platform_settings_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>engine.radix_sort_crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_radix_sort_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>engine.vertex_normals_crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_vertex_normals_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>engine.win32_crash_lock</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_diagnostics_reentrancy_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>engine.win32_file_writer</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_file_writer_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>engine.win32_input</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_input_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>engine.win32_timer</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_timer_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>engine.win32_window</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_window_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>15.0</code>

### <code>engine.xz_decode</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/engine_xz_decode_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>enhanced_renderer.geometry_quality</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/aa_geometry_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>enhanced_renderer.parallel</code>
- **Labels:** <code>area-validation</code>, <code>indexed-frame-equality</code>, <code>integration</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/enhanced_renderer_selftest.exe</code>, <code>--parallel</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>enhanced_renderer.performance</code>
- **Labels:** <code>area-validation</code>, <code>performance</code>
- **Command:** <code>&lt;build&gt;/bin/Release/enhanced_renderer_bench.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>900.0</code>

### <code>enhanced_renderer.post_filter</code>
- **Labels:** <code>area-validation</code>, <code>enhanced-visual-quality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/aa_post_filter_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>enhanced_renderer.unit</code>
- **Labels:** <code>area-validation</code>, <code>enhanced-visual-quality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/enhanced_renderer_selftest.exe</code>, <code>--serial</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>geometry.perspective_candidates</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/geometry_perspective_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>geometry.simd_candidates</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/geometry_simd_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>jjdj.repro</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>palette-timing-equality</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/pal_jjdj_check.py</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>loader.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/loader_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>mrotate.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/mrotate_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>normals.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/normals_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>pal.integrity</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>palette-timing-equality</code>
- **Command:** <code>&lt;build&gt;/bin/Release/pal_integrity.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>pal.repro</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>palette-timing-equality</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/pal_repro_check.py</code>, <code>&lt;build&gt;/tests/pal_extract</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **SKIP_RETURN_CODE:** <code>77</code>

### <code>palette.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>palette-timing-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/palette_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>persp.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/vr_projection_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>presentation.layout</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/presentation_layout_test.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>processorek_nevosolek.math</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/processorek_nevosolek_math_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>processorek_nevosolek.raster</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/processorek_nevosolek_raster_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>render.assembly_p2_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA.exe</code>, <code>--part</code>, <code>2</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.assembly_p4_fullframe</code>
- **Labels:** <code>area-validation</code>, <code>indexed-frame-equality</code>, <code>integration</code>, <code>palette-timing-equality</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/p4_production_frame_parity.py</code>, <code>&lt;build&gt;/bin/Release/VOODKA.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>90.0</code>

### <code>render.assembly_p4_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>requires-wasapi</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA.exe</code>, <code>--part</code>, <code>4</code>, <code>--auto-close-ms</code>, <code>3000</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.assembly_p5_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA.exe</code>, <code>--part</code>, <code>5</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.enhanced_fxaa_post_filter</code>
- **Labels:** <code>area-validation</code>, <code>enhanced-visual-quality</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--part</code>, <code>1</code>, <code>--renderer=enhanced</code>, <code>--aa=coverage4</code>, <code>--enhanced-scale=1</code>, <code>--post-aa=fxaa</code>, <code>--enhanced-output=rgba</code>, <code>--auto-close-ms=2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.enhanced_p1_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--part</code>, <code>1</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.enhanced_p2_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>requires-wasapi</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--part</code>, <code>2</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.enhanced_p3_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--part</code>, <code>3</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.enhanced_p4_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--part</code>, <code>4</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.enhanced_p5_exit</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-desktop</code>, <code>requires-wasapi</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--part</code>, <code>5</code>, <code>--auto-close-ms</code>, <code>80000</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>100.0</code>

### <code>render.enhanced_p5_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>requires-wasapi</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--part</code>, <code>5</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.enhanced_p6_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--part</code>, <code>6</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.enhanced_p7_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--part</code>, <code>7</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.enhanced_p8_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--part</code>, <code>8</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.exact_opt_out</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--renderer=exact</code>, <code>--part</code>, <code>1</code>, <code>--auto-close-ms</code>, <code>1500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.reference_assembly_p1_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--asm-present</code>, <code>--part</code>, <code>1</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.reference_assembly_p2_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--asm-present</code>, <code>--part</code>, <code>2</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.reference_assembly_p3_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--asm-present</code>, <code>--part</code>, <code>3</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.reference_assembly_p4_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--asm-present</code>, <code>--part</code>, <code>4</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.reference_assembly_p5_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--asm-present</code>, <code>--part</code>, <code>5</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.reference_assembly_p6_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--asm-present</code>, <code>--part</code>, <code>6</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.reference_assembly_p7_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--asm-present</code>, <code>--part</code>, <code>7</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>render.reference_assembly_p8_scene</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA_REFERENCE.exe</code>, <code>--asm-present</code>, <code>--part</code>, <code>8</code>, <code>--auto-close-ms</code>, <code>2500</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>renderer.scanline_setup</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/renderer_scanline_setup_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>renderer.texture_triangle.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/texture_triangle_rasterizer_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>renderer.water_ripple_step</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/renderer_water_ripple_step_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>renderer_contract.compatibility_profile</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/renderer_indexed_compatibility_profile_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>renderer_contract.layout</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/renderer_contract_layout_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>renderer_contract.mesh_plan</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/renderer_scene_mesh_plan_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>renderer_contract.pass_plan</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/renderer_scene_pass_plan_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>renderer_contract_baseline.integrity</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/renderer_contract_baseline.py</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>software_sprite_compositor.unit</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/software_sprite_compositor_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>swiatynia_city.path.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>math-kernel-equality</code>
- **Command:** <code>&lt;build&gt;/bin/Release/swiatynia_city_path_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>swiatynia_city.world.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>math-kernel-equality</code>
- **Command:** <code>&lt;build&gt;/bin/Release/swiatynia_city_world_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>tablica3.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/tablica3_crosscheck.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>timer.asm_probe</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>palette-timing-equality</code>
- **Command:** <code>&lt;build&gt;/bin/Release/demo_timing_adapter_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>toolset.sin_tables_baseline</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe</code>, <code>-E</code>, <code>compare_files</code>, <code>&lt;build&gt;/generated/sin_tables.asm</code>, <code>&lt;source&gt;/tools/validate/fixtures/sin_tables_baseline.asm</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>toolset.world_archive</code>
- **Labels:** <code>area-validation</code>, <code>area-viewers</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/world_archive_view_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>toonel.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/toonel_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>v2d.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/v2d_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>v3d.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/v3d_crosscheck.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>v3d.viewer_parse</code>
- **Labels:** <code>area-viewers</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/asset_viewer_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/tools/asset_viewer</code>

### <code>virtual.load</code>
- **Labels:** <code>area-viewers</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VIRTUAL.exe</code>, <code>--check</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/platform</code>

### <code>virtual.world_golden</code>
- **Labels:** <code>area-viewers</code>, <code>integration</code>
- **Command:** <code>C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe</code>, <code>-E</code>, <code>compare_files</code>, <code>&lt;build&gt;/data/world</code>, <code>&lt;source&gt;/../reference/source/demoscene-absence-voodka-master/VIRTUAL/OBJECTS/WORLD</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>vodka.archive_view</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/vodka_archive_view_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>vodka.asset_ids</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe</code>, <code>-DVOODKA_ASSET_MANIFEST=D:/Project/voodka2/port/../demoscene-absence-voodka-master/CODE/LINKER/VODKA.TXT</code>, <code>-DVOODKA_ASSET_ROOT=D:/Project/voodka2/port/../demoscene-absence-voodka-master/CODE/LINKER/DANE</code>, <code>-DVOODKA_ASSET_IDS_SCRIPT=D:/Project/voodka2/port/tools/vodka_pack/vodka_asset_ids.cmake</code>, <code>-DVOODKA_PORT_ROOT=D:/Project/voodka2/port</code>, <code>-DVOODKA_ASSET_IDS_TEST_DIR=D:/Project/voodka2/port/build/Release/tests/vodka_asset_ids</code>, <code>-P</code>, <code>&lt;source&gt;/tools/validate/vodka_asset_ids_selftest.cmake</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>vodka.golden_hash</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/golden_hash_test.exe</code>, <code>&lt;build&gt;/data/vodka.dat</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>vprep.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/vr_object_prepare_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>vr_object_draw.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/vr_object_draw_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>vr_world_loop.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/vr_world_loop_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>vr_world_loop.performance</code>
- **Labels:** <code>area-validation</code>, <code>performance</code>
- **Command:** <code>&lt;build&gt;/bin/Release/vr_world_loop_selftest.exe</code>, <code>--benchmark</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>600.0</code>

### <code>vrot.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/vrot_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>vvis.crosscheck</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/vvis_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>

### <code>water.cache</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_cache_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>water.caustics</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_caustics_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.determinism</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_determinism_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.edge_policy</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_edge_policy_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.enhanced.performance</code>
- **Labels:** <code>area-validation</code>, <code>performance</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_enhanced_bench.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>600.0</code>

### <code>water.enhanced_captures</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_surface_command_selftest.exe</code>, <code>--captures</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>water.exact_fallback</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_surface_command_selftest.exe</code>, <code>--fault</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>water.field_step</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_field_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>water.frame_parity</code>
- **Labels:** <code>area-validation</code>, <code>indexed-frame-equality</code>, <code>palette-timing-equality</code>, <code>unit</code>
- **Command:** <code>C:/Users/Adrian/AppData/Local/Programs/Python/Python310/python.exe</code>, <code>&lt;source&gt;/tools/validate/water_frame_parity.py</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>water.gerstner</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_gerstner_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>water.lod</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_lod_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.p5_bounds</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_p5_bounds_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.p5_mirror_sequence</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_p5_mirror_sequence_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.performance</code>
- **Labels:** <code>area-validation</code>, <code>performance</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_pass_bench.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>600.0</code>

### <code>water.presentation_route</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_surface_command_selftest.exe</code>, <code>--routing</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>water.profile_bounds</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_profile_bounds_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.reflection</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_reflection_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.ripple_oracle</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_ripple_oracle_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.sampler</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_sampler_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.scene_profiles</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_scene_profiles_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.shading</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_shading_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.simd</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_simd_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.spectrum</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_spectrum_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>water.surface_command</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_surface_command_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>water.tiers</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_tiers_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>water.underwater</code>
- **Labels:** <code>area-validation</code>, <code>math-kernel-equality</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/water_underwater_selftest.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.app_host</code>
- **Labels:** <code>area-validation</code>, <code>runtime-stability</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_app_host_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.app_modes</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_app_modes_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.app_startup</code>
- **Labels:** <code>area-validation</code>, <code>runtime-stability</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_app_startup_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.application_abi</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_application_abi_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.arena_prefix</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_arena_prefix_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.arena_service</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_arena_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.crash_report</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_crash_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.d3d_dispatch</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_d3d_dispatch_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.input_abi</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_input_abi_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.log_api</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_log_api_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.log_format</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_log_format_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.log_sink</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_log_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.music_path</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_music_path_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.pause_abi</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_pause_abi_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.platform_abi</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_platform_abi_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.production_entry</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-d3d11</code>, <code>requires-desktop</code>, <code>requires-wasapi</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/VOODKA.exe</code>, <code>--scene</code>, <code>oko-szklo</code>, <code>--auto-close-ms</code>, <code>2000</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>win32.progress_abi</code>
- **Labels:** <code>area-validation</code>, <code>unit</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_progress_abi_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.runtime_probe</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_runtime_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>

### <code>win32.startup_dialog</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>, <code>requires-desktop</code>, <code>runtime-stability</code>
- **Command:** <code>&lt;build&gt;/bin/Release/startup_config_dialog_probe.exe</code>, <code>--configure</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>30.0</code>

### <code>win32.timeline_sink</code>
- **Labels:** <code>area-validation</code>, <code>integration</code>
- **Command:** <code>&lt;build&gt;/bin/Release/win32_timeline_probe.exe</code>
- **WORKING_DIRECTORY:** <code>&lt;build&gt;/.</code>
- **TIMEOUT:** <code>10.0</code>
