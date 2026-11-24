// voodka_abi.h - fixed-width C boundary shared by NASM and C/C++ adapters.
//
// This is a product ABI contract, not the internal C++ platform API. Function
// calls use the Microsoft x64 ABI: RCX/RDX/R8/R9 carry the first four integer
// or pointer arguments, RAX carries scalar results, callers reserve 32 bytes
// of shadow space, and RSP is 16-byte aligned at each CALL instruction.

#ifndef VOODKA_ABI_H
#define VOODKA_ABI_H

#include <stddef.h>
#include <stdint.h>

// The host reserves one fixed arena for the lifetime of the Demo callback.
// This capacity is part of the x64 product contract, not an allocation hint.
#define VOODKA_ARENA_SIZE_BYTES UINT64_C(0x04000000)

// Engine presentation consumes borrowed, synchronous indexed-image views.
// Concrete layouts are in render_state.h; keep this boundary independent of
// scene and renderer policy declarations.
struct VoodkaRenderTargetViewV1;
struct VoodkaRenderPaletteViewV1;

#if defined(__cplusplus)
#define VOODKA_ABI_ASSERT(condition, message) static_assert(condition, message)
#else
#define VOODKA_ABI_ASSERT(condition, message) _Static_assert(condition, message)
#endif

// Startup configuration is constructed by the host and borrowed by the
// assembly startup coordinator for the duration of that call. Pointer fields
// are process addresses and therefore 64-bit in this Windows x64 ABI.
typedef struct VoodkaAppStartupConfig {
    void* hwnd;
    const char* recDir;
    const char* diagDir;
    const char* timelinePath;
    const char* musicPath;
    int32_t asmAudio;
    int32_t referenceAudio;
    int32_t asmPresenter;
    int32_t autoPauseMs;
    int32_t autoCloseMs;
    // Product-selected reserved prefix for the host arena. The exact VOODKA
    // root supplies its compatibility reservation; other products may use 0.
    uint32_t arenaReservedPrefixBytes;
} VoodkaAppStartupConfig;

VOODKA_ABI_ASSERT(sizeof(void*) == 8, "VOODKA ABI requires 64-bit pointers");
VOODKA_ABI_ASSERT(offsetof(VoodkaAppStartupConfig, hwnd) == 0,
                  "VoodkaAppStartupConfig.hwnd offset");
VOODKA_ABI_ASSERT(offsetof(VoodkaAppStartupConfig, recDir) == 8,
                  "VoodkaAppStartupConfig.recDir offset");
VOODKA_ABI_ASSERT(offsetof(VoodkaAppStartupConfig, diagDir) == 16,
                  "VoodkaAppStartupConfig.diagDir offset");
VOODKA_ABI_ASSERT(offsetof(VoodkaAppStartupConfig, timelinePath) == 24,
                  "VoodkaAppStartupConfig.timelinePath offset");
VOODKA_ABI_ASSERT(offsetof(VoodkaAppStartupConfig, musicPath) == 32,
                  "VoodkaAppStartupConfig.musicPath offset");
VOODKA_ABI_ASSERT(offsetof(VoodkaAppStartupConfig, asmAudio) == 40,
                  "VoodkaAppStartupConfig.asmAudio offset");
VOODKA_ABI_ASSERT(offsetof(VoodkaAppStartupConfig, referenceAudio) == 44,
                  "VoodkaAppStartupConfig.referenceAudio offset");
VOODKA_ABI_ASSERT(offsetof(VoodkaAppStartupConfig, asmPresenter) == 48,
                  "VoodkaAppStartupConfig.asmPresenter offset");
VOODKA_ABI_ASSERT(offsetof(VoodkaAppStartupConfig, autoPauseMs) == 52,
                  "VoodkaAppStartupConfig.autoPauseMs offset");
VOODKA_ABI_ASSERT(offsetof(VoodkaAppStartupConfig, autoCloseMs) == 56,
                  "VoodkaAppStartupConfig.autoCloseMs offset");
VOODKA_ABI_ASSERT(offsetof(VoodkaAppStartupConfig, arenaReservedPrefixBytes) == 60,
                  "VoodkaAppStartupConfig.arenaReservedPrefixBytes offset");
VOODKA_ABI_ASSERT(sizeof(VoodkaAppStartupConfig) == 64,
                  "VoodkaAppStartupConfig size");

// P4 assembly passes this caller-owned draw record to the exact NASM raster
// or the reference C++ oracle. Texture is read-only; screen is writable for
// the duration of the call. The function has no status result.
typedef struct ProcessorekNevosolekDrawArgs {
    int32_t xy[6];
    uint32_t uv[3];
    const uint8_t* texture;
    uint8_t* screen;
    uint32_t color;
} ProcessorekNevosolekDrawArgs;

VOODKA_ABI_ASSERT(offsetof(ProcessorekNevosolekDrawArgs, xy) == 0,
                  "ProcessorekNevosolekDrawArgs.xy offset");
VOODKA_ABI_ASSERT(offsetof(ProcessorekNevosolekDrawArgs, uv) == 24,
                  "ProcessorekNevosolekDrawArgs.uv offset");
VOODKA_ABI_ASSERT(offsetof(ProcessorekNevosolekDrawArgs, texture) == 40,
                  "ProcessorekNevosolekDrawArgs.texture offset");
VOODKA_ABI_ASSERT(offsetof(ProcessorekNevosolekDrawArgs, screen) == 48,
                  "ProcessorekNevosolekDrawArgs.screen offset");
VOODKA_ABI_ASSERT(offsetof(ProcessorekNevosolekDrawArgs, color) == 56,
                  "ProcessorekNevosolekDrawArgs.color offset");
VOODKA_ABI_ASSERT(sizeof(ProcessorekNevosolekDrawArgs) == 64,
                  "ProcessorekNevosolekDrawArgs size");

#if defined(__cplusplus)
extern "C" {
#endif

// Engine memory view: the host-owned arena is borrowed until platform
// shutdown. Size is zero when no arena is active.
uint64_t vk_arena_get(void);
uint64_t vk_arena_size(void);

// Demo/EOS compatibility allocator: return a zeroed 16-byte-aligned 32-bit
// offset; free does not reclaim bump-allocator storage.
uint32_t vk_arena_alloc(uint32_t bytes);
void vk_arena_free(uint32_t offset);

// Selector handles are owned by the platform selector table. Allocation
// returns a 16-bit handle or 0xffff when no slot is available; freeing an
// invalid handle is ignored. The limit is retained for the EOS adapter.
uint16_t vk_selector_alloc(uint64_t base, uint64_t limit);
void vk_selector_free(uint16_t handle);
uint64_t vk_selector_base(uint16_t handle);

// Host clock provider. qpc_us is monotonic microseconds since timer init;
// frame_counter is the absolute number of completed emulated retrace ticks.
// timer_wait_vbl blocks until one paced boundary and advances that counter.
void vk_timer_init(void);
uint64_t vk_timer_get_qpc_us(void);
uint64_t vk_timer_get_frame_counter(void);
void vk_timer_wait_vbl(void);

// Demo/EOS compatibility adapter. wait_vbl blocks through the provider and
// returns the absolute frame-counter delta since its previous call (zero on
// no progress; the first result is measured from zero). It is a tick count,
// not a duration. get_modpos separately pumps audio and returns the published
// (order << 8) | row value; audio elapsed time uses the audio transport clock.
uint64_t vk_wait_vbl(void);
uint32_t vk_get_modpos(void);
// Returns the last value sampled through vk_get_modpos without polling audio.
uint32_t vk_get_modpos_snapshot(void);
// Audio-transport elapsed time, in microseconds.
uint64_t vk_audio_elapsed_us(void);

// Internal archive loads return a 32-bit arena offset, or zero on failure.
uint32_t vk_load_internal_file(const char* name);

// Indexed presentation consumes 768-byte RGB data. Palette input is copied;
// palette output receives the current 768-byte 6-bit VGA palette. Buffer
// pointers are borrowed arena views; present_frame completes one present.
void vk_set_palette(const uint8_t* rgb);
void vk_get_palette(uint8_t* out);
void vk_set_palette_range(const uint8_t* src, uint32_t start, uint32_t count);
void vk_present_frame(void);
void* vk_backbuffer_ptr(void);
void* vk_framebuffer_ptr(void);
uint32_t vk_framebuffer_offset(void);
uint32_t vk_backbuffer_offset(void);

// Engine.Win32 indexed presentation service. V1 accepts a 320x200 INDEX8
// target (row_stride_bytes >= width and byte_length covering the final row)
// and a 256-entry, 768-byte interleaved DAC_RGB6 palette (channels 0..63).
// The views and referenced bytes are borrowed only for this synchronous call.
// Returns zero on success and nonzero for invalid views or upload failure.
// Swapchain Present and recording order remain owned by the caller.
uint32_t voodka_engine_present_indexed_v1(
    const struct VoodkaRenderTargetViewV1* target,
    const struct VoodkaRenderPaletteViewV1* palette);

// Compatibility audio controls preserve the existing backend result. Legacy
// seek functions return the reached ModPos and collapse failure to zero, so
// their result is ambiguous when zero is a valid ModPos. Keep this behavior
// for EOS callers until they use a status-bearing Engine.Audio seek contract.
int32_t vk_audio_play(void);
int32_t vk_audio_stop(void);
void vk_audio_clear(void);
void vk_audio_set_pattern(int32_t position);
uint32_t vk_audio_seek_rows(uint32_t modpos);
uint32_t vk_audio_seek_ms(int32_t milliseconds);
uint32_t vk_audio_seek_order(int32_t order);

// Current Demo-owned NASM audio-controller entrypoints. Demo.Reference's C++
// audio layer can select them for assembly playback; runtime orchestration is
// in Demo, tracker/ring algorithms are in Engine.Core, and WASAPI worker code
// is in Engine.Win32. Keep this compatibility ABI until E03 moves lifecycle
// ownership into Engine.Audio.
int32_t vk_audio_backend_init(const char* module_path, int32_t sample_rate);
void vk_audio_backend_shutdown(void);
int32_t vk_audio_backend_play(void);
int32_t vk_audio_backend_stop(void);
uint32_t vk_audio_backend_modpos(void);
uint32_t vk_audio_backend_mod_length(void);
double vk_audio_backend_elapsed_seconds(void);
void vk_audio_backend_pump(void);
uint32_t vk_audio_backend_seek_rows(uint32_t modpos);
uint32_t vk_audio_backend_seek_ms(int32_t milliseconds);
uint32_t vk_audio_backend_seek_order(int32_t order);
int32_t vk_audio_backend_self_check(int32_t seconds);

// Assembly audio-controller callback. The reference composition provides a
// C adapter; the exact composition provides an equivalent NASM service.
int32_t vk_audio_is_paused(void);

// Exact product NASM services. These are fixed C ABI providers consumed by
// sibling assembly modules; the reference executable keeps these operations
// inside its C++ platform implementation and does not link the exact shims.
void vk_audio_set_assembly_mode_impl(int32_t enabled);
int32_t vk_audio_init_impl(const char* module_path, int32_t sample_rate);
void vk_audio_shutdown_impl(void);
int32_t vk_audio_play_impl(void);
int32_t vk_audio_stop_impl(void);
uint32_t vk_audio_get_modpos_impl(void);
uint32_t vk_audio_get_mod_length_impl(void);
double vk_audio_elapsed_seconds_impl(void);
void vk_audio_pump_impl(void);
uint32_t vk_audio_seek_rows_impl(uint32_t modpos);
uint32_t vk_audio_seek_ms_impl(int32_t milliseconds);
uint32_t vk_audio_seek_order_impl(int32_t order);
int32_t vk_audio_self_check_impl(int32_t seconds);

int32_t vk_input_init_impl(void* hwnd);
void vk_input_shutdown_impl(void);
int32_t vk_input_is_key_down_impl(int32_t scancode);
void vk_input_update_impl(void);
void vk_input_key_down_impl(uint8_t scancode);
void vk_input_key_up_impl(uint8_t scancode);
void vk_input_key_reset_impl(void);
uint8_t* vk_input_raw_key_map_impl(void);
void vk_input_clear_escape_queue_impl(void);
int32_t vk_input_escape_queued_impl(void);
void vk_input_request_quit_impl(void);
int32_t vk_input_quit_requested_impl(void);

int32_t vk_platform_init_impl(uint32_t reservedPrefixBytes);
void vk_platform_shutdown_impl(void);
uint8_t* vk_platform_arena_base_impl(void);
uint64_t vk_platform_arena_size_impl(void);
uint32_t vk_platform_arena_alloc_impl(uint32_t bytes);
void vk_platform_arena_free_impl(uint32_t offset);
uint32_t vk_platform_load_internal_file_impl(const char* name);
const void* vk_platform_archive_bytes_impl(void);
uint64_t vk_platform_archive_size_impl(void);

void vk_app_log_cpu_renderer_impl(int32_t selected_or_error,
                                  int32_t requested_mode);
void vk_pause_toggle_impl(void);
void vk_selector_reset_impl(void);

void vk_renderer_set_assembly_presenter_impl(int32_t enabled);
int32_t vk_renderer_present_init_impl(void* hwnd,
                                      int32_t width,
                                      int32_t height);
void vk_renderer_shutdown_impl(void);
void vk_renderer_set_palette_impl(const uint8_t* red,
                                 const uint8_t* green,
                                 const uint8_t* blue);
void vk_renderer_get_palette_impl(uint8_t* destination);
void vk_renderer_present_frame_impl(void);
void vk_recording_init_impl(const char* directory);
void vk_recording_close_impl(void);
void vk_diagnostics_self_test_pattern_impl(void);
void vk_diagnostics_readback_init_impl(const char* directory);
void vk_diagnostics_readback_shutdown_impl(void);
int32_t vk_diagnostics_readback_enabled_impl(void);

void vk_log_init(void);
void vk_log_flush(void);
void vk_log_shutdown(void);

// Application-mode adapters are owned by the Demo/product composition. Init
// functions return 1 on success and 0 on failure; shutdown_and_exit does not
// return. Logging callbacks have no failure result.
void vk_set_entry_scene(int32_t scene_part);
int32_t vk_get_entry_scene(void);
void vk_app_seek_modpos(uint32_t requested);
void vk_app_seek_ms(int32_t milliseconds);
void vk_app_seek_order(int32_t order);
void vk_app_seek_part(uint32_t part, uint32_t modpos);
void vk_app_seek_scene(uint32_t part, uint32_t modpos);
int32_t vk_scene_part_from_name(const char* token);
void vk_app_no_entry_seek(void);
void vk_app_log_selftest(void);
void vk_app_selftest_pattern(void);
int32_t vk_app_diag_readback_enabled(void);
void vk_app_present_frame(void);
void vk_app_log_audio_check(int32_t seconds);
int32_t vk_app_audio_self_check(int32_t seconds);
void vk_app_log_demo_start(uint64_t arena_base);
void vk_app_progress_init(void* hwnd);
int32_t vk_app_input_init(void* hwnd);
int32_t vk_app_platform_init(uint32_t reservedPrefixBytes);
int32_t vk_app_quit_requested(void);
void vk_app_shutdown_all(void);
void vk_app_shutdown_and_exit(void);
void vk_app_timer_init(void);
void vk_app_timeline_init(const char* path);
void vk_app_rec_init(const char* directory);
void vk_app_log_music(const char* path);
void vk_app_audio_set_mode(int32_t enabled);
int32_t vk_app_audio_init(const char* path, int32_t sample_rate);
void vk_app_log_input_failure(void);
void vk_app_log_arena_failure(void);
void vk_app_log_audio_failure(int32_t reference_audio);
void vk_app_set_assembly_presenter(int32_t enabled);
int32_t vk_app_present_init(void* hwnd, int32_t width, int32_t height);
void vk_app_diag_init(const char* directory);
void vk_app_log_present_failure(void);
void vk_app_log_automation_failure(void);
void vk_app_log_automation(int32_t pause_ms, int32_t close_ms);
const char* vk_app_resolve_music_path(const char* override_path);

// Window callbacks update platform-owned input/quit state. Scancodes are
// truncated to the original 8-bit map. key_map_copy writes 128 status bytes.
void vk_key_down(uint32_t scancode);
void vk_key_up(uint32_t scancode);
void vk_pause_toggle(void);
void vk_request_quit(void);
void vk_platform_update_input(void);
int32_t vk_platform_quit_requested(void);
void vk_key_map_copy(uint8_t* destination);

// Shutdown callbacks stop and join workers before releasing their owner.
void vk_shutdown_input(void);
void vk_shutdown_audio(void);
void vk_shutdown_recording(void);
void vk_shutdown_diagnostics(void);
void vk_shutdown_timeline(void);
void vk_shutdown_present(void);
void vk_shutdown_selectors(void);
void vk_shutdown_platform(void);
void vk_shutdown_log_flush(void);
void vk_shutdown_log_shutdown(void);

// Diagnostic formatter is a C variadic bridge; the log subsystem owns output.
void vk_log_printf(const char* format, ...);

// P4 raster dispatch consumes the fixed record above and returns no status.
void vk_processorek_nevosolek_draw_triangle(
    const ProcessorekNevosolekDrawArgs* args);

// Assembly product lifecycle entrypoints. Startup returns 1 on full success,
// 0 after ordinary initialization failure and rollback. Shutdown is terminal.
int32_t asm_voodka_initialize_subsystems(
    const VoodkaAppStartupConfig* config);
void asm_shutdown_all(void);
void asm_shutdown_and_exit(void);

// Process-global selector and active-scene records are owned by the runtime.
extern uint64_t sel_base_table[512];
extern uint32_t vk_render_active_scene_id;

#if defined(__cplusplus)
} // extern "C"
#endif

#undef VOODKA_ABI_ASSERT

#endif // VOODKA_ABI_H
