; boot.asm - assembly demo entry.  Replaces the phase-1b smoke loop.
;
; DemoStart32 (Microsoft x64 ABI):
;       int DemoStart32(void* arenaBase, uint64_t arenaSize)
;
; Flow (mirrors DEMO.AS^ start32):
;   - Code32_addr = arenaBase
;   - _file_addr = LoadFile "voodka.dat"   (packed archive arena offset)
;   - _scr_Addr  = backbuffer arena offset (== platform kBackbufferOffset)
;   - framebuffer_off = platform framebuffer offset
;   - run the complete scene sequence (gratki, then gratki + woda)
;   - return 0
;
; Framebuffer/backbuffer offsets come from the platform via the bridge.

BITS 64
DEFAULT REL

%include "eos.inc"
%include "video.inc"
%include "vodka.inc"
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
; standalone vk_make_toonel (toonel.asm) at Start32 time.
global _tableToonel
section .bss
_tableToonel: resd 1
section .text
extern vk_make_toonel

extern scene_oko_szklo
extern scene_swiatynia_city
extern scene_tunel_wygibasy
extern scene_processorek_nevosolek
extern scene_torus_ustep_village
extern scene_gratki
extern scene_gratki_woda
extern scene_nad_czerwonym_lampa

; Phase-0 stage timing (eos_replace/perf.asm). perf_scene_id is a plain dword
; the accumulator reads at each frame boundary, so tagging a scene is a single
; store rather than a call. vk_perf_report is idempotent, so calling it from
; both the normal return and the shutdown path is safe.
extern perf_scene_id
extern vk_perf_report

; Tag the active scene for per-scene compose attribution.
%macro PERF_SCENE 1
        mov     dword [rel perf_scene_id], %1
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

        ; _scr_Addr = kBackbufferOffset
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
        ; vk_get_entry_scene(): 0 = full sequence (default), 1..8 = run only
        ; that scene. The audio timeline was seeked by --scene or its numeric
        ; --part historical selector.
        extern vk_get_entry_scene
        call    vk_get_entry_scene

        cmp     eax, 0
        je      .full_sequence
        cmp     eax, 1
        je      .single_oko_szklo
        cmp     eax, 2
        je      .single_swiatynia_city
        cmp     eax, 3
        je      .single_tunel_wygibasy
        cmp     eax, 4
        je      .single_processorek_nevosolek
        cmp     eax, 5
        je      .single_torus_ustep_village
        cmp     eax, 6
        je      .single_gratki
        cmp     eax, 7
        je      .single_gratki_woda
        cmp     eax, 8
        je      .single_nad_czerwonym_lampa
        ; unknown single part: default to the full slice
        jmp     .full_sequence

.single_oko_szklo:
        PERF_SCENE 1
        mov     rcx, r13
        mov     rdx, r14
        call    scene_oko_szklo
        jmp     .done
.single_swiatynia_city:
        PERF_SCENE 2
        mov     rcx, r13
        mov     rdx, r14
        call    scene_swiatynia_city
        jmp     .done
.single_tunel_wygibasy:
        PERF_SCENE 3
        mov     rcx, r13
        mov     rdx, r14
        call    scene_tunel_wygibasy
        jmp     .done
.single_processorek_nevosolek:
        PERF_SCENE 4
        mov     rcx, r13
        mov     rdx, r14
        call    scene_processorek_nevosolek
        jmp     .done
.single_torus_ustep_village:
        PERF_SCENE 5
        mov     rcx, r13
        mov     rdx, r14
        call    scene_torus_ustep_village
        jmp     .done
.single_gratki:
        PERF_SCENE 6
        mov     rcx, r13
        mov     rdx, r14
        call    scene_gratki
        jmp     .done
.single_gratki_woda:
        PERF_SCENE 7
        mov     rcx, r13
        mov     rdx, r14
        call    scene_gratki_woda
        jmp     .done
.single_nad_czerwonym_lampa:
        PERF_SCENE 8
        mov     rcx, r13
        mov     rdx, r14
        call    scene_nad_czerwonym_lampa
        jmp     .done

.full_sequence:
        ; current implemented slice: the eight scenes in order. processorek
        ; Nevosolek (multi-object 3D viewer) runs the full scene from its own
        ; ModPos window
        ; (0x0D40..0x1400) and hands off to torus ustep village (P5) at 0x1400.
        ; (run progress is reported centrally by the platform via the ModPos
        ; timeline; see port/platform/progress.cpp)
        PERF_SCENE 1
        mov     rcx, r13
        mov     rdx, r14
        call    scene_oko_szklo
        PERF_SCENE 2
        mov     rcx, r13
        mov     rdx, r14
        call    scene_swiatynia_city
        PERF_SCENE 3
        mov     rcx, r13
        mov     rdx, r14
        call    scene_tunel_wygibasy
        PERF_SCENE 4
        mov     rcx, r13
        mov     rdx, r14
        call    scene_processorek_nevosolek
        PERF_SCENE 5
        mov     rcx, r13
        mov     rdx, r14
        call    scene_torus_ustep_village
        PERF_SCENE 6
        mov     rcx, r13
        mov     rdx, r14
        call    scene_gratki
        PERF_SCENE 7
        mov     rcx, r13
        mov     rdx, r14
        call    scene_gratki_woda
        PERF_SCENE 8
        mov     rcx, r13
        mov     rdx, r14
        call    scene_nad_czerwonym_lampa

.done:
        ; Phase-0: emit the stage/per-scene timing report. Idempotent, so the
        ; shutdown path may call it again on the early-quit routes.
        PERF_SCENE 0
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

section .note.GNU-stack noalloc noexec nowrite progbits
