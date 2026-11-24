// d3d11_present.cpp - faithful 320x200x256 palette presentation.
//
// The NASM core renders into an 8-bit indexed framebuffer supplied through the
// Demo compatibility surface and calls setPalette(r,g,b) when the VGA palette
// changes. presentFrame() uploads both to D3D11 (R8 index texture + palette
// lookup texture), nearest-neighbour upscales to the window and presents,
// pacing the 70Hz retrace as part of the swapchain vblank.

#include "platform_abi.h"
#include "demo_memory_contract.h"
#include "timeline_api.h"
#include "presentation_layout.h"
#include "render_state.h"
#if defined(VOODKA_REFERENCE_BUILD)
#include "enhanced_renderer.h"
extern "C" uint32_t vk_render_active_scene_id;
#endif
#include <d3d11.h>
#include <d3dcompiler.h>
#include <windows.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

namespace vk {

namespace {
ID3D11Device*           g_dev = nullptr;
ID3D11DeviceContext*    g_ctx = nullptr;
IDXGISwapChain*         g_swap = nullptr;
ID3D11Texture2D*        g_indexTex = nullptr;
ID3D11ShaderResourceView* g_indexSrv = nullptr;
ID3D11Texture2D*        g_palTex = nullptr;
ID3D11ShaderResourceView* g_palSrv = nullptr;
#if defined(VOODKA_REFERENCE_BUILD)
ID3D11Texture2D*        g_rgbaTex = nullptr;
ID3D11ShaderResourceView* g_rgbaSrv = nullptr;
ID3D11PixelShader*      g_rgbaPs = nullptr;
#endif
ID3D11Buffer*           g_vb = nullptr;
ID3D11InputLayout*      g_il = nullptr;
ID3D11VertexShader*     g_vs = nullptr;
ID3D11PixelShader*      g_ps = nullptr;
ID3D11SamplerState*     g_samp = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
ID3D11RasterizerState*  g_ras = nullptr;
D3D11_VIEWPORT          g_vp{};
UINT                    g_outputWidth = 0;
UINT                    g_outputHeight = 0;

// platform-side copy of the 256-entry palette (fades update it constantly)
uint8_t g_pal[768] = {};
bool g_asmPresenter = false;
#if defined(VOODKA_REFERENCE_BUILD)
uint64_t g_enhancedGeometryPresentFrames = 0;
uint64_t g_enhancedCompatibilityPresentFrames = 0;
uint64_t g_enhancedFallbackPresentFrames = 0;
#endif

extern "C" uint32_t asm_present_init(void* hwnd, uint32_t width, uint32_t height);
extern "C" uint32_t voodka_engine_present_indexed_v1(
    const VoodkaRenderTargetViewV1* target,
    const VoodkaRenderPaletteViewV1* palette);
extern "C" uint32_t asm_present_readback(uint8_t* out, uint32_t capacity);
extern "C" int32_t asm_present_present(void);
extern "C" void asm_present_shutdown(void);
}

static const char kVS[] =
    "struct VSIn { float2 pos : POS; float2 uv : TEX; };\n"
    "struct VSOut { float4 pos : SV_Position; float2 uv : TEX; };\n"
    "VSOut main(VSIn i) { VSOut o; o.pos = float4(i.pos,0,1); o.uv = i.uv; return o; }\n";

static const char kPS[] =
    "Texture2D IndexTex : register(t0);\n"
    "Texture2D PalTex  : register(t1);\n"
    "SamplerState S0 : register(s0);\n"
    "struct VSOut { float4 pos : SV_Position; float2 uv : TEX; };\n"
    "float4 main(VSOut i) : SV_Target {\n"
    "    float idx = IndexTex.Sample(S0, i.uv).r * 255.0;\n"
    "    // center each texel: index N -> palette texel N exactly\n"
    "    return PalTex.Sample(S0, float2((idx + 0.5) / 256.0, 0.5));\n"
    "}\n";

#if defined(VOODKA_REFERENCE_BUILD)
static const char kRgbaPS[] =
    "Texture2D RgbaTex : register(t0);\n"
    "SamplerState S0 : register(s0);\n"
    "struct VSOut { float4 pos : SV_Position; float2 uv : TEX; };\n"
    "float4 main(VSOut i) : SV_Target { return RgbaTex.Sample(S0, i.uv); }\n";
#endif

struct Vertex { float x, y, u, v; };

void shutdownPresent();

void setAssemblyPresenter(bool enabled) {
    // This is intentionally a pre-init selection.  Switching ownership while
    // live would leave two independent COM resource sets active.
    g_asmPresenter = enabled;
    logPrint("[d3d] presenter=%s\n", enabled ? "native x64 assembly" : "C++ reference");
}

bool initPresent(void* hwnd, int winW, int winH) {
    logPrint("[d3d] initPresent(%p,%d,%d)\n", hwnd, winW, winH);

    const PresentationLayout layout =
        computePresentationLayout(winW, winH);
    if (!layout.valid()) {
        logPrint("[d3d] output is smaller than the 320x200 source (%dx%d)\n",
                 winW, winH);
        return false;
    }

    g_outputWidth = (UINT)winW;
    g_outputHeight = (UINT)winH;
    g_vp.TopLeftX = (FLOAT)layout.x;
    g_vp.TopLeftY = (FLOAT)layout.y;
    g_vp.Width = (FLOAT)layout.width;
    g_vp.Height = (FLOAT)layout.height;
    g_vp.MinDepth = 0.0f;
    g_vp.MaxDepth = 1.0f;

    if (g_asmPresenter) {
        uint32_t result = asm_present_init(hwnd, (uint32_t)winW, (uint32_t)winH);
        if (result != 0) {
            logPrint("[d3d] assembly presenter init failed (%u)\n", result);
            return false;
        }
        logPrint("[d3d] assembly presenter ready\n");
        return true;
    }

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = (UINT)winW;
    sd.BufferDesc.Height = (UINT)winH;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = (HWND)hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL lvl = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        &lvl, 1, D3D11_SDK_VERSION, &sd, &g_swap, &g_dev, nullptr, &g_ctx);
    if (FAILED(hr)) {
        logPrint("[d3d] CreateDeviceAndSwapChain failed %08x\n", (unsigned)hr);
        shutdownPresent();
        return false;
    }
    logPrint("[d3d] device+swapchain OK\n");

    // ---- R8 index texture 320x200 --------------------------------------
    D3D11_TEXTURE2D_DESC td{};
    td.Width = kScreenW; td.Height = kScreenH;
    td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DYNAMIC;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(g_dev->CreateTexture2D(&td, nullptr, &g_indexTex))) {
        shutdownPresent();
        return false;
    }
    if (FAILED(g_dev->CreateShaderResourceView(g_indexTex, nullptr, &g_indexSrv))) {
        shutdownPresent();
        return false;
    }

    // ---- palette texture 256x1 RGBA ------------------------------------
    td.Width = 256; td.Height = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    if (FAILED(g_dev->CreateTexture2D(&td, nullptr, &g_palTex))) {
        shutdownPresent();
        return false;
    }
    if (FAILED(g_dev->CreateShaderResourceView(g_palTex, nullptr, &g_palSrv))) {
        shutdownPresent();
        return false;
    }

#if defined(VOODKA_REFERENCE_BUILD)
    // Enhanced RGBA output keeps the same logical extent and point-sampled
    // presentation contract as the indexed path. This resource is optional:
    // failure must not prevent the default indexed presenter from starting.
    td.Width = kScreenW; td.Height = kScreenH;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    if (FAILED(g_dev->CreateTexture2D(&td, nullptr, &g_rgbaTex)) ||
        FAILED(g_dev->CreateShaderResourceView(g_rgbaTex, nullptr, &g_rgbaSrv))) {
        logPrint("[d3d] enhanced RGBA texture unavailable; indexed output remains active\n");
        if (g_rgbaSrv) g_rgbaSrv->Release();
        if (g_rgbaTex) g_rgbaTex->Release();
        g_rgbaSrv = nullptr;
        g_rgbaTex = nullptr;
    }
#endif

    // ---- shaders ---------------------------------------------------------
    ID3DBlob *vsb = nullptr, *psb = nullptr;
#if defined(VOODKA_REFERENCE_BUILD)
    ID3DBlob* rgbaPsb = nullptr;
#endif
    HRESULT hvs = D3DCompile(kVS, sizeof kVS - 1, "vs", nullptr, nullptr, "main",
                             "vs_4_0", 0, 0, &vsb, nullptr);
    HRESULT hps = D3DCompile(kPS, sizeof kPS - 1, "ps", nullptr, nullptr, "main",
                             "ps_4_0", 0, 0, &psb, nullptr);
#if defined(VOODKA_REFERENCE_BUILD)
    HRESULT hrgba = D3DCompile(kRgbaPS, sizeof kRgbaPS - 1, "rgba_ps",
                               nullptr, nullptr, "main", "ps_4_0", 0, 0,
                               &rgbaPsb, nullptr);
#endif
    if (FAILED(hvs) || FAILED(hps)) {
        logPrint("[d3d] shader compile failed vs=%08x ps=%08x\n", (unsigned)hvs, (unsigned)hps);
        if (vsb) vsb->Release();
        if (psb) psb->Release();
#if defined(VOODKA_REFERENCE_BUILD)
        if (rgbaPsb) rgbaPsb->Release();
#endif
        shutdownPresent();
        return false;
    }
    g_dev->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, &g_vs);
    g_dev->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, &g_ps);
#if defined(VOODKA_REFERENCE_BUILD)
    if (SUCCEEDED(hrgba) && rgbaPsb) {
        const HRESULT hCreateRgba = g_dev->CreatePixelShader(
            rgbaPsb->GetBufferPointer(), rgbaPsb->GetBufferSize(), nullptr,
            &g_rgbaPs);
        if (FAILED(hCreateRgba) || !g_rgbaPs)
            logPrint("[d3d] enhanced RGBA shader unavailable (%08x); indexed output remains active\n",
                     static_cast<unsigned>(hCreateRgba));
    } else {
        logPrint("[d3d] enhanced RGBA shader compile failed (%08x); indexed output remains active\n",
                 static_cast<unsigned>(hrgba));
    }
#endif

    D3D11_INPUT_ELEMENT_DESC elems[] = {
        {"POS", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEX", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    g_dev->CreateInputLayout(elems, 2, vsb->GetBufferPointer(), vsb->GetBufferSize(), &g_il);
    vsb->Release();
    psb->Release();
#if defined(VOODKA_REFERENCE_BUILD)
    if (rgbaPsb) rgbaPsb->Release();
#endif

    Vertex verts[6] = {
        {-1,-1,0,1}, { 1,-1,1,1}, {-1, 1,0,0},
        { 1, 1,1,0}, { 1,-1,1,1}, {-1, 1,0,0},
    };
    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = sizeof verts;
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA srd{};
    srd.pSysMem = verts;
    if (FAILED(g_dev->CreateBuffer(&bd, &srd, &g_vb))) {
        shutdownPresent();
        return false;
    }

    D3D11_SAMPLER_DESC smd{};
    // Set EVERY field: the zero-init'ed desc leaves AddressW (mode 0 is not a
    // valid D3D11_TEXTURE_ADDRESS_MODE; the enum starts at WRAP=1) and a few
    // LOD/explicit values, which made CreateSamplerState return E_INVALIDARG
    // (0x80070057). The state then stayed NULL and PSSetSamplers bound the
    // D3D11 DEFAULT sampler instead - MIN_MAG_MIP_LINEAR, i.e. a blurred
    // bilinear upscale. Never rely on a zeroed sampler desc.
    smd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;      // nearest-neighbour: no filtering
    smd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    smd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    smd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    smd.MipLODBias = 0;
    smd.MaxAnisotropy = 1;
    smd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    smd.MinLOD = 0;
    smd.MaxLOD = D3D11_FLOAT32_MAX;
    HRESULT hsm = g_dev->CreateSamplerState(&smd, &g_samp);
    if (FAILED(hsm) || !g_samp) {
        logPrint("[d3d] CreateSamplerState failed %08x - falling back to default (BILINEAR!)\n",
                 (unsigned)hsm);
    } else {
        logPrint("[d3d] sampler: MIN_MAG_MIP_POINT bound\n");
    }

    // Fullscreen quad is a plain 2D pass - disable back-face culling. Without
    // this, the counter-clockwise triangle of the quad is culled by D3D's
    // default (CW front) winding, so only half the frame is ever drawn.
    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    g_dev->CreateRasterizerState(&rd, &g_ras);

    ID3D11Texture2D* back = nullptr;
    if (FAILED(g_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back))) {
        logPrint("[d3d] GetBuffer for RTV failed\n");
        shutdownPresent();
        return false;
    }
    g_dev->CreateRenderTargetView(back, nullptr, &g_rtv);
    back->Release();
    logPrint("[d3d] present pipeline ready\n");
    return true;
}

void setPalette(const uint8_t r[256], const uint8_t g[256], const uint8_t b[256]) {
    // store RAW VGA values (0..63) - the demo's fade math works in 6-bit
    // space exactly like the original; scaling happens at upload time.
    for (int i = 0; i < 256; i++) {
        g_pal[i * 3 + 0] = r[i] & 63;
        g_pal[i * 3 + 1] = g[i] & 63;
        g_pal[i * 3 + 2] = b[i] & 63;
    }
}

void currentPalette(uint8_t out[768]) {
    memcpy(out, g_pal, 768);
}

// ---- presentation self-test -------------------------------------------------
// Writes a known 8-color quadrant pattern into the Demo framebuffer and a
// matching palette. After selfTestPattern() + presentFrame, the GPU readback
// must show exactly these colors in the right quadrants/positions - any
// deviation pinpoints an upload/sampling/present bug.
void selfTestPattern() {
    uint8_t* fb = arena() + voodka::demo::memory::kFramebufferOffset;
    // palette: 8 entries -> red,green,blue,yellow,cyan,magenta,white,gray
    static const uint8_t pal[8][3] = {
        {63,0,0},{0,63,0},{0,0,63},{63,63,0},
        {0,63,63},{63,0,63},{63,63,63},{31,31,31}
    };
    for (int i = 0; i < 256; i++) {
        g_pal[i*3+0] = pal[i&7][0];
        g_pal[i*3+1] = pal[i&7][1];
        g_pal[i*3+2] = pal[i&7][2];
    }
    // fill 320x200 with pattern:
    //   index = ((x/80) + ((y/50)*2)) & 7   -> 4x4 grid of 8 colors
    for (int y = 0; y < kScreenH; y++)
        for (int x = 0; x < kScreenW; x++)
            fb[y * kScreenW + x] = (uint8_t)(((x / 80) + (y / 50) * 2) & 7);
    logPrint("[d3d] selfTestPattern: wrote 4x4 8-color grid to framebuffer\n");
}

// ---- deterministic frame recorder (validation) ------------------------------
// When VOODKA_RECORD_DIR is set, every presented frame's raw 320x200x8
// framebuffer + 768-byte palette is appended to {dir}/{frame}.raw (index
// bytes, 768 bytes) for offline diffing against the original.
static FILE* g_rec = nullptr;
#if defined(VOODKA_REFERENCE_BUILD)
static FILE* g_recMeta = nullptr;
static FILE* g_profileMeta = nullptr;
static uint64_t g_presentIndex = 0;
static bool g_recModPosWindow = false;
static uint32_t g_recModPosFirst = 0;
static uint32_t g_recModPosLast = 0xffffu;
static bool g_recStopAfterLast = false;
#endif

// ---- presentation readback diagnostic --------------------------------------
// Copies the rendered swapchain back buffer back to CPU and saves it next to
// the assembly framebuffer + palette so the full path can be validated.
static FILE*  g_diagIn = nullptr;
static FILE*  g_diagSrc = nullptr;
static FILE*  g_diagPal = nullptr;
static ID3D11Texture2D* g_diagStaging = nullptr;
static int    g_diagCaptured = 0;
static bool   g_diagInit = false;
static int    g_diagCount = 0;

void diagReadbackInit(const char* dir) {
    g_diagInit = dir != nullptr;
    if (!g_diagInit) return;
    std::string base = std::string(dir);
    g_diagIn   = fopen((base + "\\frame_gpu.raw").c_str(), "wb");
    g_diagSrc  = fopen((base + "\\frame_src.raw").c_str(), "wb");
    g_diagPal  = fopen((base + "\\frame_pal.raw").c_str(), "wb");
    // The assembly presenter owns its staging texture.  The C++ side still
    // owns the diagnostic files and asks the assembly side for a tight copy.
    if (g_asmPresenter) {
        if (g_diagIn && g_diagSrc && g_diagPal)
            logPrint("[d3d] assembly readback diagnostics on -> %s\n", dir);
        return;
    }

    // staging texture matching the swapchain (R8G8B8A8)
    auto td = [](UINT w, UINT h) {
        D3D11_TEXTURE2D_DESC d{}; d.Width = w; d.Height = h;
        d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_STAGING;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        return d;
    };
    if (g_swap) {
        DXGI_SWAP_CHAIN_DESC sd;
        if (SUCCEEDED(g_swap->GetDesc(&sd))) {
            const D3D11_TEXTURE2D_DESC stagingDesc =
                td(sd.BufferDesc.Width, sd.BufferDesc.Height);
            g_dev->CreateTexture2D(&stagingDesc, nullptr, &g_diagStaging);
        }
    }
    if (g_diagIn && g_diagSrc && g_diagPal) logPrint("[d3d] readback diagnostics on -> %s\n", dir);
}
void diagReadbackShutdown() {
    if (g_diagIn) fclose(g_diagIn);
    if (g_diagSrc) fclose(g_diagSrc);
    if (g_diagPal) fclose(g_diagPal);
    if (g_diagStaging) g_diagStaging->Release();
    g_diagIn = nullptr;
    g_diagSrc = nullptr;
    g_diagPal = nullptr;
    g_diagStaging = nullptr;
    g_diagInit = false;
    g_diagCaptured = 0;
    g_diagCount = 0;
}
bool diagReadbackEnabled() { return g_diagInit; }

static void diagCapture(const uint8_t* srcFrame) {
    if (!g_diagInit || g_diagCaptured >= 4) return;
    g_diagCaptured++;
    // dump source framebuffer + palette
    fwrite(srcFrame, 1, kFramebufferBytes, g_diagSrc);
    fwrite(g_pal, 1, kPaletteBytes, g_diagPal);
    fflush(g_diagSrc); fflush(g_diagPal);

    if (g_asmPresenter) {
        const uint32_t w = g_outputWidth;
        const uint32_t h = g_outputHeight;
        std::vector<uint8_t> pixels((size_t)w * h * 4);
        if (asm_present_readback(pixels.data(), (uint32_t)pixels.size()) == 0) {
            fwrite(pixels.data(), 1, pixels.size(), g_diagIn);
        } else {
            logPrint("[d3d] assembly readback failed on diagnostic frame %d\n",
                     g_diagCaptured);
        }
        fflush(g_diagIn);
        return;
    }

    if (!g_diagStaging) return;
    // read back the presented swapchain back buffer
    ID3D11Texture2D* back = nullptr;
    if (SUCCEEDED(g_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back))) {
        g_ctx->CopyResource(g_diagStaging, back);
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(g_ctx->Map(g_diagStaging, 0, D3D11_MAP_READ, 0, &m))) {
            uint32_t w = 0, h = 0;
            D3D11_TEXTURE2D_DESC d; g_diagStaging->GetDesc(&d);
            w = d.Width; h = d.Height;
            for (UINT y = 0; y < h; y++)
                fwrite((uint8_t*)m.pData + (size_t)y * m.RowPitch, 1, w * 4, g_diagIn);
            g_ctx->Unmap(g_diagStaging, 0);
        }
        back->Release();
    }
    fflush(g_diagIn);
}

#if defined(VOODKA_REFERENCE_BUILD)
static void writeFrameMetricsHeader(FILE* output) {
    if (!output) return;
    std::fprintf(output,
        "present_index,vbl_frame,qpc_us,modpos,renderer_frame,worker_count,"
        "primitive_count,tile_count,covered_samples,shaded_samples,"
        "nearest_samples,bilinear_samples,indexed_texel_reads,fallback,"
        "aa_requested,aa_active,aa_coverage_tests,aa_covered_samples,"
        "aa_covered_pixels,aa_shaded_samples,aa_shaded_pixels,"
        "aa_resolved_edge_pixels,aa_refinement_requested,"
        "aa_refinement_granted,aa_refinement_budget,"
        "aa_refinement_saturated,aa_refinement_selected_pixels,"
        "aa_refinement_edge_candidate_pixels,"
        "aa_refinement_high_variance_candidate_pixels,"
        "aa_allocation_high_water,"
        "aa_fallback_reason,aa_fallback,setup_wall_ns,raster_wall_ns,"
        "material_shading_worker_ns,resolve_wall_ns,post_filter_wall_ns,"
        "presentation_wall_ns,"
        "index_hash_fnv1a64,palette_hash_fnv1a64,"
        "scene_transform_wall_ns,scene_sort_wall_ns,scene_projection_wall_ns,"
        "scene_transform_project_wall_ns,clip_projection_wall_ns,"
        "triangle_setup_wall_ns,binning_wall_ns,raster_non_sampling_worker_ns,"
        "sampling_worker_ns,upload_wall_ns,draw_wall_ns,present_call_wall_ns,"
        "input_triangles,input_vertex_references,input_points,"
        "clipped_triangles,rejected_triangles,prepared_triangles,tile_references,"
        "transformed_vertices,outcode_vertices,instances_tested,"
        "instances_common_outside,triangles_instance_rejected,"
        "triangles_trivially_rejected,triangles_inside_fast_path,"
        "clip_planes_evaluated,outcode_wall_ns,p4_scene_submit_wall_ns,"
        "geometry_tile_size,geometry_tiles_x,geometry_tiles_y,"
        "geometry_tile_count,geometry_empty_tiles,geometry_occupied_tiles,"
        "geometry_tile_references,geometry_triangle_references,"
        "geometry_max_references_per_tile,geometry_max_triangles_per_tile,"
        "geometry_edge_outside_references,"
        "geometry_edge_intersecting_references,"
        "geometry_edge_inside_references,geometry_coarse_rejected_references,"
        "geometry_coarse_rejected_coverage_samples,depth_status,"
        "depth_prepared_primitives,depth_effective_primitives,"
        "depth_buffer_bytes,depth_storage_wall_ns,depth_clear_wall_ns\n");
}
#endif

void recInit(const char* dir) {
    if (!dir) return;
    std::string path = std::string(dir) + "\\frames.raw";
#if defined(VOODKA_REFERENCE_BUILD)
    (void)fopen_s(&g_rec, path.c_str(), "wb");
#else
    g_rec = fopen(path.c_str(), "wb");
#endif
    if (!g_rec) {
        logPrint("[rec] cannot open frame recording '%s'\n", path.c_str());
        return;
    }
    logPrint("[rec] recording frames to %s\n", path.c_str());

#if defined(VOODKA_REFERENCE_BUILD)
    const std::string metaPath = std::string(dir) + "\\frames.csv";
    (void)fopen_s(&g_recMeta, metaPath.c_str(), "wb");
    if (!g_recMeta) {
        logPrint("[rec] cannot open per-present metadata '%s'\n", metaPath.c_str());
        return;
    }
    writeFrameMetricsHeader(g_recMeta);
    g_presentIndex = 0;
    vk_enhanced_set_stats_enabled(1);
#endif
}
#if defined(VOODKA_REFERENCE_BUILD)
void profileInit(const char* dir) {
    if (!dir || !dir[0]) return;
    if (!CreateDirectoryA(dir, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        logPrint("[profile] cannot create output directory '%s'\n", dir);
        return;
    }
    const std::string path = std::string(dir) + "\\metrics.csv";
    if (fopen_s(&g_profileMeta, path.c_str(), "wb") != 0 || !g_profileMeta) {
        logPrint("[profile] cannot open metrics '%s'\n", path.c_str());
        return;
    }
    writeFrameMetricsHeader(g_profileMeta);
    g_presentIndex = 0;
    vk_enhanced_set_stats_enabled(1);
    logPrint("[profile] writing metrics to %s (raw frame recording off)\n",
             path.c_str());
}

void recSetModPosWindow(uint32_t enabled, uint32_t first, uint32_t last,
                        uint32_t stopAfterLast) {
    g_recModPosWindow = enabled != 0 && first <= last;
    g_recModPosFirst = first;
    g_recModPosLast = last;
    g_recStopAfterLast = g_recModPosWindow && stopAfterLast != 0;
    if (g_recModPosWindow)
        logPrint("[rec] filtering presentations to ModPos 0x%x..0x%x\n",
                 first, last);
    if (g_recStopAfterLast)
        logPrint("[rec] exit after recording the ModPos window\n");
}
#endif
void recClose() {
#if defined(VOODKA_REFERENCE_BUILD)
    vk_enhanced_set_stats_enabled(0);
    if (g_recMeta) { fclose(g_recMeta); g_recMeta = nullptr; }
    if (g_profileMeta) { fclose(g_profileMeta); g_profileMeta = nullptr; }
#endif
    if (g_rec) { fclose(g_rec); g_rec = nullptr; }
}
static uint64_t fnv1a64(const uint8_t* bytes, size_t length) {
    uint64_t hash = 14695981039346656037ull;
    for (size_t i = 0; i < length; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

static void recPush(const uint8_t* frame, uint64_t presentationNs) {
#if defined(VOODKA_REFERENCE_BUILD)
    if (!g_rec && !g_recMeta && !g_profileMeta) return;
    const uint32_t modpos = currentFrameModPos();
    if (g_recModPosWindow && modpos < g_recModPosFirst)
        return;
    if (g_recModPosWindow && modpos > g_recModPosLast) {
        if (g_recStopAfterLast) requestQuit();
        return;
    }
#else
    if (!g_rec) return;
#endif
    if (g_rec) {
        fwrite(frame, 1, kFramebufferBytes, g_rec);
        fwrite(g_pal, 1, kPaletteBytes, g_rec);
        fflush(g_rec);
    }
#if defined(VOODKA_REFERENCE_BUILD)
    if (g_recMeta || g_profileMeta) {
        VoodkaEnhancedRendererStats stats{};
        if (!vk_enhanced_get_last_stats(&stats)) stats = {};
        VoodkaEnhancedDepthStatsV1 depthStats{};
        if (!vk_enhanced_get_last_depth_stats_v1(&depthStats) ||
            !stats.frame_id || depthStats.frame_id != stats.frame_id)
            depthStats = {};
        VoodkaEnhancedDepthStatsV2 depthStatsV2{};
        if (!vk_enhanced_get_last_depth_stats_v2(&depthStatsV2) ||
            !stats.frame_id || depthStatsV2.frame_id != stats.frame_id)
            depthStatsV2 = {};
        VoodkaEnhancedAAStatsV1 aaStats{};
        if (!vk_enhanced_get_last_aa_stats_v1(&aaStats)) aaStats = {};
        VoodkaEnhancedTimingStatsV1 timingStats{};
        if (!vk_enhanced_get_last_timing_stats_v1(&timingStats) ||
            !stats.frame_id || timingStats.frame_id != stats.frame_id)
            timingStats = {};
        VoodkaEnhancedGeometryProfileV1 geometryProfile{};
        if (!vk_enhanced_get_last_geometry_profile_v1(&geometryProfile) ||
            !stats.frame_id || geometryProfile.frame_id != stats.frame_id)
            geometryProfile = {};
        VoodkaEnhancedVisibilityStatsV1 visibilityStats{};
        if (!vk_enhanced_get_last_visibility_stats_v1(&visibilityStats) ||
            !stats.frame_id || visibilityStats.frame_id != stats.frame_id)
            visibilityStats = {};
        VoodkaEnhancedTileWorkProfileV1 tileWorkProfile{};
        if (!vk_enhanced_get_last_tile_work_profile_v1(&tileWorkProfile) ||
            !stats.frame_id || tileWorkProfile.frame_id != stats.frame_id)
            tileWorkProfile = {};
        VoodkaEnhancedRefinementStatsV1 refinementStats{};
        if (!vk_enhanced_get_last_refinement_stats_v1(&refinementStats) ||
            !stats.frame_id || refinementStats.frame_id != stats.frame_id)
            refinementStats = {};
        const uint64_t p4SceneSubmitWallNs =
            vk_enhanced_take_p4_scene_submit_wall_ns_v1();
        const uint64_t indexHash = fnv1a64(frame, kFramebufferBytes);
        const uint64_t paletteHash = fnv1a64(g_pal, kPaletteBytes);
        const uint64_t presentIndex = g_presentIndex++;
        const auto writeMetadata = [&](FILE* output) {
            if (!output) return;
            std::fprintf(output,
            "%llu,%llu,%llu,%u,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,"
            "%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,"
            "%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%016llx,%016llx,"
            "%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,"
            "%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,"
            "%u,%u,%u,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,"
            "%u,%llu,%llu,%llu,%llu,%llu\n",
            static_cast<unsigned long long>(presentIndex),
            static_cast<unsigned long long>(getFrameCounter()),
            static_cast<unsigned long long>(getQpcUs()),
            modpos,
            static_cast<unsigned long long>(stats.frame_id),
            static_cast<unsigned long long>(stats.worker_count),
            static_cast<unsigned long long>(stats.primitive_count),
            static_cast<unsigned long long>(stats.tile_count),
            static_cast<unsigned long long>(stats.covered_samples),
            static_cast<unsigned long long>(stats.shaded_samples),
            static_cast<unsigned long long>(stats.nearest_samples),
            static_cast<unsigned long long>(stats.bilinear_samples),
            static_cast<unsigned long long>(stats.indexed_texel_reads),
            static_cast<unsigned long long>(stats.fallback),
            static_cast<unsigned long long>(aaStats.requested_mode),
            static_cast<unsigned long long>(aaStats.active_mode),
            static_cast<unsigned long long>(aaStats.coverage_tests),
            static_cast<unsigned long long>(aaStats.covered_samples),
            static_cast<unsigned long long>(aaStats.covered_pixels),
            static_cast<unsigned long long>(aaStats.shaded_samples),
            static_cast<unsigned long long>(aaStats.shaded_pixels),
            static_cast<unsigned long long>(aaStats.resolved_edge_pixels),
            static_cast<unsigned long long>(aaStats.refinement_requested),
            static_cast<unsigned long long>(aaStats.refinement_granted),
            static_cast<unsigned long long>(refinementStats.work_budget),
            static_cast<unsigned long long>(refinementStats.budget_saturated),
            static_cast<unsigned long long>(refinementStats.selected_pixels),
            static_cast<unsigned long long>(
                refinementStats.edge_candidate_pixels),
            static_cast<unsigned long long>(
                refinementStats.high_variance_candidate_pixels),
            static_cast<unsigned long long>(aaStats.allocation_high_water),
            static_cast<unsigned long long>(aaStats.fallback_reason),
            static_cast<unsigned long long>(aaStats.fallback),
            static_cast<unsigned long long>(timingStats.setup_wall_ns),
            static_cast<unsigned long long>(timingStats.raster_wall_ns),
            static_cast<unsigned long long>(timingStats.material_shading_worker_ns),
            static_cast<unsigned long long>(timingStats.resolve_wall_ns),
            static_cast<unsigned long long>(timingStats.post_filter_wall_ns),
            static_cast<unsigned long long>(presentationNs),
            static_cast<unsigned long long>(indexHash),
            static_cast<unsigned long long>(paletteHash),
            static_cast<unsigned long long>(
                geometryProfile.scene_transform_wall_ns),
            static_cast<unsigned long long>(geometryProfile.scene_sort_wall_ns),
            static_cast<unsigned long long>(
                geometryProfile.scene_projection_wall_ns),
            static_cast<unsigned long long>(
                geometryProfile.scene_transform_project_wall_ns),
            static_cast<unsigned long long>(
                geometryProfile.clip_projection_wall_ns),
            static_cast<unsigned long long>(
                geometryProfile.triangle_setup_wall_ns),
            static_cast<unsigned long long>(geometryProfile.binning_wall_ns),
            static_cast<unsigned long long>(
                geometryProfile.raster_non_sampling_worker_ns),
            static_cast<unsigned long long>(geometryProfile.sampling_worker_ns),
            static_cast<unsigned long long>(geometryProfile.upload_wall_ns),
            static_cast<unsigned long long>(geometryProfile.draw_wall_ns),
            static_cast<unsigned long long>(
                geometryProfile.present_call_wall_ns),
            static_cast<unsigned long long>(geometryProfile.input_triangles),
            static_cast<unsigned long long>(
                geometryProfile.input_vertex_references),
            static_cast<unsigned long long>(geometryProfile.input_points),
            static_cast<unsigned long long>(
                geometryProfile.clipped_triangles),
            static_cast<unsigned long long>(
                geometryProfile.rejected_triangles),
            static_cast<unsigned long long>(
                geometryProfile.prepared_triangles),
            static_cast<unsigned long long>(geometryProfile.tile_references),
            static_cast<unsigned long long>(
                visibilityStats.transformed_vertices),
            static_cast<unsigned long long>(visibilityStats.outcode_vertices),
            static_cast<unsigned long long>(visibilityStats.instances_tested),
            static_cast<unsigned long long>(
                visibilityStats.instances_common_outside),
            static_cast<unsigned long long>(
                visibilityStats.triangles_instance_rejected),
            static_cast<unsigned long long>(
                visibilityStats.triangles_trivially_rejected),
            static_cast<unsigned long long>(
                visibilityStats.triangles_inside_fast_path),
            static_cast<unsigned long long>(
                visibilityStats.clip_planes_evaluated),
            static_cast<unsigned long long>(visibilityStats.outcode_wall_ns),
            static_cast<unsigned long long>(p4SceneSubmitWallNs),
            tileWorkProfile.tile_size,
            tileWorkProfile.tiles_x,
            tileWorkProfile.tiles_y,
            static_cast<unsigned long long>(tileWorkProfile.tile_count),
            static_cast<unsigned long long>(tileWorkProfile.empty_tile_count),
            static_cast<unsigned long long>(tileWorkProfile.occupied_tile_count),
            static_cast<unsigned long long>(tileWorkProfile.tile_references),
            static_cast<unsigned long long>(tileWorkProfile.triangle_references),
            static_cast<unsigned long long>(
                tileWorkProfile.maximum_references_per_tile),
            static_cast<unsigned long long>(
                tileWorkProfile.maximum_triangles_per_tile),
            static_cast<unsigned long long>(
                tileWorkProfile.edge_outside_references),
            static_cast<unsigned long long>(
                tileWorkProfile.edge_intersecting_references),
            static_cast<unsigned long long>(
                tileWorkProfile.edge_inside_references),
            static_cast<unsigned long long>(
                tileWorkProfile.coarse_rejected_references),
            static_cast<unsigned long long>(
                tileWorkProfile.coarse_rejected_coverage_samples),
            depthStats.status,
            static_cast<unsigned long long>(
                depthStats.prepared_depth_test_primitives),
            static_cast<unsigned long long>(
                depthStats.effective_depth_test_primitives),
            static_cast<unsigned long long>(depthStats.depth_buffer_bytes),
            static_cast<unsigned long long>(
                depthStatsV2.depth_storage_wall_ns),
            static_cast<unsigned long long>(depthStatsV2.depth_clear_wall_ns));
        };
        writeMetadata(g_recMeta);
        writeMetadata(g_profileMeta);
        if (g_recStopAfterLast && modpos >= g_recModPosLast)
            requestQuit();
    }
#endif
}

void presentFrame() {
    // Check before touching D3D state: ESC can be raised by the watchdog
    // while the assembly is between presentation calls.
    vk::updateInput();
    if (vk::quitRequested())
        vk::shutdownAndExit();   // does not return
    if (!g_ctx && !g_asmPresenter) return;
    static long cnt = 0;
    if ((cnt++ & 0x3fff) == 0) logPrint("[d3d] presentFrame #%ld\n", cnt);
    // Pump Win32 messages so the window stays responsive and input (keyboard)
    // reaches the demo. The assembly loop never touches Windows itself, so this
    // is the single per-frame opportunity to service the message queue. If a
    // window-close (WM_QUIT) was observed, tear down and exit before touching
    // any D3D11 state this frame.
    const uint8_t* frame = arena() + voodka::demo::memory::kFramebufferOffset;
    const auto presentationStart = std::chrono::steady_clock::now();
#if defined(VOODKA_REFERENCE_BUILD)
    uint64_t profileUploadNs = 0;
    uint64_t profileDrawNs = 0;
    uint64_t profilePresentCallNs = 0;
    const bool profileCollect = vk_enhanced_profile_enabled != 0;
#endif
#if defined(VOODKA_REFERENCE_BUILD)
    const VoodkaRenderIndexedCompatibilityProfileV1* indexedProfile =
        vk_render_get_indexed_compatibility_profile_v1(
            vk_render_active_scene_id);
    static uint32_t lastReportedCompatibilityScene = 0;
    if (indexedProfile && lastReportedCompatibilityScene !=
                              indexedProfile->scene_id) {
        lastReportedCompatibilityScene = indexedProfile->scene_id;
        logPrint("[render] indexed compatibility scene=%u effects=0x%08x\n",
                 indexedProfile->scene_id,
                 indexedProfile->indexed_effect_mask);
    }
    const uint32_t enhancedRoute = vk_enhanced_prepare_present_frame_v1(
        frame, kScreenW, g_pal, indexedProfile);
    switch (enhancedRoute) {
    case VK_ENHANCED_PRESENTATION_GEOMETRY:
        ++g_enhancedGeometryPresentFrames;
        break;
    case VK_ENHANCED_PRESENTATION_COMPATIBILITY:
        ++g_enhancedCompatibilityPresentFrames;
        break;
    case VK_ENHANCED_PRESENTATION_FALLBACK:
        ++g_enhancedFallbackPresentFrames;
        break;
    default:
        break;
    }
    VoodkaEnhancedRgbaFrameV1 rgbaFrame{};
    const bool haveRgbaFrame = !g_asmPresenter &&
        vk_enhanced_take_rgba_frame(&rgbaFrame) != 0;
    bool useRgba = haveRgbaFrame && g_rgbaTex && g_rgbaSrv && g_rgbaPs;
    if (haveRgbaFrame && !useRgba)
        logPrint("[d3d] enhanced RGBA presenter unavailable; using indexed presentation\n");
    if (useRgba && (!rgbaFrame.pixels ||
                    rgbaFrame.struct_size != sizeof(rgbaFrame) ||
                    rgbaFrame.version != 1 ||
                    rgbaFrame.width != kScreenW ||
                    rgbaFrame.height != kScreenH ||
                    rgbaFrame.row_stride < kScreenW * 4u ||
                    rgbaFrame.format != VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB)) {
        logPrint("[d3d] invalid enhanced RGBA frame; using indexed presentation\n");
        useRgba = false;
    }
#if defined(VOODKA_REFERENCE_BUILD)
    const auto uploadStart = profileCollect
        ? std::chrono::steady_clock::now()
        : std::chrono::steady_clock::time_point{};
#endif
    if (useRgba) {
        D3D11_MAPPED_SUBRESOURCE rgbaMap{};
        if (SUCCEEDED(g_ctx->Map(g_rgbaTex, 0, D3D11_MAP_WRITE_DISCARD,
                                 0, &rgbaMap))) {
            for (uint32_t y = 0; y < kScreenH; ++y)
                memcpy(static_cast<uint8_t*>(rgbaMap.pData) +
                           static_cast<size_t>(y) * rgbaMap.RowPitch,
                       rgbaFrame.pixels +
                           static_cast<size_t>(y) * rgbaFrame.row_stride,
                       kScreenW * 4u);
            g_ctx->Unmap(g_rgbaTex, 0);
        } else {
            logPrint("[d3d] enhanced RGBA upload failed; using indexed presentation\n");
            useRgba = false;
        }
    }
#else
    const bool useRgba = false;
#endif

    if (g_asmPresenter) {
        // Self-test writes g_pal directly, while normal frames reach this
        // point through vk_set_palette. Both paths submit the same borrowed
        // palette and indexed surface views to the Engine presenter.
        VoodkaRenderTargetViewV1 target{};
        target.struct_size = sizeof(target);
        target.version = VK_RENDER_TARGET_VIEW_VERSION_1;
        target.pixels = arena() + voodka::demo::memory::kFramebufferOffset;
        target.byte_length = kFramebufferBytes;
        target.width = kScreenW;
        target.height = kScreenH;
        target.row_stride_bytes = kScreenW;
        target.format = VK_RENDER_PIXEL_FORMAT_INDEX8;

        VoodkaRenderPaletteViewV1 palette{};
        palette.struct_size = sizeof(palette);
        palette.version = VK_RENDER_PALETTE_VIEW_VERSION_1;
        palette.entries = g_pal;
        palette.byte_length = sizeof(g_pal);
        palette.entry_count = VK_RENDER_DAC_RGB6_ENTRY_COUNT;
        palette.format = VK_RENDER_PALETTE_FORMAT_DAC_RGB6;
#if defined(VOODKA_REFERENCE_BUILD)
        const auto drawStart = profileCollect
            ? std::chrono::steady_clock::now()
            : std::chrono::steady_clock::time_point{};
#endif
        uint32_t drawResult =
            voodka_engine_present_indexed_v1(&target, &palette);
#if defined(VOODKA_REFERENCE_BUILD)
        if (profileCollect) {
            profileUploadNs = 0;
            profileDrawNs = static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - drawStart).count());
        }
#endif
        if (drawResult != 0) {
            logPrint("[d3d] assembly presenter draw failed (%u)\n", drawResult);
            return;
        }
        diagCapture(frame);
#if defined(VOODKA_REFERENCE_BUILD)
        const auto presentStart = profileCollect
            ? std::chrono::steady_clock::now()
            : std::chrono::steady_clock::time_point{};
#endif
        int32_t presentResult = asm_present_present();
#if defined(VOODKA_REFERENCE_BUILD)
        if (profileCollect)
            profilePresentCallNs = static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - presentStart).count());
#endif
        if (presentResult != 0 && presentResult != (int32_t)0x087A0001) {
            logPrint("[d3d] assembly Present failed (%08x)\n",
                     (unsigned)presentResult);
        }
        const uint64_t presentationNs = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - presentationStart).count());
#if defined(VOODKA_REFERENCE_BUILD)
        if (profileCollect)
            vk_enhanced_profile_presentation_v1(
                profileUploadNs, profileDrawNs, profilePresentCallNs);
#endif
        recPush(frame, presentationNs);
        return;
    }

    if (!useRgba) {
    // upload index texture from the arena framebuffer
    D3D11_MAPPED_SUBRESOURCE m{};
    if (SUCCEEDED(g_ctx->Map(g_indexTex, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        for (int y = 0; y < kScreenH; y++) {
            memcpy((uint8_t*)m.pData + (size_t)y * m.RowPitch,
                   frame + (size_t)y * kScreenW, kScreenW);
        }
        g_ctx->Unmap(g_indexTex, 0);
    }
    // upload palette (raw 6-bit -> 8-bit at present time, like the VGA DAC)
    if (SUCCEEDED(g_ctx->Map(g_palTex, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        uint8_t* pd = (uint8_t*)m.pData;
        for (int i = 0; i < 256; i++) {
            // The VGA DAC drives the analog outputs linearly with v/63 of full
            // scale, so the faithful 8-bit mapping is round(v*255/63), exactly
            // (v*255+31)/63 in integer math (truncating v*255/63 would lose up
            // to 1 LSB on ~half the values). Same formula as frames2img, so
            // recordings and on-screen output agree pixel-for-pixel.
            int rr = (g_pal[i * 3 + 0] * 255 + 31) / 63;
            int gg = (g_pal[i * 3 + 1] * 255 + 31) / 63;
            int bb = (g_pal[i * 3 + 2] * 255 + 31) / 63;
            pd[i * 4 + 0] = (uint8_t)(rr > 255 ? 255 : rr);
            pd[i * 4 + 1] = (uint8_t)(gg > 255 ? 255 : gg);
            pd[i * 4 + 2] = (uint8_t)(bb > 255 ? 255 : bb);
            pd[i * 4 + 3] = 255;
        }
        g_ctx->Unmap(g_palTex, 0);
    }

    }

    // render quad
#if defined(VOODKA_REFERENCE_BUILD)
    if (profileCollect)
        profileUploadNs = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - uploadStart).count());
    const auto drawStart = profileCollect
        ? std::chrono::steady_clock::now()
        : std::chrono::steady_clock::time_point{};
#endif
    float clear[4] = {0, 0, 0, 1};
    g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
    g_ctx->RSSetViewports(1, &g_vp);
    g_ctx->ClearRenderTargetView(g_rtv, clear);
    UINT stride = sizeof Vertex, off = 0;
    g_ctx->IASetVertexBuffers(0, 1, &g_vb, &stride, &off);
    g_ctx->IASetInputLayout(g_il);
    g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_ctx->VSSetShader(g_vs, nullptr, 0);
#if defined(VOODKA_REFERENCE_BUILD)
    g_ctx->PSSetShader(useRgba ? g_rgbaPs : g_ps, nullptr, 0);
    if (useRgba) {
        g_ctx->PSSetShaderResources(0, 1, &g_rgbaSrv);
        ID3D11ShaderResourceView* nullPalette = nullptr;
        g_ctx->PSSetShaderResources(1, 1, &nullPalette);
    } else {
        g_ctx->PSSetShaderResources(0, 1, &g_indexSrv);
        g_ctx->PSSetShaderResources(1, 1, &g_palSrv);
    }
#else
    g_ctx->PSSetShader(g_ps, nullptr, 0);
    g_ctx->PSSetShaderResources(0, 1, &g_indexSrv);
    g_ctx->PSSetShaderResources(1, 1, &g_palSrv);
#endif
    g_ctx->RSSetState(g_ras);
    g_ctx->PSSetSamplers(0, 1, &g_samp);
    g_ctx->Draw(6, 0);
#if defined(VOODKA_REFERENCE_BUILD)
    if (profileCollect)
        profileDrawNs = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - drawStart).count());
#endif

    diagCapture(frame);          // read back GPU output before presenting

    // Present immediately: the demo is paced by the 70 Hz retrace emulation
    // (waitVbl), like mode 13h on the original hardware. Vsync-locking here
    // (Present(1)) would add a second, unrelated clock (60 Hz display) and the
    // two waits summed to ~31 fps. Present(0) tears at worst like real VGA
    // writes did, and the delta-driven animation keeps exact speed either way.
#if defined(VOODKA_REFERENCE_BUILD)
    const auto presentStart = profileCollect
        ? std::chrono::steady_clock::now()
        : std::chrono::steady_clock::time_point{};
#endif
    g_swap->Present(0, 0);
#if defined(VOODKA_REFERENCE_BUILD)
    if (profileCollect)
        profilePresentCallNs = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - presentStart).count());
#endif
    const uint64_t presentationNs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - presentationStart).count());
#if defined(VOODKA_REFERENCE_BUILD)
    if (profileCollect)
        vk_enhanced_profile_presentation_v1(
            profileUploadNs, profileDrawNs, profilePresentCallNs);
#endif
    recPush(frame, presentationNs);
}

void shutdownPresent() {
#if defined(VOODKA_REFERENCE_BUILD)
    const uint64_t enhancedFrames = g_enhancedGeometryPresentFrames +
        g_enhancedCompatibilityPresentFrames + g_enhancedFallbackPresentFrames;
    if (enhancedFrames != 0) {
        logPrint("[render] enhanced presentation routes geometry=%llu compatibility=%llu fallback=%llu\n",
                 static_cast<unsigned long long>(g_enhancedGeometryPresentFrames),
                 static_cast<unsigned long long>(g_enhancedCompatibilityPresentFrames),
                 static_cast<unsigned long long>(g_enhancedFallbackPresentFrames));
    }
#endif
    if (g_asmPresenter) {
        asm_present_shutdown();
        std::memset(g_pal, 0, sizeof g_pal);
        return;
    }

    if (g_ctx) {
        g_ctx->ClearState();
        g_ctx->Flush();
    }

    if (g_rtv) g_rtv->Release();
    if (g_ras) g_ras->Release();
    if (g_samp) g_samp->Release();
#if defined(VOODKA_REFERENCE_BUILD)
    if (g_rgbaPs) g_rgbaPs->Release();
    if (g_rgbaSrv) g_rgbaSrv->Release();
    if (g_rgbaTex) g_rgbaTex->Release();
#endif
    if (g_ps) g_ps->Release();
    if (g_vs) g_vs->Release();
    if (g_il) g_il->Release();
    if (g_vb) g_vb->Release();
    if (g_palSrv) g_palSrv->Release();
    if (g_palTex) g_palTex->Release();
    if (g_indexSrv) g_indexSrv->Release();
    if (g_indexTex) g_indexTex->Release();
    if (g_swap) g_swap->Release();
    if (g_ctx) g_ctx->Release();
    if (g_dev) g_dev->Release();

    g_rtv = nullptr;
    g_ras = nullptr;
    g_samp = nullptr;
#if defined(VOODKA_REFERENCE_BUILD)
    g_rgbaPs = nullptr;
    g_rgbaSrv = nullptr;
    g_rgbaTex = nullptr;
#endif
    g_ps = nullptr;
    g_vs = nullptr;
    g_il = nullptr;
    g_vb = nullptr;
    g_palSrv = nullptr;
    g_palTex = nullptr;
    g_indexSrv = nullptr;
    g_indexTex = nullptr;
    g_swap = nullptr;
    g_ctx = nullptr;
    g_dev = nullptr;
    std::memset(g_pal, 0, sizeof g_pal);
}

}  // namespace vk
