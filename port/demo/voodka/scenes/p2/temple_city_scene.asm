; p2.asm - NASM x64 port of CODE/P2/P2.AS^  (part 2: the 3D stadium fly-through
; + the reflective water floor).
;
; Faithful port. The per-frame VR-world render is delegated to
; vk_vr_world_render_frame_profiled
; (vr_world_render_loop.asm) which already composes MakeCameraMatrix-input visibility +
; VirSort + the WorldKol walk + prepareObjectVirtual + drawObject, so this file
; only sequences the swiatynia city (P2) stage: camera path selection, world angle adders, the
; two frame loops (Main world / Main2 water), the sun sprite, and the drops.
;
; Timeline (ModPos): swiatynia city (P2) spans 0x0400..0x0B40
; (Demo scene_catalog.def).
;   Main  : world fly-through (camera from trasa/widoki), exits at >0x730.
;   wodda : fade + pikus water picture; Main2 loops camera+world until 0xB3F.
;
; EOS/allocator, palette (palette_operations.inc), screen (indexed_video.inc), and the archive
; (archive_asset_lookup.inc) macros match the other parts. Object loading uses vk_load_object
; (object_loader.asm); the WZet/Kol scratch and the World table come from temple_city_world_state.asm;
; camera selection from camera_path.asm.
;
; ABI: 8-push prologue + sub 0x28 -> RSP%16==0 at every call site.

BITS 64
DEFAULT REL

%include "eos.inc"
%include "indexed_video.inc"
%include "palette_operations.inc"
%include "archive_asset_lookup.inc"
%include "render_state.inc"
%include "software_sprite_compositor.inc"
%include "water_types.inc"
%include "water_scene_submit.inc"
%include "demo_render_contract.inc"
%include "demo_scene_ids.inc"
%include "reflective_floor_water.inc"

; WaitVbl + store ramki. EOS wait_vbl returns the per-frame retrace DELTA
; (~1); the port's eos_dispatch does the same (bridge vk_wait_vbl computes
; the delta), so no local last_vbl bookkeeping is needed here anymore.
%macro WaitVblDelta 0
        WaitVbl
        mov     [rel ramki], eax
%endmacro

extern vk_enhanced_begin_frame
extern vk_enhanced_end_frame
extern vk_water_submit_scene_v1
extern _screen
extern _scr_Addr
extern _file_addr
extern ModPos
extern GetModPos
extern Code32_addr
extern eos_dispatch
extern white
extern cam_cameraX
extern cam_cameraY
extern cam_cameraZ
extern cam_eyeAX
extern cam_eyeAY
extern cam_eyeAZ

; p2 render loop + camera path
extern vk_vr_world_render_frame_scene_v1
extern vk_vr_world_profile_p2
extern vk_swiatynia_city_camera
extern vk_swiatynia_city_camera_flash_flag
extern vk_make_camera_matrix
extern vk_load_object

; world table (temple_city_world_state.asm) + object struct offsets (object_loader.asm)
extern vk_swiatynia_city_world
extern vk_swiatynia_city_worldsobjects
extern lo_objects

section .data align=16
global scene_swiatynia_city

ramki:      dd 0
last_vbl:   dd 0
trasa_ruch: dd 0
plum:       dd 0
bolek:      dd 1
ileFadow:   dd 0
znacznik:   dd 0
lampa:      db 0
; world palette (jjdj, the original P2/world.p! inline palette) - the init
; copies jjdj into the arena and stores the arena offset here (port convention:
; add Code32_addr to use). NOT vodka 37: 2WORLD.PAL is torus ustep village (P5)'s palette and maps the
; swiatynia city (P2) textures to olive/gold instead of the shipped red/blue world.
_pal:       dd 0
jjdj:
        incbin "temple_city_world.rgb6"
spos:       dd 0
sun:        dd 0
sun_step:   dd 0
waterWorld: dd 0
stary:      dd 0

; shared texture-selector table (world +44 type -> selector). Filled in boot.
global textury
textury:    times 10 dw 0

; working scr + count multiples
_scrSel:    dw 0

; obroty - world[0] (torus) scripted rotation for ModPos >= 0x600 (P2.AS^ 45-65).
; idx = (ModPos & 0xf)*3; each triple is (dax,day,daz) added to world[0]'s angles.
obroty:     dd 22,22,8
            dd 22,22,8
            dd -22,22,8
            dd -22,22,8
            dd -22,22,8
            dd -22,22,8
            dd -22,-22,8
            dd -22,-22,8
            dd -22,-22,8
            dd -22,-22,8
            dd -22,-22,-13
            dd -22,-22,-13
            dd -22,-22,-13
            dd -22,-22,-13
            dd -3,-14,12
            dd -3,-14,12
            dd -3,-14,12
            dd -3,-14,12
            dd -3,-14,12
            dd -3,-14,12

; VOODKA_ASSET_WALL_V3D..VOODKA_ASSET_TORUS_V3D - the four stadium walls.
; texture index 0 (selector from textury[0]) as the original LoadObject 12,0.

section .bss align=16
worldzet:   resd 256
worldkol:   resd 256
sprite_command: resb LSB1_BYTES

section .text

; ------------------------------------------------------------------ scene_swiatynia_city ---
global scene_swiatynia_city
scene_swiatynia_city:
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
        VK_RENDER_SAVE_STACK_CONTEXT
        mov     dword [rel swiatynia_city_water_state + WST1_PAGE], 0
        mov     dword [rel swiatynia_city_water_state + WST1_DROP_CURSOR], 0

        ; ---- screen setup: _screen = _scr_Addr, clear backbuffer ----
        mov     eax, [rel _scr_Addr]
        mov     [rel _screen], eax
        mov     edi, eax
        add     rdi, qword [rel Code32_addr]
        xor     eax, eax
        mov     ecx, 16000
        rep stosd

        ; ---- sort scratch for the per-face painter sort (P2.AS^ SortMem) ----
        extern prep_sort
        call    prep_sort

        ; ---- allocate waterWorld (256*256) + its selector into textury[0] ----
        AllocateMemory 256*256, waterWorld
        mov     eax, EOS_ALLOCATE_SELECTOR
        mov     rsi, [rel waterWorld]
        add     rsi, qword [rel Code32_addr]
        mov     edi, 256*256
        call    eos_dispatch                 ; -> ax = handle
        movzx   edx, ax
        mov     word [rel textury+0], dx       ; t[0] = waterWorld (unused as texture)

        ; ---- wall textures (reference CODE/PART2): t[1]=t001(1),
        ;      t[2..4]=t002(2), t[5]=env(3); world types 1,2,5 use these ----
        ;      (an earlier version shifted t[1]/t[2] to obrazek/t001 - the
        ;      floor then showed the gold obrazek noise instead of t001)
        %macro texsel_from_vodka 2       ; %1=vka idx, %2=textury word slot
        ; NOTE: _file_addr is a DWORD (demo_runtime_state.asm resd). A 64-bit load also
        ; scoops the following dword (`len`, which oko + szklo (P1) sets to 81), so after
        ; oko + szklo (P1) runs rsi becomes garbage (0x51_00040000) and the table deref
        ; crashes. Keep this a 32-bit load (zero-extends cleanly).
        mov     esi, [rel _file_addr]
        add     rsi, qword [rel Code32_addr]
        mov     r10, rsi                ; archive offset-table real ptr
        mov     eax, [r10 + (%1)*8]     ; file offset (relative to the table)
        mov     r10, rax
        add     r10, rsi                ; base = table_rt + file_off (has _file_addr!)
        mov     rsi, r10                ; full 64-bit real ptr
        mov     edi, 256*256            ; generous limit (buffer within arena)
        mov     eax, EOS_ALLOCATE_SELECTOR
        call    eos_dispatch
        movzx   edx, ax
        mov     word [rel %2], dx
        %endmacro
        texsel_from_vodka VOODKA_ASSET_T001_DAT, textury+2
        texsel_from_vodka VOODKA_ASSET_T002_DAT, textury+4
        texsel_from_vodka VOODKA_ASSET_T002_DAT, textury+6
        texsel_from_vodka VOODKA_ASSET_T002_DAT, textury+8
        texsel_from_vodka VOODKA_ASSET_ENV_DAT, textury+10

        ; ---- sun sprite (klatki.dat) ----
        vodka   VOODKA_ASSET_KLATKI_DAT, sun

        ; ---- load the four wall/torus objects with texsel=textury[0]
        ; (seed the loader's bump allocator + object counter first)
        extern lo_bump
        extern lo_number
        mov     dword [rel lo_bump], 0x02000000
        mov     dword [rel lo_number], 0
        mov     dword [rel _obidx], VOODKA_ASSET_WALL_V3D
.load_obj_loop:
        mov     eax, [rel _obidx]
        cmp     eax, VOODKA_ASSET_TORUS_V3D + 1
        jae     .load_done
        ; resolve the arena offset of file <eax>: fileOff = _file_addr + rel
        mov     esi, [rel _file_addr]
        add     rsi, qword [rel Code32_addr]
        movsxd  r9, eax
        mov     ebx, [rsi + r9*8]           ; file relative offset
        mov     eax, ebx
        add     eax, [rel _file_addr]       ; arena offset of file data
        ; vk_load_object(base, fileOff, textureSel=textury[0])
        mov     rcx, [rel Code32_addr]
        mov     edx, eax
        movzx   r8d, word [rel textury+0]
        call    vk_load_object
        inc     dword [rel _obidx]
        jmp     .load_obj_loop
.load_done:

        ; ---- allocate stary (320*200 copy buffer) ----
        AllocateMemory 64000, stary

        ; ---- initial camera from first_ruch (= trasa[0] xyz angles) ----
        extern vk_swiatynia_city_trasa
        lea     rsi, [rel vk_swiatynia_city_trasa]
        mov     eax, [rsi + 0]
        mov     [rel cam_cameraX], eax
        mov     eax, [rsi + 4]
        mov     [rel cam_cameraY], eax
        mov     eax, [rsi + 8]
        mov     [rel cam_cameraZ], eax
        mov     eax, [rsi + 12]
        mov     [rel cam_eyeAX], eax
        mov     eax, [rsi + 16]
        mov     [rel cam_eyeAY], eax
        mov     eax, [rsi + 20]
        mov     [rel cam_eyeAZ], eax

        mov     dword [rel ramki], 0
        mov     dword [rel trasa_ruch], 0
        mov     dword [rel ileFadow], 0

        ; (eos_dispatch WAIT_VBL returns the per-frame delta, matching the
        ; original EOS; no last_vbl priming needed here anymore)

        ; ---- world palette (jjdj = the original P2/world.p! inline palette)
        ; for the stadium; oko + szklo (P1) hands off with a full-white palette (p1.asm
        ; .virtual), so swiatynia city (P2) fades into _pal below. The original P2.AS^ defines
        ; `_pal dd jjdj`; 2WORLD.PAL (vodka 37) is torus ustep village (P5)'s palette and would map
        ; the swiatynia city (P2) textures to olive/gold instead of the shipped red/blue world.
        AllocateMemory 768, _pal
        lea     rsi, [rel jjdj]                  ; source (module .data)
        mov     rdi, [rel _pal]
        add     rdi, qword [rel Code32_addr]    ; dest (arena)
        mov     ecx, 768
        rep movsb

; ------------------------------------------------------------------- Main ---
.main_loop:
        ; ---- palette fade-in from oko + szklo (P1)'s white end-state toward _pal (world).
        ; Faithful port of P2.AS^ Main 130-143: a per-frame ileFadow ramp that
        ; steps pal_fadein10 by (ileFadow>>1) toward _pal, dissolving white.
        mov     eax, [rel ileFadow]
        cmp     eax, 63
        jg      .pal_nicosc
        cmp     eax, 126
        jle     .pal_here
        mov     dword [rel ileFadow], 63
        jmp     .pal_out
.pal_here:
        inc     dword [rel ileFadow]
.pal_out:
        movzx   ebx, byte [rel ileFadow]
        sar     bl, 1
        mov     edi, [rel _pal]
        add     rdi, qword [rel Code32_addr]
        call    pal_fadein10
.pal_nicosc:

        call    GetModPos
        movzx   eax, word [rel ModPos]

        ; ---- camera: trasa path or scripted widoki ----
        movzx   ecx, ax
        mov     edx, [rel trasa_ruch]
        lea     r8, [rel swiatynia_city_cam_out]
        call    vk_swiatynia_city_camera
        ; apply camera result to globals
        mov     eax, [rel swiatynia_city_cam_out+0]
        mov     [rel cam_cameraX], eax
        mov     eax, [rel swiatynia_city_cam_out+4]
        mov     [rel cam_cameraY], eax
        mov     eax, [rel swiatynia_city_cam_out+8]
        mov     [rel cam_cameraZ], eax
        mov     eax, [rel swiatynia_city_cam_out+12]
        mov     [rel cam_eyeAX], eax
        mov     eax, [rel swiatynia_city_cam_out+16]
        mov     [rel cam_eyeAY], eax
        mov     eax, [rel swiatynia_city_cam_out+20]
        mov     [rel cam_eyeAZ], eax

        ; WIDOKI's seventh dword marks the still-camera cuts that flash the
        ; current world palette to pure white.  `plum` is the previous ModPos
        ; guard from P2.AS^, so a held audio position cannot retrigger it.
        cmp     dword [rel vk_swiatynia_city_camera_flash_flag], 0
        je      .no_widoki_flash
        movzx   eax, word [rel ModPos]
        cmp     dword [rel plum], eax
        je      .no_widoki_flash
        mov     ebx, 1
        lea     rsi, [rel white]
        call    pal_flash_current
        neg     dword [rel bolek]
.no_widoki_flash:

        ; ---- trasa-path camera advance + world rotation (P2.AS^ ruchamy) ----
        ; Only the trasa path (ModPos <= 0x63F) advances trasa_ruch / rotates the
        ; world; the scripted widoki phase does neither.
        lea     r12, [rel vk_swiatynia_city_world]      ; world base (register-indirect avoids
                                            ; ADDR32 reloc to the external .data)
        cmp     word [rel ModPos], 0x63f
        jg      .no_ruch

        ; --- ModPos <= 0x500: slow advance, no world rotation ---
        cmp     word [rel ModPos], 0x500
        jle     .slow_adv

        ; --- ModPos > 0x500: one white camera-flash + re-apply world palette ----
        cmp     byte [rel lampa], 0
        jne     .blysk_ok
        mov     byte [rel lampa], 1
        mov     ebx, 1
        lea     rsi, [rel white]
        mov     edi, [rel _pal]
        add     rdi, qword [rel Code32_addr]
        call    pal_flash
.blysk_ok:
        ; trasa_ruch += ramki (full rate)
        mov     eax, [rel ramki]
        add     [rel trasa_ruch], eax

        ; --- ModPos >= 0x600: world[0] (torus) obroty-table spin ---
        cmp     word [rel ModPos], 0x600
        jge     .obroty

        ; --- 0x500 < ModPos < 0x600: world[0].ay/az fast spin + katys ----
        mov     eax, [rel ramki]
        shl     eax, 1
        add     dword [r12 + 6*4], eax   ; world[0].ay += ramki*2
        shl     eax, 1
        add     dword [r12 + 7*4], eax   ; world[0].az += ramki*4
        jmp     .do_katys

.obroty:
        lea     r13, [rel obroty]              ; obroty base (indexed access needs
                                               ; a 64-bit index reg - rel/32-bit can't)
        movzx   eax, word [rel ModPos]
        and     eax, 0xf
        imul    eax, eax, 3                    ; (ModPos&0xf)*3  (dword count)
        movsxd  rcx, eax
        shl     rcx, 2                         ; byte offset
        mov     ebx, [r13 + rcx]
        add     dword [r12 + 20], ebx
        mov     ebx, [r13 + rcx + 4]
        add     dword [r12 + 24], ebx
        mov     ebx, [r13 + rcx + 8]
        add     dword [r12 + 28], ebx
        jmp     .no_katys

.slow_adv:
        ; ModPos <= 0x500: trasa_ruch += (ramki>4 ? ramki>>2 : 1)
        mov     eax, [rel ramki]
        cmp     eax, 4
        jg      .ksdk
        mov     eax, 1
        jmp     .slow_apply
.ksdk:
        sar     eax, 2
.slow_apply:
        add     [rel trasa_ruch], eax
        jmp     .no_katys

.do_katys:
        ; ---- world angle adders: world[i].angle += world[i].adder ----
        mov     r13d, [rel vk_swiatynia_city_worldsobjects]   ; value
        xor     ecx, ecx
.katys:
        cmp     ecx, r13d
        jae     .no_katys
        mov     eax, [r12 + 32]
        add     [r12 + 20], eax
        mov     eax, [r12 + 36]
        add     [r12 + 24], eax
        mov     eax, [r12 + 40]
        add     [r12 + 28], eax
        add     r12, 48
        inc     ecx
        jmp     .katys
.no_katys:
.no_ruch:
        movzx   eax, word [rel ModPos]
        mov     [rel plum], eax

        Screen0

        ; ---- camera matrix from eye angles ----
        mov     ecx, [rel cam_eyeAX]
        mov     edx, [rel cam_eyeAY]
        mov     r8d, [rel cam_eyeAZ]
        call    vk_make_camera_matrix

        ; ---- render the world with the P2 layout/sort profile ----
        mov     rcx, [rel Code32_addr]          ; base
        lea     rdx, [rel vk_swiatynia_city_world]      ; direct data label address
        mov     r8d, [rel vk_swiatynia_city_worldsobjects]
        lea     r9, [rel worldzet]
        lea     rax, [rel worldkol]
        mov     [rel swiatynia_city_kol_tmp], rax
        lea     rax, [rel lo_objects]
        mov     [rel swiatynia_city_obj_tmp], rax
        lea     rax, [rel textury]
        mov     [rel swiatynia_city_tex_tmp], rax
        ; vk_vr_world_render_frame_scene_v1(..., profile, scene, ModPos, retrace).
        ; Stack args 5..14 are kol, objects, textury, trace, frame, worker,
        ; profile, scene ID, ModPos, and the scene's current retrace delta.
        sub     rsp, 0x70
        mov     rax, [rel swiatynia_city_kol_tmp]
        mov     [rsp+0x20], rax
        mov     rax, [rel swiatynia_city_obj_tmp]
        mov     [rsp+0x28], rax
        mov     rax, [rel swiatynia_city_tex_tmp]
        mov     [rsp+0x30], rax
        mov     qword [rsp+0x38], 0
        mov     rax, [rsp + 0x90]
        mov     [rsp+0x40], rax
        mov     rax, [rsp + 0x98]
        mov     [rsp+0x48], rax
        lea     rax, [rel vk_vr_world_profile_p2]
        mov     [rsp+0x50], rax
        mov     dword [rsp+0x58], VK_RENDER_SCENE_P2
        mov     eax, [rel ModPos]
        mov     [rsp+0x60], rax
        mov     eax, [rel ramki]
        mov     [rsp+0x68], rax
        call    vk_vr_world_render_frame_scene_v1
        add     rsp, 0x70

        ; ---- sun sprite ----
        call    sloneczko

        ; ---- present ----
        WaitVblDelta
        Ekran

        ; ---- currant: once the fade ramp has run, commit the full world
        ; palette (faithful port of P2.AS^ currant 309-312). ----
        cmp     dword [rel ileFadow], 63
        jle     .currant_skip
        mov     esi, [rel _pal]
        add     rsi, qword [rel Code32_addr]
        call    pal_set
.currant_skip:

        ; ---- loop / exit to water stage ----
        call    GetModPos
        movzx   eax, word [rel ModPos]
        cmp     eax, 0x730
        jle     .main_loop

        ; ---- wodda: fade to white, draw pikus water picture, then Main2 ----
        lea     rsi, [rel white]
        call    pal_set
        call    pikus

        ; restore stary (the pre-water screen) into the presented framebuffer
        ; before the final swiatynia city (P2) water-transition flash, matching the original's
        ; copy to VGA memory while its DAC is still white.
        mov     esi, [rel stary]
        add     rsi, qword [rel Code32_addr]
        mov     edi, [rel framebuffer_off]
        add     rdi, qword [rel Code32_addr]
        mov     ecx, 16000
        rep movsd

        ; P2/WATER ends with pal_set(white), followed by wodda's wait and
        ; pal_set(_pal): one full-white retrace over stary, then restore.
        mov     ebx, 1
        lea     rsi, [rel white]
        mov     edi, [rel _pal]
        add     rdi, qword [rel Code32_addr]
        call    pal_flash

        ; world[0] angle adders for Main2 water wobble
        lea     r12, [rel vk_swiatynia_city_world]
        mov     dword [r12+32], 16
        mov     dword [r12+36], 6
        mov     dword [r12+40], 2

; ------------------------------------------------------------------ Main2 ---
.main2_loop:
        call    GetModPos
        movzx   eax, word [rel ModPos]

        ; ---- spos toggle: world[0].angleX *= -1 on modpos&3==0 ----
        mov     eax, [rel ModPos]
        cmp     eax, [rel spos]
        je      .spos_done
        and     eax, 3
        jnz     .spos_pos
        neg     dword [r12+32]
.spos_pos:
        movzx   eax, word [rel ModPos]
        mov     [rel spos], eax
.spos_done:

        ; ---- camera from trasa (Main2 uses trasa path, not widoki) ----
        movzx   ecx, word [rel ModPos]
        and     ecx, 0x63f                  ; force trasa branch
        mov     edx, [rel trasa_ruch]
        lea     r8, [rel swiatynia_city_cam_out]
        call    vk_swiatynia_city_camera
        mov     eax, [rel swiatynia_city_cam_out+0]
        mov     [rel cam_cameraX], eax
        mov     eax, [rel swiatynia_city_cam_out+4]
        mov     [rel cam_cameraY], eax
        mov     eax, [rel swiatynia_city_cam_out+8]
        mov     [rel cam_cameraZ], eax
        mov     eax, [rel swiatynia_city_cam_out+12]
        mov     [rel cam_eyeAX], eax
        mov     eax, [rel swiatynia_city_cam_out+16]
        mov     [rel cam_eyeAY], eax
        mov     eax, [rel swiatynia_city_cam_out+20]
        mov     [rel cam_eyeAZ], eax

        mov     eax, [rel ramki]
        add     [rel trasa_ruch], eax

        ; ---- world angle adders for all records ----
        lea     r12, [rel vk_swiatynia_city_world]
        mov     r13d, [rel vk_swiatynia_city_worldsobjects]
        xor     ecx, ecx
.katyz:
        cmp     ecx, r13d
        jae     .katyz_done
        mov     eax, [r12 + 32]
        add     [r12 + 20], eax
        mov     eax, [r12 + 36]
        add     [r12 + 24], eax
        mov     eax, [r12 + 40]
        add     [r12 + 28], eax
        add     r12, 48
        inc     ecx
        jmp     .katyz
.katyz_done:

        Screen0
        mov     ecx, [rel cam_eyeAX]
        mov     edx, [rel cam_eyeAY]
        mov     r8d, [rel cam_eyeAZ]
        call    vk_make_camera_matrix

        ; ---- render ----
        sub     rsp, 0x70
        mov     rax, [rel swiatynia_city_kol_tmp]
        mov     [rsp+0x20], rax
        mov     rax, [rel swiatynia_city_obj_tmp]
        mov     [rsp+0x28], rax
        mov     rax, [rel swiatynia_city_tex_tmp]
        mov     [rsp+0x30], rax
        mov     qword [rsp+0x38], 0
        mov     rax, [rsp + 0x90]
        mov     [rsp+0x40], rax
        mov     rax, [rsp + 0x98]
        mov     [rsp+0x48], rax
        lea     rax, [rel vk_vr_world_profile_p2]
        mov     [rsp+0x50], rax
        mov     dword [rsp+0x58], VK_RENDER_SCENE_P2
        mov     eax, [rel ModPos]
        mov     [rsp+0x60], rax
        mov     eax, [rel ramki]
        mov     [rsp+0x68], rax
        mov     rcx, [rel Code32_addr]
        lea     rdx, [rel vk_swiatynia_city_world]
        mov     r8d, [rel vk_swiatynia_city_worldsobjects]
        lea     r9, [rel worldzet]
        call    vk_vr_world_render_frame_scene_v1
        add     rsp, 0x70

        ; ---- bolek toggle (sun sweep direction) ----
        movzx   eax, word [rel ModPos]
        and     eax, 0x3f
        cmp     eax, 0x20
        jge     .dwar
        mov     dword [rel bolek], 1
        jmp     .sun
.dwar:
        mov     dword [rel bolek], -1
        .sun:
        call    sloneczko

        WaitVblDelta

        ; ---- fade toward white near the end (0xB20..0xB3F) ----
        movzx   eax, word [rel ModPos]
        cmp     eax, 0xB20
        jl      .no_fade
        and     eax, 31
        shl     eax, 1
        movzx   ebx, al
        lea     rdi, [rel white]
        call    pal_fadein10
        ; re-apply the stage world palette so the fade stays legible
        ; (faithful port of P2.AS^ parker 434-443: pal_fadein10 then pal_set _pal)
        mov     esi, [rel _pal]
        add     rsi, qword [rel Code32_addr]
        call    pal_set
.no_fade:

        Ekran

        call    GetModPos
        movzx   eax, word [rel ModPos]
        cmp     eax, 0xB3F
        jle     .main2_loop

        ; ---- teardown: free selectors/memory (no-op in port) ----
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

; ------------------------------------------------------------- sloneczko ----
; Blits the 64x64 sun sprite (klatki.dat frame at sun_step*4096) to screen at
; (254, 141) = row 205, col 254 as in the original. Advances sun_step by
; bolek*ramki/4 clamped to [0,35].
sloneczko:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x20

        ; sun_step in [0,35]
        mov     eax, [rel sun_step]
        cmp     eax, 36
        jl      .sk1
        sub     eax, 35
.sk1:
        cmp     eax, 0
        jg      .sk2
        add     eax, 35
.sk2:
        mov     [rel sun_step], eax

        ; sprite base = sun + sun_step*4096
        mov     eax, [rel sun_step]
        shl     eax, 12
        mov     esi, [rel sun]
        add     esi, eax
        add     rsi, qword [rel Code32_addr]

        ; Sprite operation: indexed key 0 at (254,141), clipped to the
        ; 320x200 target. The animation step below remains scene-owned.
        mov     edi, [rel _screen]
        add     rdi, qword [rel Code32_addr]
        VOODKA_LEGACY_SPRITE_TARGET sprite_command
        mov     qword [rel sprite_command + LSB1_SOURCE], rsi
        mov     qword [rel sprite_command + LSB1_SOURCE_BYTES], 4096
        mov     qword [rel sprite_command + LSB1_TARGET], rdi
        mov     dword [rel sprite_command + LSB1_SOURCE_WIDTH], 64
        mov     dword [rel sprite_command + LSB1_SOURCE_HEIGHT], 64
        mov     dword [rel sprite_command + LSB1_SOURCE_STRIDE], 64
        mov     dword [rel sprite_command + LSB1_DESTINATION_X], 254
        mov     dword [rel sprite_command + LSB1_DESTINATION_Y], 141
        mov     dword [rel sprite_command + LSB1_KEY_INDEX], 0
        VOODKA_LEGACY_SPRITE_SUBMIT sprite_command

        ; advance sun_step (bounded: keep it a valid 0..35 frame index)
        mov     ebx, [rel bolek]
        mov     eax, [rel ramki]
        cmp     eax, 4
        jle     .slow
        shr     eax, 2
        jmp     .doit
.slow:
        mov     eax, 1
.doit:
        imul    ebx
        add     [rel sun_step], eax

        add     rsp, 0x20
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ------------------------------------------------------------------ pikus ---
; Water picture (faithful port of CODE/P2/WATER/WATER): the stadium's
; reflective floor. Installs absence.pal, then per frame pokes a 3x2-word drop
; into _bufor1 (drop path from P2/WATER/TAB), re-copies the water.abc backdrop
; to _screen and runs the 320x80 strip water (reflective_floor_water.inc) until ModPos > 0x73f.
pikus:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x28

        vodka   VOODKA_ASSET_WATER_ABC, _waterPIC           ; 320x200 backdrop
        vodka   VOODKA_ASSET_ABSENCE_DAT, _obrazek2         ; refraction source pic
        vodka   VOODKA_ASSET_ABSENCE_PAL, _paleta

        mov     esi, [rel _paleta]
        add     rsi, qword [rel Code32_addr]
        call    SetPal

        AllocateMemoryFree 320*200*2, _bufor1
        AllocateMemoryFree 320*200*2, _bufor2
        AllocateMemoryFree 320*200*4, _water_float

%macro P2_WATER_CMD 0
        mov     rcx, [rbp + 16]
        mov     rdx, [rbp + 24]
        call    vk_enhanced_begin_frame
        test    eax, eax
        jz      %%legacy
        sub     rsp, 0x60
        mov     dword [rsp + 0x20 + WSS1_VERSION], VK_WATER_SCENE_SUBMIT_VERSION_1
        mov     dword [rsp + 0x20 + WSS1_STRUCT_SIZE], VK_WATER_SCENE_SUBMIT_V1_SIZE
        mov     dword [rsp + 0x20 + WSS1_SCENE_ID], VK_WATER_SCENE_P2
        mov     dword [rsp + 0x20 + WSS1_DOMAIN_KIND], VK_WATER_DOMAIN_SCREEN_RECT
        mov     dword [rsp + 0x20 + WSS1_FLAGS], VK_WATER_COMMAND_FLAG_REFLECTION
        mov     eax, [rel ModPos]
        and     eax, 0xff
        mov     dword [rsp + 0x20 + WSS1_PHASE], eax
        mov     rax, [rbp + 24]
        mov     [rsp + 0x20 + WSS1_WORKER], rax
        mov     eax, [rel swiatynia_city_water_state + WST1_PAGE]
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
        mov     eax, [rel _obrazek2]
        add     rax, qword [rel Code32_addr]
        mov     [rsp + 0x20 + WSS1_SOURCE], rax
        mov     eax, [rel _paleta]
        add     rax, qword [rel Code32_addr]
        mov     [rsp + 0x20 + WSS1_PALETTE], rax
        mov     eax, [rel _screen]
        add     rax, qword [rel Code32_addr]
        mov     [rsp + 0x20 + WSS1_TARGET], rax
        mov     dword [rsp + 0x20 + WSS1_FIELD_WIDTH], 320
        mov     dword [rsp + 0x20 + WSS1_FIELD_HEIGHT], 200
        mov     dword [rsp + 0x20 + WSS1_FIELD_STRIDE_WORDS], 320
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

        ; render until ModPos > 0x73f (original label: Keye)
.pikus_loop:
        ; a 3x2-word drop around the current drop position (always _bufor1)
        mov     eax, [rel swiatynia_city_water_state + WST1_DROP_CURSOR]
        and     eax, 127
        lea     rbx, [rel watertab]
        mov     ebx, [rbx + rax*4]
        mov     esi, [rel _bufor1]
        add     rsi, qword [rel Code32_addr]
        add     rsi, rbx
        mov     byte [rsi], 0xFF
        mov     byte [rsi+2], 0xFF
        mov     byte [rsi+4], 0xFF
        mov     byte [rsi+640], 0xFF
        mov     byte [rsi+642], 0xFF
        mov     byte [rsi+644], 0xFF

        mov     eax, [rel ramki]
        cmp     eax, 2
        jge     .nic
        inc     dword [rel swiatynia_city_water_state + WST1_DROP_CURSOR]
        jmp     .ouss
.nic:
        shr     eax, 1
        add     [rel swiatynia_city_water_state + WST1_DROP_CURSOR], eax
.ouss:

        ; backdrop: water.abc -> _screen (full 64000-byte frame)
        mov     esi, [rel _waterPIC]
        add     rsi, qword [rel Code32_addr]
        mov     edi, [rel _screen]
        add     rdi, qword [rel Code32_addr]
        mov     ecx, 16000
        rep movsd

        P2_WATER_CMD
        test    eax, eax
        jnz     .enhanced_water_draw
        call    drawWaterSwiatyniaCity
.enhanced_water_draw:
        call    calculateWaterSwiatyniaCity
        inc     dword [rel swiatynia_city_water_state + WST1_PAGE]

        WaitVblDelta
        Ekran

        call    GetModPos
        movzx   eax, word [rel ModPos]
        cmp     eax, 0x73f
        jle     .pikus_loop

        add     rsp, 0x28
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ------------------------------------------------------------ data/section ---
; camera selection scratch + render-frame arg temps
section .data align=16
swiatynia_city_cam_out: times 8 dd 0
swiatynia_city_kol_tmp: dq 0
swiatynia_city_obj_tmp: dq 0
swiatynia_city_tex_tmp: dq 0
_obidx:   dd 0
; pikus (water stage) asset offsets - arena offsets, add Code32_addr to use
_obrazek2: dd 0                     ; absence.dat (refraction pic)
_waterPIC: dd 0                     ; water.abc (backdrop)
_paleta:   dd 0                     ; absence.pal
; Shared arena offsets _bufor1/_bufor2 are provided by
; demo/voodka/scenes/shared_water/water_state.asm. Page and cursor are owned here.
swiatynia_city_water_state: times VK_WATER_SCENE_STATE_V1_SIZE db 0
_water_float: dd 0

%include "temple_city_water_drop_table.asm"   ; P2/WATER/TAB: the drop-path table (label watertab)
