// d3d11_asm_present_probe.cpp - host-side differential test for the complete
// assembly presenter. HWND creation and COM apartment setup are the only
// platform operations owned by this validation host.

#include <windows.h>
#include <objbase.h>
#include "render_state.h"
#include "engine_indexed_presenter.h"
#include "engine_platform_settings_win32.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

extern "C" uint32_t asm_present_init(HWND hwnd, uint32_t width, uint32_t height);
extern "C" uint32_t asm_present_readback(uint8_t* out, uint32_t capacity);
extern "C" int32_t asm_present_present(void);
extern "C" void asm_present_shutdown(void);

static LRESULT CALLBACK probeWindowProc(HWND hwnd, UINT message,
                                        WPARAM wParam, LPARAM lParam) {
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

static uint8_t vgaTo8(uint8_t value) {
    return static_cast<uint8_t>(
        (static_cast<unsigned>(value & 63u) * 255u + 31u) / 63u);
}

static std::array<uint8_t, 4> paletteColorAt(
    int32_t x, int32_t y, const std::vector<uint8_t>& palette) {
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= static_cast<int32_t>(VK_RENDER_WIDTH)) x = VK_RENDER_WIDTH - 1;
    if (y >= static_cast<int32_t>(VK_RENDER_HEIGHT)) y = VK_RENDER_HEIGHT - 1;
    const uint32_t index = static_cast<uint32_t>(((x / 80) + (y / 50) * 2) & 7);
    const uint8_t* rgb = &palette[index * 3u];
    return {vgaTo8(rgb[0]), vgaTo8(rgb[1]), vgaTo8(rgb[2]), 255};
}

int main() {
    constexpr uint32_t kLogicWidth = VK_RENDER_WIDTH;
    constexpr uint32_t kLogicHeight = VK_RENDER_HEIGHT;
    constexpr uint32_t kSourceStride = VK_RENDER_WIDTH + 16;
    constexpr uint32_t kDxgiStatusOccluded = 0x087A0001u;

    const wchar_t* className = L"VOODKA_D3D11_ASM_PRESENTER_PROBE";
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.lpfnWndProc = probeWindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = className;
    if (!RegisterClassW(&wc)) {
        std::fprintf(stderr, "RegisterClassW failed: %lu\n", GetLastError());
        return 1;
    }

    const HRESULT comHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool comInitialized = SUCCEEDED(comHr);

    std::vector<uint8_t> source(
        static_cast<size_t>(kLogicHeight - 1) * kSourceStride + kLogicWidth,
        0xcd);
    std::vector<uint8_t> palette(VK_RENDER_DAC_RGB6_PALETTE_BYTES);
    for (uint32_t i = 0; i < VK_RENDER_DAC_RGB6_ENTRY_COUNT; ++i) {
        palette[i * 3 + 0] = static_cast<uint8_t>(i & 63u);
        palette[i * 3 + 1] = static_cast<uint8_t>((i * 3u) & 63u);
        palette[i * 3 + 2] = static_cast<uint8_t>((63u - i) & 63u);
    }
    for (uint32_t y = 0; y < kLogicHeight; ++y) {
        for (uint32_t x = 0; x < kLogicWidth; ++x) {
            source[static_cast<size_t>(y) * kSourceStride + x] =
                static_cast<uint8_t>(((x / 80u) + (y / 50u) * 2u) & 7u);
        }
    }

    VoodkaRenderTargetViewV1 target{};
    target.struct_size = sizeof(target);
    target.version = VK_RENDER_TARGET_VIEW_VERSION_1;
    target.pixels = source.data();
    target.byte_length = source.size();
    target.width = kLogicWidth;
    target.height = kLogicHeight;
    target.row_stride_bytes = kSourceStride;
    target.format = VK_RENDER_PIXEL_FORMAT_INDEX8;

    VoodkaRenderPaletteViewV1 paletteView{};
    paletteView.struct_size = sizeof(paletteView);
    paletteView.version = VK_RENDER_PALETTE_VIEW_VERSION_1;
    paletteView.entries = palette.data();
    paletteView.byte_length = palette.size();
    paletteView.entry_count = VK_RENDER_DAC_RGB6_ENTRY_COUNT;
    paletteView.format = VK_RENDER_PALETTE_FORMAT_DAC_RGB6;

    struct Case {
        uint32_t width;
        uint32_t height;
        uint32_t scale_mode;
        uint32_t filter;
        uint32_t pixel_aspect;
    };
    const Case cases[] = {
        {640, 400, ENGINE_WIN32_SCALE_INTEGER_V1,
         ENGINE_WIN32_FILTER_NEAREST_V1,
         ENGINE_WIN32_PIXEL_ASPECT_SQUARE_V1},
        {1920, 1080, ENGINE_WIN32_SCALE_INTEGER_V1,
         ENGINE_WIN32_FILTER_NEAREST_V1,
         ENGINE_WIN32_PIXEL_ASPECT_SQUARE_V1},
        {1920, 1080, ENGINE_WIN32_SCALE_ASPECT_FIT_V1,
         ENGINE_WIN32_FILTER_BILINEAR_V1,
         ENGINE_WIN32_PIXEL_ASPECT_DOS_VGA_V1},
    };
    EngineWin32PlatformSettingsV1 platformSettings{};
    platformSettings.struct_size = sizeof(platformSettings);
    platformSettings.abi_version =
        ENGINE_WIN32_PLATFORM_SETTINGS_ABI_VERSION_1;
    platformSettings.flags = ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1;
    platformSettings.display_mode = ENGINE_WIN32_DISPLAY_WINDOWED_V1;
    size_t totalMismatches = 0;
    bool allPassed = true;
    uint32_t lastInit = 1;
    uint32_t lastDraw = 1;
    uint32_t lastReadback = 1;
    uint32_t lastPresent = 0xffffffffu;

    for (const Case test : cases) {
        platformSettings.scale_mode = test.scale_mode;
        platformSettings.filter = test.filter;
        platformSettings.pixel_aspect = test.pixel_aspect;
        platformSettings.display_width = test.width;
        platformSettings.display_height = test.height;
        if (!vk_engine_win32_platform_settings_set_v1(&platformSettings)) {
            std::fprintf(stderr,
                         "unable to apply assembly presenter probe settings\n");
            allPassed = false;
            continue;
        }

        HWND hwnd = CreateWindowExW(0, className,
                                    L"VOODKA assembly presenter probe",
                                    WS_POPUP, 0, 0,
                                    static_cast<int>(test.width),
                                    static_cast<int>(test.height),
                                    nullptr, nullptr, instance, nullptr);
        if (!hwnd) {
            std::fprintf(stderr, "CreateWindowExW failed: %lu\n", GetLastError());
            allPassed = false;
            continue;
        }

        const uint32_t init = asm_present_init(hwnd, test.width, test.height);
        uint32_t draw = 1;
        uint32_t readback = 1;
        int32_t present = -1;
        size_t mismatches = 0;
        std::vector<uint8_t> gpu(static_cast<size_t>(test.width) *
                                 test.height * 4u);

        if (init == 0) {
            VoodkaRenderTargetViewV1 invalidTarget = target;
            invalidTarget.row_stride_bytes = kLogicWidth - 1;
            const bool rejectsNull =
                voodka_engine_present_indexed_v1(nullptr, &paletteView) != 0;
            const bool rejectsShortStride =
                voodka_engine_present_indexed_v1(&invalidTarget, &paletteView) != 0;
            invalidTarget = target;
            invalidTarget.byte_length =
                static_cast<uint64_t>(kLogicHeight - 1) * kSourceStride +
                kLogicWidth - 1;
            const bool rejectsShortBuffer =
                voodka_engine_present_indexed_v1(&invalidTarget, &paletteView) != 0;
            VoodkaRenderPaletteViewV1 invalidPalette = paletteView;
            invalidPalette.format = VK_RENDER_PALETTE_FORMAT_RGB8;
            const bool rejectsPaletteFormat =
                voodka_engine_present_indexed_v1(&target, &invalidPalette) != 0;
            invalidPalette = paletteView;
            invalidPalette.byte_length = palette.size() - 1;
            const bool rejectsShortPalette =
                voodka_engine_present_indexed_v1(&target, &invalidPalette) != 0;
            palette[0] = 64;
            const bool rejectsNonSixBitChannel =
                voodka_engine_present_indexed_v1(&target, &paletteView) != 0;
            palette[0] = 0;
            const bool invalidViewsRejected = rejectsNull && rejectsShortStride &&
                rejectsShortBuffer && rejectsPaletteFormat &&
                rejectsShortPalette && rejectsNonSixBitChannel;
            draw = invalidViewsRejected
                ? voodka_engine_present_indexed_v1(&target, &paletteView)
                : 1u;
            if (draw == 0)
                readback = asm_present_readback(
                    gpu.data(), static_cast<uint32_t>(gpu.size()));

            int32_t viewportX = 0;
            int32_t viewportY = 0;
            int32_t viewportWidth = 0;
            int32_t viewportHeight = 0;
            const bool layoutValid =
                vk_engine_win32_presentation_viewport_v1(
                    kLogicWidth, kLogicHeight,
                    static_cast<int32_t>(test.width),
                    static_cast<int32_t>(test.height),
                    &viewportX, &viewportY, &viewportWidth,
                    &viewportHeight) != 0;
            if (!layoutValid) ++mismatches;

            if (readback == 0 && layoutValid) {
                for (uint32_t y = 0; y < test.height; ++y) {
                    for (uint32_t x = 0; x < test.width; ++x) {
                        const bool inContent =
                            x >= static_cast<uint32_t>(viewportX) &&
                            x < static_cast<uint32_t>(viewportX + viewportWidth) &&
                            y >= static_cast<uint32_t>(viewportY) &&
                            y < static_cast<uint32_t>(viewportY + viewportHeight);
                        uint8_t expected[4] = {0, 0, 0, 255};
                        if (inContent) {
                            if (test.filter == ENGINE_WIN32_FILTER_BILINEAR_V1) {
                                const double sx =
                                    (static_cast<double>(
                                         static_cast<int32_t>(x) - viewportX) + 0.5) *
                                        kLogicWidth / viewportWidth - 0.5;
                                const double sy =
                                    (static_cast<double>(
                                         static_cast<int32_t>(y) - viewportY) + 0.5) *
                                        kLogicHeight / viewportHeight - 0.5;
                                const int32_t x0 = static_cast<int32_t>(std::floor(sx));
                                const int32_t y0 = static_cast<int32_t>(std::floor(sy));
                                const double fx = sx - x0;
                                const double fy = sy - y0;
                                const auto p00 = paletteColorAt(x0, y0, palette);
                                const auto p10 = paletteColorAt(x0 + 1, y0, palette);
                                const auto p01 = paletteColorAt(x0, y0 + 1, palette);
                                const auto p11 = paletteColorAt(x0 + 1, y0 + 1, palette);
                                for (uint32_t channel = 0; channel < 4; ++channel) {
                                    const double top = p00[channel] * (1.0 - fx) +
                                                       p10[channel] * fx;
                                    const double bottom = p01[channel] * (1.0 - fx) +
                                                          p11[channel] * fx;
                                    expected[channel] = static_cast<uint8_t>(
                                        top * (1.0 - fy) + bottom * fy + 0.5);
                                }
                            } else {
                                const uint32_t sx = static_cast<uint32_t>(
                                    (static_cast<uint64_t>(
                                         static_cast<int32_t>(x) - viewportX) *
                                     kLogicWidth) / viewportWidth);
                                const uint32_t sy = static_cast<uint32_t>(
                                    (static_cast<uint64_t>(
                                         static_cast<int32_t>(y) - viewportY) *
                                     kLogicHeight) / viewportHeight);
                                const auto color = paletteColorAt(
                                    static_cast<int32_t>(sx),
                                    static_cast<int32_t>(sy), palette);
                                for (uint32_t channel = 0; channel < 4; ++channel)
                                    expected[channel] = color[channel];
                            }
                        }
                        const size_t pixel =
                            (static_cast<size_t>(y) * test.width + x) * 4u;
                        for (uint32_t c = 0; c < 4; ++c) {
                            const int difference =
                                static_cast<int>(gpu[pixel + c]) - expected[c];
                            const int absolute_difference = difference < 0
                                ? -difference : difference;
                            mismatches += absolute_difference >
                                (test.filter == ENGINE_WIN32_FILTER_BILINEAR_V1
                                     ? 1 : 0);
                        }
                    }
                }
            }
            present = asm_present_present();
        }

        asm_present_shutdown();
        DestroyWindow(hwnd);

        const uint32_t presentBits = static_cast<uint32_t>(present);
        const bool presentOk = presentBits == 0 ||
                               presentBits == kDxgiStatusOccluded;
        allPassed &= init == 0 && draw == 0 && readback == 0 && presentOk &&
                     mismatches == 0;
        totalMismatches += mismatches;
        lastInit = init;
        lastDraw = draw;
        lastReadback = readback;
        lastPresent = presentBits;
        std::printf("asm_present_case %ux%u filter=%s init=%u draw=%u readback=%u "
                    "present=%08X mismatches=%zu\n",
                    test.width, test.height,
                    test.filter == ENGINE_WIN32_FILTER_BILINEAR_V1
                        ? "bilinear" : "nearest",
                    init, draw, readback,
                    presentBits, mismatches);
    }

    if (comInitialized)
        CoUninitialize();
    UnregisterClassW(className, instance);
    std::printf("asm_present_probe total_mismatches=%zu last=%u/%u/%u/%08X\n",
                totalMismatches, lastInit, lastDraw, lastReadback, lastPresent);
    return allPassed ? 0 : 1;
}
