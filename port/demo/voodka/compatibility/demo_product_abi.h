// demo_product_abi.h - fixed-width host and exact-product Demo services.
#ifndef DEMO_PRODUCT_ABI_H
#define DEMO_PRODUCT_ABI_H

#include <stddef.h>
#include <stdint.h>

#if defined(__cplusplus)
#define DEMO_PRODUCT_ABI_ASSERT(condition, message) static_assert(condition, message)
#else
#define DEMO_PRODUCT_ABI_ASSERT(condition, message) _Static_assert(condition, message)
#endif

// Product root configuration passed to the Demo startup coordinator. Pointer
// fields are process addresses in the Windows x64 ABI. The NASM layout table
// and C offsetof assertions keep this record aligned across both languages.
typedef struct DemoProductStartupConfigV1 {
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
    uint32_t arenaReservedPrefixBytes;
} DemoProductStartupConfigV1;

DEMO_PRODUCT_ABI_ASSERT(sizeof(void*) == 8,
                        "Demo product ABI requires 64-bit pointers");
DEMO_PRODUCT_ABI_ASSERT(offsetof(DemoProductStartupConfigV1, hwnd) == 0,
                        "DemoProductStartupConfigV1.hwnd offset");
DEMO_PRODUCT_ABI_ASSERT(offsetof(DemoProductStartupConfigV1, recDir) == 8,
                        "DemoProductStartupConfigV1.recDir offset");
DEMO_PRODUCT_ABI_ASSERT(offsetof(DemoProductStartupConfigV1, diagDir) == 16,
                        "DemoProductStartupConfigV1.diagDir offset");
DEMO_PRODUCT_ABI_ASSERT(offsetof(DemoProductStartupConfigV1, timelinePath) == 24,
                        "DemoProductStartupConfigV1.timelinePath offset");
DEMO_PRODUCT_ABI_ASSERT(offsetof(DemoProductStartupConfigV1, musicPath) == 32,
                        "DemoProductStartupConfigV1.musicPath offset");
DEMO_PRODUCT_ABI_ASSERT(offsetof(DemoProductStartupConfigV1, asmAudio) == 40,
                        "DemoProductStartupConfigV1.asmAudio offset");
DEMO_PRODUCT_ABI_ASSERT(offsetof(DemoProductStartupConfigV1, referenceAudio) == 44,
                        "DemoProductStartupConfigV1.referenceAudio offset");
DEMO_PRODUCT_ABI_ASSERT(offsetof(DemoProductStartupConfigV1, asmPresenter) == 48,
                        "DemoProductStartupConfigV1.asmPresenter offset");
DEMO_PRODUCT_ABI_ASSERT(offsetof(DemoProductStartupConfigV1, autoPauseMs) == 52,
                        "DemoProductStartupConfigV1.autoPauseMs offset");
DEMO_PRODUCT_ABI_ASSERT(offsetof(DemoProductStartupConfigV1, autoCloseMs) == 56,
                        "DemoProductStartupConfigV1.autoCloseMs offset");
DEMO_PRODUCT_ABI_ASSERT(
    offsetof(DemoProductStartupConfigV1, arenaReservedPrefixBytes) == 60,
    "DemoProductStartupConfigV1.arenaReservedPrefixBytes offset");
DEMO_PRODUCT_ABI_ASSERT(sizeof(DemoProductStartupConfigV1) == 64,
                        "DemoProductStartupConfigV1 size");

#if defined(__cplusplus)
extern "C" {
#endif

// Demo-owned controller used by the exact assembly audio path and the
// reference product's optional assembly-audio mode.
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
int32_t vk_audio_is_paused(void);

// Exact-product service adapters. Demo owns these legacy calls and translates
// them to Engine services while preserving their existing symbol contract.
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
uint32_t vk_input_shutdown_impl(void);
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

int32_t vk_platform_init_impl(uint32_t reserved_prefix_bytes);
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
void vk_log_printf(const char* format, ...);

// Application-mode adapters are owned by the Demo/product composition. Init
// functions return 1 on success and 0 on failure; shutdown_and_exit is terminal.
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
int32_t vk_app_platform_init(uint32_t reserved_prefix_bytes);
int32_t vk_app_quit_requested(void);
void vk_app_shutdown_all(void);
void vk_app_shutdown_and_exit(void);
uint32_t vk_app_timer_init(void);
void vk_app_log_timer_failure(uint32_t status);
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

// Demo event adapters called by the Engine window event callback.
void vk_key_down(uint32_t scancode);
void vk_key_up(uint32_t scancode);
void vk_pause_toggle(void);
void vk_request_quit(void);
void vk_platform_update_input(void);
int32_t vk_platform_quit_requested(void);

// Product shutdown callbacks stop workers before releasing their owners.
uint32_t vk_shutdown_input(void);
void vk_shutdown_audio(void);
void vk_shutdown_recording(void);
void vk_shutdown_diagnostics(void);
void vk_shutdown_timeline(void);
void vk_shutdown_present(void);
void vk_shutdown_selectors(void);
void vk_shutdown_platform(void);
void vk_shutdown_log_flush(void);
void vk_shutdown_log_shutdown(void);

int32_t asm_voodka_initialize_subsystems(
    const DemoProductStartupConfigV1* config);
void asm_shutdown_all(void);
void asm_shutdown_and_exit(void);

#if defined(__cplusplus)
} // extern "C"
#endif

#undef DEMO_PRODUCT_ABI_ASSERT

#endif // DEMO_PRODUCT_ABI_H
