// Demo.Reference presentation policy and recording coordinator.
//
// The NASM core renders into an 8-bit indexed framebuffer supplied through the
// Demo compatibility surface and calls setPalette(r,g,b) when the VGA palette
// changes. The Engine presenter owns its D3D11 resources; this coordinator
// keeps route selection, Demo frame/palette policy, diagnostics and recording.

#include "platform_abi.h"
#include "demo_compatibility_abi.h"
#include "timeline_api.h"
#include "presentation_layout.h"
#include "render_state.h"
#include "engine_d3d11_presenter.h"
#include "engine_indexed_presenter.h"
#if defined(VOODKA_REFERENCE_BUILD)
#include "enhanced_renderer.h"
#endif
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace vk {

namespace {
constexpr uint8_t kDacRgb6MaximumValue = 63;
VoodkaEngineD3D11Presenter* g_enginePresenter = nullptr;
uint32_t g_outputWidth = 0;
uint32_t g_outputHeight = 0;

// platform-side copy of the 256-entry palette (fades update it constantly)
uint8_t g_pal[768] = {};
bool g_asmPresenter = false;
#if defined(VOODKA_REFERENCE_BUILD)
uint64_t g_enhancedGeometryPresentFrames = 0;
uint64_t g_enhancedCompatibilityPresentFrames = 0;
uint64_t g_enhancedFallbackPresentFrames = 0;
#endif

extern "C" uint32_t asm_present_init(void* hwnd, uint32_t width, uint32_t height);
extern "C" uint32_t asm_present_readback(uint8_t* out, uint32_t capacity);
extern "C" int32_t asm_present_present(void);
extern "C" void asm_present_shutdown(void);
}

void shutdownPresent();

void setAssemblyPresenter(bool enabled) {
    // This is intentionally a pre-init selection. Switching providers while
    // live would leave two independent presentation lifetimes active.
    g_asmPresenter = enabled;
    logPrint("[d3d] presenter=%s\n", enabled ? "native x64 assembly" : "C++ reference");
}

bool initPresent(void* hwnd, int winW, int winH) {
    logPrint("[d3d] initPresent(%p,%d,%d)\n", hwnd, winW, winH);

    const engine::render::IntegerPresentationLayout layout =
        engine::render::computeIntegerPresentationLayout(
            kScreenW, kScreenH, winW, winH);
    if (!layout.valid()) {
        logPrint("[d3d] output is smaller than the 320x200 source (%dx%d)\n",
                 winW, winH);
        return false;
    }

    g_outputWidth = static_cast<uint32_t>(winW);
    g_outputHeight = static_cast<uint32_t>(winH);

    if (g_asmPresenter) {
        uint32_t result = asm_present_init(hwnd, (uint32_t)winW, (uint32_t)winH);
        if (result != 0) {
            logPrint("[d3d] assembly presenter init failed (%u)\n", result);
            return false;
        }
        logPrint("[d3d] assembly presenter ready\n");
        return true;
    }

    int32_t native_hresult = 0;
    const uint32_t status = voodka_engine_d3d11_presenter_create_v1(
        hwnd, g_outputWidth, g_outputHeight, &g_enginePresenter,
        &native_hresult);
    if (status != VOODKA_ENGINE_D3D11_STATUS_OK) {
        logPrint("[d3d] C++ presenter initialization failed status=%u HRESULT=%08x\n",
                 status, static_cast<unsigned>(native_hresult));
        g_enginePresenter = nullptr;
        return false;
    }
    logPrint("[d3d] device+swapchain OK\n");
    logPrint("[d3d] sampler: MIN_MAG_MIP_POINT bound\n");
    logPrint("[d3d] present pipeline ready\n");
    return true;
}

void setPalette(const uint8_t r[256], const uint8_t g[256], const uint8_t b[256]) {
    // store RAW VGA values (0..63) - the demo's fade math works in 6-bit
    // space exactly like the original; scaling happens at upload time.
    for (int i = 0; i < 256; i++) {
        g_pal[i * 3 + 0] = r[i] & kDacRgb6MaximumValue;
        g_pal[i * 3 + 1] = g[i] & kDacRgb6MaximumValue;
        g_pal[i * 3 + 2] = b[i] & kDacRgb6MaximumValue;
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
    uint8_t* fb = static_cast<uint8_t*>(vk_framebuffer_ptr());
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
static FILE* g_profileTileRasterMeta = nullptr;
static bool g_profileWorkerDiagnosticsEnabled = false;
static bool g_profileTileRasterDiagnosticsEnabled = false;
static uint64_t g_profileTileRasterLastFrame = 0;
static uint64_t g_presentIndex = 0;
static bool g_recModPosWindow = false;
static uint32_t g_recModPosFirst = 0;
static uint32_t g_recModPosLast = 0xffffu;
static bool g_recStopAfterLast = false;
static bool g_diagPaletteTransitionArmed = false;
static bool g_diagPaletteTransitionPendingPresentation = false;
static uint32_t g_diagPaletteTransitionModPos = 0;
static uint64_t g_diagPaletteIndexHashBeforeTransition = 0;
static bool g_diagReadbackModPosArmed = false;
static uint32_t g_diagReadbackModPos = 0;
static bool g_diagReadbackPresentIndexArmed = false;
static uint32_t g_diagReadbackPresentIndex = 0;
static bool g_diagReadbackPaletteHashArmed = false;
static uint64_t g_diagReadbackPaletteHash = 0;
static bool g_diagWhitePaletteReadbackArmed = false;
static uint32_t g_diagWhitePaletteReadbackModPos = 0;
static bool g_diagTargetReadbackPendingPresentation = false;
#endif

// ---- presentation readback diagnostic --------------------------------------
// Copies the rendered swapchain back buffer back to CPU and saves it next to
// the assembly framebuffer + palette so the full path can be validated.
static FILE*  g_diagIn = nullptr;
static FILE*  g_diagSrc = nullptr;
static FILE*  g_diagPal = nullptr;
static FILE*  g_diagCpuRgba = nullptr;
#if defined(VOODKA_REFERENCE_BUILD)
static FILE*  g_diagTargetModPosIn = nullptr;
static FILE*  g_diagTargetCpuRgba = nullptr;
#endif
constexpr int kDiagnosticFrameCount = 4;
static int    g_diagCaptured = 0;
static int    g_diagCpuRgbaCaptured = 0;
static bool   g_diagInit = false;
static int    g_diagCount = 0;
#if defined(VOODKA_REFERENCE_BUILD)
static uint8_t g_diagCpuRgbaTail[kDiagnosticFrameCount]
    [kFramebufferBytes * 4u]{};
#endif

static FILE* openDiagnosticFile(const std::string& path) {
#if defined(_MSC_VER)
    FILE* output = nullptr;
    (void)fopen_s(&output, path.c_str(), "wb");
    return output;
#else
    return fopen(path.c_str(), "wb");
#endif
}

void diagReadbackInit(const char* dir) {
    g_diagInit = dir != nullptr;
    if (!g_diagInit) return;
    std::string base = std::string(dir);
    g_diagIn = openDiagnosticFile(base + "\\frame_gpu.raw");
    g_diagSrc = openDiagnosticFile(base + "\\frame_src.raw");
    g_diagPal = openDiagnosticFile(base + "\\frame_pal.raw");
#if defined(VOODKA_REFERENCE_BUILD)
    g_diagCpuRgba = openDiagnosticFile(base + "\\frame_cpu_rgba.raw");
    g_diagTargetModPosIn = openDiagnosticFile(
        base + "\\frame_gpu_modpos.raw");
    g_diagTargetCpuRgba = openDiagnosticFile(
        base + "\\frame_cpu_rgba_modpos.raw");
#endif
    // Diagnostic file policy stays in Demo.Reference. The provider lazily
    // owns any GPU staging resource needed for readback.
    if (g_asmPresenter) {
        if (g_diagIn && g_diagSrc && g_diagPal)
            logPrint("[d3d] assembly readback diagnostics on -> %s\n", dir);
        return;
    }

    if (g_diagIn && g_diagSrc && g_diagPal) logPrint("[d3d] readback diagnostics on -> %s\n", dir);
}
void diagReadbackShutdown() {
    if (g_diagIn) fclose(g_diagIn);
    if (g_diagSrc) fclose(g_diagSrc);
    if (g_diagPal) fclose(g_diagPal);
#if defined(VOODKA_REFERENCE_BUILD)
    if (g_diagCpuRgba) {
        const int frameCount = std::min(
            g_diagCpuRgbaCaptured, kDiagnosticFrameCount);
        const int firstSlot = g_diagCpuRgbaCaptured > kDiagnosticFrameCount
            ? g_diagCpuRgbaCaptured % kDiagnosticFrameCount
            : 0;
        for (int frame = 0; frame < frameCount; ++frame) {
            const int slot = (firstSlot + frame) % kDiagnosticFrameCount;
            fwrite(g_diagCpuRgbaTail[slot], 1,
                   sizeof(g_diagCpuRgbaTail[slot]), g_diagCpuRgba);
        }
        fflush(g_diagCpuRgba);
        fclose(g_diagCpuRgba);
        if (g_diagCpuRgbaCaptured > 0)
            logPrint("[d3d] enhanced CPU RGBA tail frames=%d total=%d\n",
                     frameCount, g_diagCpuRgbaCaptured);
    }
    if (g_diagTargetModPosIn) {
        fflush(g_diagTargetModPosIn);
        fclose(g_diagTargetModPosIn);
    }
    if (g_diagTargetCpuRgba) {
        fflush(g_diagTargetCpuRgba);
        fclose(g_diagTargetCpuRgba);
    }
#endif
    g_diagIn = nullptr;
    g_diagSrc = nullptr;
    g_diagPal = nullptr;
    g_diagCpuRgba = nullptr;
#if defined(VOODKA_REFERENCE_BUILD)
    g_diagTargetModPosIn = nullptr;
    g_diagTargetCpuRgba = nullptr;
#endif
    g_diagInit = false;
    g_diagCaptured = 0;
    g_diagCpuRgbaCaptured = 0;
    g_diagCount = 0;
#if defined(VOODKA_REFERENCE_BUILD)
    g_diagPaletteTransitionArmed = false;
    g_diagPaletteTransitionPendingPresentation = false;
    g_diagReadbackModPosArmed = false;
    g_diagReadbackPresentIndexArmed = false;
    g_diagReadbackPaletteHashArmed = false;
    g_diagWhitePaletteReadbackArmed = false;
    g_diagTargetReadbackPendingPresentation = false;
#endif
}
bool diagReadbackEnabled() { return g_diagInit; }

static void diagCapture(const uint8_t* srcFrame
#if defined(VOODKA_REFERENCE_BUILD)
                        , const VoodkaEnhancedRgbaFrameV1* rgbaFrame,
                        bool captureTargetModPos
#endif
) {
    if (!g_diagInit) return;
    const bool capturePresenterReadback =
        g_diagCaptured < kDiagnosticFrameCount;
#if defined(VOODKA_REFERENCE_BUILD)
    const bool captureTargetReadback = captureTargetModPos &&
        g_diagTargetModPosIn;
    const bool captureCpuRgba = g_diagCpuRgba && rgbaFrame;
    const bool captureTargetCpuRgba = captureTargetModPos &&
        g_diagTargetCpuRgba && rgbaFrame;
    if (!capturePresenterReadback && !captureTargetReadback &&
        !captureCpuRgba && !captureTargetCpuRgba) return;
#else
    if (!capturePresenterReadback) return;
#endif

    if (capturePresenterReadback ||
#if defined(VOODKA_REFERENCE_BUILD)
        captureTargetReadback
#else
        false
#endif
    ) {
        if (capturePresenterReadback) ++g_diagCaptured;
        // Dump the source framebuffer and palette alongside the presenter.
        if (capturePresenterReadback) {
            fwrite(srcFrame, 1, kFramebufferBytes, g_diagSrc);
            fwrite(g_pal, 1, kPaletteBytes, g_diagPal);
            fflush(g_diagSrc);
            fflush(g_diagPal);
        }

        if (g_asmPresenter) {
            const uint32_t w = g_outputWidth;
            const uint32_t h = g_outputHeight;
            std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 4u);
            if (asm_present_readback(pixels.data(),
                                     static_cast<uint32_t>(pixels.size())) == 0) {
                if (capturePresenterReadback)
                    fwrite(pixels.data(), 1, pixels.size(), g_diagIn);
#if defined(VOODKA_REFERENCE_BUILD)
                if (captureTargetReadback)
                    fwrite(pixels.data(), 1, pixels.size(),
                           g_diagTargetModPosIn);
#endif
            } else {
                logPrint("[d3d] assembly readback failed on diagnostic frame %d\n",
                         g_diagCaptured);
            }
            if (capturePresenterReadback) fflush(g_diagIn);
#if defined(VOODKA_REFERENCE_BUILD)
            if (captureTargetReadback)
                fflush(g_diagTargetModPosIn);
#endif
        } else {
            const uint32_t width = g_outputWidth;
            const uint32_t height = g_outputHeight;
            const size_t frameBytes =
                static_cast<size_t>(width) * height * 4u;
            std::vector<uint8_t> pixels(frameBytes);
            int32_t native_hresult = 0;
            const uint32_t status =
                voodka_engine_d3d11_presenter_readback_v1(
                    g_enginePresenter, pixels.data(), frameBytes,
                    width * 4u, &native_hresult);
            if (status == VOODKA_ENGINE_D3D11_STATUS_OK) {
                if (capturePresenterReadback)
                    fwrite(pixels.data(), 1, pixels.size(), g_diagIn);
#if defined(VOODKA_REFERENCE_BUILD)
                if (captureTargetReadback)
                    fwrite(pixels.data(), 1, pixels.size(),
                           g_diagTargetModPosIn);
#endif
            } else {
                logPrint("[d3d] C++ readback failed status=%u HRESULT=%08x\n",
                         status, static_cast<unsigned>(native_hresult));
            }
            if (capturePresenterReadback) fflush(g_diagIn);
#if defined(VOODKA_REFERENCE_BUILD)
            if (captureTargetReadback)
                fflush(g_diagTargetModPosIn);
#endif
        }
    }

#if defined(VOODKA_REFERENCE_BUILD)
    if (captureCpuRgba) {
        const uint64_t requiredBytes =
            static_cast<uint64_t>(rgbaFrame->height - 1u) *
                rgbaFrame->row_stride +
            static_cast<uint64_t>(rgbaFrame->width) * 4u;
        if (rgbaFrame->pixels &&
            rgbaFrame->struct_size == sizeof(*rgbaFrame) &&
            rgbaFrame->version == 1 &&
            rgbaFrame->width == kScreenW &&
            rgbaFrame->height == kScreenH &&
            rgbaFrame->row_stride >= kScreenW * 4u &&
            rgbaFrame->byte_length >= requiredBytes &&
            rgbaFrame->format == VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB) {
            const size_t rowBytes = static_cast<size_t>(kScreenW) * 4u;
            uint8_t* tailFrame = g_diagCpuRgbaTail[
                g_diagCpuRgbaCaptured % kDiagnosticFrameCount];
            for (uint32_t y = 0; y < rgbaFrame->height; ++y) {
                const uint8_t* row = rgbaFrame->pixels +
                    static_cast<size_t>(y) * rgbaFrame->row_stride;
                std::memcpy(tailFrame + static_cast<size_t>(y) * rowBytes,
                            row, rowBytes);
            }
            ++g_diagCpuRgbaCaptured;
            if (g_diagCpuRgbaCaptured == 1)
                logPrint("[d3d] enhanced CPU RGBA capture width=%u height=%u format=rgba8-srgb\n",
                         rgbaFrame->width, rgbaFrame->height);
        } else {
            logPrint("[d3d] invalid enhanced CPU RGBA diagnostic frame\n");
        }
    }
    if (captureTargetCpuRgba) {
        const uint64_t requiredBytes =
            static_cast<uint64_t>(rgbaFrame->height - 1u) *
                rgbaFrame->row_stride +
            static_cast<uint64_t>(rgbaFrame->width) * 4u;
        if (rgbaFrame->pixels &&
            rgbaFrame->struct_size == sizeof(*rgbaFrame) &&
            rgbaFrame->version == 1 &&
            rgbaFrame->width == kScreenW &&
            rgbaFrame->height == kScreenH &&
            rgbaFrame->row_stride >= kScreenW * 4u &&
            rgbaFrame->byte_length >= requiredBytes &&
            rgbaFrame->format == VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB) {
            const size_t rowBytes = static_cast<size_t>(kScreenW) * 4u;
            for (uint32_t y = 0; y < rgbaFrame->height; ++y) {
                const uint8_t* row = rgbaFrame->pixels +
                    static_cast<size_t>(y) * rgbaFrame->row_stride;
                fwrite(row, 1, rowBytes, g_diagTargetCpuRgba);
            }
            fflush(g_diagTargetCpuRgba);
        } else {
            logPrint("[d3d] invalid target-matched enhanced CPU RGBA diagnostic frame\n");
        }
    }
#endif
}

#if defined(VOODKA_REFERENCE_BUILD)
template <size_t Capacity>
static void formatWorkerDiagnosticValues(
    char (&output)[Capacity], const uint64_t* values, uint32_t count) {
    size_t offset = 0;
    output[0] = '\0';
    for (uint32_t i = 0; i < count; ++i) {
        const int written = std::snprintf(
            output + offset, Capacity - offset, "%s%llu", i == 0 ? "" : ";",
            static_cast<unsigned long long>(values[i]));
        if (written < 0 || static_cast<size_t>(written) >= Capacity - offset) {
            output[0] = '\0';
            return;
        }
        offset += static_cast<size_t>(written);
    }
}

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
        "depth_buffer_bytes,depth_storage_wall_ns,depth_clear_wall_ns,"
        "lighting_rate_active,lighting_evaluations,"
        "lighting_reused_samples,worker_task_counts,worker_cpu_time_100ns,"
        "worker_wall_time_100ns,worker_cpu_cycles\n");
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
    const std::string tileRasterPath = std::string(dir) + "\\tile_raster.csv";
    if (fopen_s(&g_profileTileRasterMeta, tileRasterPath.c_str(), "wb") == 0 &&
        g_profileTileRasterMeta) {
        std::fprintf(g_profileTileRasterMeta,
            "present_index,renderer_frame,modpos,tiles_x,tiles_y,tile_count,"
            "tile_raster_worker_ns_sum,tile_raster_worker_ns_min,"
            "tile_raster_worker_ns_mean,tile_raster_worker_ns_stddev,"
            "tile_raster_worker_ns_max,shaded_samples_mean,"
            "shaded_samples_stddev,shaded_samples_max,"
            "raster_time_sample_correlation_milli\n");
        g_profileTileRasterDiagnosticsEnabled =
            vk_enhanced_set_tile_raster_profile_for_benchmark(1) != 0;
    }
    if (!g_profileTileRasterDiagnosticsEnabled) {
        if (g_profileTileRasterMeta) {
            fclose(g_profileTileRasterMeta);
            g_profileTileRasterMeta = nullptr;
        }
        logPrint("[profile] per-tile raster timing diagnostics unavailable\n");
    }
    g_presentIndex = 0;
    g_profileTileRasterLastFrame = 0;
    vk_enhanced_set_stats_enabled(1);
    g_profileWorkerDiagnosticsEnabled =
        vk_enhanced_set_worker_diagnostics_for_benchmark(1) != 0;
    if (g_profileWorkerDiagnosticsEnabled)
        vk_enhanced_reset_worker_diagnostics_for_benchmark();
    else
        logPrint("[profile] per-worker timing diagnostics unavailable\n");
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
        logPrint("[rec] exit after leaving the ModPos window\n");
}

void diagSetNonuniformPaletteTransition(uint32_t modpos) {
    g_diagPaletteTransitionModPos = modpos;
    g_diagPaletteTransitionArmed = true;
    g_diagPaletteTransitionPendingPresentation = false;
    logPrint("[diag] armed nonuniform palette transition at ModPos 0x%04x\n",
             modpos);
}

void diagSetPresentedReadbackModPos(uint32_t modpos) {
    g_diagReadbackModPos = modpos;
    g_diagReadbackModPosArmed = true;
    logPrint("[diag] requested presented-frame readback at ModPos 0x%04x\n",
             modpos);
}

void diagSetPresentedReadbackPresentIndex(uint32_t presentIndex) {
    g_diagReadbackPresentIndex = presentIndex;
    g_diagReadbackPresentIndexArmed = true;
    logPrint("[diag] requested presented-frame readback at index %u\n",
             presentIndex);
}

void diagSetPresentedReadbackPaletteHash(uint64_t paletteHash) {
    g_diagReadbackPaletteHash = paletteHash;
    g_diagReadbackPaletteHashArmed = true;
    logPrint("[diag] requested presented-frame readback at palette hash %016llx\n",
             static_cast<unsigned long long>(paletteHash));
}

void diagSetPresentedWhitePaletteReadback(uint32_t modpos) {
    g_diagWhitePaletteReadbackModPos = modpos;
    g_diagWhitePaletteReadbackArmed = true;
    logPrint("[diag] requested white-palette presented-frame readback at ModPos 0x%04x\n",
             modpos);
}
#endif
void recClose() {
#if defined(VOODKA_REFERENCE_BUILD)
    vk_enhanced_set_stats_enabled(0);
    if (g_profileTileRasterDiagnosticsEnabled) {
        vk_enhanced_set_tile_raster_profile_for_benchmark(0);
        g_profileTileRasterDiagnosticsEnabled = false;
    }
    if (g_profileTileRasterMeta) {
        fclose(g_profileTileRasterMeta);
        g_profileTileRasterMeta = nullptr;
    }
    if (g_profileWorkerDiagnosticsEnabled) {
        vk_enhanced_set_worker_diagnostics_for_benchmark(0);
        g_profileWorkerDiagnosticsEnabled = false;
    }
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
    if (!g_rec && !g_recMeta && !g_profileMeta &&
        !(g_recModPosWindow && g_recStopAfterLast))
        return;
    const uint32_t modpos = currentFrameModPos();
    if (g_recModPosWindow && modpos < g_recModPosFirst) {
        if (g_profileWorkerDiagnosticsEnabled)
            vk_enhanced_reset_worker_diagnostics_for_benchmark();
        return;
    }
    if (g_recModPosWindow && modpos > g_recModPosLast) {
        if (g_profileWorkerDiagnosticsEnabled)
            vk_enhanced_reset_worker_diagnostics_for_benchmark();
        if (g_recStopAfterLast) requestQuit();
        return;
    }
    if (!g_rec && !g_recMeta && !g_profileMeta) return;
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
        VoodkaEnhancedLightingRateStatsV1 lightingRateStats{};
        if (!vk_enhanced_get_lighting_rate_stats_v1(&lightingRateStats) ||
            !stats.frame_id || lightingRateStats.frame_id != stats.frame_id)
            lightingRateStats = {};
        const uint64_t p4SceneSubmitWallNs =
            vk_enhanced_take_p4_scene_submit_wall_ns_v1();
        const uint64_t indexHash = fnv1a64(frame, kFramebufferBytes);
        const uint64_t paletteHash = fnv1a64(g_pal, kPaletteBytes);
        const uint64_t presentIndex = g_presentIndex++;
        uint64_t workerTaskCounts[VK_ENHANCED_MAX_WORKERS]{};
        uint64_t workerCpuTime100ns[VK_ENHANCED_MAX_WORKERS]{};
        uint64_t workerWallTime100ns[VK_ENHANCED_MAX_WORKERS]{};
        uint64_t workerCpuCycles[VK_ENHANCED_MAX_WORKERS]{};
        const uint32_t workerDiagnosticCount =
            g_profileWorkerDiagnosticsEnabled
            ? vk_enhanced_get_worker_diagnostics_for_benchmark(
                workerTaskCounts, workerCpuTime100ns, workerWallTime100ns,
                workerCpuCycles, VK_ENHANCED_MAX_WORKERS)
            : 0u;
        constexpr size_t kWorkerMetricTextCapacity =
            VK_ENHANCED_MAX_WORKERS *
            (std::numeric_limits<uint64_t>::digits10 + 2u);
        char workerTaskText[kWorkerMetricTextCapacity]{};
        char workerCpuText[kWorkerMetricTextCapacity]{};
        char workerWallText[kWorkerMetricTextCapacity]{};
        char workerCyclesText[kWorkerMetricTextCapacity]{};
        formatWorkerDiagnosticValues(workerTaskText, workerTaskCounts,
                                     workerDiagnosticCount);
        formatWorkerDiagnosticValues(workerCpuText, workerCpuTime100ns,
                                     workerDiagnosticCount);
        formatWorkerDiagnosticValues(workerWallText, workerWallTime100ns,
                                     workerDiagnosticCount);
        formatWorkerDiagnosticValues(workerCyclesText, workerCpuCycles,
                                     workerDiagnosticCount);
        const auto writeMetadata = [&](FILE* output) {
            if (!output) return;
            std::fprintf(output,
            "%llu,%llu,%llu,%u,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,"
            "%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,"
            "%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%016llx,%016llx,"
            "%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,"
            "%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,"
            "%u,%u,%u,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,"
            "%u,%llu,%llu,%llu,%llu,%llu,%u,%llu,%llu,\"%s\",\"%s\",\"%s\",\"%s\"\n",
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
            static_cast<unsigned long long>(depthStatsV2.depth_clear_wall_ns),
            lightingRateStats.active,
            static_cast<unsigned long long>(
                lightingRateStats.lighting_evaluations),
            static_cast<unsigned long long>(
                lightingRateStats.reused_samples),
            workerTaskText, workerCpuText, workerWallText, workerCyclesText);
        };
        writeMetadata(g_recMeta);
        writeMetadata(g_profileMeta);
        if (g_profileTileRasterDiagnosticsEnabled && g_profileTileRasterMeta) {
            VoodkaEnhancedTileRasterProfileV1 tileRasterProfile{};
            if (vk_enhanced_get_last_tile_raster_profile_v1(
                    &tileRasterProfile) &&
                tileRasterProfile.frame_id == stats.frame_id &&
                tileRasterProfile.frame_id != g_profileTileRasterLastFrame) {
                std::fprintf(g_profileTileRasterMeta,
                    "%llu,%llu,%u,%u,%u,%llu,%llu,%llu,%llu,%llu,%llu,"
                    "%llu,%llu,%llu,%d\n",
                    static_cast<unsigned long long>(presentIndex),
                    static_cast<unsigned long long>(tileRasterProfile.frame_id),
                    modpos, tileRasterProfile.tiles_x, tileRasterProfile.tiles_y,
                    static_cast<unsigned long long>(tileRasterProfile.tile_count),
                    static_cast<unsigned long long>(tileRasterProfile.raster_ns_sum),
                    static_cast<unsigned long long>(tileRasterProfile.raster_ns_min),
                    static_cast<unsigned long long>(tileRasterProfile.raster_ns_mean),
                    static_cast<unsigned long long>(tileRasterProfile.raster_ns_stddev),
                    static_cast<unsigned long long>(tileRasterProfile.raster_ns_max),
                    static_cast<unsigned long long>(tileRasterProfile.shaded_samples_mean),
                    static_cast<unsigned long long>(tileRasterProfile.shaded_samples_stddev),
                    static_cast<unsigned long long>(tileRasterProfile.shaded_samples_max),
                    tileRasterProfile.raster_time_sample_correlation_milli);
                g_profileTileRasterLastFrame = tileRasterProfile.frame_id;
            }
        }
        if (g_profileWorkerDiagnosticsEnabled)
            vk_enhanced_reset_worker_diagnostics_for_benchmark();
        if (g_recStopAfterLast && modpos >= g_recModPosLast)
            requestQuit();
    }
#endif
}

void presentFrame() {
    // Check before presentation: ESC can be raised by the watchdog while the
    // assembly is between presentation calls.
    vk::updateInput();
    if (vk::quitRequested())
        vk::shutdownAndExit();   // does not return
    if (!g_enginePresenter && !g_asmPresenter) return;
    static long cnt = 0;
    if ((cnt++ & 0x3fff) == 0) logPrint("[d3d] presentFrame #%ld\n", cnt);
    // Pump Win32 messages so the window stays responsive and input (keyboard)
    // reaches the demo. The assembly loop never touches Windows itself, so this
    // is the single per-frame opportunity to service the message queue. If a
    // window-close (WM_QUIT) was observed, tear down and exit before touching
    // any presentation state this frame.
    uint8_t* frame = static_cast<uint8_t*>(vk_framebuffer_ptr());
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
    if (g_diagReadbackPresentIndexArmed &&
        g_presentIndex == g_diagReadbackPresentIndex) {
        g_diagReadbackPresentIndexArmed = false;
        g_diagTargetReadbackPendingPresentation = true;
        logPrint("[diag] armed presented-frame readback at index %u\n",
                 g_diagReadbackPresentIndex);
    }
    if (g_diagReadbackPaletteHashArmed &&
        fnv1a64(g_pal, kPaletteBytes) == g_diagReadbackPaletteHash) {
        g_diagReadbackPaletteHashArmed = false;
        g_diagTargetReadbackPendingPresentation = true;
        logPrint("[diag] armed presented-frame readback at palette hash %016llx\n",
                 static_cast<unsigned long long>(g_diagReadbackPaletteHash));
    }
    if (g_diagReadbackModPosArmed &&
        currentFrameModPos() == g_diagReadbackModPos) {
        g_diagReadbackModPosArmed = false;
        g_diagTargetReadbackPendingPresentation = true;
        logPrint("[diag] armed presented-frame readback at ModPos 0x%04x\n",
                 g_diagReadbackModPos);
    }
    if (g_diagWhitePaletteReadbackArmed &&
        currentFrameModPos() == g_diagWhitePaletteReadbackModPos) {
        bool whitePalette = true;
        for (size_t component = 0; component < kPaletteBytes; ++component) {
            if (g_pal[component] != kDacRgb6MaximumValue) {
                whitePalette = false;
                break;
            }
        }
        if (whitePalette) {
            g_diagWhitePaletteReadbackArmed = false;
            g_diagTargetReadbackPendingPresentation = true;
            logPrint("[diag] armed white-palette presented-frame readback at ModPos 0x%04x\n",
                     g_diagWhitePaletteReadbackModPos);
        }
    }
    if (g_diagPaletteTransitionArmed &&
        currentFrameModPos() == g_diagPaletteTransitionModPos) {
        constexpr size_t kFirstPaletteEntry = 0;
        constexpr size_t kLastPaletteEntry = 255;
        constexpr size_t kPaletteComponents = 3;
        const size_t firstOffset = kFirstPaletteEntry * kPaletteComponents;
        const size_t lastOffset = kLastPaletteEntry * kPaletteComponents;
        g_pal[firstOffset + 0] = 0;
        g_pal[firstOffset + 1] = 0;
        g_pal[firstOffset + 2] = 0;
        g_pal[lastOffset + 0] = kDacRgb6MaximumValue;
        g_pal[lastOffset + 1] = kDacRgb6MaximumValue;
        g_pal[lastOffset + 2] = kDacRgb6MaximumValue;
        g_diagPaletteTransitionArmed = false;
        g_diagPaletteTransitionPendingPresentation = true;
        g_diagTargetReadbackPendingPresentation = true;
        g_diagPaletteIndexHashBeforeTransition =
            fnv1a64(frame, kFramebufferBytes);
        logPrint("[diag] applied nonuniform DAC palette transition at ModPos 0x%04x\n",
                 g_diagPaletteTransitionModPos);
    }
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
    if (g_diagPaletteTransitionPendingPresentation) {
        logPrint("[diag] palette-transition renderer route=%u "
                 "index-hash-before=%016llx index-hash-after=%016llx\n",
                 enhancedRoute,
                 static_cast<unsigned long long>(
                     g_diagPaletteIndexHashBeforeTransition),
                 static_cast<unsigned long long>(
                     fnv1a64(frame, kFramebufferBytes)));
    }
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
    bool useRgba = haveRgbaFrame &&
        voodka_engine_d3d11_presenter_supports_rgba_v1(g_enginePresenter);
    if (haveRgbaFrame && !useRgba)
        logPrint("[d3d] enhanced RGBA presenter unavailable; using indexed presentation\n");
    if (useRgba && (!rgbaFrame.pixels ||
                    rgbaFrame.struct_size != sizeof(rgbaFrame) ||
                    rgbaFrame.version != 1 ||
                    rgbaFrame.width != kScreenW ||
                    rgbaFrame.height != kScreenH ||
                    rgbaFrame.row_stride < kScreenW * 4u ||
                    rgbaFrame.byte_length <
                        static_cast<uint64_t>(rgbaFrame.height - 1u) *
                            rgbaFrame.row_stride + kScreenW * 4u ||
                    rgbaFrame.format != VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB)) {
        logPrint("[d3d] invalid enhanced RGBA frame; using indexed presentation\n");
        useRgba = false;
    }
#else
    const bool useRgba = false;
#endif

    VoodkaRenderTargetViewV1 indexed_target{};
    indexed_target.struct_size = sizeof(indexed_target);
    indexed_target.version = VK_RENDER_TARGET_VIEW_VERSION_1;
    indexed_target.pixels = frame;
    indexed_target.byte_length = kFramebufferBytes;
    indexed_target.width = kScreenW;
    indexed_target.height = kScreenH;
    indexed_target.row_stride_bytes = kScreenW;
    indexed_target.format = VK_RENDER_PIXEL_FORMAT_INDEX8;

    VoodkaRenderPaletteViewV1 palette{};
    palette.struct_size = sizeof(palette);
    palette.version = VK_RENDER_PALETTE_VIEW_VERSION_1;
    palette.entries = g_pal;
    palette.byte_length = sizeof(g_pal);
    palette.entry_count = VK_RENDER_DAC_RGB6_ENTRY_COUNT;
    palette.format = VK_RENDER_PALETTE_FORMAT_DAC_RGB6;

    if (g_asmPresenter) {
        // Self-test writes g_pal directly, while normal frames reach this
        // point through vk_set_palette. Both paths submit the same borrowed
        // palette and indexed surface views to the Engine presenter.
#if defined(VOODKA_REFERENCE_BUILD)
        const auto drawStart = profileCollect
            ? std::chrono::steady_clock::now()
            : std::chrono::steady_clock::time_point{};
#endif
        uint32_t drawResult =
            voodka_engine_present_indexed_v1(&indexed_target, &palette);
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
#if defined(VOODKA_REFERENCE_BUILD)
        diagCapture(frame, nullptr,
                    g_diagTargetReadbackPendingPresentation);
        g_diagPaletteTransitionPendingPresentation = false;
        g_diagTargetReadbackPendingPresentation = false;
#else
        diagCapture(frame);
#endif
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

    VoodkaEngineD3D11PresentationMetricsV1 metrics{};
    metrics.struct_size = sizeof(metrics);
    metrics.version = VOODKA_ENGINE_D3D11_METRICS_VERSION_1;

#if defined(VOODKA_REFERENCE_BUILD)
    if (useRgba) {
        VoodkaRenderTargetViewV1 rgba_target{};
        rgba_target.struct_size = sizeof(rgba_target);
        rgba_target.version = VK_RENDER_TARGET_VIEW_VERSION_1;
        rgba_target.pixels = const_cast<uint8_t*>(rgbaFrame.pixels);
        rgba_target.byte_length = rgbaFrame.byte_length;
        rgba_target.width = rgbaFrame.width;
        rgba_target.height = rgbaFrame.height;
        rgba_target.row_stride_bytes = rgbaFrame.row_stride;
        rgba_target.format = VK_RENDER_PIXEL_FORMAT_RGBA8_SRGB;
        const uint32_t rgba_status =
            voodka_engine_d3d11_presenter_draw_rgba_v1(
                g_enginePresenter, &rgba_target,
                profileCollect ? &metrics : nullptr, nullptr);
        if (rgba_status != VOODKA_ENGINE_D3D11_STATUS_OK) {
            logPrint("[d3d] enhanced RGBA upload failed status=%u; using indexed presentation\n",
                     rgba_status);
            profileUploadNs += metrics.upload_nanoseconds;
            profileDrawNs += metrics.draw_nanoseconds;
            useRgba = false;
        } else if (profileCollect) {
            profileUploadNs = metrics.upload_nanoseconds;
            profileDrawNs = metrics.draw_nanoseconds;
        }
    }
#endif

    if (!useRgba) {
        metrics.upload_nanoseconds = 0;
        metrics.draw_nanoseconds = 0;
        int32_t native_hresult = 0;
        const uint32_t draw_status =
            voodka_engine_d3d11_presenter_draw_indexed_v1(
                g_enginePresenter, &indexed_target, &palette,
                profileCollect ? &metrics : nullptr, &native_hresult);
        if (draw_status != VOODKA_ENGINE_D3D11_STATUS_OK) {
            logPrint("[d3d] C++ indexed presenter draw failed status=%u HRESULT=%08x\n",
                     draw_status, static_cast<unsigned>(native_hresult));
            return;
        }
#if defined(VOODKA_REFERENCE_BUILD)
        if (profileCollect) {
            profileUploadNs += metrics.upload_nanoseconds;
            profileDrawNs += metrics.draw_nanoseconds;
        }
#endif
    }

#if defined(VOODKA_REFERENCE_BUILD)
    diagCapture(frame, useRgba ? &rgbaFrame : nullptr,
                g_diagTargetReadbackPendingPresentation);
    g_diagPaletteTransitionPendingPresentation = false;
    g_diagTargetReadbackPendingPresentation = false;
#else
    diagCapture(frame);
#endif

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
    int32_t native_hresult = 0;
    const uint32_t present_status =
        voodka_engine_d3d11_presenter_present_v1(
            g_enginePresenter, &native_hresult);
#if defined(VOODKA_REFERENCE_BUILD)
    if (profileCollect)
        profilePresentCallNs = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - presentStart).count());
#endif
    if (present_status != VOODKA_ENGINE_D3D11_STATUS_OK) {
        logPrint("[d3d] C++ Present failed status=%u HRESULT=%08x\n",
                 present_status, static_cast<unsigned>(native_hresult));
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

    voodka_engine_d3d11_presenter_destroy_v1(g_enginePresenter);
    g_enginePresenter = nullptr;
    std::memset(g_pal, 0, sizeof g_pal);
}

}  // namespace vk
