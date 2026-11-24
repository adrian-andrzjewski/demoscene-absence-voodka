/* C compiler probe for the Engine.Win32 D3D11 presenter API layout. */
#include "engine_d3d11_presenter.h"

#include <stddef.h>

#define VOODKA_ABI_ASSERT(condition, name) \
    typedef char voodka_abi_assert_##name[(condition) ? 1 : -1]

VOODKA_ABI_ASSERT(
    sizeof(VoodkaEngineD3D11PresentationMetricsV1) ==
        VOODKA_ENGINE_D3D11_METRICS_V1_SIZE,
    metrics_size);
VOODKA_ABI_ASSERT(
    offsetof(VoodkaEngineD3D11PresentationMetricsV1, struct_size) == 0,
    metrics_size_offset);
VOODKA_ABI_ASSERT(
    offsetof(VoodkaEngineD3D11PresentationMetricsV1, version) == 4,
    metrics_version_offset);
VOODKA_ABI_ASSERT(
    offsetof(VoodkaEngineD3D11PresentationMetricsV1, upload_nanoseconds) == 8,
    metrics_upload_offset);
VOODKA_ABI_ASSERT(
    offsetof(VoodkaEngineD3D11PresentationMetricsV1, draw_nanoseconds) == 16,
    metrics_draw_offset);
VOODKA_ABI_ASSERT(sizeof(VoodkaEngineD3D11Presenter*) == sizeof(void*),
                  opaque_presenter_handle_size);
VOODKA_ABI_ASSERT(sizeof(VoodkaRenderTargetViewV1) ==
                      VK_RENDER_TARGET_VIEW_V1_SIZE,
                  target_view_size);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderTargetViewV1, struct_size) == 0,
                  target_view_size_field_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderTargetViewV1, version) == 4,
                  target_view_version_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderTargetViewV1, pixels) == 8,
                  target_view_pixels_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderTargetViewV1, byte_length) == 16,
                  target_view_length_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderTargetViewV1, width) == 24,
                  target_view_width_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderTargetViewV1, height) == 28,
                  target_view_height_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderTargetViewV1, row_stride_bytes) == 32,
                  target_view_stride_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderTargetViewV1, format) == 36,
                  target_view_format_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderTargetViewV1, flags) == 40,
                  target_view_flags_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderTargetViewV1, reserved) == 44,
                  target_view_reserved_offset);
VOODKA_ABI_ASSERT(sizeof(VoodkaRenderPaletteViewV1) ==
                      VK_RENDER_PALETTE_VIEW_V1_SIZE,
                  palette_view_size);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderPaletteViewV1, struct_size) == 0,
                  palette_view_size_field_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderPaletteViewV1, version) == 4,
                  palette_view_version_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderPaletteViewV1, entries) == 8,
                  palette_view_entries_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderPaletteViewV1, byte_length) == 16,
                  palette_view_length_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderPaletteViewV1, content_identity) == 24,
                  palette_view_identity_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderPaletteViewV1, entry_count) == 32,
                  palette_view_count_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderPaletteViewV1, format) == 36,
                  palette_view_format_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderPaletteViewV1, flags) == 40,
                  palette_view_flags_offset);
VOODKA_ABI_ASSERT(offsetof(VoodkaRenderPaletteViewV1, reserved) == 44,
                  palette_view_reserved_offset);

int voodka_engine_d3d11_presenter_c_abi_probe(void) {
    return VOODKA_ENGINE_D3D11_PRESENTER_ABI_VERSION_1 == 1 &&
                   VOODKA_ENGINE_D3D11_STATUS_OK == 0
               ? 0
               : 1;
}
