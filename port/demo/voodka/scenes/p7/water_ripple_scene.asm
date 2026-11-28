; p7.asm - NASM x64 port of CODE/P7/P7.AS^  (7-phase water ripples, part 7).
;
; Translation notes:
;   - Two data blobs per phase via vodka <idxA>,<idxB>; mieszanie blends
;     _pulse over _obrazek2 into _obrazek.
;   - woda (drop injection) uses tablica3 + licznik + ramki; ported inline.
;   - The water sim (calculateWater/drawWater/MUL160) is water.inc.
;   - ModPos thresholds drive the phase ladder:
;       1d1f -> 1d3f -> 1e1f -> 1e3f -> 1f1f -> 1f3f, then a fade window
;       (each fade step = (ModPos & 3f) - 14, clamped) until 203f exits.

BITS 64
DEFAULT REL

%include "eos.inc"
%include "indexed_video.inc"
%include "palette_operations.inc"
%include "archive_asset_lookup.inc"
%include "render_state.inc"
%include "demo_render_contract.inc"
%include "water_ripple.inc"
%include "water_types.inc"
%include "water_scene_submit.inc"

extern vk_enhanced_begin_frame
extern vk_enhanced_end_frame
extern vk_water_submit_scene_v1
extern _screen
extern _scr_Addr
extern ModPos
extern GetModPos
extern Code32_addr
extern eos_dispatch
extern white
extern vk_p7_mix
extern _obrazek, _bufor1, _bufor2

section .data
; P7-only water state. Shared arena offsets live in water_state.asm.
ramki:      dd 0
_water_float: dd 0
_paleta:    dd 0
_bufor3:    dd 0
_obrazek2:  dd 0
ofset:      dd 0
x_of:       dd 10
y_of:       dd 50
x_jest:     db 0
y_jest:     db 0
global gratki_woda_water_state
gratki_woda_water_state: times VK_WATER_SCENE_STATE_V1_SIZE db 0
_pulse:     dd 0
_pulseW:    dd 0
znikanie:   dd 0
; per-phase exit thresholds
phase_exit: dd 0

section .text

%macro P7_RENDER_ARGS 0
        mov     rcx, [rsp + 0x20]
        mov     rdx, [rsp + 0x28]
        lea     r8, [rdx + RW_SCRATCH + RWS_EFFECT]
        mov     eax, [rel gratki_woda_water_state + WST1_PAGE]
        mov     [r8 + RE_PARAM], eax
%endmacro

; ------------------------------------------------------------------ woda ----
%macro woda 0
        mov     eax, [rel gratki_woda_water_state + WST1_DROP_CURSOR]
        and     eax, 127
        lea     rcx, [rel tablica3]
        mov     ebx, [rcx + rax*4]
        mov     [rel ofset], ebx
        mov     esi, [rel _bufor1]
        add     rsi, qword [rel Code32_addr]
        mov     eax, ebx
        mov     byte [rsi + rax], 0xFF
        mov     eax, [rel ramki]
        add     [rel gratki_woda_water_state + WST1_DROP_CURSOR], eax
%endmacro

; ----------------------------------------------------------------- mieszanie
mieszanie:
        push    rbp
        mov     rbp, rsp
        push    rsi
        push    rdi
        push    rbx
        push    r13
        mov     esi, [rel _pulseW]
        add     rsi, qword [rel Code32_addr]
        mov     edi, [rel _bufor1]
        add     rdi, qword [rel Code32_addr]
        mov     ecx, 32000/4
        rep movsd

        mov     r13d, [rel _obrazek2]
        add     r13, qword [rel Code32_addr]
        mov     edi, [rel _obrazek]
        add     rdi, qword [rel Code32_addr]
        mov     esi, [rel _pulse]
        add     rsi, qword [rel Code32_addr]
        mov     rcx, rdi
        mov     rdx, rsi
        mov     r8, r13
        mov     r9d, 160*100
        sub     rsp, 0x20
        call    vk_p7_mix
        add     rsp, 0x20
        pop     r13
        pop     rbx
        pop     rdi
        pop     rsi
        pop     rbp
        ret

%macro P7_WATER_CMD 0
        mov     rcx, [rbp + 16]
        mov     rdx, [rbp + 24]
        call    vk_enhanced_begin_frame
        test    eax, eax
        jz      %%legacy
        sub     rsp, 0x60
        mov     dword [rsp + 0x20 + WSS1_VERSION], VK_WATER_SCENE_SUBMIT_VERSION_1
        mov     dword [rsp + 0x20 + WSS1_STRUCT_SIZE], VK_WATER_SCENE_SUBMIT_V1_SIZE
        mov     dword [rsp + 0x20 + WSS1_SCENE_ID], VK_WATER_SCENE_P7
        mov     dword [rsp + 0x20 + WSS1_DOMAIN_KIND], VK_WATER_DOMAIN_SCREEN_RECT
        mov     dword [rsp + 0x20 + WSS1_FLAGS], VK_WATER_COMMAND_FLAG_REFLECTION
        mov     eax, [rel ModPos]
        and     eax, 0xff
        mov     dword [rsp + 0x20 + WSS1_PHASE], eax
        mov     rax, [rbp + 24]
        mov     [rsp + 0x20 + WSS1_WORKER], rax
        mov     eax, [rel gratki_woda_water_state + WST1_PAGE]
        and     eax, 1
        mov     esi, [rel _bufor1]
        test    eax, eax
        jz      %%field
        mov     esi, [rel _bufor2]
%%field:
        add     rsi, qword [rel Code32_addr]
        mov     [rsp + 0x20 + WSS1_FIELD], rsi
        mov     eax, [rel _water_float]
        add     rax, qword [rel Code32_addr]
        mov     [rsp + 0x20 + WSS1_FIELD_FLOAT], rax
        mov     eax, [rel _obrazek]
        add     rax, qword [rel Code32_addr]
        mov     [rsp + 0x20 + WSS1_SOURCE], rax
        mov     eax, [rel _paleta]
        add     rax, qword [rel Code32_addr]
        mov     [rsp + 0x20 + WSS1_PALETTE], rax
        mov     eax, [rel _screen]
        add     rax, qword [rel Code32_addr]
        mov     [rsp + 0x20 + WSS1_TARGET], rax
        mov     dword [rsp + 0x20 + WSS1_FIELD_WIDTH], 160
        mov     dword [rsp + 0x20 + WSS1_FIELD_HEIGHT], 100
        mov     dword [rsp + 0x20 + WSS1_FIELD_STRIDE_WORDS], 160
        mov     eax, [rel ramki]
        mov     dword [rsp + 0x20 + WSS1_RETRACE_DELTA], eax
        lea     rcx, [rsp + 0x20]
        call    vk_water_submit_scene_v1
        add     rsp, 0x60
        mov     rcx, [rbp + 16]
        mov     rdx, [rbp + 24]
        call    vk_enhanced_end_frame
        mov     eax, 1
        jmp     %%done
%%legacy:
        xor     eax, eax
%%done:
%endmacro

; ---------------------------------------------------- phase_body macro ----
; sets up one phase: two vodka loads, mieszanie, palette setup, then the
; frame loop (woda + drawWater + calculateWater + wait_vbl + Ekran) until
; ModPos > phase_exit.
%macro PHASE_BODY 2   ; %1 = pulse idx, %2 = pulseW idx
        vodka   %1, _pulse
        vodka   %2, _pulseW
        call    mieszanie
        mov     ebx, 1
        lea     rsi, [rel white]
        mov     edi, [rel _paleta]
        add     rdi, qword [rel Code32_addr]
        call    pal_flash
%%.frame_loop:
        woda
        P7_WATER_CMD
        test    eax, eax
        jnz     %%.enhanced_draw
        P7_RENDER_ARGS
        sub     rsp, 0x20
        call    drawWater
        add     rsp, 0x20
%%.enhanced_draw:
        P7_RENDER_ARGS
        sub     rsp, 0x20
        call    calculateWater
        add     rsp, 0x20
        inc     dword [rel gratki_woda_water_state + WST1_PAGE]
        WaitVbl
        mov     [rel ramki], eax
        Ekran
        call    GetModPos
        movzx   eax, word [rel ModPos]
        cmp     eax, [rel phase_exit]
        jle     %%.frame_loop
%endmacro
global scene_gratki_woda
scene_gratki_woda:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x38
        mov     [rsp + 0x20], rcx
        mov     [rsp + 0x28], rdx
        mov     dword [rel gratki_woda_water_state + WST1_PAGE], 0
        mov     dword [rel gratki_woda_water_state + WST1_DROP_CURSOR], 0

        mov     eax, [rel _scr_Addr]
        mov     [rel _screen], eax

        vodka   VOODKA_ASSET_WODA_PAL, _paleta
        vodka   VOODKA_ASSET_WODA_DAT, _obrazek2

        AllocateMemory  320*100, _bufor3
        AllocateMemory  160*100, _obrazek
        ; page buffers: pad by two extra rows worth (640 bytes) so drawWater's
        ; boundary reads ([esi+320], [esi+2]) at the last row stay in-bounds.
        ; The original tolerated these over-reads in flat DOS memory; Windows
        ; guard pages fault instead.
        AllocateMemoryFree 32000 + 640, _bufor1
        AllocateMemoryFree 32000 + 640, _bufor2
        AllocateMemoryFree 160*100*4, _water_float

        ; The water effect receives resolved resources and its page index
        ; through the worker-owned effect record.
        mov     r10, [rsp + 0x28]
        add     r10, RW_SCRATCH + RWS_EFFECT
        mov     dword [r10 + RE_KIND], 7
        mov     eax, [rel _obrazek]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + RE_RESOURCE0], rax
        mov     eax, [rel _bufor1]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + RE_RESOURCE1], rax
        mov     eax, [rel _bufor2]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + RE_RESOURCE2], rax

        WaitVbl

        mov     dword [rel phase_exit], 0x1d1f
        PHASE_BODY 56, 57
        mov     dword [rel phase_exit], 0x1d3f
        PHASE_BODY 58, 59
        mov     dword [rel phase_exit], 0x1e1f
        PHASE_BODY 60, 61
        mov     dword [rel phase_exit], 0x1e3f
        PHASE_BODY 62, 63
        mov     dword [rel phase_exit], 0x1f1f
        PHASE_BODY 64, 65
        mov     dword [rel phase_exit], 0x1f3f
        PHASE_BODY 66, 67

        ; ---- phase 7: fade window until 203f ----
        vodka   VOODKA_ASSET_PULSE_DAT, _pulse
        vodka   VOODKA_ASSET_PLS_DAT, _pulseW
        call    mieszanie
        mov     ebx, 1
        lea     rsi, [rel white]
        mov     edi, [rel _paleta]
        add     rdi, qword [rel Code32_addr]
        call    pal_flash
.seven_loop:
        woda
        P7_WATER_CMD
        test    eax, eax
        jnz     .enhanced_draw
        P7_RENDER_ARGS
        sub     rsp, 0x20
        call    drawWater
        add     rsp, 0x20
.enhanced_draw:
        P7_RENDER_ARGS
        sub     rsp, 0x20
        call    calculateWater
        add     rsp, 0x20
        inc     dword [rel gratki_woda_water_state + WST1_PAGE]
        WaitVbl
        mov     [rel ramki], eax
        Ekran
        call    GetModPos
        movzx   eax, word [rel ModPos]
        cmp     eax, 0x2014
        jl      .seven_no_fade
        ; fade step = (ModPos & 3f) - 14
        and     eax, 0x3f
        sub     eax, 14
        movzx   ebx, al
        ; edi = target palette = white (fade toward white)
        lea     rdi, [rel white]
        call    pal_fadein10
        ; then re-apply the picture palette so base stays
        mov     esi, [rel _paleta]
        add     rsi, qword [rel Code32_addr]
        call    pal_set
.seven_no_fade:
        movzx   eax, word [rel ModPos]
        cmp     eax, 0x203f
        jge     .seven_done
        jmp     .seven_loop
.seven_done:

        add     rsp, 0x38
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

section .data
%include "water_phase_table.asm"   ; global tablica3
