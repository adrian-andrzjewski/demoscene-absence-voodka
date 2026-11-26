// Direct contract and live-output probe for the reusable Engine D3D11 presenter.

#include "engine_d3d11_presenter.h"
#include "engine_platform_settings_win32.h"

#include <windows.h>
#include <objbase.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

constexpr uint32_t kSourceStride = VK_RENDER_WIDTH + 17u;
constexpr uint32_t kRgbaStride = VK_RENDER_WIDTH * 4u + 20u;
constexpr uint32_t kReadbackPadding = 32u;
constexpr uint8_t kCanary = 0xcd;
constexpr uint8_t kReadbackCanary = 0xa7;
constexpr uint32_t kDxgiStatusOccluded = 0x087a0001u;

LRESULT CALLBACK probeWindowProc(HWND hwnd, UINT message,
                                 WPARAM wParam, LPARAM lParam) {
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

bool check(bool condition, const char* label) {
    if (condition) return true;
    std::fprintf(stderr, "engine_d3d11_presenter_probe: %s failed\n", label);
    return false;
}

bool expectStatus(uint32_t actual, uint32_t expected, const char* label) {
    if (actual == expected) return true;
    std::fprintf(stderr,
                 "engine_d3d11_presenter_probe: %s status=%u expected=%u\n",
                 label, actual, expected);
    return false;
}

uint8_t vgaTo8(uint8_t value) {
    return static_cast<uint8_t>(
        (static_cast<uint32_t>(value) * 255u + 31u) / 63u);
}

std::array<uint8_t, VK_RENDER_DAC_RGB6_PALETTE_BYTES> makePalette() {
    std::array<uint8_t, VK_RENDER_DAC_RGB6_PALETTE_BYTES> palette{};
    for (uint32_t i = 0; i < VK_RENDER_DAC_RGB6_ENTRY_COUNT; ++i) {
        palette[i * 3u + 0u] = static_cast<uint8_t>(i & 63u);
        palette[i * 3u + 1u] = static_cast<uint8_t>((i * 3u) & 63u);
        palette[i * 3u + 2u] = static_cast<uint8_t>((63u - i) & 63u);
    }
    return palette;
}

uint8_t indexAt(uint32_t x, uint32_t y) {
    return static_cast<uint8_t>((x + y * 37u) & 255u);
}

std::array<uint8_t, 4> rgbaAt(uint32_t x, uint32_t y) {
    return {
        static_cast<uint8_t>(x * 3u + y),
        static_cast<uint8_t>(x + y * 7u),
        static_cast<uint8_t>(x * 5u + y * 11u),
        static_cast<uint8_t>(x * 9u + y * 13u),
    };
}

VoodkaRenderTargetViewV1 makeTarget(const uint8_t* pixels,
                                    uint64_t byte_length,
                                    uint32_t width, uint32_t height,
                                    uint32_t row_stride, uint32_t format) {
    VoodkaRenderTargetViewV1 target{};
    target.struct_size = sizeof(target);
    target.version = VK_RENDER_TARGET_VIEW_VERSION_1;
    target.pixels = const_cast<uint8_t*>(pixels);
    target.byte_length = byte_length;
    target.width = width;
    target.height = height;
    target.row_stride_bytes = row_stride;
    target.format = format;
    return target;
}

VoodkaRenderPaletteViewV1 makePaletteView(
    const std::array<uint8_t, VK_RENDER_DAC_RGB6_PALETTE_BYTES>& palette) {
    VoodkaRenderPaletteViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_RENDER_PALETTE_VIEW_VERSION_1;
    view.entries = palette.data();
    view.byte_length = palette.size();
    view.entry_count = VK_RENDER_DAC_RGB6_ENTRY_COUNT;
    view.format = VK_RENDER_PALETTE_FORMAT_DAC_RGB6;
    return view;
}

bool rejectInvalidContracts(HWND hwnd,
                            VoodkaEngineD3D11Presenter* presenter,
                            const VoodkaRenderTargetViewV1& indexed_target,
                            const VoodkaRenderPaletteViewV1& palette,
                            const VoodkaRenderTargetViewV1& rgba_target,
                            uint32_t output_width, uint32_t output_height) {
    bool passed = true;
    auto expect = [&passed](uint32_t actual, uint32_t expected,
                            const char* label) {
        passed = expectStatus(actual, expected, label) && passed;
    };

    VoodkaEngineD3D11Presenter* rejected =
        reinterpret_cast<VoodkaEngineD3D11Presenter*>(uintptr_t{1});
    int32_t native_hresult = 0;
    expect(voodka_engine_d3d11_presenter_create_v1(
               nullptr, output_width, output_height, &rejected, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject null HWND");
    passed = rejected == nullptr && passed;
    rejected = reinterpret_cast<VoodkaEngineD3D11Presenter*>(uintptr_t{1});
    expect(voodka_engine_d3d11_presenter_create_v1(
               nullptr, 0, output_height, &rejected, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject invalid create dimensions");
    passed = rejected == nullptr && passed;
    expect(voodka_engine_d3d11_presenter_create_v1(
               nullptr, output_width, output_height, nullptr, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject null create output");
    expect(voodka_engine_d3d11_presenter_create_v1(
               hwnd, 16385u, VK_RENDER_HEIGHT, &rejected, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject oversized create dimensions");
    passed = rejected == nullptr && passed;
    passed = voodka_engine_d3d11_presenter_supports_rgba_v1(nullptr) == 0 &&
             passed;

    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, nullptr, &palette, nullptr, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject null indexed view");

    VoodkaRenderTargetViewV1 invalid_target = indexed_target;
    --invalid_target.struct_size;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &invalid_target, &palette, nullptr, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject indexed structure size");
    invalid_target = indexed_target;
    ++invalid_target.version;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &invalid_target, &palette, nullptr, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject indexed version");
    invalid_target = indexed_target;
    invalid_target.pixels = nullptr;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &invalid_target, &palette, nullptr, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject null indexed pixels");
    invalid_target = indexed_target;
    invalid_target.row_stride_bytes = VK_RENDER_WIDTH - 1u;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &invalid_target, &palette, nullptr, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject short indexed stride");
    invalid_target = indexed_target;
    --invalid_target.byte_length;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &invalid_target, &palette, nullptr, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject short indexed buffer");
    invalid_target = indexed_target;
    invalid_target.format = VK_RENDER_PIXEL_FORMAT_RGBA8_SRGB;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &invalid_target, &palette, nullptr, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_UNSUPPORTED_FORMAT,
           "reject indexed format mismatch");
    invalid_target = indexed_target;
    invalid_target.width = 16385u;
    invalid_target.row_stride_bytes = invalid_target.width;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &invalid_target, &palette, nullptr, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_UNSUPPORTED_FORMAT,
           "reject oversized indexed target");
    invalid_target = indexed_target;
    invalid_target.reserved = 1;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &invalid_target, &palette, nullptr, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject indexed reserved field");
    invalid_target = indexed_target;
    invalid_target.flags = 2;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &invalid_target, &palette, nullptr, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject indexed flags");

    VoodkaRenderPaletteViewV1 invalid_palette = palette;
    --invalid_palette.struct_size;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &indexed_target, &invalid_palette, nullptr,
               &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject palette structure size");
    invalid_palette = palette;
    ++invalid_palette.version;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &indexed_target, &invalid_palette, nullptr,
               &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject palette version");
    invalid_palette = palette;
    invalid_palette.byte_length--;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &indexed_target, &invalid_palette, nullptr,
               &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject short palette");
    invalid_palette = palette;
    invalid_palette.format = VK_RENDER_PALETTE_FORMAT_RGB8;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &indexed_target, &invalid_palette, nullptr,
               &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_UNSUPPORTED_FORMAT,
           "reject palette format mismatch");
    invalid_palette = palette;
    invalid_palette.entry_count--;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &indexed_target, &invalid_palette, nullptr,
               &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject palette entry count");
    invalid_palette = palette;
    invalid_palette.flags = 1;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &indexed_target, &invalid_palette, nullptr,
               &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject palette flags");
    invalid_palette = palette;
    invalid_palette.reserved = 1;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &indexed_target, &invalid_palette, nullptr,
               &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject palette reserved field");
    std::array<uint8_t, VK_RENDER_DAC_RGB6_PALETTE_BYTES> bad_palette{};
    bad_palette[0] = 64;
    invalid_palette = makePaletteView(bad_palette);
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &indexed_target, &invalid_palette, nullptr,
               &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject non-RGB6 channel");

    VoodkaEngineD3D11PresentationMetricsV1 invalid_metrics{};
    invalid_metrics.struct_size = sizeof(invalid_metrics) - 1u;
    invalid_metrics.version = VOODKA_ENGINE_D3D11_METRICS_VERSION_1;
    expect(voodka_engine_d3d11_presenter_draw_indexed_v1(
               presenter, &indexed_target, &palette, &invalid_metrics,
               &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject short metrics record");
    invalid_metrics.struct_size = sizeof(invalid_metrics);
    ++invalid_metrics.version;
    expect(voodka_engine_d3d11_presenter_draw_rgba_v1(
               presenter, &rgba_target, &invalid_metrics, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
           "reject metrics version");

    std::vector<uint8_t> output(
        static_cast<size_t>(output_width) * output_height * 4u, kReadbackCanary);
    expect(voodka_engine_d3d11_presenter_readback_v1(
               presenter, output.data(), output.size(), output_width * 4u,
               &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_STATE,
           "reject readback before draw");
    expect(voodka_engine_d3d11_presenter_present_v1(presenter, &native_hresult),
           VOODKA_ENGINE_D3D11_STATUS_INVALID_STATE,
           "reject present before draw");

    return passed;
}

template <typename ExpectedPixel>
bool readbackMatches(VoodkaEngineD3D11Presenter* presenter,
                     uint32_t output_width, uint32_t output_height,
                     ExpectedPixel expected_pixel, const char* label,
                     bool bilinear_filter = false) {
    const uint32_t row_stride = output_width * 4u + kReadbackPadding;
    const uint64_t byte_length =
        static_cast<uint64_t>(output_height - 1u) * row_stride +
        output_width * 4u;
    const uint64_t allocated_bytes =
        static_cast<uint64_t>(row_stride) * output_height;
    std::vector<uint8_t> output(static_cast<size_t>(allocated_bytes),
                                kReadbackCanary);
    int32_t native_hresult = 0;

    if (!expectStatus(voodka_engine_d3d11_presenter_readback_v1(
                          presenter, output.data(), byte_length,
                          output_width * 4u - 1u, &native_hresult),
                      VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
                      "reject short readback stride") ||
        !expectStatus(voodka_engine_d3d11_presenter_readback_v1(
                          presenter, output.data(), byte_length - 1u,
                          row_stride, &native_hresult),
                      VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
                      "reject short readback buffer") ||
        !expectStatus(voodka_engine_d3d11_presenter_readback_v1(
                          presenter, output.data(), allocated_bytes, row_stride,
                          &native_hresult),
                      VOODKA_ENGINE_D3D11_STATUS_OK,
                      "read back rendered frame"))
        return false;

    int32_t viewport_x = 0;
    int32_t viewport_y = 0;
    int32_t viewport_width = 0;
    int32_t viewport_height = 0;
    if (!vk_engine_win32_presentation_viewport_v1(
            VK_RENDER_WIDTH, VK_RENDER_HEIGHT,
            static_cast<int32_t>(output_width),
            static_cast<int32_t>(output_height),
            &viewport_x, &viewport_y, &viewport_width, &viewport_height))
        return false;
    size_t mismatches = 0;
    size_t padding_mismatches = 0;
    size_t reported_mismatches = 0;
    for (uint32_t y = 0; y < output_height; ++y) {
        for (uint32_t x = 0; x < output_width; ++x) {
            const bool in_content =
                x >= static_cast<uint32_t>(viewport_x) &&
                x < static_cast<uint32_t>(viewport_x + viewport_width) &&
                y >= static_cast<uint32_t>(viewport_y) &&
                y < static_cast<uint32_t>(viewport_y + viewport_height);
            std::array<uint8_t, 4> expected = {0, 0, 0, 255};
            if (in_content) {
                if (bilinear_filter) {
                    const double source_x =
                        (static_cast<double>(static_cast<int32_t>(x) - viewport_x) + 0.5) *
                            VK_RENDER_WIDTH / viewport_width - 0.5;
                    const double source_y =
                        (static_cast<double>(static_cast<int32_t>(y) - viewport_y) + 0.5) *
                            VK_RENDER_HEIGHT / viewport_height - 0.5;
                    const int32_t x0 = static_cast<int32_t>(std::floor(source_x));
                    const int32_t y0 = static_cast<int32_t>(std::floor(source_y));
                    const double fx = source_x - x0;
                    const double fy = source_y - y0;
                    const auto sample = [&expected_pixel](int32_t sx, int32_t sy) {
                        if (sx < 0) sx = 0;
                        if (sy < 0) sy = 0;
                        if (sx >= static_cast<int32_t>(VK_RENDER_WIDTH))
                            sx = VK_RENDER_WIDTH - 1;
                        if (sy >= static_cast<int32_t>(VK_RENDER_HEIGHT))
                            sy = VK_RENDER_HEIGHT - 1;
                        return expected_pixel(static_cast<uint32_t>(sx),
                                              static_cast<uint32_t>(sy));
                    };
                    const auto p00 = sample(x0, y0);
                    const auto p10 = sample(x0 + 1, y0);
                    const auto p01 = sample(x0, y0 + 1);
                    const auto p11 = sample(x0 + 1, y0 + 1);
                    for (uint32_t channel = 0; channel < 4; ++channel) {
                        const double top = p00[channel] * (1.0 - fx) +
                                           p10[channel] * fx;
                        const double bottom = p01[channel] * (1.0 - fx) +
                                              p11[channel] * fx;
                        expected[channel] = static_cast<uint8_t>(
                            top * (1.0 - fy) + bottom * fy + 0.5);
                    }
                } else {
                    const uint32_t source_x = static_cast<uint32_t>(
                        (static_cast<uint64_t>(static_cast<int32_t>(x) - viewport_x) *
                         VK_RENDER_WIDTH) / viewport_width);
                    const uint32_t source_y = static_cast<uint32_t>(
                        (static_cast<uint64_t>(static_cast<int32_t>(y) - viewport_y) *
                         VK_RENDER_HEIGHT) / viewport_height);
                    expected = expected_pixel(source_x, source_y);
                }
            }
            const size_t pixel = static_cast<size_t>(y) * row_stride + x * 4u;
            for (uint32_t channel = 0; channel < 4; ++channel) {
                const int difference = static_cast<int>(output[pixel + channel]) -
                                       static_cast<int>(expected[channel]);
                const int absolute_difference = difference < 0
                    ? -difference : difference;
                // D3D11 linear filtering may quantize the interpolation
                // fraction in hardware. Allow two 8-bit levels for that
                // documented precision freedom; point scaling stays exact.
                if (absolute_difference > (bilinear_filter ? 2 : 0)) {
                    ++mismatches;
                    if (reported_mismatches++ < 6)
                        std::fprintf(stderr,
                            "  mismatch at %u,%u channel %u actual=%u expected=%u\n",
                            x, y, channel, output[pixel + channel],
                            expected[channel]);
                }
            }
        }
        for (uint32_t byte = output_width * 4u; byte < row_stride; ++byte) {
            const size_t offset = static_cast<size_t>(y) * row_stride + byte;
            padding_mismatches += output[offset] != kReadbackCanary;
        }
    }
    if (mismatches != 0 || padding_mismatches != 0) {
        std::fprintf(stderr,
                     "engine_d3d11_presenter_probe: %s mismatches=%zu "
                     "padding=%zu\n",
                     label, mismatches, padding_mismatches);
        return false;
    }
    return true;
}

bool runCase(const wchar_t* class_name, HINSTANCE instance,
             uint32_t output_width, uint32_t output_height,
             const std::array<uint8_t, VK_RENDER_DAC_RGB6_PALETTE_BYTES>& palette,
             const EngineWin32PlatformSettingsV1& platform_settings) {
    if (!vk_engine_win32_platform_settings_set_v1(&platform_settings)) {
        std::fprintf(stderr,
                     "engine_d3d11_presenter_probe: invalid presentation settings\n");
        return false;
    }
    const bool bilinear_filter =
        platform_settings.filter == ENGINE_WIN32_FILTER_BILINEAR_V1;
    HWND hwnd = CreateWindowExW(
        0, class_name, L"VOODKA Engine D3D11 presenter probe", WS_POPUP,
        0, 0, static_cast<int>(output_width), static_cast<int>(output_height),
        nullptr, nullptr, instance, nullptr);
    if (!hwnd) {
        std::fprintf(stderr,
                     "engine_d3d11_presenter_probe: CreateWindowExW failed: %lu\n",
                     GetLastError());
        return false;
    }

    VoodkaEngineD3D11Presenter* presenter = nullptr;
    int32_t native_hresult = 0;
    uint32_t status = voodka_engine_d3d11_presenter_create_v1(
        hwnd, output_width, output_height, &presenter, &native_hresult);
    bool passed = expectStatus(status, VOODKA_ENGINE_D3D11_STATUS_OK,
                               "create D3D11 presenter") && presenter;
    if (!passed) {
        std::fprintf(stderr,
                     "engine_d3d11_presenter_probe: create HRESULT=%08x\n",
                     static_cast<uint32_t>(native_hresult));
        voodka_engine_d3d11_presenter_destroy_v1(presenter);
        DestroyWindow(hwnd);
        return false;
    }

    const uint64_t index_bytes =
        static_cast<uint64_t>(VK_RENDER_HEIGHT - 1u) * kSourceStride +
        VK_RENDER_WIDTH;
    std::vector<uint8_t> indexed_source(static_cast<size_t>(index_bytes),
                                        kCanary);
    for (uint32_t y = 0; y < VK_RENDER_HEIGHT; ++y) {
        for (uint32_t x = 0; x < VK_RENDER_WIDTH; ++x) {
            indexed_source[static_cast<size_t>(y) * kSourceStride + x] =
                indexAt(x, y);
        }
    }
    const auto palette_view = makePaletteView(palette);
    const auto indexed_target = makeTarget(
        indexed_source.data(), index_bytes, VK_RENDER_WIDTH, VK_RENDER_HEIGHT,
        kSourceStride, VK_RENDER_PIXEL_FORMAT_INDEX8);

    const uint64_t rgba_bytes =
        static_cast<uint64_t>(VK_RENDER_HEIGHT - 1u) * kRgbaStride +
        VK_RENDER_WIDTH * 4u;
    std::vector<uint8_t> rgba_source(static_cast<size_t>(rgba_bytes), kCanary);
    for (uint32_t y = 0; y < VK_RENDER_HEIGHT; ++y) {
        for (uint32_t x = 0; x < VK_RENDER_WIDTH; ++x) {
            const auto pixel = rgbaAt(x, y);
            const size_t offset = static_cast<size_t>(y) * kRgbaStride + x * 4u;
            for (uint32_t channel = 0; channel < 4; ++channel)
                rgba_source[offset + channel] = pixel[channel];
        }
    }
    const auto rgba_target = makeTarget(
        rgba_source.data(), rgba_bytes, VK_RENDER_WIDTH, VK_RENDER_HEIGHT,
        kRgbaStride, VK_RENDER_PIXEL_FORMAT_RGBA8_SRGB);

    passed = rejectInvalidContracts(hwnd, presenter, indexed_target, palette_view,
                                    rgba_target, output_width, output_height) &&
             passed;
    const bool rgba_supported =
        voodka_engine_d3d11_presenter_supports_rgba_v1(presenter) == 1u;
    passed = check(rgba_supported, "optional RGBA path available") && passed;

    VoodkaEngineD3D11PresentationMetricsV1 metrics{};
    metrics.struct_size = sizeof(metrics);
    metrics.version = VOODKA_ENGINE_D3D11_METRICS_VERSION_1;
    status = voodka_engine_d3d11_presenter_draw_indexed_v1(
        presenter, &indexed_target, &palette_view, &metrics, &native_hresult);
    passed = expectStatus(status, VOODKA_ENGINE_D3D11_STATUS_OK,
                          "draw indexed padded source") && passed;
    if (status == VOODKA_ENGINE_D3D11_STATUS_OK) {
        passed = readbackMatches(
                     presenter, output_width, output_height,
                     [&palette](uint32_t x, uint32_t y) {
                         const uint32_t index = indexAt(x, y);
                         const uint32_t offset = index * 3u;
                         return std::array<uint8_t, 4>{
                             vgaTo8(palette[offset + 0u]),
                             vgaTo8(palette[offset + 1u]),
                             vgaTo8(palette[offset + 2u]), 255};
                     },
                      "indexed palette/scaling/black-bar readback",
                      bilinear_filter) && passed;
        const uint32_t present_status =
            voodka_engine_d3d11_presenter_present_v1(presenter,
                                                      &native_hresult);
        passed = expectStatus(present_status, VOODKA_ENGINE_D3D11_STATUS_OK,
                              "present indexed frame") && passed;
        passed = expectStatus(voodka_engine_d3d11_presenter_present_v1(
                                  presenter, &native_hresult),
                              VOODKA_ENGINE_D3D11_STATUS_INVALID_STATE,
                              "reject duplicate present") && passed;
    }

    if (rgba_supported) {
        metrics.upload_nanoseconds = 0;
        metrics.draw_nanoseconds = 0;
        status = voodka_engine_d3d11_presenter_draw_rgba_v1(
            presenter, &rgba_target, &metrics, &native_hresult);
        passed = expectStatus(status, VOODKA_ENGINE_D3D11_STATUS_OK,
                              "draw RGBA padded source") && passed;
        if (status == VOODKA_ENGINE_D3D11_STATUS_OK) {
            passed = readbackMatches(
                         presenter, output_width, output_height, rgbaAt,
                         "RGBA scaling/black-bar readback",
                         bilinear_filter) && passed;
            const uint32_t present_status =
                voodka_engine_d3d11_presenter_present_v1(
                    presenter, &native_hresult);
            passed = expectStatus(present_status,
                                  VOODKA_ENGINE_D3D11_STATUS_OK,
                                  "present RGBA frame") && passed;
        }

        VoodkaRenderTargetViewV1 failed_rgba = rgba_target;
        --failed_rgba.byte_length;
        status = voodka_engine_d3d11_presenter_draw_rgba_v1(
            presenter, &failed_rgba, nullptr, &native_hresult);
        passed = expectStatus(status,
                              VOODKA_ENGINE_D3D11_STATUS_INVALID_ARGUMENT,
                              "reject invalid RGBA upload") && passed;
        status = voodka_engine_d3d11_presenter_draw_indexed_v1(
            presenter, &indexed_target, &palette_view, nullptr,
            &native_hresult);
        passed = expectStatus(status, VOODKA_ENGINE_D3D11_STATUS_OK,
                              "indexed fallback after RGBA failure") && passed;
        if (status == VOODKA_ENGINE_D3D11_STATUS_OK) {
            passed = readbackMatches(
                         presenter, output_width, output_height,
                         [&palette](uint32_t x, uint32_t y) {
                             const uint32_t offset = indexAt(x, y) * 3u;
                             return std::array<uint8_t, 4>{
                                 vgaTo8(palette[offset + 0u]),
                                 vgaTo8(palette[offset + 1u]),
                                 vgaTo8(palette[offset + 2u]), 255};
                         },
                          "indexed fallback readback",
                          bilinear_filter) && passed;
            passed = expectStatus(voodka_engine_d3d11_presenter_present_v1(
                                      presenter, &native_hresult),
                                  VOODKA_ENGINE_D3D11_STATUS_OK,
                                  "present indexed fallback") && passed;
        }
    }

    status = voodka_engine_d3d11_presenter_present_v1(presenter,
                                                      &native_hresult);
    passed = expectStatus(status, VOODKA_ENGINE_D3D11_STATUS_INVALID_STATE,
                          "reject present without pending frame") && passed;
    voodka_engine_d3d11_presenter_destroy_v1(presenter);
    DestroyWindow(hwnd);
    std::printf("engine_d3d11_presenter_case %ux%u filter=%s rgba=%s status=%s\n",
                output_width, output_height,
                bilinear_filter ? "bilinear" : "nearest",
                rgba_supported ? "available" : "unavailable",
                passed ? "PASS" : "FAIL");
    return passed;
}

} // namespace

int main() {
    const wchar_t* class_name = L"VOODKA_ENGINE_D3D11_PRESENTER_PROBE";
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW window_class{};
    window_class.lpfnWndProc = probeWindowProc;
    window_class.hInstance = instance;
    window_class.lpszClassName = class_name;
    if (!RegisterClassW(&window_class)) {
        std::fprintf(stderr,
                     "engine_d3d11_presenter_probe: RegisterClassW failed: %lu\n",
                     GetLastError());
        return 1;
    }

    const HRESULT com_result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(com_result)) {
        std::fprintf(stderr,
                     "engine_d3d11_presenter_probe: CoInitializeEx failed: %08x\n",
                     static_cast<uint32_t>(com_result));
        UnregisterClassW(class_name, instance);
        return 1;
    }

    const auto palette = makePalette();
    EngineWin32PlatformSettingsV1 settings{};
    settings.struct_size = sizeof(settings);
    settings.abi_version = ENGINE_WIN32_PLATFORM_SETTINGS_ABI_VERSION_1;
    settings.flags = ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1;
    settings.scale_mode = ENGINE_WIN32_SCALE_INTEGER_V1;
    settings.filter = ENGINE_WIN32_FILTER_NEAREST_V1;
    settings.pixel_aspect = ENGINE_WIN32_PIXEL_ASPECT_SQUARE_V1;
    settings.display_mode = ENGINE_WIN32_DISPLAY_WINDOWED_V1;
    settings.display_width = 640;
    settings.display_height = 400;
    const bool case_640 = runCase(class_name, instance, 640, 400, palette,
                                  settings);
    settings.display_width = 1920;
    settings.display_height = 1080;
    const bool case_1920 = runCase(class_name, instance, 1920, 1080, palette,
                                   settings);
    settings.scale_mode = ENGINE_WIN32_SCALE_ASPECT_FIT_V1;
    settings.filter = ENGINE_WIN32_FILTER_BILINEAR_V1;
    settings.pixel_aspect = ENGINE_WIN32_PIXEL_ASPECT_DOS_VGA_V1;
    const bool case_bilinear = runCase(
        class_name, instance, 1920, 1080, palette, settings);

    CoUninitialize();
    UnregisterClassW(class_name, instance);
    return case_640 && case_1920 && case_bilinear ? 0 : 1;
}
