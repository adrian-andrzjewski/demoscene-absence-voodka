/* Engine-owned D3D11 presenter for borrowed indexed and RGBA render views. */
#include "engine_d3d11_presenter.h"
#include "engine_platform_settings_win32.h"

#include "presentation_layout.h"

#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#include <windows.h>
#include <chrono>
#include <cstring>
#include <new>

struct VoodkaEngineD3D11Presenter {
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    IDXGISwapChain* swap_chain = nullptr;
    ID3D11Texture2D* index_texture = nullptr;
    ID3D11ShaderResourceView* index_view = nullptr;
    ID3D11Texture2D* palette_texture = nullptr;
    ID3D11ShaderResourceView* palette_view = nullptr;
    ID3D11Texture2D* rgba_texture = nullptr;
    ID3D11ShaderResourceView* rgba_view = nullptr;
    ID3D11Texture2D* readback_texture = nullptr;
    ID3D11VertexShader* vertex_shader = nullptr;
    ID3D11PixelShader* indexed_pixel_shader = nullptr;
    ID3D11PixelShader* indexed_linear_pixel_shader = nullptr;
    ID3D11PixelShader* rgba_pixel_shader = nullptr;
    ID3D11InputLayout* input_layout = nullptr;
    ID3D11Buffer* vertex_buffer = nullptr;
    ID3D11SamplerState* sampler = nullptr;
    ID3D11SamplerState* linear_sampler = nullptr;
    ID3D11RasterizerState* rasterizer = nullptr;
    ID3D11RenderTargetView* render_target = nullptr;
    uint32_t output_width = 0;
    uint32_t output_height = 0;
    uint32_t index_width = 0;
    uint32_t index_height = 0;
    uint32_t rgba_width = 0;
    uint32_t rgba_height = 0;
    bool frame_drawn = false;
};

namespace {

using Presenter = VoodkaEngineD3D11Presenter;

constexpr uint32_t kMaxTextureDimension =
    D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION;

const char kVertexShaderSource[] =
    "struct VSIn { float2 pos : POS; float2 uv : TEX; };\n"
    "struct VSOut { float4 pos : SV_Position; float2 uv : TEX; };\n"
    "VSOut main(VSIn i) { VSOut o; o.pos = float4(i.pos,0,1); o.uv = i.uv; return o; }\n";

const char kIndexedPixelShaderSource[] =
    "Texture2D IndexTex : register(t0);\n"
    "Texture2D PalTex  : register(t1);\n"
    "SamplerState S0 : register(s0);\n"
    "struct VSOut { float4 pos : SV_Position; float2 uv : TEX; };\n"
    "float4 main(VSOut i) : SV_Target {\n"
    "    float idx = IndexTex.Sample(S0, i.uv).r * 255.0;\n"
    "    return PalTex.Sample(S0, float2((idx + 0.5) / 256.0, 0.5));\n"
    "}\n";

const char kIndexedLinearPixelShaderSource[] =
    "Texture2D IndexTex : register(t0);\n"
    "Texture2D PalTex  : register(t1);\n"
    "struct VSOut { float4 pos : SV_Position; float2 uv : TEX; };\n"
    "float4 colorAt(int2 pixel, int2 size) {\n"
    "    pixel = clamp(pixel, int2(0,0), size - 1);\n"
    "    float idx = round(IndexTex.Load(int3(pixel,0)).r * 255.0);\n"
    "    return PalTex.Load(int3((int)idx,0,0));\n"
    "}\n"
    "float4 main(VSOut i) : SV_Target {\n"
    "    uint width, height; IndexTex.GetDimensions(width,height);\n"
    "    int2 size = int2(width,height);\n"
    "    float2 p = i.uv * float2(size) - 0.5;\n"
    "    int2 p0 = int2(floor(p)); float2 f = frac(p);\n"
    "    float4 a = lerp(colorAt(p0,size), colorAt(p0+int2(1,0),size), f.x);\n"
    "    float4 b = lerp(colorAt(p0+int2(0,1),size), colorAt(p0+int2(1,1),size), f.x);\n"
    "    return lerp(a,b,f.y);\n"
    "}\n";

const char kRgbaPixelShaderSource[] =
    "Texture2D RgbaTex : register(t0);\n"
    "SamplerState S0 : register(s0);\n"
    "struct VSOut { float4 pos : SV_Position; float2 uv : TEX; };\n"
    "float4 main(VSOut i) : SV_Target { return RgbaTex.Sample(S0, i.uv); }\n";

struct Vertex {
    float x;
    float y;
    float u;
    float v;
};

template <typename T>
void releaseCom(T*& object) {
    if (object) {
        object->Release();
        object = nullptr;
    }
}

void releaseResources(Presenter* presenter) {
    if (!presenter) return;
    if (presenter->context) {
        presenter->context->ClearState();
        presenter->context->Flush();
    }
    releaseCom(presenter->render_target);
    releaseCom(presenter->rasterizer);
    releaseCom(presenter->linear_sampler);
    releaseCom(presenter->sampler);
    releaseCom(presenter->vertex_buffer);
    releaseCom(presenter->input_layout);
    releaseCom(presenter->rgba_pixel_shader);
    releaseCom(presenter->indexed_linear_pixel_shader);
    releaseCom(presenter->indexed_pixel_shader);
    releaseCom(presenter->vertex_shader);
    releaseCom(presenter->readback_texture);
    releaseCom(presenter->rgba_view);
    releaseCom(presenter->rgba_texture);
    releaseCom(presenter->palette_view);
    releaseCom(presenter->palette_texture);
    releaseCom(presenter->index_view);
    releaseCom(presenter->index_texture);
    releaseCom(presenter->swap_chain);
    releaseCom(presenter->context);
    releaseCom(presenter->device);
}

uint32_t failCreate(Presenter* presenter, HRESULT result,
                    int32_t* out_native_hresult) {
    if (out_native_hresult)
        *out_native_hresult = static_cast<int32_t>(result);
    releaseResources(presenter);
    delete presenter;
    return result == E_OUTOFMEMORY
        ? VOODKA_ENGINE_D3D11_STATUS_RESOURCE_UNAVAILABLE
        : VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE;
}

bool validMetrics(VoodkaEngineD3D11PresentationMetricsV1* metrics) {
    if (!metrics) return true;
    if (metrics->struct_size != sizeof(*metrics) ||
        metrics->version != VOODKA_ENGINE_D3D11_METRICS_VERSION_1)
        return false;
    metrics->upload_nanoseconds = 0;
    metrics->draw_nanoseconds = 0;
    return true;
}

bool checkedRequiredBytes(uint32_t width, uint32_t height,
                          uint32_t row_stride, uint32_t bytes_per_pixel,
                          uint64_t byte_length, uint64_t* out_required) {
    if (width == 0 || height == 0 || bytes_per_pixel == 0) return false;
    const uint64_t row_bytes = static_cast<uint64_t>(width) * bytes_per_pixel;
    if (row_stride < row_bytes) return false;
    const uint64_t rows_before_last = static_cast<uint64_t>(height) - 1;
    if (rows_before_last != 0 &&
        row_stride > (UINT64_MAX - row_bytes) / rows_before_last)
        return false;
    const uint64_t required = rows_before_last * row_stride + row_bytes;
    if (byte_length < required) return false;
    if (out_required) *out_required = required;
    return true;
}

uint32_t validateTarget(const VoodkaRenderTargetViewV1* target,
                        uint32_t expected_format, uint32_t bytes_per_pixel) {
    if (!target || target->struct_size != sizeof(*target) ||
        target->version != VK_RENDER_TARGET_VIEW_VERSION_1 ||
        !target->pixels || target->reserved != 0 ||
        (target->flags & ~VK_RENDER_TARGET_FLAG_WRITABLE) != 0)
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT;
    if (target->format != expected_format)
        return VOODKA_ENGINE_D3D11_STATUS_UNSUPPORTED_FORMAT;
    if (target->width > kMaxTextureDimension ||
        target->height > kMaxTextureDimension)
        return VOODKA_ENGINE_D3D11_STATUS_UNSUPPORTED_FORMAT;
    if (!checkedRequiredBytes(target->width, target->height,
                              target->row_stride_bytes, bytes_per_pixel,
                              target->byte_length, nullptr))
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT;
    return VOODKA_ENGINE_D3D11_STATUS_OK;
}

uint32_t validatePalette(const VoodkaRenderPaletteViewV1* palette) {
    if (!palette || palette->struct_size != sizeof(*palette) ||
        palette->version != VK_RENDER_PALETTE_VIEW_VERSION_1 ||
        !palette->entries || palette->entry_count != VK_RENDER_DAC_RGB6_ENTRY_COUNT ||
        palette->byte_length < VK_RENDER_DAC_RGB6_PALETTE_BYTES ||
        palette->flags != 0 || palette->reserved != 0)
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT;
    if (palette->format != VK_RENDER_PALETTE_FORMAT_DAC_RGB6)
        return VOODKA_ENGINE_D3D11_STATUS_UNSUPPORTED_FORMAT;
    for (uint32_t i = 0; i < VK_RENDER_DAC_RGB6_PALETTE_BYTES; ++i) {
        if (palette->entries[i] > 63)
            return VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT;
    }
    return VOODKA_ENGINE_D3D11_STATUS_OK;
}

HRESULT createDynamicTexture(Presenter* presenter, uint32_t width,
                             uint32_t height, DXGI_FORMAT format,
                             ID3D11Texture2D** out_texture,
                             ID3D11ShaderResourceView** out_view) {
    if (!presenter || !out_texture || !out_view || width == 0 || height == 0 ||
        width > kMaxTextureDimension || height > kMaxTextureDimension)
        return E_INVALIDARG;

    D3D11_TEXTURE2D_DESC description{};
    description.Width = width;
    description.Height = height;
    description.MipLevels = 1;
    description.ArraySize = 1;
    description.Format = format;
    description.SampleDesc.Count = 1;
    description.Usage = D3D11_USAGE_DYNAMIC;
    description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    ID3D11Texture2D* texture = nullptr;
    HRESULT result = presenter->device->CreateTexture2D(
        &description, nullptr, &texture);
    if (FAILED(result) || !texture)
        return FAILED(result) ? result : E_FAIL;

    ID3D11ShaderResourceView* view = nullptr;
    result = presenter->device->CreateShaderResourceView(texture, nullptr, &view);
    if (FAILED(result) || !view) {
        releaseCom(texture);
        return FAILED(result) ? result : E_FAIL;
    }

    *out_texture = texture;
    *out_view = view;
    return S_OK;
}

HRESULT ensureIndexTexture(Presenter* presenter, uint32_t width,
                           uint32_t height) {
    if (presenter->index_texture && presenter->index_view &&
        presenter->index_width == width && presenter->index_height == height)
        return S_OK;
    ID3D11Texture2D* texture = nullptr;
    ID3D11ShaderResourceView* view = nullptr;
    HRESULT result = createDynamicTexture(presenter, width, height,
        DXGI_FORMAT_R8_UNORM, &texture, &view);
    if (FAILED(result)) return result;
    releaseCom(presenter->index_view);
    releaseCom(presenter->index_texture);
    presenter->index_texture = texture;
    presenter->index_view = view;
    presenter->index_width = width;
    presenter->index_height = height;
    return S_OK;
}

HRESULT ensureRgbaTexture(Presenter* presenter, uint32_t width,
                          uint32_t height) {
    if (presenter->rgba_texture && presenter->rgba_view &&
        presenter->rgba_width == width && presenter->rgba_height == height)
        return S_OK;
    ID3D11Texture2D* texture = nullptr;
    ID3D11ShaderResourceView* view = nullptr;
    HRESULT result = createDynamicTexture(presenter, width, height,
        DXGI_FORMAT_R8G8B8A8_UNORM, &texture, &view);
    if (FAILED(result)) return result;
    releaseCom(presenter->rgba_view);
    releaseCom(presenter->rgba_texture);
    presenter->rgba_texture = texture;
    presenter->rgba_view = view;
    presenter->rgba_width = width;
    presenter->rgba_height = height;
    return S_OK;
}

HRESULT createPaletteTexture(Presenter* presenter) {
    D3D11_TEXTURE2D_DESC description{};
    description.Width = VK_RENDER_DAC_RGB6_ENTRY_COUNT;
    description.Height = 1;
    description.MipLevels = 1;
    description.ArraySize = 1;
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.Usage = D3D11_USAGE_DYNAMIC;
    description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    HRESULT result = presenter->device->CreateTexture2D(
        &description, nullptr, &presenter->palette_texture);
    if (FAILED(result) || !presenter->palette_texture)
        return FAILED(result) ? result : E_FAIL;
    result = presenter->device->CreateShaderResourceView(
        presenter->palette_texture, nullptr, &presenter->palette_view);
    return FAILED(result) || !presenter->palette_view
        ? (FAILED(result) ? result : E_FAIL)
        : S_OK;
}

HRESULT initializePipeline(Presenter* presenter, void* hwnd) {
    DXGI_SWAP_CHAIN_DESC swap_description{};
    swap_description.BufferCount = 2;
    swap_description.BufferDesc.Width = presenter->output_width;
    swap_description.BufferDesc.Height = presenter->output_height;
    swap_description.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swap_description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swap_description.OutputWindow = static_cast<HWND>(hwnd);
    swap_description.SampleDesc.Count = 1;
    swap_description.Windowed = TRUE;
    swap_description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL feature_level = D3D_FEATURE_LEVEL_11_0;
    IDXGIAdapter* selected_adapter = static_cast<IDXGIAdapter*>(
        vk_engine_win32_selected_adapter_v1());
    HRESULT result = D3D11CreateDeviceAndSwapChain(
        selected_adapter,
        selected_adapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE,
        nullptr, 0, &feature_level, 1,
        D3D11_SDK_VERSION, &swap_description, &presenter->swap_chain,
        &presenter->device, nullptr, &presenter->context);
    if (FAILED(result) && selected_adapter) {
        releaseCom(presenter->context);
        releaseCom(presenter->device);
        releaseCom(presenter->swap_chain);
        result = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &feature_level, 1,
            D3D11_SDK_VERSION, &swap_description, &presenter->swap_chain,
            &presenter->device, nullptr, &presenter->context);
    }
    if (FAILED(result) || !presenter->swap_chain || !presenter->device ||
        !presenter->context)
        return FAILED(result) ? result : E_FAIL;

    result = createDynamicTexture(presenter, VK_RENDER_WIDTH, VK_RENDER_HEIGHT,
        DXGI_FORMAT_R8_UNORM, &presenter->index_texture, &presenter->index_view);
    if (FAILED(result)) return result;
    presenter->index_width = VK_RENDER_WIDTH;
    presenter->index_height = VK_RENDER_HEIGHT;

    result = createPaletteTexture(presenter);
    if (FAILED(result)) return result;

    /* RGBA is an optional reference-renderer output. Its failure must not
     * prevent the indexed compatibility path from initializing. */
    HRESULT rgba_texture_result = createDynamicTexture(
        presenter, VK_RENDER_WIDTH, VK_RENDER_HEIGHT,
        DXGI_FORMAT_R8G8B8A8_UNORM, &presenter->rgba_texture,
        &presenter->rgba_view);
    if (SUCCEEDED(rgba_texture_result)) {
        presenter->rgba_width = VK_RENDER_WIDTH;
        presenter->rgba_height = VK_RENDER_HEIGHT;
    } else {
        releaseCom(presenter->rgba_view);
        releaseCom(presenter->rgba_texture);
    }

    ID3DBlob* vertex_blob = nullptr;
    ID3DBlob* indexed_blob = nullptr;
    ID3DBlob* indexed_linear_blob = nullptr;
    result = D3DCompile(kVertexShaderSource, sizeof(kVertexShaderSource) - 1,
        "engine_present_vs", nullptr, nullptr, "main", "vs_4_0", 0, 0,
        &vertex_blob, nullptr);
    if (FAILED(result) || !vertex_blob) {
        if (SUCCEEDED(result)) result = E_FAIL;
        goto cleanup_blobs;
    }

    result = D3DCompile(kIndexedPixelShaderSource,
        sizeof(kIndexedPixelShaderSource) - 1, "engine_present_indexed_ps",
        nullptr, nullptr, "main", "ps_4_0", 0, 0, &indexed_blob, nullptr);
    if (FAILED(result) || !indexed_blob) {
        if (SUCCEEDED(result)) result = E_FAIL;
        goto cleanup_blobs;
    }

    result = D3DCompile(kIndexedLinearPixelShaderSource,
        sizeof(kIndexedLinearPixelShaderSource) - 1,
        "engine_present_indexed_linear_ps", nullptr, nullptr, "main",
        "ps_4_0", 0, 0, &indexed_linear_blob, nullptr);
    if (FAILED(result) || !indexed_linear_blob) {
        if (SUCCEEDED(result)) result = E_FAIL;
        goto cleanup_blobs;
    }

    result = presenter->device->CreateVertexShader(
        vertex_blob->GetBufferPointer(), vertex_blob->GetBufferSize(), nullptr,
        &presenter->vertex_shader);
    if (FAILED(result) || !presenter->vertex_shader) {
        if (SUCCEEDED(result)) result = E_FAIL;
        goto cleanup_blobs;
    }

    result = presenter->device->CreatePixelShader(
        indexed_blob->GetBufferPointer(), indexed_blob->GetBufferSize(), nullptr,
        &presenter->indexed_pixel_shader);
    if (FAILED(result) || !presenter->indexed_pixel_shader) {
        if (SUCCEEDED(result)) result = E_FAIL;
        goto cleanup_blobs;
    }

    result = presenter->device->CreatePixelShader(
        indexed_linear_blob->GetBufferPointer(),
        indexed_linear_blob->GetBufferSize(), nullptr,
        &presenter->indexed_linear_pixel_shader);
    if (FAILED(result) || !presenter->indexed_linear_pixel_shader) {
        if (SUCCEEDED(result)) result = E_FAIL;
        goto cleanup_blobs;
    }

    {
        D3D11_INPUT_ELEMENT_DESC elements[] = {
            {"POS", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0,
             D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEX", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8,
             D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        result = presenter->device->CreateInputLayout(
            elements, 2, vertex_blob->GetBufferPointer(),
            vertex_blob->GetBufferSize(), &presenter->input_layout);
        if (FAILED(result) || !presenter->input_layout) {
            if (SUCCEEDED(result)) result = E_FAIL;
            goto cleanup_blobs;
        }
    }

    {
        const Vertex vertices[6] = {
            {-1, -1, 0, 1}, {1, -1, 1, 1}, {-1, 1, 0, 0},
            {1, 1, 1, 0}, {1, -1, 1, 1}, {-1, 1, 0, 0},
        };
        D3D11_BUFFER_DESC description{};
        description.ByteWidth = sizeof(vertices);
        description.Usage = D3D11_USAGE_DEFAULT;
        description.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA initial_data{};
        initial_data.pSysMem = vertices;
        result = presenter->device->CreateBuffer(
            &description, &initial_data, &presenter->vertex_buffer);
        if (FAILED(result) || !presenter->vertex_buffer) {
            if (SUCCEEDED(result)) result = E_FAIL;
            goto cleanup_blobs;
        }
    }

    {
        D3D11_SAMPLER_DESC description{};
        description.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        description.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        description.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        description.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        description.MipLODBias = 0;
        description.MaxAnisotropy = 1;
        description.ComparisonFunc = D3D11_COMPARISON_NEVER;
        description.MinLOD = 0;
        description.MaxLOD = D3D11_FLOAT32_MAX;
        result = presenter->device->CreateSamplerState(
            &description, &presenter->sampler);
        if (FAILED(result) || !presenter->sampler) {
            if (SUCCEEDED(result)) result = E_FAIL;
            goto cleanup_blobs;
        }
        description.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        result = presenter->device->CreateSamplerState(
            &description, &presenter->linear_sampler);
        if (FAILED(result) || !presenter->linear_sampler) {
            if (SUCCEEDED(result)) result = E_FAIL;
            goto cleanup_blobs;
        }
    }

    {
        D3D11_RASTERIZER_DESC description{};
        description.FillMode = D3D11_FILL_SOLID;
        description.CullMode = D3D11_CULL_NONE;
        description.DepthClipEnable = TRUE;
        result = presenter->device->CreateRasterizerState(
            &description, &presenter->rasterizer);
        if (FAILED(result) || !presenter->rasterizer) {
            if (SUCCEEDED(result)) result = E_FAIL;
            goto cleanup_blobs;
        }
    }

    {
        ID3D11Texture2D* back_buffer = nullptr;
        result = presenter->swap_chain->GetBuffer(
            0, __uuidof(ID3D11Texture2D),
            reinterpret_cast<void**>(&back_buffer));
        if (FAILED(result) || !back_buffer) {
            if (SUCCEEDED(result)) result = E_FAIL;
            goto cleanup_blobs;
        }
        result = presenter->device->CreateRenderTargetView(
            back_buffer, nullptr, &presenter->render_target);
        releaseCom(back_buffer);
        if (FAILED(result) || !presenter->render_target) {
            if (SUCCEEDED(result)) result = E_FAIL;
            goto cleanup_blobs;
        }
    }

    /* Compile/create the independent RGBA shader last so all indexed-pipeline
     * requirements are established before the optional path is attempted. */
    if (presenter->rgba_texture && presenter->rgba_view) {
        ID3DBlob* rgba_blob = nullptr;
        const HRESULT rgba_compile = D3DCompile(
            kRgbaPixelShaderSource, sizeof(kRgbaPixelShaderSource) - 1,
            "engine_present_rgba_ps", nullptr, nullptr, "main", "ps_4_0",
            0, 0, &rgba_blob, nullptr);
        if (SUCCEEDED(rgba_compile) && rgba_blob) {
            const HRESULT rgba_create = presenter->device->CreatePixelShader(
                rgba_blob->GetBufferPointer(), rgba_blob->GetBufferSize(),
                nullptr, &presenter->rgba_pixel_shader);
            if (FAILED(rgba_create) || !presenter->rgba_pixel_shader) {
                releaseCom(presenter->rgba_pixel_shader);
                releaseCom(presenter->rgba_view);
                releaseCom(presenter->rgba_texture);
                presenter->rgba_width = 0;
                presenter->rgba_height = 0;
            }
        } else {
            releaseCom(presenter->rgba_view);
            releaseCom(presenter->rgba_texture);
            presenter->rgba_width = 0;
            presenter->rgba_height = 0;
        }
        releaseCom(rgba_blob);
    }

cleanup_blobs:
    releaseCom(indexed_linear_blob);
    releaseCom(indexed_blob);
    releaseCom(vertex_blob);
    return result;
}

uint32_t createPresenter(Presenter* presenter, void* hwnd,
                         int32_t* out_native_hresult) {
    const HRESULT result = initializePipeline(presenter, hwnd);
    if (FAILED(result)) return failCreate(presenter, result, out_native_hresult);
    if (out_native_hresult) *out_native_hresult = static_cast<int32_t>(result);
    return VOODKA_ENGINE_D3D11_STATUS_OK;
}

HRESULT resizeLayout(Presenter* presenter, uint32_t source_width,
                     uint32_t source_height,
                     D3D11_VIEWPORT* out_viewport) {
    if (!presenter || !out_viewport) return E_INVALIDARG;
    int32_t x = 0;
    int32_t y = 0;
    int32_t width = 0;
    int32_t height = 0;
    if (!vk_engine_win32_presentation_viewport_v1(
            static_cast<int32_t>(source_width),
            static_cast<int32_t>(source_height),
            static_cast<int32_t>(presenter->output_width),
            static_cast<int32_t>(presenter->output_height),
            &x, &y, &width, &height))
        return E_INVALIDARG;
    out_viewport->TopLeftX = static_cast<float>(x);
    out_viewport->TopLeftY = static_cast<float>(y);
    out_viewport->Width = static_cast<float>(width);
    out_viewport->Height = static_cast<float>(height);
    out_viewport->MinDepth = 0.0f;
    out_viewport->MaxDepth = 1.0f;
    return S_OK;
}

void drawQuad(Presenter* presenter, const D3D11_VIEWPORT& viewport,
              ID3D11PixelShader* pixel_shader,
              ID3D11ShaderResourceView* first_view,
              ID3D11ShaderResourceView* second_view,
              ID3D11SamplerState* sampler) {
    const FLOAT clear_color[4] = {0, 0, 0, 1};
    presenter->context->OMSetRenderTargets(1, &presenter->render_target, nullptr);
    presenter->context->RSSetViewports(1, &viewport);
    presenter->context->ClearRenderTargetView(presenter->render_target,
                                               clear_color);
    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    presenter->context->IASetVertexBuffers(
        0, 1, &presenter->vertex_buffer, &stride, &offset);
    presenter->context->IASetInputLayout(presenter->input_layout);
    presenter->context->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    presenter->context->VSSetShader(presenter->vertex_shader, nullptr, 0);
    presenter->context->PSSetShader(pixel_shader, nullptr, 0);
    presenter->context->PSSetShaderResources(0, 1, &first_view);
    presenter->context->PSSetShaderResources(1, 1, &second_view);
    presenter->context->RSSetState(presenter->rasterizer);
    presenter->context->PSSetSamplers(0, 1, &sampler);
    presenter->context->Draw(6, 0);
    presenter->frame_drawn = true;
}

uint32_t drawFailure(HRESULT result, int32_t* out_native_hresult) {
    if (out_native_hresult) *out_native_hresult = static_cast<int32_t>(result);
    return result == E_OUTOFMEMORY
        ? VOODKA_ENGINE_D3D11_STATUS_RESOURCE_UNAVAILABLE
        : VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE;
}

} // namespace

extern "C" uint32_t voodka_engine_d3d11_presenter_create_v1(
    void* hwnd, uint32_t output_width, uint32_t output_height,
    VoodkaEngineD3D11Presenter** out_presenter,
    int32_t* out_native_hresult) {
    if (out_native_hresult) *out_native_hresult = 0;
    if (!out_presenter) return VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT;
    *out_presenter = nullptr;
    if (!hwnd || output_width == 0 || output_height == 0 ||
        output_width > kMaxTextureDimension ||
        output_height > kMaxTextureDimension)
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT;

    Presenter* presenter = new (std::nothrow) Presenter{};
    if (!presenter) {
        if (out_native_hresult)
            *out_native_hresult = static_cast<int32_t>(E_OUTOFMEMORY);
        return VOODKA_ENGINE_D3D11_STATUS_RESOURCE_UNAVAILABLE;
    }
    presenter->output_width = output_width;
    presenter->output_height = output_height;
    const uint32_t status = createPresenter(
        presenter, hwnd, out_native_hresult);
    if (status == VOODKA_ENGINE_D3D11_STATUS_OK)
        *out_presenter = presenter;
    return status;
}

extern "C" uint32_t voodka_engine_d3d11_presenter_supports_rgba_v1(
    const VoodkaEngineD3D11Presenter* presenter) {
    return presenter && presenter->rgba_texture && presenter->rgba_view &&
                   presenter->rgba_pixel_shader
        ? 1u
        : 0u;
}

extern "C" uint32_t voodka_engine_d3d11_presenter_draw_indexed_v1(
    VoodkaEngineD3D11Presenter* presenter,
    const VoodkaRenderTargetViewV1* target,
    const VoodkaRenderPaletteViewV1* palette,
    VoodkaEngineD3D11PresentationMetricsV1* optional_metrics,
    int32_t* out_native_hresult) {
    if (out_native_hresult) *out_native_hresult = 0;
    if (!presenter || !presenter->context || !presenter->swap_chain ||
        !presenter->render_target || !presenter->index_texture ||
        !presenter->palette_texture)
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_STATE;
    if (!validMetrics(optional_metrics))
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT;
    uint32_t status = validateTarget(
        target, VK_RENDER_PIXEL_FORMAT_INDEX8, 1);
    if (status != VOODKA_ENGINE_D3D11_STATUS_OK) return status;
    status = validatePalette(palette);
    if (status != VOODKA_ENGINE_D3D11_STATUS_OK) return status;

    D3D11_VIEWPORT viewport{};
    if (FAILED(resizeLayout(presenter, target->width, target->height,
                            &viewport)))
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT;

    presenter->frame_drawn = false;
    const auto upload_start = std::chrono::steady_clock::now();
    HRESULT result = ensureIndexTexture(
        presenter, target->width, target->height);
    if (FAILED(result)) return drawFailure(result, out_native_hresult);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    result = presenter->context->Map(presenter->index_texture, 0,
        D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (FAILED(result)) return drawFailure(result, out_native_hresult);
    if (mapped.RowPitch < target->width) {
        presenter->context->Unmap(presenter->index_texture, 0);
        if (out_native_hresult)
            *out_native_hresult = static_cast<int32_t>(E_FAIL);
        return VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE;
    }
    if (!mapped.pData) {
        presenter->context->Unmap(presenter->index_texture, 0);
        if (out_native_hresult)
            *out_native_hresult = static_cast<int32_t>(E_FAIL);
        return VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE;
    }
    for (uint32_t y = 0; y < target->height; ++y) {
        std::memcpy(static_cast<uint8_t*>(mapped.pData) +
                        static_cast<size_t>(y) * mapped.RowPitch,
                    target->pixels +
                        static_cast<size_t>(y) * target->row_stride_bytes,
                    target->width);
    }
    presenter->context->Unmap(presenter->index_texture, 0);

    result = presenter->context->Map(presenter->palette_texture, 0,
        D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (FAILED(result)) return drawFailure(result, out_native_hresult);
    if (mapped.RowPitch < VK_RENDER_DAC_RGB6_ENTRY_COUNT * 4u) {
        presenter->context->Unmap(presenter->palette_texture, 0);
        if (out_native_hresult)
            *out_native_hresult = static_cast<int32_t>(E_FAIL);
        return VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE;
    }
    if (!mapped.pData) {
        presenter->context->Unmap(presenter->palette_texture, 0);
        if (out_native_hresult)
            *out_native_hresult = static_cast<int32_t>(E_FAIL);
        return VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE;
    }
    uint8_t* destination = static_cast<uint8_t*>(mapped.pData);
    for (uint32_t i = 0; i < VK_RENDER_DAC_RGB6_ENTRY_COUNT; ++i) {
        const uint32_t source = i * 3u;
        const uint32_t output = i * 4u;
        destination[output + 0] = static_cast<uint8_t>(
            (palette->entries[source + 0] * 255u + 31u) / 63u);
        destination[output + 1] = static_cast<uint8_t>(
            (palette->entries[source + 1] * 255u + 31u) / 63u);
        destination[output + 2] = static_cast<uint8_t>(
            (palette->entries[source + 2] * 255u + 31u) / 63u);
        destination[output + 3] = 255;
    }
    presenter->context->Unmap(presenter->palette_texture, 0);
    if (optional_metrics) {
        optional_metrics->upload_nanoseconds = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - upload_start).count());
    }

    const auto draw_start = std::chrono::steady_clock::now();
    const bool linear_filter = vk_engine_win32_presentation_filter_v1() ==
                               ENGINE_WIN32_FILTER_BILINEAR_V1;
    drawQuad(presenter, viewport,
             linear_filter ? presenter->indexed_linear_pixel_shader
                           : presenter->indexed_pixel_shader,
             presenter->index_view, presenter->palette_view,
             presenter->sampler);
    if (optional_metrics) {
        optional_metrics->draw_nanoseconds = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - draw_start).count());
    }
    return VOODKA_ENGINE_D3D11_STATUS_OK;
}

extern "C" uint32_t voodka_engine_d3d11_presenter_draw_rgba_v1(
    VoodkaEngineD3D11Presenter* presenter,
    const VoodkaRenderTargetViewV1* target,
    VoodkaEngineD3D11PresentationMetricsV1* optional_metrics,
    int32_t* out_native_hresult) {
    if (out_native_hresult) *out_native_hresult = 0;
    if (!presenter || !presenter->context || !presenter->swap_chain ||
        !presenter->render_target)
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_STATE;
    if (!validMetrics(optional_metrics))
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT;
    const uint32_t status = validateTarget(
        target, VK_RENDER_PIXEL_FORMAT_RGBA8_SRGB, 4);
    if (status != VOODKA_ENGINE_D3D11_STATUS_OK) return status;
    if (!voodka_engine_d3d11_presenter_supports_rgba_v1(presenter))
        return VOODKA_ENGINE_D3D11_STATUS_RESOURCE_UNAVAILABLE;

    D3D11_VIEWPORT viewport{};
    if (FAILED(resizeLayout(presenter, target->width, target->height,
                            &viewport)))
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT;

    presenter->frame_drawn = false;
    const auto upload_start = std::chrono::steady_clock::now();
    HRESULT result = ensureRgbaTexture(
        presenter, target->width, target->height);
    if (FAILED(result)) return drawFailure(result, out_native_hresult);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    result = presenter->context->Map(presenter->rgba_texture, 0,
        D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (FAILED(result)) return drawFailure(result, out_native_hresult);
    const uint32_t source_row_bytes = target->width * 4u;
    if (mapped.RowPitch < source_row_bytes) {
        presenter->context->Unmap(presenter->rgba_texture, 0);
        if (out_native_hresult)
            *out_native_hresult = static_cast<int32_t>(E_FAIL);
        return VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE;
    }
    if (!mapped.pData) {
        presenter->context->Unmap(presenter->rgba_texture, 0);
        if (out_native_hresult)
            *out_native_hresult = static_cast<int32_t>(E_FAIL);
        return VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE;
    }
    for (uint32_t y = 0; y < target->height; ++y) {
        std::memcpy(static_cast<uint8_t*>(mapped.pData) +
                        static_cast<size_t>(y) * mapped.RowPitch,
                    target->pixels +
                        static_cast<size_t>(y) * target->row_stride_bytes,
                    source_row_bytes);
    }
    presenter->context->Unmap(presenter->rgba_texture, 0);
    if (optional_metrics) {
        optional_metrics->upload_nanoseconds = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - upload_start).count());
    }

    ID3D11ShaderResourceView* no_second_view = nullptr;
    const auto draw_start = std::chrono::steady_clock::now();
    const bool linear_filter = vk_engine_win32_presentation_filter_v1() ==
                               ENGINE_WIN32_FILTER_BILINEAR_V1;
    drawQuad(presenter, viewport, presenter->rgba_pixel_shader,
             presenter->rgba_view, no_second_view,
             linear_filter ? presenter->linear_sampler : presenter->sampler);
    if (optional_metrics) {
        optional_metrics->draw_nanoseconds = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - draw_start).count());
    }
    return VOODKA_ENGINE_D3D11_STATUS_OK;
}

extern "C" uint32_t voodka_engine_d3d11_presenter_readback_v1(
    VoodkaEngineD3D11Presenter* presenter, uint8_t* pixels,
    uint64_t byte_length, uint32_t row_stride_bytes,
    int32_t* out_native_hresult) {
    if (out_native_hresult) *out_native_hresult = 0;
    if (!presenter || !presenter->context || !presenter->swap_chain)
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_STATE;
    if (!pixels || !checkedRequiredBytes(
            presenter->output_width, presenter->output_height,
            row_stride_bytes, 4, byte_length, nullptr))
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT;
    if (!presenter->frame_drawn)
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_STATE;

    ID3D11Texture2D* back_buffer = nullptr;
    HRESULT result = presenter->swap_chain->GetBuffer(
        0, __uuidof(ID3D11Texture2D),
        reinterpret_cast<void**>(&back_buffer));
    if (FAILED(result) || !back_buffer)
        return drawFailure(FAILED(result) ? result : E_FAIL,
                           out_native_hresult);

    D3D11_TEXTURE2D_DESC back_description{};
    back_buffer->GetDesc(&back_description);
    if (back_description.Width != presenter->output_width ||
        back_description.Height != presenter->output_height ||
        back_description.Format != DXGI_FORMAT_R8G8B8A8_UNORM) {
        releaseCom(back_buffer);
        if (out_native_hresult)
            *out_native_hresult = static_cast<int32_t>(E_INVALIDARG);
        return VOODKA_ENGINE_D3D11_STATUS_UNSUPPORTED_FORMAT;
    }
    if (!presenter->readback_texture) {
        D3D11_TEXTURE2D_DESC staging_description{};
        staging_description.Width = back_description.Width;
        staging_description.Height = back_description.Height;
        staging_description.MipLevels = 1;
        staging_description.ArraySize = 1;
        staging_description.Format = back_description.Format;
        staging_description.SampleDesc.Count = 1;
        staging_description.Usage = D3D11_USAGE_STAGING;
        staging_description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        result = presenter->device->CreateTexture2D(
            &staging_description, nullptr, &presenter->readback_texture);
        if (FAILED(result) || !presenter->readback_texture) {
            releaseCom(back_buffer);
            return drawFailure(FAILED(result) ? result : E_FAIL,
                               out_native_hresult);
        }
    }

    presenter->context->CopyResource(presenter->readback_texture, back_buffer);
    releaseCom(back_buffer);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    result = presenter->context->Map(presenter->readback_texture, 0,
        D3D11_MAP_READ, 0, &mapped);
    if (FAILED(result)) return drawFailure(result, out_native_hresult);
    if (!mapped.pData) {
        presenter->context->Unmap(presenter->readback_texture, 0);
        if (out_native_hresult)
            *out_native_hresult = static_cast<int32_t>(E_FAIL);
        return VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE;
    }
    const uint32_t row_bytes = presenter->output_width * 4u;
    if (mapped.RowPitch < row_bytes) {
        presenter->context->Unmap(presenter->readback_texture, 0);
        if (out_native_hresult)
            *out_native_hresult = static_cast<int32_t>(E_FAIL);
        return VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE;
    }
    for (uint32_t y = 0; y < presenter->output_height; ++y) {
        std::memcpy(pixels + static_cast<size_t>(y) * row_stride_bytes,
                    static_cast<const uint8_t*>(mapped.pData) +
                        static_cast<size_t>(y) * mapped.RowPitch,
                    row_bytes);
    }
    presenter->context->Unmap(presenter->readback_texture, 0);
    return VOODKA_ENGINE_D3D11_STATUS_OK;
}

extern "C" uint32_t voodka_engine_d3d11_presenter_present_v1(
    VoodkaEngineD3D11Presenter* presenter,
    int32_t* out_native_hresult) {
    if (out_native_hresult) *out_native_hresult = 0;
    if (!presenter || !presenter->swap_chain)
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_STATE;
    if (!presenter->frame_drawn)
        return VOODKA_ENGINE_D3D11_STATUS_INVALID_STATE;
    const HRESULT result = presenter->swap_chain->Present(0, 0);
    presenter->frame_drawn = false;
    if (out_native_hresult) *out_native_hresult = static_cast<int32_t>(result);
    return FAILED(result)
        ? VOODKA_ENGINE_D3D11_STATUS_DEVICE_FAILURE
        : VOODKA_ENGINE_D3D11_STATUS_OK;
}

extern "C" void voodka_engine_d3d11_presenter_destroy_v1(
    VoodkaEngineD3D11Presenter* presenter) {
    if (!presenter) return;
    releaseResources(presenter);
    delete presenter;
}
