// demo_compatibility_abi.h - stable C services for the VOODKA EOS adapter.
//
// Keep these scene-facing offset, selector, timing, presentation, and legacy
// audio services out of the shared Engine/product ABI. The exact assembly
// product and the reference C++ product implement the same symbols.

#ifndef VOODKA_DEMO_COMPATIBILITY_ABI_H
#define VOODKA_DEMO_COMPATIBILITY_ABI_H

#include <stdint.h>

#if defined(__cplusplus)
extern "C" {
#endif

struct VoodkaLegacyIndexedSpriteV1;
struct VoodkaLegacyIndexedSpanBatchV1;
struct VoodkaSpriteAssetViewV1;
struct VoodkaSpriteCommandV1;
struct VoodkaSpriteProjectedPolygonV1;
struct VoodkaEnhancedCameraSpriteQuadV1;

// Legacy EOS allocation returns a zeroed, 16-byte-aligned 32-bit arena offset.
// Free is retained as a no-op for existing scene call sites.
uint32_t vk_arena_alloc(uint32_t bytes);
void vk_arena_free(uint32_t offset);

// x64 selector emulation table and its EOS allocation/base adapters.
extern uint64_t sel_base_table[512];
uint16_t vk_selector_alloc(uint64_t base, uint64_t limit);
void vk_selector_free(uint16_t handle);
uint64_t vk_selector_base(uint16_t handle);
void vk_selector_reset_impl(void);

// EOS timing and audio-position compatibility. wait_vbl returns a frame-tick
// delta; ModPos is (order << 8) | row. Elapsed time comes from audio transport.
uint64_t vk_wait_vbl(void);
uint32_t vk_get_modpos(void);
uint32_t vk_get_modpos_snapshot(void);
uint64_t vk_audio_elapsed_us(void);

// Archive file lookup returns an arena offset or zero on failure.
uint32_t vk_load_internal_file(const char* name);

// Legacy VGA palette and indexed-surface services. Palette streams contain
// 768 interleaved RGB6 bytes; frame pointers are borrowed Demo arena views.
void vk_set_palette(const uint8_t* rgb);
void vk_get_palette(uint8_t* out);
void vk_set_palette_range(const uint8_t* src, uint32_t start, uint32_t count);
void vk_present_frame(void);
void* vk_backbuffer_ptr(void);
void* vk_framebuffer_ptr(void);
uint32_t vk_framebuffer_offset(void);
uint32_t vk_backbuffer_offset(void);
// Shared bounded INDEX8 operation. The exact product dispatches directly to
// the NASM kernel; the reference renderer also records this operation for its
// linear-light sprite composition pass.
uint32_t vk_submit_legacy_indexed_sprite_v1(
    const struct VoodkaLegacyIndexedSpriteV1* command);
// Deferred, ordered INDEX8 span operations used to replay legacy direct
// framebuffer effects after exact geometry during enhanced compatibility
// fallback. Exact builds accept and ignore this capture-only operation.
uint32_t vk_submit_legacy_indexed_span_batch_v1(
    const struct VoodkaLegacyIndexedSpanBatchV1* batch);
// Capture the fixed 320x200 indexed screen before a legacy effect mutates it.
// The reference renderer uses this source when replaying the submitted spans.
uint32_t vk_capture_legacy_indexed_overlay_source_v1(
    const uint8_t* pixels, uint32_t byte_length);
// Mark the next camera-source presentation as using the current indexed frame
// as a binary reveal mask; exact rendering already applied that mask directly.
uint32_t vk_capture_legacy_indexed_reveal_mask_v1(
    const uint8_t* revealed_frame, uint32_t byte_length);
// Enhanced-only V1 submissions. Asset pixel and palette storage must remain
// immutable and alive until matching present-frame preparation completes.
uint32_t vk_submit_sprite_v1(
    const struct VoodkaSpriteAssetViewV1* asset,
    const struct VoodkaSpriteCommandV1* command);
// Projective submission accepts a camera-clipped convex polygon in 1/256
// logical-pixel coordinates. The camera-space quad adapter uses the active
// enhanced camera profile and performs frustum clipping before queueing.
uint32_t vk_submit_projected_sprite_polygon_v1(
    const struct VoodkaSpriteAssetViewV1* asset,
    const struct VoodkaSpriteCommandV1* command,
    const struct VoodkaSpriteProjectedPolygonV1* polygon);
uint32_t vk_submit_camera_sprite_quad_v1(
    const struct VoodkaSpriteAssetViewV1* asset,
    const struct VoodkaSpriteCommandV1* command,
    const struct VoodkaEnhancedCameraSpriteQuadV1* quad);

// The active scene tag selects Demo.Reference compatibility policy.
extern uint32_t vk_render_active_scene_id;

// Legacy scene audio controls retain the original result shape. A zero seek
// result remains ambiguous between failure and the valid start ModPos.
int32_t vk_audio_play(void);
int32_t vk_audio_stop(void);
void vk_audio_clear(void);
void vk_audio_set_pattern(int32_t position);
uint32_t vk_audio_seek_rows(uint32_t modpos);
uint32_t vk_audio_seek_ms(int32_t milliseconds);
uint32_t vk_audio_seek_order(int32_t order);

// EOS key-map snapshot: 128 normalized PC scancode bytes (1 = pressed).
void vk_key_map_copy(uint8_t* destination);

#if defined(__cplusplus)
} // extern "C"
#endif

#endif // VOODKA_DEMO_COMPATIBILITY_ABI_H
