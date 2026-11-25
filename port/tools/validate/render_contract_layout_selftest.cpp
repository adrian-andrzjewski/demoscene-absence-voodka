// render_contract_layout_selftest.cpp - compare the C and NASM render ABIs.

#include "../../engine/core/render/render_state.h"
#include "../../demo/voodka/render/demo_render_contract.h"
#include "../../demo/voodka/render/demo_scene_ids.h"
#include "../../demo/voodka/timeline/scene_catalog.h"
#include "../../platform/enhanced_renderer.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>

extern "C" const uint32_t vk_render_contract_abi_manifest[];

#define ABI_OFFSET(type, field) static_cast<uint32_t>(offsetof(type, field))

int main() {
    static_assert(VK_RENDER_SCENE_P1 ==
                  static_cast<uint32_t>(vk::SceneId::OkoSzklo));
    static_assert(VK_RENDER_SCENE_P2 ==
                  static_cast<uint32_t>(vk::SceneId::SwiatyniaCity));
    static_assert(VK_RENDER_SCENE_P3 ==
                  static_cast<uint32_t>(vk::SceneId::TunelWygibasy));
    static_assert(VK_RENDER_SCENE_P4 ==
                  static_cast<uint32_t>(vk::SceneId::ProcessorekNevosolek));
    static_assert(VK_RENDER_SCENE_P5 ==
                  static_cast<uint32_t>(vk::SceneId::TorusUstepVillage));
    static_assert(VK_RENDER_SCENE_P6 ==
                  static_cast<uint32_t>(vk::SceneId::Gratki));
    static_assert(VK_RENDER_SCENE_P7 ==
                  static_cast<uint32_t>(vk::SceneId::GratkiWoda));
    static_assert(VK_RENDER_SCENE_P8 ==
                  static_cast<uint32_t>(vk::SceneId::NadCzerwonymLampa));
    static_assert(VK_RENDER_PIXEL_FORMAT_INDEX8 == VK_ENHANCED_TEXEL_INDEX8);
    static_assert(VK_RENDER_PIXEL_FORMAT_RGB8 == VK_ENHANCED_TEXEL_RGB8);
    static_assert(VK_RENDER_SAMPLER_FILTER_INHERIT ==
                  VK_ENHANCED_SAMPLER_FILTER_INHERIT);
    static_assert(VK_RENDER_SAMPLER_FILTER_NEAREST ==
                  VK_ENHANCED_SAMPLER_FILTER_NEAREST);
    static_assert(VK_RENDER_SAMPLER_FILTER_BILINEAR ==
                  VK_ENHANCED_SAMPLER_FILTER_BILINEAR);
    static_assert(VK_RENDER_SAMPLER_FILTER_TRILINEAR ==
                  VK_ENHANCED_SAMPLER_FILTER_TRILINEAR);
    static_assert(VK_RENDER_SAMPLER_FILTER_ANISOTROPIC ==
                  VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC);
    static_assert(VK_RENDER_SAMPLER_FILTER_EWA == VK_ENHANCED_SAMPLER_FILTER_EWA);
    static_assert(VK_RENDER_WRAP_REPEAT == VK_ENHANCED_WRAP_REPEAT);
    static_assert(VK_RENDER_WRAP_CLAMP == VK_ENHANCED_WRAP_CLAMP);
    static_assert(VK_RENDER_OUTPUT_INDEXED == VK_ENHANCED_OUTPUT_INDEXED);
    static_assert(VK_RENDER_OUTPUT_ORDERED_DITHER ==
                  VK_ENHANCED_OUTPUT_ORDERED_DITHER);
    static_assert(VK_RENDER_OUTPUT_RGBA8_SRGB == VK_ENHANCED_OUTPUT_RGBA8);

    const uint32_t expected[] = {
        static_cast<uint32_t>(sizeof(VoodkaRenderFrameContext)),
        ABI_OFFSET(VoodkaRenderFrameContext, arena_base),
        ABI_OFFSET(VoodkaRenderFrameContext, backbuffer),
        ABI_OFFSET(VoodkaRenderFrameContext, framebuffer),
        ABI_OFFSET(VoodkaRenderFrameContext, palette),
        ABI_OFFSET(VoodkaRenderFrameContext, materials),
        ABI_OFFSET(VoodkaRenderFrameContext, effects),
        ABI_OFFSET(VoodkaRenderFrameContext, material_count),
        ABI_OFFSET(VoodkaRenderFrameContext, width),
        ABI_OFFSET(VoodkaRenderFrameContext, height),
        ABI_OFFSET(VoodkaRenderFrameContext, pitch),
        ABI_OFFSET(VoodkaRenderFrameContext, camera_position),
        ABI_OFFSET(VoodkaRenderFrameContext, flags),
        ABI_OFFSET(VoodkaRenderFrameContext, camera_matrix),
        ABI_OFFSET(VoodkaRenderFrameContext, trace_buffer),
        ABI_OFFSET(VoodkaRenderFrameContext, trace_capacity),
        ABI_OFFSET(VoodkaRenderFrameContext, reserved),
        ABI_OFFSET(VoodkaRenderFrameContext, current_target),

        static_cast<uint32_t>(sizeof(VoodkaRenderMaterial)),
        ABI_OFFSET(VoodkaRenderMaterial, texture0),
        ABI_OFFSET(VoodkaRenderMaterial, texture1),
        ABI_OFFSET(VoodkaRenderMaterial, lookup),
        ABI_OFFSET(VoodkaRenderMaterial, kind),
        ABI_OFFSET(VoodkaRenderMaterial, flags),
        ABI_OFFSET(VoodkaRenderMaterial, shade_offset),
        ABI_OFFSET(VoodkaRenderMaterial, color_offset),
        ABI_OFFSET(VoodkaRenderMaterial, reserved),

        static_cast<uint32_t>(sizeof(VoodkaRenderEffect)),
        ABI_OFFSET(VoodkaRenderEffect, kind),
        ABI_OFFSET(VoodkaRenderEffect, flags),
        ABI_OFFSET(VoodkaRenderEffect, resource0),
        ABI_OFFSET(VoodkaRenderEffect, resource1),
        ABI_OFFSET(VoodkaRenderEffect, resource2),
        ABI_OFFSET(VoodkaRenderEffect, resource3),
        ABI_OFFSET(VoodkaRenderEffect, param),

        static_cast<uint32_t>(sizeof(VoodkaRenderTriangle)),
        ABI_OFFSET(VoodkaRenderTriangle, xy),
        ABI_OFFSET(VoodkaRenderTriangle, attr0),
        ABI_OFFSET(VoodkaRenderTriangle, attr1),
        ABI_OFFSET(VoodkaRenderTriangle, material_index),
        ABI_OFFSET(VoodkaRenderTriangle, raster_kind),
        ABI_OFFSET(VoodkaRenderTriangle, draw_sequence),
        ABI_OFFSET(VoodkaRenderTriangle, flags),

        static_cast<uint32_t>(sizeof(VoodkaRenderWorkerContext)),
        ABI_OFFSET(VoodkaRenderWorkerContext, frame),
        ABI_OFFSET(VoodkaRenderWorkerContext, worker_index),
        ABI_OFFSET(VoodkaRenderWorkerContext, scratch_bytes),
        ABI_OFFSET(VoodkaRenderWorkerContext, reserved),
        ABI_OFFSET(VoodkaRenderWorkerContext, scratch),

        VK_DEMO_P6_STATE_OFFSET,
        ABI_OFFSET(VoodkaDemoP6ScratchState, bump_x),
        ABI_OFFSET(VoodkaDemoP6ScratchState, bump_y),
        ABI_OFFSET(VoodkaDemoP6ScratchState, bump_x_base),
        ABI_OFFSET(VoodkaDemoP6ScratchState, bump_y_base),
        VK_DEMO_P7_STATE_OFFSET,
        ABI_OFFSET(VoodkaDemoP7ScratchState, water_x),
        ABI_OFFSET(VoodkaDemoP7ScratchState, water_y),
        ABI_OFFSET(VoodkaDemoP7ScratchState, inner_water),

        static_cast<uint32_t>(sizeof(VoodkaVrWorldProfileV1)),
        VK_VR_WORLD_PROFILE_VERSION_1,
        ABI_OFFSET(VoodkaVrWorldProfileV1, size),
        ABI_OFFSET(VoodkaVrWorldProfileV1, version),
        ABI_OFFSET(VoodkaVrWorldProfileV1, world_record_stride_bytes),
        ABI_OFFSET(VoodkaVrWorldProfileV1, visible_offset_bytes),
        ABI_OFFSET(VoodkaVrWorldProfileV1, position_offset_bytes),
        ABI_OFFSET(VoodkaVrWorldProfileV1, object_slot_offset_bytes),
        ABI_OFFSET(VoodkaVrWorldProfileV1, texture_slot_offset_bytes),
        ABI_OFFSET(VoodkaVrWorldProfileV1, minimum_visible_depth),
        ABI_OFFSET(VoodkaVrWorldProfileV1, sort_depth_shift),
        ABI_OFFSET(VoodkaVrWorldProfileV1, sort_direction),
        ABI_OFFSET(VoodkaVrWorldProfileV1, object_table_stride_bytes),
        ABI_OFFSET(VoodkaVrWorldProfileV1, object_slot_bias),
        ABI_OFFSET(VoodkaVrWorldProfileV1, object_slot_count),
        ABI_OFFSET(VoodkaVrWorldProfileV1, texture_table_stride_bytes),
        ABI_OFFSET(VoodkaVrWorldProfileV1, texture_slot_bias),
        ABI_OFFSET(VoodkaVrWorldProfileV1, texture_slot_count),
        ABI_OFFSET(VoodkaVrWorldProfileV1, max_world_records),
        ABI_OFFSET(VoodkaVrWorldProfileV1, angles_offset_bytes),

        static_cast<uint32_t>(sizeof(VoodkaRenderFrameDescV1)),
        VK_RENDER_FRAME_DESC_VERSION_1,
        ABI_OFFSET(VoodkaRenderFrameDescV1, struct_size),
        ABI_OFFSET(VoodkaRenderFrameDescV1, version),
        ABI_OFFSET(VoodkaRenderFrameDescV1, frame_id),
        ABI_OFFSET(VoodkaRenderFrameDescV1, palette_epoch),
        ABI_OFFSET(VoodkaRenderFrameDescV1, mod_pos),
        ABI_OFFSET(VoodkaRenderFrameDescV1, retrace_delta),
        ABI_OFFSET(VoodkaRenderFrameDescV1, logical_width),
        ABI_OFFSET(VoodkaRenderFrameDescV1, logical_height),
        ABI_OFFSET(VoodkaRenderFrameDescV1, logical_pitch_bytes),
        ABI_OFFSET(VoodkaRenderFrameDescV1, backend),
        ABI_OFFSET(VoodkaRenderFrameDescV1, output_mode),
        ABI_OFFSET(VoodkaRenderFrameDescV1, flags),
        ABI_OFFSET(VoodkaRenderFrameDescV1, target),
        ABI_OFFSET(VoodkaRenderFrameDescV1, palette),
        ABI_OFFSET(VoodkaRenderFrameDescV1, profile),
        ABI_OFFSET(VoodkaRenderFrameDescV1, materials),
        ABI_OFFSET(VoodkaRenderFrameDescV1, material_count),
        ABI_OFFSET(VoodkaRenderFrameDescV1, reserved),

        static_cast<uint32_t>(sizeof(VoodkaRenderSceneProfileV1)),
        VK_RENDER_SCENE_PROFILE_VERSION_1,
        ABI_OFFSET(VoodkaRenderSceneProfileV1, struct_size),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, version),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, scene_id),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, profile_id),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, backend_capabilities),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, output_capabilities),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, transform_kind),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, projection_kind),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, cull_kind),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, world_sort_kind),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, face_sort_kind),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, raster_coverage_kind),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, uv_kind),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, material_operation),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, sort_depth_shift),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, sort_direction),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, sort_tie_policy),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, clip_left),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, clip_top),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, clip_right),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, clip_bottom),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, reserved0),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, transform_constants),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, transform_constant_count),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, reserved1),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, projection_constants),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, projection_constant_count),
        ABI_OFFSET(VoodkaRenderSceneProfileV1, reserved2),

        static_cast<uint32_t>(sizeof(VoodkaRenderTargetViewV1)),
        VK_RENDER_TARGET_VIEW_VERSION_1,
        ABI_OFFSET(VoodkaRenderTargetViewV1, struct_size),
        ABI_OFFSET(VoodkaRenderTargetViewV1, version),
        ABI_OFFSET(VoodkaRenderTargetViewV1, pixels),
        ABI_OFFSET(VoodkaRenderTargetViewV1, byte_length),
        ABI_OFFSET(VoodkaRenderTargetViewV1, width),
        ABI_OFFSET(VoodkaRenderTargetViewV1, height),
        ABI_OFFSET(VoodkaRenderTargetViewV1, row_stride_bytes),
        ABI_OFFSET(VoodkaRenderTargetViewV1, format),
        ABI_OFFSET(VoodkaRenderTargetViewV1, flags),
        ABI_OFFSET(VoodkaRenderTargetViewV1, reserved),

        static_cast<uint32_t>(sizeof(VoodkaRenderPaletteViewV1)),
        VK_RENDER_PALETTE_VIEW_VERSION_1,
        ABI_OFFSET(VoodkaRenderPaletteViewV1, struct_size),
        ABI_OFFSET(VoodkaRenderPaletteViewV1, version),
        ABI_OFFSET(VoodkaRenderPaletteViewV1, entries),
        ABI_OFFSET(VoodkaRenderPaletteViewV1, byte_length),
        ABI_OFFSET(VoodkaRenderPaletteViewV1, content_identity),
        ABI_OFFSET(VoodkaRenderPaletteViewV1, entry_count),
        ABI_OFFSET(VoodkaRenderPaletteViewV1, format),
        ABI_OFFSET(VoodkaRenderPaletteViewV1, flags),
        ABI_OFFSET(VoodkaRenderPaletteViewV1, reserved),

        static_cast<uint32_t>(sizeof(VoodkaRenderTextureViewV1)),
        VK_RENDER_TEXTURE_VIEW_VERSION_1,
        ABI_OFFSET(VoodkaRenderTextureViewV1, struct_size),
        ABI_OFFSET(VoodkaRenderTextureViewV1, version),
        ABI_OFFSET(VoodkaRenderTextureViewV1, pixels),
        ABI_OFFSET(VoodkaRenderTextureViewV1, byte_length),
        ABI_OFFSET(VoodkaRenderTextureViewV1, width),
        ABI_OFFSET(VoodkaRenderTextureViewV1, height),
        ABI_OFFSET(VoodkaRenderTextureViewV1, row_stride_bytes),
        ABI_OFFSET(VoodkaRenderTextureViewV1, format),
        ABI_OFFSET(VoodkaRenderTextureViewV1, flags),
        ABI_OFFSET(VoodkaRenderTextureViewV1, reserved),
        ABI_OFFSET(VoodkaRenderTextureViewV1, content_identity),
        ABI_OFFSET(VoodkaRenderTextureViewV1, palette_epoch),

        static_cast<uint32_t>(sizeof(VoodkaRenderMaterialViewV1)),
        VK_RENDER_MATERIAL_VIEW_VERSION_1,
        ABI_OFFSET(VoodkaRenderMaterialViewV1, struct_size),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, version),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, texture0),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, texture1),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, palette),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, lookup),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, lookup_byte_length),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, shading_operation),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, sampler_filter),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, wrap_u),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, wrap_v),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, flags),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, shade_offset),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, color_offset),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, index_offset),
        ABI_OFFSET(VoodkaRenderMaterialViewV1, reserved),

        VK_RENDER_BACKEND_EXACT, VK_RENDER_BACKEND_ENHANCED_GEOMETRY,
        VK_RENDER_BACKEND_COMPATIBILITY_PRESENTATION,
        VK_RENDER_BACKEND_CAP_EXACT, VK_RENDER_BACKEND_CAP_ENHANCED_GEOMETRY,
        VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION,
        VK_RENDER_OUTPUT_INDEXED, VK_RENDER_OUTPUT_ORDERED_DITHER,
        VK_RENDER_OUTPUT_RGBA8_SRGB, VK_RENDER_PIXEL_FORMAT_INDEX8,
        VK_RENDER_OUTPUT_CAP_INDEXED, VK_RENDER_OUTPUT_CAP_ORDERED_DITHER,
        VK_RENDER_OUTPUT_CAP_RGBA8_SRGB,
        VK_RENDER_PIXEL_FORMAT_RGB8, VK_RENDER_PIXEL_FORMAT_RGBA8_SRGB,
        VK_RENDER_PALETTE_FORMAT_DAC_RGB6, VK_RENDER_PALETTE_FORMAT_RGB8,
        VK_RENDER_PROFILE_POLICY_SCENE_SPECIFIC,
        static_cast<uint32_t>(VK_RENDER_SORT_DIRECTION_NEAR_TO_FAR),
        static_cast<uint32_t>(VK_RENDER_SORT_DIRECTION_FAR_TO_NEAR),
        VK_RENDER_SORT_TIE_STABLE_INPUT,
        VK_RENDER_MATERIAL_OP_SCENE_LEGACY, VK_RENDER_MATERIAL_OP_INDEX_LOOKUP,
        VK_RENDER_MATERIAL_OP_INDEX_OFFSET, VK_RENDER_MATERIAL_OP_RGB_SAMPLE,
        VK_RENDER_SAMPLER_FILTER_INHERIT, VK_RENDER_SAMPLER_FILTER_NEAREST,
        VK_RENDER_SAMPLER_FILTER_BILINEAR, VK_RENDER_SAMPLER_FILTER_TRILINEAR,
        VK_RENDER_SAMPLER_FILTER_ANISOTROPIC, VK_RENDER_SAMPLER_FILTER_EWA,
        VK_RENDER_WRAP_REPEAT, VK_RENDER_WRAP_CLAMP,
        VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY,
        VK_RENDER_VIEW_FLAG_PALETTE_DEPENDENT, VK_RENDER_TARGET_FLAG_WRITABLE,
        VK_RENDER_SCENE_P1, VK_RENDER_SCENE_P2, VK_RENDER_SCENE_P3,
        VK_RENDER_SCENE_P4, VK_RENDER_SCENE_P5, VK_RENDER_SCENE_P6,
        VK_RENDER_SCENE_P7, VK_RENDER_SCENE_P8,

        VK_ENHANCED_P2_OUTCODE_CAPACITY, RWS_P2DRAW, RWS_P2_OUTCODES,
        RWS_P2_OUTCODES,
        P2D_BASE, P2D_REC, P2D_TEX, P2D_COPY, P2D_WSP, P2D_MODE,
        P2D_SKIP, P2D_VIS, P2D_COUNT, P2D_AFACE, P2D_ORDER,
        P2D_WORKER, P2D_MATERIAL, P2D_FRAME, P2D_SORT_ADDRS,
        P2D_TRIANGLE, P2D_BUCKET_COUNTS, P2D_MATERIAL_RECORD,
        P2D_RENDER_MODE, P2D_EXACT_FALLBACK, P2D_ENHANCED_INPUT,
        P2D_TEXTURE_SLOT, P2D_OUTCODES, P2D_OUTCODES_READY,
        P2D_INSTANCE_OUTCODE, P2D_STATE_BYTES,

        static_cast<uint32_t>(sizeof(VoodkaRenderPassStepV1)),
        VK_RENDER_PASS_STEP_VERSION_1,
        ABI_OFFSET(VoodkaRenderPassStepV1, struct_size),
        ABI_OFFSET(VoodkaRenderPassStepV1, version),
        ABI_OFFSET(VoodkaRenderPassStepV1, phase),
        ABI_OFFSET(VoodkaRenderPassStepV1, ordinal),
        ABI_OFFSET(VoodkaRenderPassStepV1, kind),
        ABI_OFFSET(VoodkaRenderPassStepV1, operation),
        ABI_OFFSET(VoodkaRenderPassStepV1, cadence),
        ABI_OFFSET(VoodkaRenderPassStepV1, flags),

        static_cast<uint32_t>(sizeof(VoodkaRenderPassPlanV1)),
        VK_RENDER_PASS_PLAN_VERSION_1,
        ABI_OFFSET(VoodkaRenderPassPlanV1, struct_size),
        ABI_OFFSET(VoodkaRenderPassPlanV1, version),
        ABI_OFFSET(VoodkaRenderPassPlanV1, scene_id),
        ABI_OFFSET(VoodkaRenderPassPlanV1, step_count),
        ABI_OFFSET(VoodkaRenderPassPlanV1, steps),

        static_cast<uint32_t>(sizeof(VoodkaRenderPassDepthPolicyV1)),
        VK_RENDER_PASS_DEPTH_POLICY_VERSION_1,
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, struct_size),
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, version),
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, content_class),
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, target),
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, coverage),
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, exact_ordering),
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, enhanced_ordering),
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, exact_depth_test),
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, exact_depth_write),
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, enhanced_depth_test),
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, enhanced_depth_write),
        ABI_OFFSET(VoodkaRenderPassDepthPolicyV1, flags),

        VK_RENDER_PASS_PHASE_SETUP, VK_RENDER_PASS_PHASE_INTRO,
        VK_RENDER_PASS_PHASE_FRAME, VK_RENDER_PASS_PHASE_TRANSITION,
        VK_RENDER_PASS_PHASE_OUTRO, VK_RENDER_PASS_PHASE_SECONDARY,
        VK_RENDER_PASS_KIND_SCENE_SETUP, VK_RENDER_PASS_KIND_STATE_UPDATE,
        VK_RENDER_PASS_KIND_GEOMETRY, VK_RENDER_PASS_KIND_EFFECT,
        VK_RENDER_PASS_KIND_PALETTE_COMMIT, VK_RENDER_PASS_KIND_WAIT_RETRACE,
        VK_RENDER_PASS_KIND_PRESENT,
        VK_RENDER_PASS_CADENCE_ONCE, VK_RENDER_PASS_CADENCE_PER_FRAME,
        VK_RENDER_PASS_CADENCE_CONDITIONAL,
        VK_RENDER_PASS_OP_SCENE_SETUP, VK_RENDER_PASS_OP_STATE_UPDATE,
        VK_RENDER_PASS_OP_CAMERA_MORPH_UPDATE, VK_RENDER_PASS_OP_WORLD_DRAW,
        VK_RENDER_PASS_OP_OBJECT_DRAW, VK_RENDER_PASS_OP_INDEXED_DRAW,
        VK_RENDER_PASS_OP_TUNNEL_DRAW, VK_RENDER_PASS_OP_BUMP_DRAW,
        VK_RENDER_PASS_OP_WATER_DRAW, VK_RENDER_PASS_OP_MIRROR_BAKE,
        VK_RENDER_PASS_OP_RIPPLE_UPDATE, VK_RENDER_PASS_OP_SUN_DRAW,
        VK_RENDER_PASS_OP_LOGO_DRAW, VK_RENDER_PASS_OP_SPRITE_DRAW,
        VK_RENDER_PASS_OP_IMAGE_DRAW, VK_RENDER_PASS_OP_SCREEN_ROLL,
        VK_RENDER_PASS_OP_PHASE_MIX, VK_RENDER_PASS_OP_PALETTE_LOAD,
        VK_RENDER_PASS_OP_PALETTE_FADE, VK_RENDER_PASS_OP_PALETTE_FLASH,
        VK_RENDER_PASS_OP_PALETTE_RESTORE, VK_RENDER_PASS_OP_WAIT_RETRACE,
        VK_RENDER_PASS_OP_FRAME_PRESENT, VK_RENDER_PASS_OP_SCENE_OUTRO,
        VK_RENDER_PASS_OP_PAGE_ADVANCE,
        VK_RENDER_PASS_CONTENT_OPAQUE, VK_RENDER_PASS_CONTENT_CUTOUT,
        VK_RENDER_PASS_CONTENT_BLENDED, VK_RENDER_PASS_CONTENT_OVERLAY,
        VK_RENDER_PASS_CONTENT_CONTROL,
        VK_RENDER_PASS_TARGET_NONE, VK_RENDER_PASS_TARGET_MAIN_COLOR,
        VK_RENDER_PASS_TARGET_AUXILIARY_COLOR, VK_RENDER_PASS_TARGET_PALETTE,
        VK_RENDER_PASS_TARGET_PRESENTATION,
        VK_RENDER_PASS_COVERAGE_FULL, VK_RENDER_PASS_COVERAGE_ZERO_INDEX_KEY,
        VK_RENDER_PASS_COVERAGE_SOURCE_DEFINED,
        VK_RENDER_PASS_ORDER_NONE, VK_RENDER_PASS_ORDER_SOURCE,
        VK_RENDER_PASS_ORDER_LEGACY_PAINTER,
        VK_RENDER_PASS_ORDER_PER_PIXEL_NEAREST,
        VK_RENDER_PASS_ORDER_BACK_TO_FRONT,
        VK_RENDER_PASS_ORDER_PALETTE_STATE,
        VK_RENDER_PASS_ORDER_PRESENTATION,
        VK_RENDER_PASS_DEPTH_POLICY_FLAG_NOT_ENABLED,

        VK_RENDER_MESH_GROUP_V1_SIZE, VK_RENDER_MESH_GROUP_VERSION_1,
        ABI_OFFSET(VoodkaRenderMeshGroupV1, struct_size),
        ABI_OFFSET(VoodkaRenderMeshGroupV1, version),
        ABI_OFFSET(VoodkaRenderMeshGroupV1, group_id),
        ABI_OFFSET(VoodkaRenderMeshGroupV1, transform_group_id),
        ABI_OFFSET(VoodkaRenderMeshGroupV1, first_face),
        ABI_OFFSET(VoodkaRenderMeshGroupV1, face_count),
        ABI_OFFSET(VoodkaRenderMeshGroupV1, first_vertex),
        ABI_OFFSET(VoodkaRenderMeshGroupV1, vertex_count),
        ABI_OFFSET(VoodkaRenderMeshGroupV1, material_id),
        ABI_OFFSET(VoodkaRenderMeshGroupV1, uv_kind),
        ABI_OFFSET(VoodkaRenderMeshGroupV1, flags),
        ABI_OFFSET(VoodkaRenderMeshGroupV1, reserved),

        VK_RENDER_MESH_MATERIAL_V1_SIZE,
        VK_RENDER_MESH_MATERIAL_VERSION_1,
        ABI_OFFSET(VoodkaRenderMeshMaterialV1, struct_size),
        ABI_OFFSET(VoodkaRenderMeshMaterialV1, version),
        ABI_OFFSET(VoodkaRenderMeshMaterialV1, material_id),
        ABI_OFFSET(VoodkaRenderMeshMaterialV1, texture_slot),
        ABI_OFFSET(VoodkaRenderMeshMaterialV1, shading_operation),
        ABI_OFFSET(VoodkaRenderMeshMaterialV1, sampler_filter),
        ABI_OFFSET(VoodkaRenderMeshMaterialV1, wrap_u),
        ABI_OFFSET(VoodkaRenderMeshMaterialV1, wrap_v),
        ABI_OFFSET(VoodkaRenderMeshMaterialV1, flags),
        ABI_OFFSET(VoodkaRenderMeshMaterialV1, index_offset),
        ABI_OFFSET(VoodkaRenderMeshMaterialV1, reserved),

        VK_RENDER_SCENE_MESH_PLAN_V1_SIZE,
        VK_RENDER_SCENE_MESH_PLAN_VERSION_1,
        ABI_OFFSET(VoodkaRenderSceneMeshPlanV1, struct_size),
        ABI_OFFSET(VoodkaRenderSceneMeshPlanV1, version),
        ABI_OFFSET(VoodkaRenderSceneMeshPlanV1, scene_id),
        ABI_OFFSET(VoodkaRenderSceneMeshPlanV1, group_count),
        ABI_OFFSET(VoodkaRenderSceneMeshPlanV1, material_count),
        ABI_OFFSET(VoodkaRenderSceneMeshPlanV1, face_count),
        ABI_OFFSET(VoodkaRenderSceneMeshPlanV1, vertex_count),
        ABI_OFFSET(VoodkaRenderSceneMeshPlanV1, reserved),
        ABI_OFFSET(VoodkaRenderSceneMeshPlanV1, groups),
        ABI_OFFSET(VoodkaRenderSceneMeshPlanV1, materials),

        VK_RENDER_MESH_UV_KIND_CON2_POSITION,
        VK_RENDER_MESH_UV_KIND_PROJECTED_PLANE,
        VK_RENDER_MESH_UV_KIND_NORMAL_DERIVED,
        VK_RENDER_MESH_TRANSFORM_GROUP_STATIC,
        VK_RENDER_MESH_TRANSFORM_GROUP_P4_ANIMATED,
        VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_1,
        VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_2,
        VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_3,
        VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL,
        VK_RENDER_MESH_GROUP_P4_BASE_SHAPE,
        VK_RENDER_MESH_GROUP_P4_AUXILIARY_PLATE,
        VK_RENDER_MESH_GROUP_P4_PLANE,
        VK_RENDER_MESH_GROUP_P4_CPU_DETAIL,
        VK_RENDER_MESH_GROUP_P4_CHROME,
        VK_RENDER_MESH_GROUP_P8_UPPER_RING,
        VK_RENDER_MESH_GROUP_P8_CAP_PLANE,
        VK_RENDER_MESH_GROUP_P8_CAP_TRANSITION,
        VK_RENDER_MESH_GROUP_P8_HERO_1,
        VK_RENDER_MESH_GROUP_P8_HERO_2,
        VK_RENDER_MESH_GROUP_P8_HERO_3,
        VK_RENDER_MESH_GROUP_P8_LOWER_CLOSURE,
        VK_RENDER_MESH_MATERIAL_P4_SW_BASE,
        VK_RENDER_MESH_MATERIAL_P4_V_TXR1,
        VK_RENDER_MESH_MATERIAL_P4_SW_PLANE,
        VK_RENDER_MESH_MATERIAL_P4_PROC,
        VK_RENDER_MESH_MATERIAL_P4_METAL,
        VK_RENDER_MESH_MATERIAL_P8_SW_BASE,
        VK_RENDER_MESH_MATERIAL_P8_SW_PLANE,
        VK_RENDER_MESH_MATERIAL_P8_SW_CAP,
        VK_RENDER_MESH_MATERIAL_P8_METAL,

        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE,
        VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1,
        ABI_OFFSET(VoodkaRenderIndexedCompatibilityProfileV1, struct_size),
        ABI_OFFSET(VoodkaRenderIndexedCompatibilityProfileV1, version),
        ABI_OFFSET(VoodkaRenderIndexedCompatibilityProfileV1, scene_id),
        ABI_OFFSET(VoodkaRenderIndexedCompatibilityProfileV1,
                   backend_capabilities),
        ABI_OFFSET(VoodkaRenderIndexedCompatibilityProfileV1,
                   output_capabilities),
        ABI_OFFSET(VoodkaRenderIndexedCompatibilityProfileV1, target_format),
        ABI_OFFSET(VoodkaRenderIndexedCompatibilityProfileV1, palette_format),
        ABI_OFFSET(VoodkaRenderIndexedCompatibilityProfileV1,
                   indexed_effect_mask),
        ABI_OFFSET(VoodkaRenderIndexedCompatibilityProfileV1, reserved),

        VK_RENDER_INDEXED_EFFECT_MASK_FADE,
        VK_RENDER_INDEXED_EFFECT_LOGO_OVERLAY,
        VK_RENDER_INDEXED_EFFECT_TUNNEL_LOOKUP,
        VK_RENDER_INDEXED_EFFECT_CUSTOM_DUAL_TEXTURE_RASTER,
        VK_RENDER_INDEXED_EFFECT_SUN_SPRITE,
        VK_RENDER_INDEXED_EFFECT_SCREEN_ROLL,
        VK_RENDER_INDEXED_EFFECT_BUMP_MAP,
        VK_RENDER_INDEXED_EFFECT_PHASE_IMAGE_MIX,
        VK_RENDER_INDEXED_EFFECT_WATER_SIMULATION,
        VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS,
        VK_RENDER_INDEXED_EFFECT_KNOWN_MASK,
        VK_RENDER_DAC_RGB6_ENTRY_COUNT,
        VK_RENDER_DAC_RGB6_PALETTE_BYTES,
    };

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
        if (vk_render_contract_abi_manifest[i] != expected[i]) {
            std::fprintf(stderr,
                         "render_contract.layout: entry %zu C=0x%08x NASM=0x%08x\n",
                         i, expected[i], vk_render_contract_abi_manifest[i]);
            return 1;
        }
    }
    if (vk_render_contract_abi_manifest[sizeof(expected) / sizeof(expected[0])] !=
        0xffffffffu) {
        std::fprintf(stderr, "render_contract.layout: manifest length differs\n");
        return 1;
    }
    std::puts("render_contract.layout: OK");
    return 0;
}

#undef ABI_OFFSET
