; p1.asm - NASM x64 port of CODE/P1/P1.ASM  (part 1: textured 3D head).
;
; Faithful port of oko + szklo (P1): a 3D "head" (602 verts / 1156 faces, shape3/constr3),
; texture-mapped with _rm.inc (map) via tm_face, framed by two 2D cut polygons
; (cut_tab1 built from p_tab/p_tab2), with text logos overlaid, and a three
; step pixel fade (znika1/2/3) driven by the _wlk1..3 mask frames.
;
; Port notes:
;   - Pointer model: the ENGINE needs arena offsets in shape_addr/con_addr...
;     so part start copies the static word tables (shape, con) into arena
;     blocks and points the engine at those offsets.  cut_tab1, p_tab,
;     p_tab2, tablica, logo_tab stay in-module statics.
;   - Demo resolves map_sel through sel_base_table when preparing the material;
;     the Engine texture rasterizer receives the borrowed texture base.
;   - screen = scr_addr (backbuffer = _scr_Addr).  "VGA 0xA0000" becomes the
;     presented framebuffer (framebuffer_off), handled by the Ekran macro.
;   - `logo_tab` first dword was `o logoN` (offset of a dword var); with parts
;     loaded at high VAs we substitute an index 0..3 into the logo_array[]
;     dwords (which hold the arena offsets of the bitmap files).  Blit
;     arithmetic is unchanged.
;   - `move`/`line` are unreferenced (dead) in the original and are omitted.
;
; Timeline (ModPos): entrance ~0x10, exit >0x400; interior thresholds 0x10/
; 0x20/0x30 (znika fade windows), 0x100 (I_nie_znika), 0x200 (tablica +
; logo selection), 0x300 (palette fade), 0x400 (virtual / end).
;
; ABI: prologue uses 8 pushed regs + sub 0x28 so RSP%16==0 at every
; NASM->C++ call (eos_dispatch, pal_set, vk_present_frame).

BITS 64
DEFAULT REL

%include "eos.inc"
%include "software_sprite_compositor.inc"
%include "indexed_video.inc"
%include "palette_operations.inc"
%include "archive_asset_lookup.inc"
%include "render_state.inc"
%include "demo_scene_ids.inc"
%include "render_profile.inc"



extern _screen
extern _scr_Addr
extern _scrSel
extern ModPos
extern GetModPos
extern Code32_addr
extern eos_dispatch
extern white
extern len

; legacy geometry state and sorting adapters (Demo compatibility)
extern shape_addr
extern srot_addr
extern n_addr
extern nrot_addr
extern inc_addr
extern con_addr
extern sort_addr
extern points
extern faces
extern r_x, r_y, r_z
extern n_calc
extern rotate_shape
extern rotate_normals
extern sort
extern prep_sort

; Engine.Render texture triangle rasterizer
extern vk_tm_face
extern sel_base_table
extern vk_enhanced_begin_projected_scene_frame_v1
extern vk_enhanced_submit_projected_triangle_v1
extern vk_enhanced_begin_scene_input_frame_v1
extern vk_enhanced_submit_camera_triangle_v1
extern vk_enhanced_submit_camera_triangle_v2
extern vk_enhanced_transform_scene_vertices_v1
extern vk_enhanced_end_frame
extern vk_submit_legacy_indexed_span_batch_v1
extern vk_capture_legacy_indexed_overlay_source_v1
extern vk_capture_legacy_indexed_reveal_mask_v1

p_num   EQU 602
f_num   EQU 1156
zoom    EQU 400
P1_SCREEN_BYTES EQU 320*200
P1_INDEXED_SPANS_PER_ROW EQU 4
P1_INDEXED_SPAN_COUNT EQU 200*P1_INDEXED_SPANS_PER_ROW

%macro P1_CAPTURE_REVEAL_MASK 0
        cmp     dword [rel p1_camera_input_mode], 2
        jne     %%done
        mov     edi, [rel scr_addr]
        add     rdi, qword [rel Code32_addr]
        mov     edx, P1_SCREEN_BYTES
        sub     rsp, 0x20
        call    vk_capture_legacy_indexed_reveal_mask_v1
        add     rsp, 0x20
%%done:
%endmacro

; --------------------------------------------------------------------- .bss
section .bss align=16
global scene_oko_szklo

scr_sel:    resw 1
map_sel:    resw 1
scr_addr:   resd 1

; arena offsets of the four bitmap files, indexed by logo_tab entry[0]
; (idx 0..3 = logo1..logo4); [4] holds the map for the fs selector
logo_array: resd 5

; in-arena working tables (allocated + zeroed at part start)
n_vert:     resd 1          ; 602*3 words (normals)
n_add:      resd 1          ; 602 words    (incidence)
rcalc:      resd 1          ; 602*3 words  (rotated shape)
n_rot:      resd 1          ; 602*2 words  (rotated normals)
plane:      resd 1          ; 602*2 words  (projected)
zet_tab:    resd 1          ; 1156 dwords  (draw order scratch)
shape_a:    resd 1          ; shape arena offset
con_a:      resd 1          ; con arena offset
align 8
camera_xyz_double: resq p_num*3
camera_uv0_double: resq p_num*2
camera_transform_request: resb EST_V1_SIZE
sprite_command: resb LSB1_BYTES
p1_camera_input_mode: resd 1
align 16
indexed_span_commands: resb P1_INDEXED_SPAN_COUNT*LISP1_BYTES
indexed_span_batch: resb LSBP1_BYTES

l_addr:     resd 1          ; logo index 0..3 (from logo_tab entry)
l_add:      resd 1
l_x:        resd 1
l_y:        resd 1
l_sub:      resd 1

ramki:      resd 1

_Znik1:     resd 1
_Znik2:     resd 1
_Znik3:     resd 1
_ZnikL:     resb 1
_ZnikL2:    resb 1
_ZnikL3:    resb 1

sh_x:       resw 1
sh_y:       resw 1
zoomx:      resw 1
zoomy:      resw 1

; per-row left/right cut positions (200 rows * 2 words)
cut_tab1:   resw 400

; --------------------------------------------------------------------- .data
section .data align=16
; rm_eye palette (used at both pal and pal2 sites in the original)
pal:    incbin "eye_glass.rgb6"
pal2:   incbin "eye_glass.rgb6"

; static geometry tables (copied into arena at part start)
shape:
%include "head_vertices.inc"
con:
%include "head_triangles.inc"

%include "scene_data.inc"

; ------------------------------------------------------------------- .text
section .text

; ------------------------------------------------------------------- part1
global scene_oko_szklo
scene_oko_szklo:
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

        mov     word [rel zoomx], zoom+30
        mov     word [rel zoomy], zoom
        mov     word [rel sh_x], 160
        mov     word [rel sh_y], 100

        ; logo blit init (original .data defaults: l_add/l_x/l_y/l_sub = 2)
        mov     dword [rel l_addr], 0        ; logo index 0 = logo1
        mov     dword [rel l_add], 2
        mov     dword [rel l_x], 2
        mov     dword [rel l_y], 2
        mov     dword [rel l_sub], 2

        ; ---- load archive files ------------------------------------------
        vodka   VOODKA_ASSET_WLK1_DAT, _Znik1
        vodka   VOODKA_ASSET_WLK2_DAT, _Znik2
        vodka   VOODKA_ASSET_WLK3_DAT, _Znik3

        vodka   VOODKA_ASSET_RM_INC, logo_array          ; map (fs texture)
        vodka   VOODKA_ASSET_LOGO1_INC, logo_array+4     ; logo1
        vodka   VOODKA_ASSET_LOGO2_INC, logo_array+8     ; logo2
        vodka   VOODKA_ASSET_LOGO3_INC, logo_array+12    ; logo3
        vodka   VOODKA_ASSET_LOGO4_INC, logo_array+16    ; logo4

        ; ---- screen addr + selector ---------------------------------------
        mov     ax, [_scrSel]
        mov     [rel scr_sel], ax
        mov     eax, [_scr_Addr]
        mov     [rel scr_addr], eax
        mov     [_screen], eax

        ; selector for the backbuffer screen (gs for tm_face)
        mov     eax, EOS_ALLOCATE_SELECTOR
        lea     rsi, [rel scr_addr]
        mov     esi, [rsi]
        add     rsi, qword [rel Code32_addr]
        mov     edi, 320*200
        call    eos_dispatch
        mov     [rel scr_sel], ax
        mov     [_scrSel], ax

        ; selector for the texture map (256*200)
        mov     eax, EOS_ALLOCATE_SELECTOR
        mov     esi, [rel logo_array]
        add     rsi, qword [rel Code32_addr]
        mov     edi, 256*200
        call    eos_dispatch
        mov     [rel map_sel], ax

        ; ---- engine bring-up ----------------------------------------------
        mov     dword [rel len], 81
        call    p1_copy_tables          ; arena copies of shape/con + zeroed tables

        mov     eax, [rel shape_a]
        mov     [shape_addr], eax
        mov     eax, [rel con_a]
        mov     [con_addr], eax
        mov     eax, [rel rcalc]
        mov     [srot_addr], eax
        mov     eax, [rel n_vert]
        mov     [n_addr], eax
        mov     eax, [rel n_rot]
        mov     [nrot_addr], eax
        mov     eax, [rel n_add]
        mov     [inc_addr], eax
        mov     eax, [rel zet_tab]
        mov     [sort_addr], eax
        mov     dword [points], p_num
        mov     dword [faces], f_num
        call    prep_sort               ; engine radix scratch (drawers*16*4)

        ; prepare: double every con word (index -> byte-offset stepping)
        mov     eax, [rel con_a]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, f_num*3
.prep_loop:
        lodsw
        add     ax, ax
        stosw
        loop    .prep_loop

        call    n_calc
        call    calc_cut
        call    clear

        ; set palette = rm_eye pal
        lea     rsi, [rel pal]
        call    pal_set

        mov     byte [rel _ZnikL], 0
        mov     byte [rel _ZnikL2], 0
        mov     byte [rel _ZnikL3], 0

.main_loop:
        call    copy

        call    GetModPos
        cmp     word [rel ModPos], 0x0400
        jg      .virtual
        cmp     word [rel ModPos], 0x0100
        jge     .i_nie_znika
        cmp     word [rel ModPos], 0x0010
        jle     .nie_drawujemy
        cmp     word [rel ModPos], 0x0030
        jg      .znika3
        cmp     word [rel ModPos], 0x0020
        jg      .znika2
        jmp     .znika1                 ; 0x10 < ModPos <= 0x20
.i_nie_znika:
        ; present backbuffer -> framebuffer (the old rep movsw to 0xA0000)
        Ekran

        ; Screen flash (ModPos >= 0x300), faithful to P1.ASM I_nie_znika: the
        ; original copies the frame to VGA first, then brightens every DAC
        ; component toward white by (ModPos & 63), holds that palette for one
        ; retrace, and restores rm_eye.  The indexed frame itself is unchanged.
        cmp     word [rel ModPos], 0x0300
        jl      .yogi
        mov     ax, [rel ModPos]
        and     ax, 63
        movzx   ebx, al
        mov     ecx, 1
        call    pal_flash_brighten
.yogi:

.nie_drawujemy:
        call    clear

        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_TRANSFORM
        call    rotate_shape
        neg     word [r_x]
        neg     word [r_y]
        neg     word [r_z]
        call    rotate_normals
        neg     word [r_x]
        neg     word [r_y]
        neg     word [r_z]
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_TRANSFORM
        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_SORT
        call    bit_sort
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_SORT

        cmp     word [rel ModPos], 0x0200
        jl      .akio
        movzx   ebx, word [rel ModPos]
        and     bx, 31                  ; 0..31 table index
        lea     rsi, [rel tablica]
        movzx   eax, word [rsi + rbx*4]
        mov     [rel sh_x], ax
        movzx   eax, word [rsi + rbx*4 + 2]
        mov     [rel sh_y], ax
.akio:
        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_PROJECTION
        call    p_calc
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_PROJECTION

        ; wait_vbl -> eax = frame-tick delta (normally 1)
        mov     eax, EOS_WAIT_VBL
        call    eos_dispatch
        mov     [rel ramki], eax

        ; Match P1.ASM: ramki is the wait_vbl tick delta (not an accumulated
        ; frame number). Apply the original 2/2/4 angle units per tick while
        ; preserving its low-word wrap semantics.
        mov     eax, [rel ramki]
        shl     ax, 1
        add     word [r_z], ax
        add     word [r_y], ax
        shl     ax, 1
        add     word [r_x], ax

        call    GetModPos
        mov     rcx, [rsp + 0x20]
        mov     rdx, [rsp + 0x28]
        call    show

        cmp     word [rel ModPos], 0x0200
        jl      .zenek
        ; Build logo_tab byte offset = (ModPos & 0xff)*16 + (ModPos>>8 - 2)*1024.
        ; The table is 160 entries * 16 bytes = 2560 bytes; clamp the offset to
        ; 2544 so the 4-dword read (up to +12) always stays inside the table.
        ; Without the clamp, ModPos >= ~0x2A0 made the offset exceed the table,
        ; reading garbage and driving an out-of-bounds write in copy()'s blit.
        movzx   eax, word [rel ModPos]
        and     eax, 0x00ff
        shl     eax, 4
        mov     ebx, eax                ; part A = low*16
        movzx   eax, word [rel ModPos]
        and     eax, 0xff00
        shr     eax, 8                  ; high byte
        sub     eax, 2
        jns     .log_hi_ok
        xor     eax, eax                ; clamp negative term to 0
.log_hi_ok:
        shl     eax, 10                 ; *1024
        add     ebx, eax                ; total byte offset
        cmp     ebx, 2544
        jbe     .log_in
        ; ModPos >= ~0x2A0 overruns the 160-entry (2560-byte) logo_tab, exactly
        ; as in the original, which then reads the l_addr/l_add/l_x/l_y defaults
        ; that immediately follow logo_tab in .data -> a tiny 2x2 logo1 splash
        ; at offset 2 (index 0 = logo1, l_add=2, l_x=2, l_y=2). Reproduce that
        ; defined overrun instead of clamping to a full-size tail entry.
        mov     dword [rel l_addr], 0
        mov     dword [rel l_add], 2
        mov     dword [rel l_x], 2
        mov     dword [rel l_sub], 318
        mov     dword [rel l_y], 2
        jmp     .zenek
.log_in:
        lea     rsi, [rel logo_tab]
        add     rsi, rbx
        mov     eax, [rsi]
        mov     [rel l_addr], eax
        mov     eax, [rsi+4]
        mov     [rel l_add], eax
        mov     eax, [rsi+8]
        mov     [rel l_x], eax
        mov     ebx, 320
        sub     ebx, eax
        mov     [rel l_sub], ebx
        mov     eax, [rsi+12]
        mov     [rel l_y], eax
.zenek:
        jmp     .main_loop

.virtual:
        lea     rsi, [rel white]
        call    pal_set

        mov     eax, EOS_DEALLOCATE_SELECTOR
        movzx   ebx, word [rel map_sel]
        call    eos_dispatch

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

; -------------------------------------------------------------- znika1 ----
.znika1:
        mov     esi, [rel scr_addr]
        add     rsi, qword [rel Code32_addr]
        mov     rbp, rsi
        mov     eax, [rel _Znik1]
        add     rax, qword [rel Code32_addr]
        mov     r12, rax
        mov     ecx, 64000
.znika:
        mov     al, [rbp]
        cmp     al, 80
        jb      .zero
        cmp     al, 80+80-1
        ja      .zero
        mov     al, [r12]
        movzx   edx, byte [rel _ZnikL]
        cmp     al, dl
        ja      .zero
        jmp     .ous
.zero:
        mov     byte [rbp], 0
.ous:
        inc     rbp
        inc     r12
        dec     ecx
        jnz     .znika

        mov     eax, [rel ramki]
        cmp     eax, 4
        jge     .q1q1
        mov     eax, 1
        jmp     .qqq1
.q1q1:
        shr     eax, 2
.qqq1:
        movzx   edx, byte [rel _ZnikL]
        cmp     dl, 63
        jbe     .endfck
        mov     byte [rel _ZnikL], 63
        jmp     .fuc1
.endfck:
        add     [rel _ZnikL], al
.fuc1:
        P1_CAPTURE_REVEAL_MASK
        jmp     .i_nie_znika

; -------------------------------------------------------------- znika2 ----
.znika2:
        mov     esi, [rel scr_addr]
        add     rsi, qword [rel Code32_addr]
        mov     rbp, rsi
        mov     eax, [rel _Znik2]
        add     rax, qword [rel Code32_addr]
        mov     r12, rax
        mov     ecx, 64000
.znikaa:
        mov     al, [rbp]
        cmp     al, 80+80-1
        ja      .zeroa
        cmp     al, 80
        jae     .ousa
        mov     al, [r12]
        movzx   edx, byte [rel _ZnikL2]
        cmp     al, dl
        jb      .ousa
.zeroa:
        mov     byte [rbp], 0
.ousa:
        inc     rbp
        inc     r12
        dec     ecx
        jnz     .znikaa

        mov     eax, [rel ramki]
        cmp     eax, 4
        jge     .q1q2
        mov     eax, 1
        jmp     .qqq2
.q1q2:
        shr     eax, 2
.qqq2:
        movzx   edx, byte [rel _ZnikL2]
        cmp     dl, 63
        jb      .endfcka
        mov     byte [rel _ZnikL2], 63
        jmp     .fuc1a
.endfcka:
        add     [rel _ZnikL2], al
.fuc1a:
        P1_CAPTURE_REVEAL_MASK
        jmp     .i_nie_znika

; -------------------------------------------------------------- znika3 ----
.znika3:
        mov     esi, [rel scr_addr]
        add     rsi, qword [rel Code32_addr]
        mov     rbp, rsi
        mov     eax, [rel _Znik3]
        add     rax, qword [rel Code32_addr]
        mov     r12, rax
        mov     ecx, 64000
.znikaq:
        mov     al, [rbp]
        cmp     al, 80+80
        jb      .ous3
        mov     al, [r12]
        movzx   edx, byte [rel _ZnikL3]
        cmp     al, dl
        jb      .ous3
.zero3:
        mov     byte [rbp], 0
.ous3:
        inc     rbp
        inc     r12
        dec     ecx
        jnz     .znikaq

        mov     eax, [rel ramki]
        cmp     eax, 4
        jge     .q1q3
        mov     eax, 1
        jmp     .qqq3
.q1q3:
        shr     eax, 2
.qqq3:
        movzx   edx, byte [rel _ZnikL3]
        cmp     dl, 63
        jb      .endfck3
        mov     byte [rel _ZnikL3], 63
        jmp     .fuc13
.endfck3:
        add     [rel _ZnikL3], al
.fuc13:
        P1_CAPTURE_REVEAL_MASK
        jmp     .i_nie_znika

; -------------------------------------------------------- p1_copy_tables ----
; Allocate + copy the static shape/con tables into the arena; allocate the
; zeroed working tables (n_vert, n_add, rcalc, n_rot, plane, zet_tab).
p1_copy_tables:
        push    rbp
        mov     rbp, rsp
        push    rsi
        push    rdi
        push    rcx
        push    rbx
        ; entry RSP%16==8; push rbp -> 0; 4 more pushes -> stays 0; sub 0x20 keeps 0
        sub     rsp, 0x20

        ; shape: 602*3 words = 3612
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, p_num*3*2
        call    eos_dispatch
        mov     [rel shape_a], edx
        mov     rdi, rdx
        add     rdi, qword [rel Code32_addr]
        lea     rsi, [rel shape]
        mov     ecx, (p_num*3*2)>>2
        rep movsd

        ; con: 1156*3 words = 6936
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, f_num*3*2
        call    eos_dispatch
        mov     [rel con_a], edx
        mov     rdi, rdx
        add     rdi, qword [rel Code32_addr]
        lea     rsi, [rel con]
        mov     ecx, (f_num*3*2)>>2
        rep movsd

        ; zeroed working tables (EOS_ALLOCATE_MEMORY zero-fills)
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, p_num*3*2
        call    eos_dispatch
        mov     [rel n_vert], edx
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, p_num*2
        call    eos_dispatch
        mov     [rel n_add], edx
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, p_num*3*2
        call    eos_dispatch
        mov     [rel rcalc], edx
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, p_num*4
        call    eos_dispatch
        mov     [rel n_rot], edx
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, p_num*4
        call    eos_dispatch
        mov     [rel plane], edx
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, f_num*4
        call    eos_dispatch
        mov     [rel zet_tab], edx

        add     rsp, 0x20
        pop     rbx
        pop     rcx
        pop     rdi
        pop     rsi
        pop     rbp
        ret

; ------------------------------------------------------------------- copy --
copy:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        sub     rsp, 0x20

        ; Preserve the actual pre-effect image for linear translucent
        ; composition in the camera-source renderer. The exact product stub
        ; is a no-op; the classic INDEX8 loops below remain authoritative.
        cmp     dword [rel p1_camera_input_mode], 2
        jne     .no_overlay_source_capture
        mov     edi, [rel scr_addr]
        add     rdi, qword [rel Code32_addr]
        mov     rcx, rdi
        mov     edx, 64000
        call    vk_capture_legacy_indexed_overlay_source_v1
.no_overlay_source_capture:

        ; frame arms from cut_tab1: left band add 80, right band add 160
        lea     rsi, [rel cut_tab1]
        mov     edi, [rel scr_addr]
        add     rdi, qword [rel Code32_addr]
        mov     ecx, 200
.lo1:
        mov     bx, [rsi]
        mov     r12d, ebx
        mov     bp, bx
        inc     bp
.lo2:
        xor     edx, edx
        mov     dx, bx
        add     byte [rdi+rdx], 80
        dec     bx
        dec     bp
        jnz     .lo2
        mov     ebx, r12d
        xor     edx, edx
        mov     dx, bx
        mov     byte [rdi+rdx], 80+52
        mov     byte [rdi+rdx+1], 80+52

        mov     bx, [rsi+2]
        mov     r12d, ebx
        mov     bp, 320
        sub     bp, bx
.lo3:
        xor     edx, edx
        mov     dx, bx
        add     byte [rdi+rdx], 160
        inc     bx
        dec     bp
        jnz     .lo3
        mov     ebx, r12d
        xor     edx, edx
        mov     dx, bx
        mov     byte [rdi+rdx], 160+52
        mov     byte [rdi+rdx+1], 160+52

        add     rsi, 4
        add     rdi, 320
        loop    .lo1

        ; The renderer's frame-start snapshot predates these direct INDEX8
        ; bands. Capture their ordered span form for exact palette fallback;
        ; the regular framebuffer loops above remain the visible classic path.
        cmp     dword [rel p1_camera_input_mode], 2
        jne     .no_deferred_spans
        lea     rsi, [rel cut_tab1]
        lea     rdi, [rel indexed_span_commands]
        mov     ecx, 200
.span_row:
        mov     r12d, 200
        sub     r12d, ecx
        imul    r12d, 320
        movzx   r9d, word [rsi]
        mov     [rdi + LISP1_PIXEL_OFFSET], r12d
        lea     eax, [r9d + 1]
        mov     [rdi + LISP1_PIXEL_COUNT], eax
        mov     dword [rdi + LISP1_OPERATION], INDEXED_SPAN_ADD_OFFSET
        mov     dword [rdi + LISP1_OPERAND], 80
        lea     eax, [r12d + r9d]
        mov     [rdi + LISP1_BYTES + LISP1_PIXEL_OFFSET], eax
        mov     dword [rdi + LISP1_BYTES + LISP1_PIXEL_COUNT], 2
        mov     dword [rdi + LISP1_BYTES + LISP1_OPERATION], INDEXED_SPAN_SET
        mov     dword [rdi + LISP1_BYTES + LISP1_OPERAND], 132

        movzx   r10d, word [rsi + 2]
        lea     r11d, [r12d + r10d]
        mov     [rdi + LISP1_BYTES*2 + LISP1_PIXEL_OFFSET], r11d
        mov     eax, 320
        sub     eax, r10d
        mov     [rdi + LISP1_BYTES*2 + LISP1_PIXEL_COUNT], eax
        mov     dword [rdi + LISP1_BYTES*2 + LISP1_OPERATION], INDEXED_SPAN_ADD_OFFSET
        mov     dword [rdi + LISP1_BYTES*2 + LISP1_OPERAND], 160
        mov     [rdi + LISP1_BYTES*3 + LISP1_PIXEL_OFFSET], r11d
        mov     dword [rdi + LISP1_BYTES*3 + LISP1_PIXEL_COUNT], 2
        mov     dword [rdi + LISP1_BYTES*3 + LISP1_OPERATION], INDEXED_SPAN_SET
        mov     dword [rdi + LISP1_BYTES*3 + LISP1_OPERAND], 212

        add     rsi, 4
        add     rdi, LISP1_BYTES*P1_INDEXED_SPANS_PER_ROW
        dec     ecx
        jnz     .span_row
        mov     dword [rel indexed_span_batch + LSBP1_SIZE], LSBP1_BYTES
        mov     dword [rel indexed_span_batch + LSBP1_VERSION], 1
        lea     rax, [rel indexed_span_commands]
        mov     [rel indexed_span_batch + LSBP1_SPANS], rax
        mov     dword [rel indexed_span_batch + LSBP1_SPAN_COUNT], P1_INDEXED_SPAN_COUNT
        mov     dword [rel indexed_span_batch + LSBP1_RESERVED], 0
        lea     rcx, [rel indexed_span_batch]
        sub     rsp, 0x20
        call    vk_submit_legacy_indexed_span_batch_v1
        add     rsp, 0x20
.no_deferred_spans:

        ; logo blit
        mov     esi, [rel l_addr]       ; logo index 0..3
        lea     rcx, [rel logo_array+4] ; logo1..4 slots
        mov     esi, [rcx + rsi*4]      ; arena offset of the logo bitmap
        add     rsi, qword [rel Code32_addr]
        mov     edi, [rel scr_addr]
        add     rdi, qword [rel Code32_addr]
        VOODKA_LEGACY_SPRITE_TARGET sprite_command
        mov     qword [rel sprite_command + LSB1_SOURCE], rsi
        mov     qword [rel sprite_command + LSB1_TARGET], rdi
        mov     eax, [rel l_x]
        mov     dword [rel sprite_command + LSB1_SOURCE_WIDTH], eax
        mov     dword [rel sprite_command + LSB1_SOURCE_STRIDE], eax
        mov     edx, [rel l_y]
        mov     dword [rel sprite_command + LSB1_SOURCE_HEIGHT], edx
        imul    eax, edx
        mov     qword [rel sprite_command + LSB1_SOURCE_BYTES], rax
        mov     eax, [rel l_add]
        xor     edx, edx
        mov     ecx, 320
        div     ecx
        mov     dword [rel sprite_command + LSB1_DESTINATION_X], edx
        mov     dword [rel sprite_command + LSB1_DESTINATION_Y], eax
        mov     dword [rel sprite_command + LSB1_KEY_INDEX], 0
        mov     dword [rel sprite_command + LSB1_INDEX_OPERATION], SPRITE_INDEX_ADD_OFFSET
        mov     dword [rel sprite_command + LSB1_INDEX_OFFSET], 240
        VOODKA_LEGACY_SPRITE_SUBMIT sprite_command

        add     rsp, 0x20
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ---------------------------------------------------------------- clear ----
clear:
        push    rbp
        mov     rbp, rsp
        push    rdi
        push    rcx
        sub     rsp, 0x20
        mov     edi, [rel scr_addr]
        add     rdi, qword [rel Code32_addr]
        mov     eax, 0x01010101
        mov     ecx, 16000
        rep stosd
        add     rsp, 0x20
        pop     rcx
        pop     rdi
        pop     rbp
        ret

; --------------------------------------------------------------- bit_sort ----
; Per face: sum the 3 vertices' z from rcalc (via the prepared con offset),
; add 16000, then store depth in the high word and the face byte-offset in the
; low word. p_calc divides by (z - 3600), so visible forward depth is
; (3600 - z): smaller z is farther away. The ascending full-width sort emits
; far-to-near order, with source-face order retained for equal depth keys.
bit_sort:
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

        mov     eax, [rel con_a]
        add     rax, qword [rel Code32_addr]
        mov     r12, rax                ; con ptr (prepared = 2*vertex)
        mov     eax, [rel rcalc]
        add     rax, qword [rel Code32_addr]
        mov     r13, rax                ; rcalc ptr (6 bytes/vertex)
        mov     eax, [rel zet_tab]
        add     rax, qword [rel Code32_addr]
        mov     rdi, rax                ; zet_tab ptr (stosd target)

        xor     eax, eax
        mov     ecx, [faces]
        xor     esi, esi                ; con face byte offset (0,6,12,..)
.make_tab:
        ; z of three vertices: byte offset into rcalc = 3*con + 4
        movzx   ebx, word [r12 + rsi]
        lea     ebx, [rbx*2 + rbx + 4]
        mov     ax, [r13 + rbx]
        movzx   ebx, word [r12 + rsi + 2]
        lea     ebx, [rbx*2 + rbx + 4]
        add     ax, [r13 + rbx]
        movzx   ebx, word [r12 + rsi + 4]
        lea     ebx, [rbx*2 + rbx + 4]
        add     ax, [r13 + rbx]
        add     ax, 16000
        mov     [rdi], si               ; low = face byte offset
        mov     [rdi + 2], ax           ; high = zsum depth key
        add     rdi, 4
        add     rsi, 6
        dec     ecx
        jnz     .make_tab

        call    sort                    ; ascending radix: far-to-near, low word is face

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

; ---------------------------------------------------------------- p_calc ----
p_calc:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        sub     rsp, 0x20
        mov     eax, [rel rcalc]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     eax, [rel plane]
        add     rax, qword [rel Code32_addr]
        mov     rdi, rax
        mov     ecx, [points]
.p_lop:
        movsx   ebx, word [rsi+4]        ; z
        sub     bx, 3600
        mov     ax, [rel zoomx]
        imul    word [rsi]               ; dx:ax = zoomx * x
        idiv    bx
        add     ax, [rel sh_x]
        stosw
        mov     ax, [rel zoomy]
        imul    word [rsi+2]             ; dx:ax = zoomy * y
        idiv    bx
        add     ax, [rel sh_y]
        stosw
        add     rsi, 6
        loop    .p_lop
        add     rsp, 0x20
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

show:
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

        ; Explicit renderer inputs occupy the Win64 home area. Per-triangle
        ; mutation and material resolution live in the serial worker scratch.
        VK_RENDER_SAVE_CONTEXT

        ; Build the shared floating transform from original source points.
        lea     r10, [rel camera_transform_request]
        mov     dword [r10 + EST_SIZE], EST_V1_SIZE
        mov     dword [r10 + EST_VERSION], EST_V1_VERSION
        mov     dword [r10 + EST_SCENE_ID], VK_RENDER_SCENE_P1
        mov     dword [r10 + EST_VERTEX_COUNT], p_num
        mov     dword [r10 + EST_SOURCE_STRIDE], 6
        mov     dword [r10 + EST_FLAGS], EST_FLAG_NORMAL_UV0
        mov     eax, [rel shape_a]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + EST_SOURCE_POSITIONS], rax
        lea     rax, [rel camera_xyz_double]
        mov     [r10 + EST_CAMERA_POSITIONS], rax
        mov     eax, [rel n_vert]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + EST_SOURCE_NORMALS], rax
        lea     rax, [rel camera_uv0_double]
        mov     [r10 + EST_NORMAL_UV0], rax
        movsx   eax, word [rel r_x]
        mov     [r10 + EST_OBJECT_ANGLE_X], eax
        movsx   eax, word [rel r_y]
        mov     [r10 + EST_OBJECT_ANGLE_Y], eax
        movsx   eax, word [rel r_z]
        mov     [r10 + EST_OBJECT_ANGLE_Z], eax
        mov     dword [r10 + EST_CAMERA_ANGLE_X], 0
        mov     dword [r10 + EST_CAMERA_ANGLE_Y], 0
        mov     dword [r10 + EST_CAMERA_ANGLE_Z], 0
        mov     qword [r10 + EST_TRANSLATION_X], 0
        mov     qword [r10 + EST_TRANSLATION_Y], 0
        mov     qword [r10 + EST_TRANSLATION_Z], 0
        mov     eax, 128
        cvtsi2sd xmm0, eax
        movsd   [r10 + EST_NORMAL_UV_BIAS_U], xmm0
        mov     eax, 108
        cvtsi2sd xmm0, eax
        movsd   [r10 + EST_NORMAL_UV_BIAS_V], xmm0
        mov     rcx, r10
        call    vk_enhanced_transform_scene_vertices_v1
        mov     r10, [rbp + 24]
        mov     [r10 + RW_SCRATCH + RWS_P1 + P1_FLOAT_TRANSFORM], eax

        mov     rax, [rbp + 24]
        lea     r10, [rax + RW_SCRATCH + RWS_P1 + P1_MATERIAL]
        movzx   ecx, word [rel map_sel]
        lea     rdx, [rel sel_base_table]
        mov     rdx, [rdx + rcx*8]
        mov     [r10 + RM_TEXTURE0], rdx
        mov     dword [r10 + RM_KIND], 1

        mov     rax, [rbp + 16]
        mov     rdx, [rax + RF_BACKBUFFER]
        mov     [rax + RF_CURRENT_TARGET], rdx
        and     dword [rax + RF_FLAGS], ~VK_RENDER_FLAG_ENHANCED_ACTIVE
        mov     r10, [rbp + 24]
        lea     r10, [r10 + RW_SCRATCH + RWS_P1 + P1_CAMERA_PROFILE]
        mov     dword [r10 + ECP_SIZE], ECP_V1_SIZE
        mov     dword [r10 + ECP_VERSION], ECP_V1_VERSION
        mov     dword [r10 + ECP_SCENE_ID], VK_RENDER_SCENE_P1
        mov     dword [r10 + ECP_FLAGS], 0
        movsx   eax, word [rel zoomx]
        neg     eax
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_FOCAL_X], xmm0
        movsx   eax, word [rel zoomy]
        neg     eax
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_FOCAL_Y], xmm0
        movsx   eax, word [rel sh_x]
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_CENTER_X], xmm0
        movsx   eax, word [rel sh_y]
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_CENTER_Y], xmm0
        mov     eax, -1
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_DEPTH_SCALE], xmm0
        mov     eax, 3600
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_DEPTH_OFFSET], xmm0
        mov     eax, 1
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_NEAR_DEPTH], xmm0
        mov     eax, 262144
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_FAR_DEPTH], xmm0
        mov     rcx, [rbp + 16]
        mov     rdx, [rbp + 24]
        mov     r8, r10
        call    vk_enhanced_begin_scene_input_frame_v1
        mov     r10d, eax
        mov     rax, [rbp + 24]
        mov     [rax + RW_SCRATCH + RWS_P1 + P1_INPUT_MODE], r10d
        mov     [rel p1_camera_input_mode], r10d
        test    r10d, r10d
        jz      .enhanced_begin_done
        mov     rax, [rbp + 16]
        or      dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
.enhanced_begin_done:

        mov     eax, [rel zet_tab]
        add     rax, qword [rel Code32_addr]
        mov     r12, rax                ; zet_tab
        mov     eax, [rel con_a]
        add     rax, qword [rel Code32_addr]
        mov     r13, rax                ; con
        mov     eax, [rel plane]
        add     rax, qword [rel Code32_addr]
        mov     r14, rax                ; plane (4 bytes/vertex)
        mov     eax, [rel n_rot]
        add     rax, qword [rel Code32_addr]
        mov     r15, rax                ; n_rot (4 bytes/vertex)

        mov     ecx, [faces]
.lop:
        mov     rax, [rbp + 24]
        lea     r11, [rax + RW_SCRATCH + RWS_P1 + P1_TRIANGLE]
        movzx   edi, word [r12]         ; low word = 6*face -> con byte offset

        movzx   ebx, word [r13 + rdi]           ; con[6f] = 2*v
        movsx   eax, word [r14 + rbx*2]         ; plane[4v] = x
        mov     [r11 + RT_XY + 0], eax
        movsx   eax, word [r14 + rbx*2 + 2]
        mov     [r11 + RT_XY + 4], eax
        mov     ax, [r15 + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 0], ax
        mov     ax, [r15 + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 2], ax

        movzx   ebx, word [r13 + rdi + 2]
        movsx   eax, word [r14 + rbx*2]
        mov     [r11 + RT_XY + 8], eax
        movsx   eax, word [r14 + rbx*2 + 2]
        mov     [r11 + RT_XY + 12], eax
        mov     ax, [r15 + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 4], ax
        mov     ax, [r15 + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 6], ax

        movzx   ebx, word [r13 + rdi + 4]
        movsx   eax, word [r14 + rbx*2]
        mov     [r11 + RT_XY + 16], eax
        movsx   eax, word [r14 + rbx*2 + 2]
        mov     [r11 + RT_XY + 20], eax
        mov     ax, [r15 + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 8], ax
        mov     ax, [r15 + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 10], ax

        ; backface cull: sign of (y3-y2)*(x1-x2) - (y2-y1)*(x2-x3)
        push    rcx
        mov     ax, [r11 + RT_XY + 0]
        sub     ax, [r11 + RT_XY + 8]
        mov     bx, [r11 + RT_XY + 20]
        sub     bx, [r11 + RT_XY + 12]
        imul    bx, ax
        mov     ax, [r11 + RT_XY + 8]
        sub     ax, [r11 + RT_XY + 16]
        mov     cx, [r11 + RT_XY + 12]
        sub     cx, [r11 + RT_XY + 4]
        imul    cx, ax
        sub     bx, cx
        jge     .hide

        mov     rax, [rbp + 16]
        test    dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
        jz      .exact_face
        mov     dword [r11 + RT_FLAGS], 1
        mov     dword [r11 + RT_MATERIAL_INDEX], 0
        mov     rax, [rbp + 24]
        cmp     dword [rax + RW_SCRATCH + RWS_P1 + P1_INPUT_MODE], 2
        jne     .projected_submit
        cmp     dword [rax + RW_SCRATCH + RWS_P1 + P1_FLOAT_TRANSFORM], 1
        je      .camera_submit_v2
        jmp     .camera_submit
.projected_submit:
        mov     rcx, [rbp + 24]
        mov     rdx, r11
        mov     rax, [rbp + 24]
        lea     r8, [rax + RW_SCRATCH + RWS_P1 + P1_MATERIAL]
        sub     rsp, 0x28
        call    vk_enhanced_submit_projected_triangle_v1
        add     rsp, 0x28
        jmp     .hide
.camera_submit_v2:
        mov     r10, r11
        mov     rax, [rbp + 24]
        lea     r9, [rax + RW_SCRATCH + RWS_P1 + P1_CAMERA_INPUT]
        mov     dword [r9 + ECT2_SIZE], ECT_V2_SIZE
        mov     dword [r9 + ECT2_VERSION], ECT_V2_VERSION
        mov     dword [r9 + ECT2_FLAGS], 0
        mov     dword [r9 + ECT2_RESERVED], 0
        mov     r8d, edi
        lea     r11, [rel camera_xyz_double]
        lea     rsi, [rel camera_uv0_double]

        movzx   ebx, word [r13 + r8]
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 2
        movsd   xmm0, [r11 + rdi]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_CAMERA_X], xmm0
        movsd   xmm0, [r11 + rdi + 8]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_CAMERA_Y], xmm0
        movsd   xmm0, [r11 + rdi + 16]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_CAMERA_Z], xmm0
        lea     rdi, [rbx*8]
        movsd   xmm0, [rsi + rdi]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_UV0_U], xmm0
        movsd   xmm0, [rsi + rdi + 8]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_UV0_V], xmm0
        mov     dword [r9 + ECT2_VERTEX0 + ECV2_UV1_U], 0
        mov     dword [r9 + ECT2_VERTEX0 + ECV2_UV1_U + 4], 0
        mov     dword [r9 + ECT2_VERTEX0 + ECV2_UV1_V], 0
        mov     dword [r9 + ECT2_VERTEX0 + ECV2_UV1_V + 4], 0

        movzx   ebx, word [r13 + r8 + 2]
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 2
        movsd   xmm0, [r11 + rdi]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_CAMERA_X], xmm0
        movsd   xmm0, [r11 + rdi + 8]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_CAMERA_Y], xmm0
        movsd   xmm0, [r11 + rdi + 16]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_CAMERA_Z], xmm0
        lea     rdi, [rbx*8]
        movsd   xmm0, [rsi + rdi]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_UV0_U], xmm0
        movsd   xmm0, [rsi + rdi + 8]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_UV0_V], xmm0
        mov     dword [r9 + ECT2_VERTEX1 + ECV2_UV1_U], 0
        mov     dword [r9 + ECT2_VERTEX1 + ECV2_UV1_U + 4], 0
        mov     dword [r9 + ECT2_VERTEX1 + ECV2_UV1_V], 0
        mov     dword [r9 + ECT2_VERTEX1 + ECV2_UV1_V + 4], 0

        movzx   ebx, word [r13 + r8 + 4]
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 2
        movsd   xmm0, [r11 + rdi]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_CAMERA_X], xmm0
        movsd   xmm0, [r11 + rdi + 8]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_CAMERA_Y], xmm0
        movsd   xmm0, [r11 + rdi + 16]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_CAMERA_Z], xmm0
        lea     rdi, [rbx*8]
        movsd   xmm0, [rsi + rdi]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV0_U], xmm0
        movsd   xmm0, [rsi + rdi + 8]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV0_V], xmm0
        mov     dword [r9 + ECT2_VERTEX2 + ECV2_UV1_U], 0
        mov     dword [r9 + ECT2_VERTEX2 + ECV2_UV1_U + 4], 0
        mov     dword [r9 + ECT2_VERTEX2 + ECV2_UV1_V], 0
        mov     dword [r9 + ECT2_VERTEX2 + ECV2_UV1_V + 4], 0

        mov     rcx, [rbp + 24]
        mov     rdx, r10
        mov     rax, [rbp + 24]
        lea     r8, [rax + RW_SCRATCH + RWS_P1 + P1_MATERIAL]
        sub     rsp, 0x28
        call    vk_enhanced_submit_camera_triangle_v2
        add     rsp, 0x28
        jmp     .hide
.camera_submit:
        mov     rax, [rbp + 24]
        lea     r9, [rax + RW_SCRATCH + RWS_P1 + P1_CAMERA_INPUT]
        mov     dword [r9 + ECT_SIZE], ECT_V1_SIZE
        mov     dword [r9 + ECT_VERSION], ECT_V1_VERSION
        mov     dword [r9 + ECT_FLAGS], 0
        mov     dword [r9 + ECT_RESERVED], 0
        mov     r8d, edi                ; preserve face's con byte offset
        mov     eax, [rel rcalc]
        add     rax, qword [rel Code32_addr]
        mov     r10, rax                ; rotated camera XYZ (6 bytes/vertex)

        movzx   ebx, word [r13 + r8]
        lea     edi, [rbx + rbx*2]
        movsx   eax, word [r10 + rdi]
        mov     [r9 + ECT_VERTEX0 + ECV_CAMERA_X], eax
        movsx   eax, word [r10 + rdi + 2]
        mov     [r9 + ECT_VERTEX0 + ECV_CAMERA_Y], eax
        movsx   eax, word [r10 + rdi + 4]
        mov     [r9 + ECT_VERTEX0 + ECV_CAMERA_Z], eax
        mov     eax, [r11 + RT_ATTR0 + 0]
        mov     [r9 + ECT_VERTEX0 + ECV_UV0_8_8], eax
        mov     dword [r9 + ECT_VERTEX0 + ECV_UV1_8_8], 0

        movzx   ebx, word [r13 + r8 + 2]
        lea     edi, [rbx + rbx*2]
        movsx   eax, word [r10 + rdi]
        mov     [r9 + ECT_VERTEX1 + ECV_CAMERA_X], eax
        movsx   eax, word [r10 + rdi + 2]
        mov     [r9 + ECT_VERTEX1 + ECV_CAMERA_Y], eax
        movsx   eax, word [r10 + rdi + 4]
        mov     [r9 + ECT_VERTEX1 + ECV_CAMERA_Z], eax
        mov     eax, [r11 + RT_ATTR0 + 4]
        mov     [r9 + ECT_VERTEX1 + ECV_UV0_8_8], eax
        mov     dword [r9 + ECT_VERTEX1 + ECV_UV1_8_8], 0

        movzx   ebx, word [r13 + r8 + 4]
        lea     edi, [rbx + rbx*2]
        movsx   eax, word [r10 + rdi]
        mov     [r9 + ECT_VERTEX2 + ECV_CAMERA_X], eax
        movsx   eax, word [r10 + rdi + 2]
        mov     [r9 + ECT_VERTEX2 + ECV_CAMERA_Y], eax
        movsx   eax, word [r10 + rdi + 4]
        mov     [r9 + ECT_VERTEX2 + ECV_CAMERA_Z], eax
        mov     eax, [r11 + RT_ATTR0 + 8]
        mov     [r9 + ECT_VERTEX2 + ECV_UV0_8_8], eax
        mov     dword [r9 + ECT_VERTEX2 + ECV_UV1_8_8], 0

        mov     rcx, [rbp + 24]
        mov     rdx, r11
        mov     rax, [rbp + 24]
        lea     r8, [rax + RW_SCRATCH + RWS_P1 + P1_MATERIAL]
        sub     rsp, 0x28
        call    vk_enhanced_submit_camera_triangle_v1
        add     rsp, 0x28
        jmp     .hide
.exact_face:
        mov     rcx, [rbp + 24]
        mov     rdx, r11
        mov     rax, [rbp + 24]
        lea     r8, [rax + RW_SCRATCH + RWS_P1 + P1_MATERIAL]
        call    vk_tm_face

.hide:
        pop     rcx
        add     r12, 4
        dec     ecx
        jnz     .lop

        mov     rax, [rbp + 16]
        test    dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
        jz      .enhanced_end_done
        mov     rcx, [rbp + 16]
        mov     rdx, [rbp + 24]
        sub     rsp, 0x20
        call    vk_enhanced_end_frame
        add     rsp, 0x20
        mov     rax, [rbp + 16]
        and     dword [rax + RF_FLAGS], ~VK_RENDER_FLAG_ENHANCED_ACTIVE
.enhanced_end_done:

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

; -------------------------------------------------------------- calc_cut ----
; build cut_tab1: for both polygons (p_tab/p_tab2) interpolate the edge x
; per row into cut_tab1[row*2] (left) and cut_tab1[row*2+1] (right).
calc_cut:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        sub     rsp, 0x20

        lea     rsi, [rel p_tab+4]
        mov     ecx, [rsi-4]            ; segment count (5-1)
.cut1:
        push    rcx
        mov     bx, [rsi]               ; x0
        movzx   r12d, word [rsi+2]      ; y0
        mov     ax, [rsi+4]             ; x1
        mov     cx, [rsi+6]             ; y1
        lea     rdi, [rel cut_tab1]
        movzx   edx, r12w
        shl     edx, 2
        add     rdi, rdx                ; cut_tab1 + y0*4 bytes
        sub     ax, bx
        sub     cx, r12w
        shl     ax, 6
        shl     bx, 6
        cwd
        idiv    cx
.make:
        mov     dx, bx
        shr     dx, 6
        mov     [rdi], dx
        add     rdi, 4
        add     bx, ax
        loop    .make
        pop     rcx
        add     rsi, 4
        loop    .cut1

        lea     rsi, [rel p_tab2+4]
        mov     ecx, [rsi-4]            ; segment count (6-1)
.cut2:
        push    rcx
        mov     bx, [rsi]
        movzx   r12d, word [rsi+2]
        mov     ax, [rsi+4]
        mov     cx, [rsi+6]
        lea     rdi, [rel cut_tab1]
        movzx   edx, r12w
        shl     edx, 2
        add     rdi, rdx
        add     rdi, 2                  ; right column
        sub     ax, bx
        sub     cx, r12w
        shl     ax, 6
        shl     bx, 6
        cwd
        idiv    cx
.make2:
        mov     dx, bx
        shr     dx, 6
        mov     [rdi], dx
        add     rdi, 4
        add     bx, ax
        loop    .make2
        pop     rcx
        add     rsi, 4
        loop    .cut2

        add     rsp, 0x20
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret
