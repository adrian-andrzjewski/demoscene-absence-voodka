; bridge_application.asm - shipped application/startup bridge.
;
; This replaces the production bridge.cpp body.  Every operation below is a
; narrow C ABI service used by the NASM host/core, and every implementation it
; forwards to is already native assembly.  The C++ bridge remains in the
; reference executable as the behavioral oracle.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

extern vk_audio_seek_rows_impl
extern vk_audio_seek_ms_impl
extern vk_audio_seek_order_impl
extern vk_progress_init
extern vk_input_init_impl
extern vk_platform_init_impl
extern vk_input_quit_requested_impl
extern vk_timer_init
extern vk_timeline_init
extern vk_recording_init_impl
extern vk_audio_set_assembly_mode_impl
extern vk_audio_init_impl
extern vk_renderer_set_assembly_presenter_impl
extern vk_renderer_present_init_impl
extern vk_diagnostics_readback_init_impl
extern vk_diagnostics_self_test_pattern_impl
extern vk_diagnostics_readback_enabled_impl
extern vk_renderer_present_frame_impl
extern vk_audio_self_check_impl
extern vk_input_key_down_impl
extern vk_input_key_up_impl
extern vk_pause_toggle_impl
extern vk_input_request_quit_impl
extern vk_input_update_impl
extern asm_shutdown_all
extern asm_shutdown_and_exit
extern asm_voodka_resolve_music_path
extern vk_log_printf

global vk_app_seek_modpos
global vk_app_seek_ms
global vk_app_seek_order
global vk_app_seek_part
global vk_app_seek_scene
global vk_scene_part_from_name
global vk_app_no_entry_seek
global vk_app_log_selftest
global vk_app_selftest_pattern
global vk_app_diag_readback_enabled
global vk_app_present_frame
global vk_app_log_audio_check
global vk_app_audio_self_check
global vk_app_log_demo_start
global vk_app_log_cpu_renderer_impl
global vk_app_progress_init
global vk_app_input_init
global vk_app_platform_init
global vk_app_quit_requested
global vk_app_shutdown_all
global vk_app_shutdown_and_exit
global vk_app_timer_init
global vk_app_timeline_init
global vk_app_rec_init
global vk_app_log_music
global vk_app_audio_set_mode
global vk_app_audio_init
global vk_app_log_input_failure
global vk_app_log_arena_failure
global vk_app_log_timer_failure
global vk_app_log_audio_failure
global vk_app_set_assembly_presenter
global vk_app_present_init
global vk_app_diag_init
global vk_app_log_present_failure
global vk_app_log_automation_failure
global vk_app_log_automation
global vk_app_resolve_music_path
global vk_set_entry_scene
global vk_get_entry_scene
global vk_key_down
global vk_key_up
global vk_pause_toggle
global vk_request_quit
global vk_platform_update_input
global vk_platform_quit_requested

section .bss
align 4
app_entry_scene: resd 1

section .rdata
app_empty_string: db 0
app_none_string: db '(none)', 0
app_unknown_scene: db 'unknown scene', 0
app_enabled_string: db 'enabled', 0
app_off_string: db 'off', 0

app_seek_modpos_format: db '[app] seek --modpos %ld -> reached ModPos %u', 10, 0
app_seek_ms_format: db '[app] seek --ms %ld -> reached ModPos %u', 10, 0
app_seek_order_format: db '[app] seek --order %ld -> reached ModPos %u', 10, 0
app_seek_part_format: db '[app] seek --part %ld (%s) -> ModPos 0x%x reached %u', 10, 0
app_seek_scene_format: db '[app] seek --scene %s -> ModPos 0x%x reached %u', 10, 0
app_no_seek_format: db '[app] no entry seek (module starts at beginning)', 10, 0
app_selftest_format: db '[app] SELF-TEST: rendering known pattern', 10, 0
app_audio_check_format: db '[app] AUDIO CHECK: running %d s', 10, 0
app_demo_start_format: db '[app] arena=%p starting demo core', 10, 0
app_cpu_renderer_format: db '[app] CPU renderer: %s', 10, 0
app_cpu_renderer_scalar_auto: db 'scalar (auto fallback)', 0
app_cpu_renderer_scalar_forced: db 'scalar (forced)', 0
app_cpu_renderer_avx2_auto: db 'AVX2 P7 mix (auto; transforms/visibility scalar)', 0
app_cpu_renderer_avx2_forced: db 'AVX2 candidate kernels (forced)', 0
app_cpu_renderer_invalid: db 'invalid --cpu-renderer (expected auto|scalar|avx2)', 0
app_cpu_renderer_unavailable: db 'AVX2 requested but unavailable with OS YMM state', 0
app_music_format: db "[app] music module: '%s'", 10, 0
app_input_failure_format: db '[app] input watcher init failed', 10, 0
app_arena_failure_format: db '[app] arena init failed', 10, 0
app_timer_failure_format: db '[app] timer initialization failed (status=%u)', 10, 0
app_reference_audio_failure: db '[app] reference audio initialization failed', 10, 0
app_assembly_audio_failure: db '[app] assembly audio initialization failed', 10, 0
app_present_failure_format: db '[app] D3D11 init failed', 10, 0
app_automation_failure_format: db '[app] lifecycle automation initialization failed', 10, 0
app_automation_format: db '[app] lifecycle automation: pause=%s close=%s', 10, 0

align 8
scene_name_table:
        dq 0
%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) dq display_label
%define VK_CUE(scene, position, effect, label)
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE
scene_name_table_end:
scene_name_count equ (scene_name_table_end - scene_name_table) / 8 - 1

align 8
scene_token_table:
%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) dq token_label
%define VK_CUE(scene, position, effect, label)
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE
scene_token_table_end:
scene_token_count equ (scene_token_table_end - scene_token_table) / 8

align 4
scene_id_table:
%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) dd id
%define VK_CUE(scene, position, effect, label)
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE

%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) token_label: db token, 0
%define VK_CUE(scene, position, effect, label)
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE

%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) display_label: db display, 0
%define VK_CUE(scene, position, effect, label)
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE

section .text

; int scene_token_equals(const char* token, const char* expected)
scene_token_equals:
        xor     eax, eax
.compare:
        mov     r8b, [rcx]
        mov     r9b, [rdx]
        cmp     r8b, '_'
        jne     .token_not_underscore
        mov     r8b, '-'
.token_not_underscore:
        cmp     r9b, '_'
        jne     .expected_not_underscore
        mov     r9b, '-'
.expected_not_underscore:
        movzx   r10d, r8b
        sub     r10d, 'A'
        cmp     r10d, 'Z' - 'A'
        ja      .token_lower
        add     r8b, 'a' - 'A'
.token_lower:
        movzx   r10d, r9b
        sub     r10d, 'A'
        cmp     r10d, 'Z' - 'A'
        ja      .expected_lower
        add     r9b, 'a' - 'A'
.expected_lower:
        cmp     r8b, r9b
        jne     .not_equal
        test    r8b, r8b
        je      .equal
        inc     rcx
        inc     rdx
        jmp     .compare
.equal:
        mov     eax, 1
.not_equal:
        ret

; const char* scene_name_for_part(uint32_t part)
scene_name_for_part:
        cmp     ecx, scene_name_count
        ja      .unknown
        lea     rax, [rel scene_name_table]
        mov     rax, [rax + rcx * 8]
        test    rax, rax
        jnz     .done
.unknown:
        lea     rax, [rel app_unknown_scene]
.done:
        ret

; uint32_t vk_app_seek_modpos(uint32_t requested)
vk_app_seek_modpos:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        sub     rsp, 0x20
        mov     r12d, ecx
        call    vk_audio_seek_rows_impl
        mov     r13d, eax
        lea     rcx, [rel app_seek_modpos_format]
        movsxd  rdx, r12d
        mov     r8d, r13d
        call    vk_log_printf
        mov     eax, r13d
        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rbp
        ret

; uint32_t vk_app_seek_ms(int ms)
vk_app_seek_ms:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        sub     rsp, 0x20
        mov     r12d, ecx
        call    vk_audio_seek_ms_impl
        mov     r13d, eax
        lea     rcx, [rel app_seek_ms_format]
        movsxd  rdx, r12d
        mov     r8d, r13d
        call    vk_log_printf
        mov     eax, r13d
        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rbp
        ret

; uint32_t vk_app_seek_order(int order)
vk_app_seek_order:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        sub     rsp, 0x20
        mov     r12d, ecx
        call    vk_audio_seek_order_impl
        mov     r13d, eax
        lea     rcx, [rel app_seek_order_format]
        movsxd  rdx, r12d
        mov     r8d, r13d
        call    vk_log_printf
        mov     eax, r13d
        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rbp
        ret

; void vk_app_seek_part(uint32_t part, uint32_t modpos)
vk_app_seek_part:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x28
        mov     r12d, ecx
        mov     r13d, edx
        mov     ecx, r13d
        call    vk_audio_seek_rows_impl
        mov     r14d, eax
        mov     ecx, r12d
        call    scene_name_for_part
        mov     r10, rax
        lea     rcx, [rel app_seek_part_format]
        movsxd  rdx, r12d
        mov     r8, r10
        mov     r9d, r13d
        mov     dword [rsp + 0x20], r14d
        call    vk_log_printf
        mov     ecx, r12d
        call    vk_set_entry_scene
        mov     eax, r14d
        add     rsp, 0x28
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

; void vk_app_seek_scene(uint32_t part, uint32_t modpos)
vk_app_seek_scene:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x28
        mov     r12d, ecx
        mov     r13d, edx
        mov     ecx, r13d
        call    vk_audio_seek_rows_impl
        mov     r14d, eax
        mov     ecx, r12d
        call    scene_name_for_part
        mov     r10, rax
        lea     rcx, [rel app_seek_scene_format]
        mov     rdx, r10
        mov     r8d, r13d
        mov     r9d, r14d
        call    vk_log_printf
        mov     ecx, r12d
        call    vk_set_entry_scene
        mov     eax, r14d
        add     rsp, 0x28
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

; int vk_scene_part_from_name(const char* token)
vk_scene_part_from_name:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        mov     [rbp - 8], rcx
        test    rcx, rcx
        jz      .scene_zero
        mov     dword [rbp - 12], 0
.scene_lookup:
        mov     eax, [rbp - 12]
        cmp     eax, scene_token_count
        jae     .scene_zero
        lea     rdx, [rel scene_token_table]
        mov     rdx, [rdx + rax * 8]
        mov     rcx, [rbp - 8]
        call    scene_token_equals
        test    eax, eax
        jnz     .scene_match
        inc     dword [rbp - 12]
        jmp     .scene_lookup
.scene_match:
        mov     eax, [rbp - 12]
        lea     rdx, [rel scene_id_table]
        mov     eax, [rdx + rax * 4]
        jmp     .scene_done
.scene_zero:
        xor     eax, eax
.scene_done:
        add     rsp, 0x20
        pop     rbp
        ret

vk_app_no_entry_seek:
        sub     rsp, 0x28
        lea     rcx, [rel app_no_seek_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_log_selftest:
        sub     rsp, 0x28
        lea     rcx, [rel app_selftest_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_selftest_pattern:
        jmp     vk_diagnostics_self_test_pattern_impl

vk_app_diag_readback_enabled:
        sub     rsp, 0x28
        call    vk_diagnostics_readback_enabled_impl
        movzx   eax, al
        add     rsp, 0x28
        ret

vk_app_present_frame:
        jmp     vk_renderer_present_frame_impl

vk_app_log_audio_check:
        sub     rsp, 0x28
        mov     edx, ecx
        lea     rcx, [rel app_audio_check_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_audio_self_check:
        jmp     vk_audio_self_check_impl

vk_app_log_demo_start:
        sub     rsp, 0x28
        mov     rdx, rcx
        lea     rcx, [rel app_demo_start_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

; void vk_app_log_cpu_renderer_impl(int selectedOrError, int requestedMode)
vk_app_log_cpu_renderer_impl:
        sub     rsp, 0x28
        test    ecx, ecx
        js      .error
        jz      .scalar
        cmp     edx, 2
        je      .avx2_forced
        lea     rdx, [rel app_cpu_renderer_avx2_auto]
        jmp     .log
.avx2_forced:
        lea     rdx, [rel app_cpu_renderer_avx2_forced]
        jmp     .log
.scalar:
        cmp     edx, 1
        je      .scalar_forced
        lea     rdx, [rel app_cpu_renderer_scalar_auto]
        jmp     .log
.scalar_forced:
        lea     rdx, [rel app_cpu_renderer_scalar_forced]
        jmp     .log
.error:
        cmp     ecx, -2
        jne     .invalid
        lea     rdx, [rel app_cpu_renderer_unavailable]
        jmp     .log
.invalid:
        lea     rdx, [rel app_cpu_renderer_invalid]
.log:
        lea     rcx, [rel app_cpu_renderer_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_progress_init:
        jmp     vk_progress_init

vk_app_input_init:
        sub     rsp, 0x28
        call    vk_input_init_impl
        movzx   eax, al
        add     rsp, 0x28
        ret

vk_app_platform_init:
        sub     rsp, 0x28
        call    vk_platform_init_impl
        movzx   eax, al
        add     rsp, 0x28
        ret

vk_app_quit_requested:
        sub     rsp, 0x28
        call    vk_input_quit_requested_impl
        movzx   eax, al
        add     rsp, 0x28
        ret

vk_app_shutdown_all:
        jmp     asm_shutdown_all

vk_app_shutdown_and_exit:
        jmp     asm_shutdown_and_exit

vk_app_timer_init:
        jmp     vk_timer_init

vk_app_log_timer_failure:
        sub     rsp, 0x28
        mov     edx, ecx
        lea     rcx, [rel app_timer_failure_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_timeline_init:
        jmp     vk_timeline_init

vk_app_rec_init:
        jmp     vk_recording_init_impl

vk_app_log_music:
        sub     rsp, 0x28
        mov     rdx, rcx
        test    rcx, rcx
        jz      .music_none
        cmp     byte [rcx], 0
        jnz     .music_log
.music_none:
        lea     rdx, [rel app_none_string]
.music_log:
        lea     rcx, [rel app_music_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_audio_set_mode:
        jmp     vk_audio_set_assembly_mode_impl

vk_app_audio_init:
        test    rcx, rcx
        jnz     .audio_path_ready
        lea     rcx, [rel app_empty_string]
.audio_path_ready:
        jmp     vk_audio_init_impl

vk_app_log_input_failure:
        sub     rsp, 0x28
        lea     rcx, [rel app_input_failure_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_log_arena_failure:
        sub     rsp, 0x28
        lea     rcx, [rel app_arena_failure_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_log_audio_failure:
        sub     rsp, 0x28
        test    ecx, ecx
        jz      .assembly_failure
        lea     rcx, [rel app_reference_audio_failure]
        jmp     .audio_failure_log
.assembly_failure:
        lea     rcx, [rel app_assembly_audio_failure]
.audio_failure_log:
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_set_assembly_presenter:
        jmp     vk_renderer_set_assembly_presenter_impl

vk_app_present_init:
        sub     rsp, 0x28
        call    vk_renderer_present_init_impl
        movzx   eax, al
        add     rsp, 0x28
        ret

vk_app_diag_init:
        jmp     vk_diagnostics_readback_init_impl

vk_app_log_present_failure:
        sub     rsp, 0x28
        lea     rcx, [rel app_present_failure_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_log_automation_failure:
        sub     rsp, 0x28
        lea     rcx, [rel app_automation_failure_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_log_automation:
        sub     rsp, 0x28
        mov     r9d, edx
        test    ecx, ecx
        jns     .pause_enabled
        lea     rdx, [rel app_off_string]
        jmp     .pause_ready
.pause_enabled:
        lea     rdx, [rel app_enabled_string]
.pause_ready:
        test    r9d, r9d
        jns     .close_enabled
        lea     r8, [rel app_off_string]
        jmp     .automation_log
.close_enabled:
        lea     r8, [rel app_enabled_string]
.automation_log:
        lea     rcx, [rel app_automation_format]
        call    vk_log_printf
        add     rsp, 0x28
        ret

vk_app_resolve_music_path:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20
        xor     edx, edx                    ; embedded module needs no root
        call    asm_voodka_resolve_music_path
        add     rsp, 0x20
        pop     rbp
        ret

vk_set_entry_scene:
        mov     [rel app_entry_scene], ecx
        ret

vk_get_entry_scene:
        mov     eax, [rel app_entry_scene]
        ret

vk_key_down:
        movzx   ecx, cl
        jmp     vk_input_key_down_impl

vk_key_up:
        movzx   ecx, cl
        jmp     vk_input_key_up_impl

vk_pause_toggle:
        jmp     vk_pause_toggle_impl

vk_request_quit:
        jmp     vk_input_request_quit_impl

vk_platform_update_input:
        jmp     vk_input_update_impl

vk_platform_quit_requested:
        sub     rsp, 0x28
        call    vk_input_quit_requested_impl
        movzx   eax, al
        add     rsp, 0x28
        ret

section .rdata

section .note.GNU-stack noalloc noexec nowrite progbits
