/* C++ compiler probe paired with the C Engine.Win32 presenter ABI probe. */
#include "engine_d3d11_presenter.h"

#include <cstddef>

static_assert(sizeof(VoodkaEngineD3D11Presenter*) == sizeof(void*));
static_assert(sizeof(VoodkaEngineD3D11PresentationMetricsV1) ==
              VOODKA_ENGINE_D3D11_METRICS_V1_SIZE);
static_assert(offsetof(VoodkaEngineD3D11PresentationMetricsV1, struct_size) == 0);
static_assert(offsetof(VoodkaEngineD3D11PresentationMetricsV1, version) == 4);
static_assert(offsetof(VoodkaEngineD3D11PresentationMetricsV1,
                       upload_nanoseconds) == 8);
static_assert(offsetof(VoodkaEngineD3D11PresentationMetricsV1,
                       draw_nanoseconds) == 16);

static_assert(sizeof(VoodkaRenderTargetViewV1) ==
              VK_RENDER_TARGET_VIEW_V1_SIZE);
static_assert(offsetof(VoodkaRenderTargetViewV1, struct_size) == 0);
static_assert(offsetof(VoodkaRenderTargetViewV1, version) == 4);
static_assert(offsetof(VoodkaRenderTargetViewV1, pixels) == 8);
static_assert(offsetof(VoodkaRenderTargetViewV1, byte_length) == 16);
static_assert(offsetof(VoodkaRenderTargetViewV1, width) == 24);
static_assert(offsetof(VoodkaRenderTargetViewV1, height) == 28);
static_assert(offsetof(VoodkaRenderTargetViewV1, row_stride_bytes) == 32);
static_assert(offsetof(VoodkaRenderTargetViewV1, format) == 36);
static_assert(offsetof(VoodkaRenderTargetViewV1, flags) == 40);
static_assert(offsetof(VoodkaRenderTargetViewV1, reserved) == 44);

static_assert(sizeof(VoodkaRenderPaletteViewV1) ==
              VK_RENDER_PALETTE_VIEW_V1_SIZE);
static_assert(offsetof(VoodkaRenderPaletteViewV1, struct_size) == 0);
static_assert(offsetof(VoodkaRenderPaletteViewV1, version) == 4);
static_assert(offsetof(VoodkaRenderPaletteViewV1, entries) == 8);
static_assert(offsetof(VoodkaRenderPaletteViewV1, byte_length) == 16);
static_assert(offsetof(VoodkaRenderPaletteViewV1, content_identity) == 24);
static_assert(offsetof(VoodkaRenderPaletteViewV1, entry_count) == 32);
static_assert(offsetof(VoodkaRenderPaletteViewV1, format) == 36);
static_assert(offsetof(VoodkaRenderPaletteViewV1, flags) == 40);
static_assert(offsetof(VoodkaRenderPaletteViewV1, reserved) == 44);

extern "C" int voodka_engine_d3d11_presenter_c_abi_probe(void);

int main() {
    return voodka_engine_d3d11_presenter_c_abi_probe();
}
