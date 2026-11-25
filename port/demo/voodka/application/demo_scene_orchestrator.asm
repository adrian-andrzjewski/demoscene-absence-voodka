; demo_scene_orchestrator.asm - assembly demo entry.  Replaces the phase-1b smoke loop.
;
; DemoStart32 (Microsoft x64 ABI):
;       int DemoStart32(void* arenaBase, uint64_t arenaSize)
;
; Flow (mirrors DEMO.AS^ start32):
;   - Code32_addr = arenaBase
;   - _file_addr = LoadFile "voodka.dat"   (packed archive arena offset)
;   - _scr_Addr  = Demo backbuffer arena offset
;   - framebuffer_off = Demo framebuffer arena offset
;   - run the complete scene sequence (gratki, then gratki + woda)
;   - return 0
;
; Framebuffer/backbuffer offsets come from the platform via the bridge.

BITS 64
DEFAULT REL

%include "eos.inc"
%include "indexed_video.inc"
%include "archive_asset_lookup.inc"
%include "render_state.inc"

section .text

extern vk_load_internal_file
extern vk_framebuffer_offset
extern vk_backbuffer_offset
extern Code32_addr
extern eos_dispatch

extern _scr_Addr
extern _scrSel
extern _file_addr
extern _screen
extern GetModPos
extern ModPos

; shared tunnel tables (DEMO.AS^): _tableToonel arena offset, filled by the
; standalone vk_make_toonel (tunnel_table_generator.asm) at Start32 time.
global _tableToonel
section .bss
_tableToonel: resd 1
section .text
extern vk_make_toonel

%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) extern entry
%define VK_CUE(scene, position, effect, label)
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE

; Scene dispatch owns the active ID used by performance attribution and the
; reference indexed-output adapter. Both are scene-boundary stores, so neither
; adds work to frame or effect loops. vk_perf_report is idempotent.
extern perf_scene_id
extern vk_perf_report
extern vk_render_active_scene_id

%macro SCENE_ENTRY 1
        mov     dword [rel perf_scene_id], %1
        mov     dword [rel vk_render_active_scene_id], %1
%endmacro

global DemoStart32
DemoStart32:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        ; 7 pushes (56): entry RSP%16==8 -> after pushes ==0; sub 0x20 keeps 0.
        sub     rsp, 0x20
        mov     r12, rcx                ; preserve arenaBase before zeroing context storage

        ; One caller-owned frame and one serial worker live for the complete
        ; demo call. The worker carries per-renderer scratch; 64-byte alignment
        ; is established explicitly inside this stack allocation.
        ; Probe one page at a time so Windows commits the stack guard pages
        ; before the large frame/worker reservation is initialized below.
        mov     rax, rsp
        mov     ecx, 0x20400
.probe_context_stack:
        sub     rax, 0x1000
        mov     byte [rax], 0
        sub     ecx, 0x1000
        ja      .probe_context_stack
        sub     rsp, 0x20400
        mov     r13, rsp
        lea     r14, [rsp + RF_SIZE + 63]
        and     r14, -64
        xor     eax, eax
        mov     rdi, r13
        mov     ecx, RF_SIZE / 8
        rep stosq
        mov     rdi, r14
        mov     ecx, (RW_SCRATCH + VK_RENDER_WORKER_SCRATCH_BYTES) / 8
        rep stosq
        mov     [r14 + RW_FRAME], r13
        mov     dword [r14 + RW_WORKER_INDEX], 0
        mov     dword [r14 + RW_SCRATCH_BYTES], VK_RENDER_WORKER_SCRATCH_BYTES
        lea     r10, [r14 + RW_SCRATCH + RWS_SORT_BUCKETS]
        lea     r11, [r14 + RW_SCRATCH + RWS_SORT_ADDRS]
        xor     ecx, ecx
.sortScratch:
        mov     [r11 + rcx*8], r10
        add     r10, RWS_SORT_BUCKET_BYTES
        inc     ecx
        cmp     ecx, 16
        jne     .sortScratch

        ; preserve arenaBase in the shared compatibility symbol.
        mov     [rel Code32_addr], r12
        mov     [r13 + RF_ARENA_BASE], r12
        mov     dword [r13 + RF_WIDTH], VK_RENDER_WIDTH
        mov     dword [r13 + RF_HEIGHT], VK_RENDER_HEIGHT
        mov     dword [r13 + RF_PITCH], VK_RENDER_PITCH

        ; framebuffer_off = platform offset
        call    vk_framebuffer_offset
        mov     [rel framebuffer_off], eax
        mov     rdx, r12
        mov     eax, [rel framebuffer_off]
        add     rdx, rax
        mov     [r13 + RF_FRAMEBUFFER], rdx

        ; load the packed archive (name passed via dispatch)
        lea     rdx, [rel archive_name]
        mov     eax, EOS_LOAD_INTERNAL_FILE
        call    eos_dispatch
        mov     [rel _file_addr], eax

        ; _scr_Addr = the Demo backbuffer overlay offset
        call    vk_backbuffer_offset
        mov     [rel _scr_Addr], eax
        mov     rdx, r12
        mov     eax, [rel _scr_Addr]
        add     rdx, rax
        mov     [r13 + RF_BACKBUFFER], rdx
        mov     [r13 + RF_CURRENT_TARGET], rdx

        ; _scrSel = selector over the backbuffer (DEMO.AS^ allocates the
        ; screen selector at Start32; the tunnel and object scenes read _scrSel
        ; for gs_sel). Without this, standalone scene runs (--scene NAME, or legacy --part N) inherit
        ; tm_face writes to a null screen base.
        mov     eax, EOS_ALLOCATE_SELECTOR
        mov     esi, [rel _scr_Addr]
        add     rsi, qword [rel Code32_addr]
        mov     edi, 320*200
        call    eos_dispatch
        mov     [rel _scrSel], ax

        ; shared tunnel tables (built once in Start32, used by the tunnel parts)
        ; _tableToonel = 128000-byte arena table: u/v coordinates for 320x200.
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, 128000
        call    eos_dispatch
        mov     [rel _tableToonel], edx
        mov     rcx, rdx
        add     rcx, qword [rel Code32_addr]   ; real 128000-byte arena buffer
        call    vk_make_toonel

        ; ---- run the selected scene ----------------------------------------
        ; vk_get_entry_scene(): 0 = full sequence (default), 1..catalog count
        ; runs only that scene. The audio timeline was seeked by --scene or
        ; its numeric --part historical selector.
        extern vk_get_entry_scene
        call    vk_get_entry_scene
        test    eax, eax
        jz      .full_sequence
        cmp     eax, scene_entry_count
        ja      .full_sequence
        mov     r10d, eax
        mov     dword [rel perf_scene_id], eax
        mov     dword [rel vk_render_active_scene_id], eax
        dec     r10d
        lea     rax, [rel scene_entry_table]
        mov     rax, [rax + r10 * 8]
        mov     rcx, r13
        mov     rdx, r14
        call    rax
        jmp     .done

.full_sequence:
        xor     ebx, ebx
.scene_loop:
        cmp     ebx, scene_entry_count
        jae     .done
        lea     ecx, [rbx + 1]
        mov     dword [rel perf_scene_id], ecx
        mov     dword [rel vk_render_active_scene_id], ecx
        lea     rax, [rel scene_entry_table]
        mov     rax, [rax + rbx * 8]
        mov     rcx, r13
        mov     rdx, r14
        call    rax
        inc     ebx
        jmp     .scene_loop

.done:
        ; Phase-0: emit the stage/per-scene timing report. Idempotent, so the
        ; shutdown path may call it again on the early-quit routes.
        SCENE_ENTRY 0
        call    vk_perf_report
        xor     eax, eax
        add     rsp, 0x20420
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

section .data
archive_name: db "voodka.dat", 0

section .rdata
align 8
scene_entry_table:
%define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) dq entry
%define VK_CUE(scene, position, effect, label)
%include "scene_catalog.def"
%undef VK_CUE
%undef VK_SCENE
scene_entry_table_end:
scene_entry_count equ (scene_entry_table_end - scene_entry_table) / 8

section .note.GNU-stack noalloc noexec nowrite progbits
