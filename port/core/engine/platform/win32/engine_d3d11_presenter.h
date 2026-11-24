/* Reusable Win32 D3D11 presentation service for borrowed Engine render views. */
#ifndef VOODKA_ENGINE_D3D11_PRESENTER_H
#define VOODKA_ENGINE_D3D11_PRESENTER_H

#include <stddef.h>
#include <stdint.h>
#include "render_state.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct VoodkaEngineD3D11Presenter VoodkaEngineD3D11Presenter;

enum {
    VOODKA_ENGINE_D3D11_PRESENTER_ABI_VERSION_1 = 1,
    VOODKA_ENGINE_D3D11_METRICS_VERSION_1 = 1,
    VOODKA_ENGINE_D3D11_METRICS_V1_SIZE = 24,
    VOODKA_ENGINE_D3D11_STATUS_OK = 0,
    VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT = 1,
    VOODKA_ENGINE_D3D11_STATUS_INVALID_STATE = 2,
    VOODKA_ENGINE_D3D11_STATUS_UNSUPPORTED_FORMAT = 3,
    VOODKA_ENGINE_D3D11_STATUS_RESOURCE_UNAVAILABLE = 4,
    VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE = 5,
};

/* Optional stage timings for one synchronous draw. Engine fills the record
 * only when a non-null, correctly sized/versioned record is supplied. */
typedef struct VoodkaEngineD3D11PresentationMetricsV1 {
    uint32_t struct_size;
    uint32_t version;
    uint64_t upload_nanoseconds;
    uint64_t draw_nanoseconds;
} VoodkaEngineD3D11PresentationMetricsV1;

/* Caller serializes all calls for a presenter on one thread. HWND is opaque;
 * no Win32 or D3D11 types cross this header. Create owns device/swapchain/GPU
 * resources; target/palette memory is borrowed only for the synchronous call.
 * readback copies the most recently drawn backbuffer before present_v1. */
uint32_t voodka_engine_d3d11_presenter_create_v1(
    void* hwnd, uint32_t output_width, uint32_t output_height,
    VoodkaEngineD3D11Presenter** out_presenter,
    int32_t* out_native_hresult);
uint32_t voodka_engine_d3d11_presenter_supports_rgba_v1(
    const VoodkaEngineD3D11Presenter* presenter);
uint32_t voodka_engine_d3d11_presenter_draw_indexed_v1(
    VoodkaEngineD3D11Presenter* presenter,
    const VoodkaRenderTargetViewV1* target,
    const VoodkaRenderPaletteViewV1* palette,
    VoodkaEngineD3D11PresentationMetricsV1* optional_metrics,
    int32_t* out_native_hresult);
uint32_t voodka_engine_d3d11_presenter_draw_rgba_v1(
    VoodkaEngineD3D11Presenter* presenter,
    const VoodkaRenderTargetViewV1* target,
    VoodkaEngineD3D11PresentationMetricsV1* optional_metrics,
    int32_t* out_native_hresult);
uint32_t voodka_engine_d3d11_presenter_readback_v1(
    VoodkaEngineD3D11Presenter* presenter,
    uint8_t* pixels, uint64_t byte_length, uint32_t row_stride_bytes,
    int32_t* out_native_hresult);
uint32_t voodka_engine_d3d11_presenter_present_v1(
    VoodkaEngineD3D11Presenter* presenter,
    int32_t* out_native_hresult);
void voodka_engine_d3d11_presenter_destroy_v1(
    VoodkaEngineD3D11Presenter* presenter);

#ifdef __cplusplus
} /* extern "C" */

static_assert(sizeof(VoodkaEngineD3D11PresentationMetricsV1) ==
                  VOODKA_ENGINE_D3D11_METRICS_V1_SIZE,
              "D3D11 presentation metrics V1 size changed");
static_assert(offsetof(VoodkaEngineD3D11PresentationMetricsV1,
                       upload_nanoseconds) == 8,
              "D3D11 presentation metrics upload offset changed");
static_assert(offsetof(VoodkaEngineD3D11PresentationMetricsV1,
                       draw_nanoseconds) == 16,
              "D3D11 presentation metrics draw offset changed");
#endif

#endif /* VOODKA_ENGINE_D3D11_PRESENTER_H */
