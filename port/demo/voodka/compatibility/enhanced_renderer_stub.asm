; Production/test stub for the optional C++ enhanced renderer.
; VOODKA's shipped target remains exact and assembly-only. The C++ reference
; target supplies the real symbols from platform/enhanced_renderer.cpp.

BITS 64
DEFAULT REL

%define SPRITE_STATUS_DRAWN 1

extern voodka_indexed_sprite_blit_v1

section .data
global vk_enhanced_profile_enabled
vk_enhanced_profile_enabled: dd 0

section .text

; The exact product keeps the indexed byte/palette contract. Share only the
; bounded kernel implementation with the reference renderer.
global vk_submit_legacy_indexed_sprite_v1
vk_submit_legacy_indexed_sprite_v1:
        jmp     voodka_indexed_sprite_blit_v1

; Capture-only enhanced fallback metadata. The exact product already executes
; the legacy direct framebuffer writes and has no deferred renderer replay.
global vk_submit_legacy_indexed_span_batch_v1
vk_submit_legacy_indexed_span_batch_v1:
        mov     eax, SPRITE_STATUS_DRAWN
        ret

; Optional pre-effect capture for enhanced composition. Exact rendering has
; already-authentic indexed framebuffer writes and does not need a snapshot.
global vk_capture_legacy_indexed_overlay_source_v1
vk_capture_legacy_indexed_overlay_source_v1:
        mov     eax, SPRITE_STATUS_DRAWN
        ret

; The exact renderer already applied P1's reveal mask to INDEX8 pixels.
global vk_capture_legacy_indexed_reveal_mask_v1
vk_capture_legacy_indexed_reveal_mask_v1:
        mov     eax, SPRITE_STATUS_DRAWN
        ret

; Generic RGBA sprite commands belong to the optional reference renderer.
; The exact product remains indexed and reports an unsupported submission.
global vk_submit_sprite_v1
vk_submit_sprite_v1:
        xor     eax, eax
        ret

; Projective sprite submission requires the optional camera/color pipeline.
global vk_submit_projected_sprite_polygon_v1
vk_submit_projected_sprite_polygon_v1:
        xor     eax, eax
        ret

global vk_submit_camera_sprite_quad_v1
vk_submit_camera_sprite_quad_v1:
        xor     eax, eax
        ret

global vk_enhanced_profile_stage_v1
vk_enhanced_profile_stage_v1:
        ret

global vk_enhanced_begin_frame
vk_enhanced_begin_frame:
        xor     eax, eax
        ret

global vk_enhanced_begin_scene_frame_v1
vk_enhanced_begin_scene_frame_v1:
        xor     eax, eax
        ret

global vk_enhanced_begin_projected_scene_frame_v1
vk_enhanced_begin_projected_scene_frame_v1:
        xor     eax, eax
        ret

global vk_enhanced_set_scene_input_mode_v1
vk_enhanced_set_scene_input_mode_v1:
        xor     eax, eax
        ret

global vk_enhanced_set_scene_transform_mode_v1
vk_enhanced_set_scene_transform_mode_v1:
        xor     eax, eax
        ret

global vk_enhanced_transform_scene_vertices_v1
vk_enhanced_transform_scene_vertices_v1:
        xor     eax, eax
        ret

global vk_enhanced_transform_scene_vertices_v2
vk_enhanced_transform_scene_vertices_v2:
        xor     eax, eax
        ret

global vk_enhanced_begin_scene_input_frame_v1
vk_enhanced_begin_scene_input_frame_v1:
        xor     eax, eax
        ret

global vk_enhanced_submit_triangle
vk_enhanced_submit_triangle:
        ret

global vk_enhanced_prepare_mesh_clip_outcodes_v1
vk_enhanced_prepare_mesh_clip_outcodes_v1:
        xor     eax, eax
        ret

global vk_enhanced_submit_triangle_v3
vk_enhanced_submit_triangle_v3:
        ret

global vk_enhanced_submit_lighting_triangle_v1
vk_enhanced_submit_lighting_triangle_v1:
        ret

; The exact product never activates an enhanced lighting frame.
global vk_enhanced_lighting_frame_active_v1
vk_enhanced_lighting_frame_active_v1:
        xor     eax, eax
        ret

global vk_enhanced_get_p2_camera_position_world_m_v1
vk_enhanced_get_p2_camera_position_world_m_v1:
        xor     eax, eax
        ret

global vk_enhanced_get_vr_world_camera_position_world_m_v1
vk_enhanced_get_vr_world_camera_position_world_m_v1:
        xor     eax, eax
        ret

global vk_enhanced_prepare_vr_world_normals_v1
vk_enhanced_prepare_vr_world_normals_v1:
        xor     eax, eax
        ret

global vk_enhanced_submit_vr_world_lighting_triangle_v1
vk_enhanced_submit_vr_world_lighting_triangle_v1:
        ret

global vk_enhanced_vr_world_attribute_failure_v1
vk_enhanced_vr_world_attribute_failure_v1:
        ret

global vk_enhanced_prepare_p2_world_normals_v1
vk_enhanced_prepare_p2_world_normals_v1:
        xor     eax, eax
        ret

global vk_enhanced_submit_p2_lighting_triangle_v1
vk_enhanced_submit_p2_lighting_triangle_v1:
        ret

global vk_enhanced_p2_attribute_failure_v1
vk_enhanced_p2_attribute_failure_v1:
        ret

global vk_enhanced_submit_projected_triangle_v1
vk_enhanced_submit_projected_triangle_v1:
        ret

global vk_enhanced_submit_camera_triangle_v1
vk_enhanced_submit_camera_triangle_v1:
        ret

global vk_enhanced_submit_camera_triangle_v2
vk_enhanced_submit_camera_triangle_v2:
        ret

global vk_enhanced_submit_camera_triangle_v3
vk_enhanced_submit_camera_triangle_v3:
        ret

global vk_enhanced_submit_point
vk_enhanced_submit_point:
        ret

global vk_enhanced_end_frame
vk_enhanced_end_frame:
        ret

; P3's optional palette-recolorable screen history is reference-only. These
; callbacks are inert in the exact product, preserving its original indexed
; screen-roll and palette behavior.
global vk_enhanced_p3_history_begin_copy_v1
vk_enhanced_p3_history_begin_copy_v1:
        xor     eax, eax
        ret

global vk_enhanced_p3_history_record_row_v1
vk_enhanced_p3_history_record_row_v1:
        xor     eax, eax
        ret

global vk_enhanced_p3_history_rotate_v1
vk_enhanced_p3_history_rotate_v1:
        ret

global vk_water_submit_scene_v1
vk_water_submit_scene_v1:
        xor     eax, eax
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
