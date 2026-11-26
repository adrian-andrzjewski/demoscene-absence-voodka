; demo_host_coordinator.asm - shipped production host coordinator.
;
; This is the production replacement for app.cpp's host body.  It consumes
; the command-line values already parsed by demo_command_line.asm, preserves the
; existing logging/window/startup/seek/run/shutdown order, and leaves the
; complete C++ host in VOODKA_REFERENCE.exe as the differential oracle.

BITS 64
DEFAULT REL

%include "win64_abi.inc"
%include "demo_product_abi.inc"
%include "demo_memory_contract.inc"
%include "engine_window_abi.inc"
%include "window_title.inc"

extern vk_log_init
extern vk_log_printf
extern asm_voodka_arg_libxmp
extern asm_voodka_arg_record
extern asm_voodka_arg_diag
extern asm_voodka_arg_music
extern asm_voodka_arg_timeline
extern asm_voodka_arg_auto_pause
extern asm_voodka_arg_auto_close
extern asm_voodka_arg_fullscreen
extern vk_app_resolve_music_path
extern vk_engine_win32_window_create_configured_v1
extern demo_window_event_v1
extern asm_shutdown_set_window
extern asm_shutdown_all
extern asm_voodka_initialize_subsystems
extern asm_voodka_apply_entry_seek
extern vk_arena_get
extern vk_arena_size
extern asm_voodka_run_mode

global asm_voodka_host_main

section .bss
align 8
app_startup_config: resb DEMO_STARTUP_CONFIG_V1_SIZE
app_window_create_info: resb ENGINE_WINDOW_CREATE_INFO_V1_SIZE
app_window_handle: resq 1
app_window_error: resd 1

section .data
app_session_message: db "---- VOODKA x64 port session ----", 10, 0
app_start_message:   db "[app] VOODKA x64 port starting", 10, 0
app_record_message:  db "[app] recording to '%s'", 10, 0
app_no_record:       db "[app] no --record", 10, 0
app_diag_message:    db "[app] readback diag to '%s'", 10, 0
app_timeline_message: db "[app] A/V timeline to '%s'", 10, 0
app_presenter_message: db "[app] native x64 assembly presenter selected (production default)", 10, 0
app_reference_audio_message: db "[app] --libxmp-audio reference path selected", 10, 0
app_assembly_audio_message: db "[app] dedicated assembly audio selected (default)", 10, 0
app_pause_message:    db "[app] auto-pause after %ld ms (resume after 1 s)", 10, 0
app_close_message:    db "[app] auto-close after %ld ms", 10, 0
app_window_failure:   db "[app] assembly window bootstrap failed", 10, 0
align 2
app_window_title:
        VOODKA_EMIT_WINDOW_TITLE_W

%define CS_HREDRAW                  0x0002
%define CS_VREDRAW                  0x0001
%define WS_OVERLAPPEDWINDOW         0x00CF0000
%define WS_POPUP                    0x80000000
%define WS_EX_TOPMOST               0x00000008

section .text

; int asm_voodka_host_main(HINSTANCE hInst, LPSTR ignoredCommandLine, int,
;                          DemoEntryFn demoEntry)
asm_voodka_host_main:
        push    rbp
        mov     rbp, rsp
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x30                    ; 32-byte shadow + 16-byte locals
        mov     r12, rcx                     ; HINSTANCE
        mov     [rbp - 0x30], r9             ; preserve product-supplied entry

        call    vk_log_init
        lea     rcx, [rel app_start_message]
        call    vk_log_printf

        ; Fill the fixed startup record from assembly-owned argument storage.
        lea     r15, [rel app_startup_config]
        mov     [r15 + DEMO_STARTUP_CONFIG_V1_ASM_PRESENTER], dword 1
        mov     [r15 + DEMO_STARTUP_CONFIG_V1_ARENA_RESERVED_PREFIX], dword VOODKA_DEMO_ARENA_RESERVED_PREFIX_BYTES

        call    asm_voodka_arg_record
        mov     [r15 + DEMO_STARTUP_CONFIG_V1_REC_DIR], rax
        test    rax, rax
        jz      .no_record
        lea     rcx, [rel app_record_message]
        mov     rdx, rax
        call    vk_log_printf
        jmp     .record_done
.no_record:
        lea     rcx, [rel app_no_record]
        call    vk_log_printf
.record_done:

        call    asm_voodka_arg_diag
        mov     [r15 + DEMO_STARTUP_CONFIG_V1_DIAG_DIR], rax
        test    rax, rax
        jz      .diag_done
        lea     rcx, [rel app_diag_message]
        mov     rdx, rax
        call    vk_log_printf
.diag_done:

        call    asm_voodka_arg_timeline
        mov     [r15 + DEMO_STARTUP_CONFIG_V1_TIMELINE_PATH], rax
        test    rax, rax
        jz      .timeline_done
        lea     rcx, [rel app_timeline_message]
        mov     rdx, rax
        call    vk_log_printf
.timeline_done:

        lea     rcx, [rel app_presenter_message]
        call    vk_log_printf

        call    asm_voodka_arg_libxmp
        and     eax, 1
        mov     [r15 + DEMO_STARTUP_CONFIG_V1_REFERENCE_AUDIO], eax
        mov     ecx, 1
        sub     ecx, eax
        mov     [r15 + DEMO_STARTUP_CONFIG_V1_ASM_AUDIO], ecx
        test    eax, eax
        jz      .assembly_audio
        lea     rcx, [rel app_reference_audio_message]
        call    vk_log_printf
        jmp     .audio_log_done
.assembly_audio:
        lea     rcx, [rel app_assembly_audio_message]
        call    vk_log_printf
.audio_log_done:

        call    asm_voodka_arg_auto_pause
        mov     [r15 + DEMO_STARTUP_CONFIG_V1_AUTO_PAUSE_MS], eax
        test    eax, eax
        js      .pause_done
        lea     rcx, [rel app_pause_message]
        movsxd  rdx, eax
        call    vk_log_printf
.pause_done:

        call    asm_voodka_arg_auto_close
        mov     [r15 + DEMO_STARTUP_CONFIG_V1_AUTO_CLOSE_MS], eax
        test    eax, eax
        js      .close_done
        lea     rcx, [rel app_close_message]
        movsxd  rdx, eax
        call    vk_log_printf
.close_done:

        call    asm_voodka_arg_music
        mov     rcx, rax
        call    vk_app_resolve_music_path
        mov     [r15 + DEMO_STARTUP_CONFIG_V1_MUSIC_PATH], rax

        ; Demo policy selects the title, 1280x800 client size, and the
        ; windowed versus borderless-primary-monitor profile. Engine owns the
        ; Win32 class/window lifecycle and message procedure.
        lea     r14, [rel app_window_create_info]
        mov     dword [r14 + ENGINE_WINDOW_CREATE_INFO_V1_STRUCT_SIZE], ENGINE_WINDOW_CREATE_INFO_V1_SIZE
        mov     dword [r14 + ENGINE_WINDOW_CREATE_INFO_V1_LAYOUT], ENGINE_WINDOW_LAYOUT_CENTERED_WORK_AREA_V1
        mov     [r14 + ENGINE_WINDOW_CREATE_INFO_V1_INSTANCE], r12
        lea     rax, [rel app_window_title]
        mov     [r14 + ENGINE_WINDOW_CREATE_INFO_V1_TITLE], rax
        mov     dword [r14 + ENGINE_WINDOW_CREATE_INFO_V1_CLIENT_WIDTH], 1280
        mov     dword [r14 + ENGINE_WINDOW_CREATE_INFO_V1_CLIENT_HEIGHT], 800
        mov     dword [r14 + ENGINE_WINDOW_CREATE_INFO_V1_CLASS_STYLE], CS_HREDRAW | CS_VREDRAW
        mov     dword [r14 + ENGINE_WINDOW_CREATE_INFO_V1_WINDOW_STYLE], WS_OVERLAPPEDWINDOW
        mov     dword [r14 + ENGINE_WINDOW_CREATE_INFO_V1_EXTENDED_STYLE], WS_EX_TOPMOST
        mov     dword [r14 + ENGINE_WINDOW_CREATE_INFO_V1_FLAGS], ENGINE_WINDOW_CREATE_SHOW_V1 | ENGINE_WINDOW_CREATE_FOCUS_V1 | ENGINE_WINDOW_CREATE_POST_QUIT_ON_DESTROY_V1
        lea     rax, [rel demo_window_event_v1]
        mov     [r14 + ENGINE_WINDOW_CREATE_INFO_V1_EVENT_CALLBACK], rax
        mov     qword [r14 + ENGINE_WINDOW_CREATE_INFO_V1_EVENT_CONTEXT], 0
        call    asm_voodka_arg_fullscreen
        test    eax, eax
        jz      .window_config_ready
        mov     dword [r14 + ENGINE_WINDOW_CREATE_INFO_V1_LAYOUT], ENGINE_WINDOW_LAYOUT_PRIMARY_MONITOR_V1
        mov     dword [r14 + ENGINE_WINDOW_CREATE_INFO_V1_WINDOW_STYLE], WS_POPUP
.window_config_ready:
        lea     rcx, [rel app_window_create_info]
        lea     rdx, [rel app_window_handle]
        xor     r8d, r8d                    ; optional geometry is not logged here
        lea     r9, [rel app_window_error]
        call    vk_engine_win32_window_create_configured_v1
        test    eax, eax
        jz      .window_create_failed
        mov     r13, [rel app_window_handle] ; opaque Engine window handle
        test    r13, r13
        jnz     .window_ready
.window_create_failed:
        lea     rcx, [rel app_window_failure]
        call    vk_log_printf
        call    asm_shutdown_all
        mov     eax, 1
        jmp     .done
.window_ready:
        mov     [r15 + DEMO_STARTUP_CONFIG_V1_HWND], r13
        mov     rcx, r13
        call    asm_shutdown_set_window

        mov     rcx, r15
        call    asm_voodka_initialize_subsystems
        test    eax, eax
        jz      .done                       ; coordinator already rolled back

        call    asm_voodka_apply_entry_seek
        call    vk_arena_get
        mov     r14, rax
        call    vk_arena_size
        mov     rdx, rax
        mov     rcx, r14
        mov     r8, [rbp - 0x30]             ; Demo entry callback
        call    asm_voodka_run_mode
        mov     r13d, eax                    ; application result
        call    asm_shutdown_all
        mov     eax, r13d
.done:
        add     rsp, 0x30
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
