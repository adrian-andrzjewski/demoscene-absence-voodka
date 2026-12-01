; p3.asm - NASM x64 port of CODE/P3/P3.ASM  (part 3: twisted landscape + tunnel).
;
; Faithful port. tunel + wygibasy (P3) uses the oko + szklo (P1) legacy geometry module (shape/
; con/n_calc/rotate_shape/rotate_normals/bit_sort/sort + a textured-triangle
; show/face).  Two extras:
;   - tooneling : the background tunnel, sampling the shared _tableToonel u/v
;     table (built in boot) into the _yayo texture, scrolled by licznik+_mulek.
;   - copy      : vertical scroll of the rolling scr_tab screens into skrin,
;     modulated by sinus of `step`, scaled by p_x/p_y.
;   - sloneczko : the sun sprite.
;   - face      : DUAL-texture rasterizer - shades a face from BOTH `map`
;     (fs) and `lgmap` (es), summed per pixel.  Carries an extra coordinate
;     channel m_1..m_3 (Pos coords) alongside p_1..p_3 (n_rot coords).
;
; The original face patches instruction immediates (v1..v4 span steps and the
; a1/a2 screen-base).  W^X forbids that; ported as explicit globals
; f_pstep/f_estep + resolved register bases (identical arithmetic).
;
; face() keeps BOTH raster paths like the original: draw_1 (middle vertex left
; of the long edge, span right->left) and draw_2 (middle vertex right of the
; long edge, span left->right, virtual-scanned off-left edge).  A previous port
; only had draw_1 and routed the positive-span case into it, so `sub bp,di` was
; negative every row and roughly half of all faces never rendered (the hero
; "A" object looked full of holes).  Edge integer reads are signed 16-bit
; (movsx), matching `mov di/bp, w ..+2` - movzx dropped off-screen-left rows.
;
; Memory model (matches p1.asm): all engine-visible working tables (n_vert,
; n_add, rcalc, n_rot, plane, pos, zet_tab) are ARENA OFFSETS (dd); every
; routine adds Code32_addr before dereferencing.  shape/con statics are copied
; into the arena by p3_engine_set.
;
; Timeline (ModPos): tunel + wygibasy (P3) spans 0x0B40..0x0D3E (tunnel flashes near the end).
;
; ABI: 8-push prologue + sub 0x28 -> RSP%16==0 at call sites.

BITS 64
DEFAULT REL

%include "eos.inc"
%include "indexed_video.inc"
%include "palette_operations.inc"
%include "archive_asset_lookup.inc"
%include "render_state.inc"
%include "software_sprite_compositor.inc"
%include "demo_scene_ids.inc"
%include "render_profile.inc"
%include "shared_raster/scanline_setup.inc"

extern _screen
extern _scr_Addr
extern ModPos
extern GetModPos
extern Code32_addr
extern eos_dispatch
extern white
extern sel_base_table
extern len
extern vk_enhanced_begin_projected_scene_frame_v1
extern vk_enhanced_submit_projected_triangle_v1
extern vk_enhanced_begin_scene_input_frame_v1
extern vk_enhanced_submit_camera_triangle_v1
extern vk_enhanced_submit_camera_triangle_v2
extern vk_enhanced_submit_camera_triangle_v3
extern vk_enhanced_transform_scene_vertices_v2
extern vk_enhanced_end_frame

; legacy geometry/sort surfaces - same globals used by oko + szklo/swiatynia city (P1/P2)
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
extern sinus

; shared tunnel coord table (demo_scene_orchestrator.asm builds it, 128000 bytes)
extern _tableToonel

ile      EQU 32
step_1   EQU 3
step_2   EQU 24
p_num    EQU 341
f_num    EQU 646
zoom     EQU 216
x2_min   EQU 0
x2_max   EQU 320
y2_min   EQU 0
y2_max   EQU 200

section .data align=16
global scene_tunel_wygibasy

map_sel:   dw 0
lgmap_sel: dw 0

spal:      incbin "tunnel_landscape.rgb6"
tunel_pal: incbin "tunnel_background.rgb6"
mypal:     times 256*3 db 0

sh_x: dw 160
sh_y: dw 100
or_x: dw 0
or_y: dw 0
or_z: dw 0

; static geometry tables (copied to arena by p3_engine_set)
shape:
%include "landscape_vertices.inc"
con:
%include "landscape_faces.inc"

flesze:
        times 32 dd 0,0
        dd 1,0                         ; 20h
        dd 1,0                         ; 21h
        dd 0,0
        dd 0,0
        dd 1,0                         ; 24h
        dd 0,0
        dd 1,0                         ; 26h
        dd 0,0
        dd 1,0                         ; 28h
        dd 1,0                         ; 29h
        dd 1,0                         ; 2ah
        dd 0,0
        dd 1,0                         ; 2ch
        dd 1,0                         ; 2dh
        dd 1,0                         ; 2eh
        dd 0,0
        times 16 dd 1,0                ; 30h..3fh

tablica:
        times 4  dd 0,0,1,0
        times 8  dd 80,20,-1,0
        times 8  dd -60,-30,1,0
        times 8  dd -30,20,-1,0
        times 8  dd 40,70,1,0
        times 8  dd -80,-20,-1,0
        times 8  dd -20,30,1,0
        times 8  dd 50,-50,-1,0
        times 4  dd -80,80,1,0

_count:  dd ile
step:    dd 0

skrin:   dq 0
rollbuf: dq 0    ; base of the ile-screen rolling ring (scr_tab[i] = rollbuf+i*64000);
                 ; kept SEPARATE from skrin (the composite screen), like the original
                 ; P3.ASM (anonymous ring alloc vs `skrin` screen at P3.ASM:205-208).
sun:     dq 0
sun_step: dd 0
ramki:   dd 0
_mulek:  dd 0
znacznik: dd 0
znacznik2: dd 0
licznik: dw 0
_yayo:   dq 0
map:     dq 0
lgmap:   dq 0
p3_inv256: dq 0.00390625

p_x: dd 0
p_y: dd 0
_size: dd 0
_skip1: dd 0
_skip2: dd 0

; arena offsets of working tables (stored as qwords so [x] qword loads stay clean;
; AllocateMemory writes the low 32 bits, high stay 0)
n_vert_a: dq 0
n_add_a:  dq 0
rcalc_a:  dq 0
n_rot_a:  dq 0
plane_a:  dq 0
pos_a:    dq 0
zet_a:    dq 0
shape_a:  dq 0
con_a:    dq 0

section .bss align=16
scr_tab: resd ile
align 8
camera_xyz_double: resq p_num*3
camera_uv0_double: resq p_num*2
camera_normals_double: resq p_num*3
camera_transform_request: resb EST_V2_SIZE
sprite_command: resb LSB1_BYTES

section .data align=16

section .bss align=16

section .text

; ================================================================== PART3 ===
global scene_tunel_wygibasy
scene_tunel_wygibasy:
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

        mov     eax, [rel _scr_Addr]
        mov     [rel _screen], eax

        v_sync
        lea     rsi, [rel white]
        call    pal_set

        AllocateMemory 320*200, skrin

        vodka   VOODKA_ASSET_4TOONEL_DAT, _yayo
        vodka   VOODKA_ASSET_S2_DAT, sun

        ; brightness-boost _yayo by adding 256-16
        mov     rsi, [rel _yayo]
        add     rsi, qword [rel Code32_addr]
        xor     rdi, rdi
        mov     ecx, 256*256
.makl:
        movzx   eax, byte [rsi + rdi]
        add     eax, 256-16
        mov     byte [rsi + rdi], al
        inc     rdi
        dec     ecx
        jnz     .makl

        ; engine tables + texture selectors + anim pre-roll
        mov     rcx, [rsp + 0x20]
        mov     rdx, [rsp + 0x28]
        call    prepare_twist

        ; orientation from or_*
        mov     ax, [rel or_x]
        mov     word [rel r_x], ax
        mov     ax, [rel or_y]
        mov     word [rel r_y], ax
        mov     ax, [rel or_z]
        mov     word [rel r_z], ax

        mov     dword [rel len], 32
        call    n_calc
        call    prep_pos
        mov     dword [rel len], 72
        call    n_calc

        mov     dword [rel znacznik], 0
        mov     dword [rel znacznik2], 0

.main_loop:
        WaitVbl
        mov     [rel ramki], eax

        cmp     dword [rel znacznik2], 1
        je      .noz
        cmp     dword [rel znacznik], 1
        jne     .noz
        v_sync
        lea     rsi, [rel mypal]
        mov     byte [rsi], 0
        mov     byte [rsi+1], 0
        mov     byte [rsi+2], 0
        set_pal mypal, 0, 256
        set_pal tunel_pal, 256-16, 16
        mov     dword [rel znacznik2], 1
.noz:

        call    GetModPos
        movzx   eax, word [rel ModPos]
        and     eax, 0x3f
        add     eax, eax
        lea     rbx, [rel tablica]
        mov     ecx, [rbx + rax*8]
        mov     [rel p_x], ecx
        mov     ecx, [rbx + rax*8 + 4]
        mov     [rel p_y], ecx
        mov     ecx, [rbx + rax*8 + 8]
        mov     [rel _mulek], ecx

        call    tooneling
        call    copy
        call    sloneczko

        ; NOTE: the original P3.ASM main loop calls wait_vbl THEN v_sync
        ; (VGA retrace poll). The port forwards BOTH to EOS_WAIT_VBL (a full
        ; 70 Hz QPC wait), which waited twice per frame and halved the frame
        ; rate (~35 fps instead of the original's ~70 fps). Since wait_vbl at
        ; the top of this loop already lands on the frame boundary, v_sync is
        ; dropped here so the object's per-frame rotation stays in sync with
        ; the original (the whole tunel + wygibasy (P3) object phase cycle, including the solid
        ; cog pose, is then reached).
        ; skrin -> framebuffer
        mov     esi, [rel skrin]
        add     rsi, qword [rel Code32_addr]
        mov     edi, [rel framebuffer_off]
        add     rdi, qword [rel Code32_addr]
        mov     ecx, 16000
        rep movsd
        ; present the just-blitted frame
        extern vk_present_frame
        sub     rsp, 0x20
        call    vk_present_frame
        add     rsp, 0x20
        call    clear

        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_TRANSFORM
        call    rotate_shape
        neg     word [rel r_x]
        neg     word [rel r_y]
        neg     word [rel r_z]
        call    rotate_normals
        neg     word [rel r_x]
        neg     word [rel r_y]
        neg     word [rel r_z]
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_TRANSFORM
        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_SORT
        call    bit_sort
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_SORT
        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_PROJECTION
        call    p_calc
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_PROJECTION
        mov     rcx, [rsp + 0x20]
        mov     rdx, [rsp + 0x28]
        call    show
        call    roll

        mov     dword [rel znacznik], 1

        mov     eax, [rel ramki]
        add     word [rel r_z], ax
        add     word [rel r_y], ax
        add     word [rel r_x], ax
        add     dword [rel step], step_2

        call    GetModPos
        movzx   eax, word [rel ModPos]
        cmp     eax, 0xd3e
        jg      .done
        cmp     eax, 0xd19
        jle     .bez_fleszy
        movzx   eax, ax
        and     eax, 0x3f
        lea     rbx, [rel flesze]
        cmp     dword [rbx + rax*8], 0
        je      .bez_fleszy
        cmp     dword [rbx + rax*8 + 4], 0
        jne     .bez_fleszy
        mov     dword [rbx + rax*8 + 4], 0
        mov     ebx, 1
        lea     rsi, [rel white]
        call    pal_flash_current
.bez_fleszy:
        jmp     .main_loop

.done:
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

; ------------------------------------------------------- prepare_twist -------
global prepare_twist
prepare_twist:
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

        vodka   VOODKA_ASSET_JUP_INC, map
        vodka   VOODKA_ASSET_LGMAP_INC, lgmap

        AllocateMemory 320*200*ile, rollbuf
        lea     r12, [rel scr_tab]
        xor     edi, edi
        mov     ecx, ile
        mov     edx, [rel rollbuf]
.alloc_scr:
        mov     [r12 + rdi], edx
        add     edx, 320*200
        add     edi, 4
        dec     ecx
        jnz     .alloc_scr

        ; zero roll block
        mov     edi, [rel rollbuf]
        add     rdi, qword [rel Code32_addr]
        xor     eax, eax
        mov     ecx, 16000*ile
        rep stosd

        ; selectors for map / lgmap
        mov     eax, EOS_ALLOCATE_SELECTOR
        mov     rsi, [rel map]
        add     rsi, qword [rel Code32_addr]
        mov     edi, 0xffff
        call    eos_dispatch
        mov     [rel map_sel], ax
        mov     eax, EOS_ALLOCATE_SELECTOR
        mov     rsi, [rel lgmap]
        add     rsi, qword [rel Code32_addr]
        mov     edi, 0xffff
        call    eos_dispatch
        mov     [rel lgmap_sel], ax

        call    p3_engine_set
        call    make_pal
        call    p3_prepare

        mov     dword [rel len], 42
        call    n_calc
        call    prep_pos
        mov     dword [rel len], 72
        call    n_calc

        ; make_anim: ile frames pre-roll
        mov     ecx, [rel _count]
.make_anim:
        call    rotate_shape
        neg     word [rel r_x]
        neg     word [rel r_y]
        neg     word [rel r_z]
        call    rotate_normals
        neg     word [rel r_x]
        neg     word [rel r_y]
        neg     word [rel r_z]
        call    bit_sort
        call    p_calc
        mov     rcx, [rsp + 0x20]
        mov     rdx, [rsp + 0x28]
        call    show
        call    roll

        WaitVbl
        mov     edx, eax
        add     word [rel r_z], dx
        add     word [rel r_y], dx
        add     word [rel r_x], dx
        add     dword [rel step], step_2

        dec     dword [rel _count]
        jnz     .make_anim

        mov     ax, word [rel r_x]
        mov     [rel or_x], ax
        mov     ax, word [rel r_y]
        mov     [rel or_y], ax
        mov     ax, word [rel r_z]
        mov     [rel or_z], ax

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

; ------------------------------------------------------------ make_pal ------
make_pal:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    rcx
        sub     rsp, 0x20
        lea     rsi, [rel spal]
        lea     rdi, [rel mypal]
        mov     bl, 63
        mov     ecx, 16
.f_lo1:
        push    rcx
        push    rsi
        xor     r12, r12
        mov     ecx, 16*3
.f_lo2:
        ; 8-bit add exactly like the original (P3.ASM make_pal): the byte wraps
        ; mod 256 and `jns` tests bit 7, so any sum that lands negative as a
        ; signed BYTE clamps to 0. (A 32-bit add here made bit 31 the sign and
        ; let wrapped bytes 128..255 through - bright where the original is
        ; black.)
        movzx   eax, byte [rsi + r12]
        add     al, bl
        jns     .pa1
        xor     al, al
.pa1:
        cmp     al, 63
        jle     .pa2
        mov     al, 63
.pa2:
        mov     [rdi], al
        inc     rdi
        inc     r12
        dec     ecx
        jnz     .f_lo2
        sub     bl, 11
        pop     rsi
        pop     rcx
        loop    .f_lo1
        add     rsp, 0x20
        pop     rcx
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ------------------------------------------------------------ p3_prepare -----
p3_prepare:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        sub     rsp, 0x20

        ; double every con word (in arena copy)
        mov     rsi, [rel con_a]
        add     rsi, qword [rel Code32_addr]
        mov     rdi, rsi
        xor     r12, r12
        mov     ecx, f_num*3
.pr_lo1:
        movzx   eax, word [rsi + r12]
        add     eax, eax
        mov     word [rdi + r12], ax
        add     r12, 2
        dec     ecx
        jnz     .pr_lo1

        ; shl lgmap bytes << 4 (in place, real buffer)
        mov     rsi, [rel lgmap]
        add     rsi, qword [rel Code32_addr]
        mov     rdi, rsi
        xor     r12, r12
        mov     ecx, 256*199
.pr_lo2:
        movzx   eax, byte [rsi + r12]
        shl     eax, 4
        mov     byte [rdi + r12], al
        add     r12, 1
        dec     ecx
        jnz     .pr_lo2

        add     rsp, 0x20
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ------------------------------------------------------------- prep_pos -----
prep_pos:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x20
        mov     r12, [rel n_vert_a]
        add     r12, qword [rel Code32_addr]   ; n_vert base (64-bit)
        mov     r13, [rel pos_a]
        add     r13, qword [rel Code32_addr]   ; pos base (64-bit)
        xor     rsi, rsi                       ; vertex index
        mov     ecx, p_num
.prep:
        ; n_vert: x @ v*6, y @ v*6+2 (3 words/vertex). pos: 2 words/vertex.
        lea     rax, [rsi + rsi*2]             ; v*3
        add     rax, rax                       ; v*6 (bytes)
        movzx   ebx, word [r12 + rax]          ; nx
        add     ebx, 128
        shl     bx, 8
        lea     rdi, [r13 + rsi*4]             ; pos byte offset v*4 (2 words/vertex)
        mov     [rdi], bx
        movzx   ebx, word [r12 + rax + 2]      ; ny
        add     ebx, 96
        shl     bx, 8
        mov     [rdi+2], bx
        inc     rsi
        dec     ecx
        jnz     .prep
        add     rsp, 0x20
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ------------------------------------------------------------ tooneling ------
tooneling:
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

        mov     edi, [rel skrin]
        add     rdi, qword [rel Code32_addr]
        mov     r12, [rel _yayo]
        add     r12, qword [rel Code32_addr]
        mov     edx, [rel _tableToonel]     ; dword arena offset -> zero-extend
        add     rdx, qword [rel Code32_addr]
        movzx   r14d, word [rel licznik]
        mov     esi, 32000
.Spier:
        movzx   ecx, word [rdx + rsi*2 - 2]
        movzx   ebx, word [rdx + 64000 + rsi*2 - 2]
        mov     r13d, ebx
        add     r13d, r14d
        and     r13d, 0xffff        ; 16-bit wrap like the original's bx (64KB tex)
        mov     r15d, ecx
        add     r15d, r14d
        and     r15d, 0xffff        ; 16-bit wrap like the original's cx
        movzx   eax, byte [r12 + r13]
        movzx   ebx, byte [r12 + r15]
        mov     ah, bl              ; ax = (u-texel<<8) | v-texel, like [edi],ax
        mov     [rdi], ax
        add     rdi, 2
        dec     esi
        jnz     .Spier

        mov     eax, [rel ramki]
        movsxd  rbx, eax
        mov     eax, [rel _mulek]
        shl     eax, 1
        add     eax, 256
        imul    ebx, eax
        add     [rel licznik], ax       ; original: add licznik,ax (accumulates)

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

; ---------------------------------------------------------------- copy ------
; vertical scroll copy: for each screen row, copy _size bytes from the rolling
; scr_tab screen (selected by (-sinus[step]*ebp)>>16 + ile/2) into skrin.
copy:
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

        mov     dword [rel _size], 320
        mov     eax, [rel p_x]
        cmp     eax, 0
        jge     .p1
        add     [rel _size], eax
        neg     eax
        mov     [rel _skip1], eax
        mov     dword [rel _skip2], 0
        jmp     .cp1
.p1:
        sub     [rel _size], eax
        mov     dword [rel _skip1], 0
        mov     [rel _skip2], eax
.cp1:
        ; rows: ecx = 200 - p_y when p_y >= 0, else 200 (P3.ASM:535-547)
        mov     ecx, 200
        mov     eax, [rel p_y]
        cmp     eax, 0
        jl      .p2
        sub     ecx, eax
.p2:
        ; dst = skrin + p_y*320 + p_x (running pointer, advances per row)
        mov     r15, [rel Code32_addr]
        mov     rdi, [rel skrin]
        add     rdi, r15
        mov     eax, [rel p_y]
        imul    eax, 320
        add     eax, [rel p_x]
        movsxd  rax, eax
        add     rdi, rax
        mov     ebx, [rel step]
        and     ebx, 0x3ff
        mov     ebp, ile-4
        lea     r12, [rel scr_tab]
        lea     r11, [rel sinus]
        xor     r13, r13            ; running src row offset (row*320)
        mov     r8d, [rel p_y]      ; running p_y (inc per row, like the original)
.c_lop:
        test    ecx, ecx
        jle     .ret
        cmp     r8d, 0
        jge     .gosp
        add     rdi, 320            ; p_y < 0: skip dst row, no draw (P3.ASM:571-574)
        jmp     .cosp
.gosp:
        ; src = scr_tab[ ((-sinus[ebx]*ebp)>>16) + ile/2 ] + row*320 + _skip1
        movsx   eax, word [r11 + rbx*2]
        neg     eax
        imul    ebp
        sar     eax, 16
        add     eax, ile/2
        mov     eax, [r12 + rax*4]  ; scr_tab[sel] (arena offset, already absolute)
        add     rax, r13
        mov     edx, [rel _skip1]
        movsxd  rdx, edx
        add     rax, rdx
        lea     rsi, [rax + r15]    ; src real
        mov     r14, rdi            ; dst cursor = rdi + _skip1
        add     r14, rdx
        mov     edx, [rel _size]
        ; copy row, skipping zeros
.cprow:
        mov     al, byte [rsi]
        or      al, al
        jz      .zu
        mov     byte [r14], al
.zu:
        inc     rsi
        inc     r14
        dec     edx
        jnz     .cprow
        ; dst advance: _skip1 + _size + _skip2 (= 320) (P3.ASM:584-594)
        mov     eax, [rel _skip1]
        add     eax, [rel _size]
        add     eax, [rel _skip2]
        movsxd  rax, eax
        add     rdi, rax
.cosp:
        add     ebx, step_1
        and     ebx, 0x3ff
        add     r13, 320
        inc     r8d
        dec     ecx
        jmp     .c_lop
.ret:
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

; ---------------------------------------------------------------- clear -----
; clears the ring's head screen (scr_tab[0]) for the next 3D draw (P3.ASM:606)
clear:
        push    rbp
        mov     rbp, rsp
        push    rdi
        push    rcx
        sub     rsp, 0x20
        mov     edi, [rel scr_tab]
        add     rdi, qword [rel Code32_addr]
        xor     eax, eax
        mov     ecx, 16000
        rep stosd
        add     rsp, 0x20
        pop     rcx
        pop     rdi
        pop     rbp
        ret

; ------------------------------------------------------------ bit_sort ------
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

        mov     r12, [rel con_a]
        add     r12, qword [rel Code32_addr]
        mov     r13, [rel zet_a]
        add     r13, qword [rel Code32_addr]
        mov     r14, [rel rcalc_a]
        add     r14, qword [rel Code32_addr]

        mov     ecx, [rel faces]
        xor     esi, esi               ; con byte offset (0,6,12,..)
        xor     edi, edi               ; zet_tab byte offset
.make_tab:
        movzx   eax, word [r12 + rsi]
        lea     eax, [rax*2 + rax + 4]
        mov     ax, word [r14 + rax]
        movzx   edx, word [r12 + rsi + 2]
        lea     edx, [rdx*2 + rdx + 4]
        add     ax, word [r14 + rdx]
        movzx   edx, word [r12 + rsi + 4]
        lea     edx, [rdx*2 + rdx + 4]
        add     ax, word [r14 + rdx]
        add     ax, 16000
        ; The port sorts the complete unsigned dword. Put zsum in the high
        ; word and the face byte offset in the low word so depth is primary.
        mov     [r13 + rdi], si
        mov     [r13 + rdi + 2], ax
        add     edi, 4
        add     esi, 6
        dec     ecx
        jnz     .make_tab

        call    sort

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

; ---------------------------------------------------------------- p_calc -----
p_calc:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x20
        mov     rsi, [rel rcalc_a]
        add     rsi, qword [rel Code32_addr]
        mov     rdi, [rel plane_a]
        add     rdi, qword [rel Code32_addr]
        mov     ecx, p_num
.p_lop:
        movsx   ebx, word [rsi+4]       ; z
        sub     bx, 6200
        movsx   ebx, bx                 ; signed 16-bit divisor for idiv ebx
        movsx   eax, word [rsi]
        imul    eax, zoom+32
        cdq
        idiv    ebx
        add     ax, word [rel sh_x]
        mov     [rdi], ax
        add     rdi, 2
        movsx   eax, word [rsi+2]
        imul    eax, zoom
        cdq
        idiv    ebx
        add     ax, word [rel sh_y]
        mov     [rdi], ax
        add     rdi, 2
        add     rsi, 6
        dec     ecx
        jnz     .p_lop
        add     rsp, 0x20
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ---------------------------------------------------------------- show ------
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
        VK_RENDER_SAVE_CONTEXT

        ; Compute high-precision camera positions, normal-derived UVs, and
        ; camera-space shading normals from the source mesh and current pose.
        lea     r10, [rel camera_transform_request]
        mov     dword [r10 + EST_SIZE], EST_V2_SIZE
        mov     dword [r10 + EST_VERSION], EST_V2_VERSION
        mov     dword [r10 + EST_SCENE_ID], VK_RENDER_SCENE_P3
        mov     dword [r10 + EST_VERTEX_COUNT], p_num
        mov     dword [r10 + EST_SOURCE_STRIDE], 6
        mov     dword [r10 + EST_FLAGS], \
                EST_FLAG_NORMAL_UV0 | EST_FLAG_CAMERA_NORMALS
        mov     eax, [rel shape_a]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + EST_SOURCE_POSITIONS], rax
        lea     rax, [rel camera_xyz_double]
        mov     [r10 + EST_CAMERA_POSITIONS], rax
        mov     eax, [rel n_vert_a]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + EST_SOURCE_NORMALS], rax
        lea     rax, [rel camera_uv0_double]
        mov     [r10 + EST_NORMAL_UV0], rax
        lea     rax, [rel camera_normals_double]
        mov     [r10 + EST_CAMERA_NORMALS], rax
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
        call    vk_enhanced_transform_scene_vertices_v2
        mov     r10, [rbp + 24]
        mov     [r10 + RW_SCRATCH + RWS_P3 + P3_FLOAT_TRANSFORM], eax

        ; Resolve both texture inputs into this worker's material record.
        mov     rax, [rbp + 24]
        lea     r10, [rax + RW_SCRATCH + RWS_P3]
        lea     r11, [r10 + P3_MATERIAL]
        lea     rbx, [rel sel_base_table]
        movzx   eax, word [rel map_sel]
        and     eax, 0x1ff
        mov     rdi, [rbx + rax*8]
        mov     [r11 + RM_TEXTURE0], rdi
        movzx   eax, word [rel lgmap_sel]
        and     eax, 0x1ff
        mov     rdi, [rbx + rax*8]
        mov     [r11 + RM_TEXTURE1], rdi

        ; draw target = the rolling ring's head screen (scr_tab[0]); the
        ; original patches scr_tab into face's store (P3.ASM:1007/1122).
        mov     r15, [rel Code32_addr]
        mov     eax, [rel scr_tab]
        lea     rdi, [rax + r15]
        mov     rax, [rbp + 16]
        mov     [rax + RF_CURRENT_TARGET], rdi
        and     dword [rax + RF_FLAGS], ~VK_RENDER_FLAG_ENHANCED_ACTIVE
        mov     r10, [rbp + 24]
        lea     r10, [r10 + RW_SCRATCH + RWS_P3 + P3_CAMERA_PROFILE]
        mov     dword [r10 + ECP_SIZE], ECP_V1_SIZE
        mov     dword [r10 + ECP_VERSION], ECP_V1_VERSION
        mov     dword [r10 + ECP_SCENE_ID], VK_RENDER_SCENE_P3
        mov     dword [r10 + ECP_FLAGS], 0
        mov     eax, -(zoom+32)
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_FOCAL_X], xmm0
        mov     eax, -zoom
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
        mov     eax, 6200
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
        mov     [rax + RW_SCRATCH + RWS_P3 + P3_INPUT_MODE], r10d
        test    r10d, r10d
        jz      .enhanced_begin_done
        mov     rax, [rbp + 16]
        or      dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
.enhanced_begin_done:

        ; arena bases for tables
        mov     rbx, [rel con_a]
        add     rbx, r15
        mov     [rel .conB], rbx
        mov     rbx, [rel plane_a]
        add     rbx, r15
        mov     [rel .plB], rbx
        mov     rbx, [rel n_rot_a]
        add     rbx, r15
        mov     [rel .nrB], rbx
        mov     rbx, [rel pos_a]
        add     rbx, r15
        mov     [rel .posB], rbx

        mov     rsi, [rel zet_a]
        add     rsi, r15
        mov     ecx, [rel faces]
.lop:
        push    rcx
        push    rsi
        movzx   edi, word [rsi]        ; face byte offset (low-word tie key)
        mov     rax, [rbp + 24]
        lea     r11, [rax + RW_SCRATCH + RWS_P3 + P3_TRIANGLE]

        mov     r12, [rel .conB]
        mov     r13, [rel .plB]
        mov     r14, [rel .nrB]
        mov     r15, [rel .posB]

        movzx   ebx, word [r12 + rdi]
        movsx   eax, word [r13 + rbx*2]
        mov     [r11 + RT_XY + 0], eax
        movsx   eax, word [r13 + rbx*2 + 2]
        mov     [r11 + RT_XY + 4], eax
        mov     ax, word [r14 + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 0], ax
        mov     ax, word [r14 + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 2], ax
        mov     eax, dword [r15 + rbx*2]
        mov     [r11 + RT_ATTR1 + 0], eax

        movzx   ebx, word [r12 + rdi + 2]
        movsx   eax, word [r13 + rbx*2]
        mov     [r11 + RT_XY + 8], eax
        movsx   eax, word [r13 + rbx*2 + 2]
        mov     [r11 + RT_XY + 12], eax
        mov     ax, word [r14 + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 4], ax
        mov     ax, word [r14 + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 6], ax
        mov     eax, dword [r15 + rbx*2]
        mov     [r11 + RT_ATTR1 + 4], eax

        movzx   ebx, word [r12 + rdi + 4]
        movsx   eax, word [r13 + rbx*2]
        mov     [r11 + RT_XY + 16], eax
        movsx   eax, word [r13 + rbx*2 + 2]
        mov     [r11 + RT_XY + 20], eax
        mov     ax, word [r14 + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 8], ax
        mov     ax, word [r14 + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [r11 + RT_ATTR0 + 10], ax
        mov     eax, dword [r15 + rbx*2]
        mov     [r11 + RT_ATTR1 + 8], eax

        ; backface cull
        mov     ax, word [r11 + RT_XY + 0]
        sub     ax, word [r11 + RT_XY + 8]
        mov     bx, word [r11 + RT_XY + 20]
        sub     bx, word [r11 + RT_XY + 12]
        imul    bx, ax
        mov     ax, word [r11 + RT_XY + 8]
        sub     ax, word [r11 + RT_XY + 16]
        mov     cx, word [r11 + RT_XY + 12]
        sub     cx, word [r11 + RT_XY + 4]
        imul    cx, ax
        sub     bx, cx
        jge     .hide
        mov     rax, [rbp + 16]
        test    dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
        jz      .exact_face
        mov     dword [r11 + RT_FLAGS], 1
        mov     dword [r11 + RT_MATERIAL_INDEX], 0
        mov     rax, [rbp + 24]
        cmp     dword [rax + RW_SCRATCH + RWS_P3 + P3_INPUT_MODE], 2
        jne     .projected_submit
        cmp     dword [rax + RW_SCRATCH + RWS_P3 + P3_FLOAT_TRANSFORM], 1
        je      .camera_submit_v3
        jmp     .camera_submit
.projected_submit:
        mov     rcx, [rbp + 24]
        mov     rdx, r11
        mov     rax, [rbp + 24]
        lea     r8, [rax + RW_SCRATCH + RWS_P3 + P3_MATERIAL]
        sub     rsp, 0x20
        call    vk_enhanced_submit_projected_triangle_v1
        add     rsp, 0x20
        jmp     .hide
.camera_submit_v3:
        mov     r10, r11
        mov     rax, [rbp + 24]
        lea     r9, [rax + RW_SCRATCH + RWS_P3 + P3_CAMERA_INPUT]
        mov     dword [r9 + ECT3_SIZE], ECT_V3_SIZE
        mov     dword [r9 + ECT3_VERSION], ECT_V3_VERSION
        mov     dword [r9 + ECT3_FLAGS], 0
        mov     dword [r9 + ECT3_RESERVED], 0
        mov     r8d, edi
        lea     r11, [rel camera_xyz_double]
        lea     rsi, [rel camera_uv0_double]
        lea     rdx, [rel camera_normals_double]

        movzx   ebx, word [r12 + r8]
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 2
        movsd   xmm0, [r11 + rdi]
        movsd   [r9 + ECT3_VERTEX0 + ECV3_CAMERA_X], xmm0
        movsd   xmm0, [r11 + rdi + 8]
        movsd   [r9 + ECT3_VERTEX0 + ECV3_CAMERA_Y], xmm0
        movsd   xmm0, [r11 + rdi + 16]
        movsd   [r9 + ECT3_VERTEX0 + ECV3_CAMERA_Z], xmm0
        lea     rdi, [rbx*8]
        movsd   xmm0, [rsi + rdi]
        movsd   [r9 + ECT3_VERTEX0 + ECV3_UV0_U], xmm0
        movsd   xmm0, [rsi + rdi + 8]
        movsd   [r9 + ECT3_VERTEX0 + ECV3_UV0_V], xmm0
        movzx   eax, word [r10 + RT_ATTR1 + 0]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p3_inv256]
        movsd   [r9 + ECT3_VERTEX0 + ECV3_UV1_U], xmm0
        movzx   eax, word [r10 + RT_ATTR1 + 2]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p3_inv256]
        movsd   [r9 + ECT3_VERTEX0 + ECV3_UV1_V], xmm0
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 3
        movsd   xmm0, [rdx + rdi]
        movsd   [r9 + ECT3_VERTEX0 + ECV3_NORMAL_X], xmm0
        movsd   xmm0, [rdx + rdi + 8]
        movsd   [r9 + ECT3_VERTEX0 + ECV3_NORMAL_Y], xmm0
        movsd   xmm0, [rdx + rdi + 16]
        movsd   [r9 + ECT3_VERTEX0 + ECV3_NORMAL_Z], xmm0

        movzx   ebx, word [r12 + r8 + 2]
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 2
        movsd   xmm0, [r11 + rdi]
        movsd   [r9 + ECT3_VERTEX1 + ECV3_CAMERA_X], xmm0
        movsd   xmm0, [r11 + rdi + 8]
        movsd   [r9 + ECT3_VERTEX1 + ECV3_CAMERA_Y], xmm0
        movsd   xmm0, [r11 + rdi + 16]
        movsd   [r9 + ECT3_VERTEX1 + ECV3_CAMERA_Z], xmm0
        lea     rdi, [rbx*8]
        movsd   xmm0, [rsi + rdi]
        movsd   [r9 + ECT3_VERTEX1 + ECV3_UV0_U], xmm0
        movsd   xmm0, [rsi + rdi + 8]
        movsd   [r9 + ECT3_VERTEX1 + ECV3_UV0_V], xmm0
        movzx   eax, word [r10 + RT_ATTR1 + 4]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p3_inv256]
        movsd   [r9 + ECT3_VERTEX1 + ECV3_UV1_U], xmm0
        movzx   eax, word [r10 + RT_ATTR1 + 6]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p3_inv256]
        movsd   [r9 + ECT3_VERTEX1 + ECV3_UV1_V], xmm0
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 3
        movsd   xmm0, [rdx + rdi]
        movsd   [r9 + ECT3_VERTEX1 + ECV3_NORMAL_X], xmm0
        movsd   xmm0, [rdx + rdi + 8]
        movsd   [r9 + ECT3_VERTEX1 + ECV3_NORMAL_Y], xmm0
        movsd   xmm0, [rdx + rdi + 16]
        movsd   [r9 + ECT3_VERTEX1 + ECV3_NORMAL_Z], xmm0

        movzx   ebx, word [r12 + r8 + 4]
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 2
        movsd   xmm0, [r11 + rdi]
        movsd   [r9 + ECT3_VERTEX2 + ECV3_CAMERA_X], xmm0
        movsd   xmm0, [r11 + rdi + 8]
        movsd   [r9 + ECT3_VERTEX2 + ECV3_CAMERA_Y], xmm0
        movsd   xmm0, [r11 + rdi + 16]
        movsd   [r9 + ECT3_VERTEX2 + ECV3_CAMERA_Z], xmm0
        lea     rdi, [rbx*8]
        movsd   xmm0, [rsi + rdi]
        movsd   [r9 + ECT3_VERTEX2 + ECV3_UV0_U], xmm0
        movsd   xmm0, [rsi + rdi + 8]
        movsd   [r9 + ECT3_VERTEX2 + ECV3_UV0_V], xmm0
        movzx   eax, word [r10 + RT_ATTR1 + 8]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p3_inv256]
        movsd   [r9 + ECT3_VERTEX2 + ECV3_UV1_U], xmm0
        movzx   eax, word [r10 + RT_ATTR1 + 10]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p3_inv256]
        movsd   [r9 + ECT3_VERTEX2 + ECV3_UV1_V], xmm0
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 3
        movsd   xmm0, [rdx + rdi]
        movsd   [r9 + ECT3_VERTEX2 + ECV3_NORMAL_X], xmm0
        movsd   xmm0, [rdx + rdi + 8]
        movsd   [r9 + ECT3_VERTEX2 + ECV3_NORMAL_Y], xmm0
        movsd   xmm0, [rdx + rdi + 16]
        movsd   [r9 + ECT3_VERTEX2 + ECV3_NORMAL_Z], xmm0

        mov     rcx, [rbp + 24]
        mov     rdx, r10
        mov     rax, [rbp + 24]
        lea     r8, [rax + RW_SCRATCH + RWS_P3 + P3_MATERIAL]
        sub     rsp, 0x20
        call    vk_enhanced_submit_camera_triangle_v3
        add     rsp, 0x20
        jmp     .hide
.camera_submit:
        mov     rax, [rbp + 24]
        lea     r9, [rax + RW_SCRATCH + RWS_P3 + P3_CAMERA_INPUT]
        mov     dword [r9 + ECT_SIZE], ECT_V1_SIZE
        mov     dword [r9 + ECT_VERSION], ECT_V1_VERSION
        mov     dword [r9 + ECT_FLAGS], 0
        mov     dword [r9 + ECT_RESERVED], 0
        mov     r8d, edi                ; preserve face's con byte offset
        mov     rax, [rel rcalc_a]
        add     rax, qword [rel Code32_addr]
        mov     r10, rax                ; rotated camera XYZ (6 bytes/vertex)

        movzx   ebx, word [r12 + r8]
        lea     edi, [rbx + rbx*2]
        movsx   eax, word [r10 + rdi]
        mov     [r9 + ECT_VERTEX0 + ECV_CAMERA_X], eax
        movsx   eax, word [r10 + rdi + 2]
        mov     [r9 + ECT_VERTEX0 + ECV_CAMERA_Y], eax
        movsx   eax, word [r10 + rdi + 4]
        mov     [r9 + ECT_VERTEX0 + ECV_CAMERA_Z], eax
        mov     eax, [r11 + RT_ATTR0 + 0]
        mov     [r9 + ECT_VERTEX0 + ECV_UV0_8_8], eax
        mov     eax, [r11 + RT_ATTR1 + 0]
        mov     [r9 + ECT_VERTEX0 + ECV_UV1_8_8], eax

        movzx   ebx, word [r12 + r8 + 2]
        lea     edi, [rbx + rbx*2]
        movsx   eax, word [r10 + rdi]
        mov     [r9 + ECT_VERTEX1 + ECV_CAMERA_X], eax
        movsx   eax, word [r10 + rdi + 2]
        mov     [r9 + ECT_VERTEX1 + ECV_CAMERA_Y], eax
        movsx   eax, word [r10 + rdi + 4]
        mov     [r9 + ECT_VERTEX1 + ECV_CAMERA_Z], eax
        mov     eax, [r11 + RT_ATTR0 + 4]
        mov     [r9 + ECT_VERTEX1 + ECV_UV0_8_8], eax
        mov     eax, [r11 + RT_ATTR1 + 4]
        mov     [r9 + ECT_VERTEX1 + ECV_UV1_8_8], eax

        movzx   ebx, word [r12 + r8 + 4]
        lea     edi, [rbx + rbx*2]
        movsx   eax, word [r10 + rdi]
        mov     [r9 + ECT_VERTEX2 + ECV_CAMERA_X], eax
        movsx   eax, word [r10 + rdi + 2]
        mov     [r9 + ECT_VERTEX2 + ECV_CAMERA_Y], eax
        movsx   eax, word [r10 + rdi + 4]
        mov     [r9 + ECT_VERTEX2 + ECV_CAMERA_Z], eax
        mov     eax, [r11 + RT_ATTR0 + 8]
        mov     [r9 + ECT_VERTEX2 + ECV_UV0_8_8], eax
        mov     eax, [r11 + RT_ATTR1 + 8]
        mov     [r9 + ECT_VERTEX2 + ECV_UV1_8_8], eax

        mov     rcx, [rbp + 24]
        mov     rdx, r11
        mov     rax, [rbp + 24]
        lea     r8, [rax + RW_SCRATCH + RWS_P3 + P3_MATERIAL]
        sub     rsp, 0x20
        call    vk_enhanced_submit_camera_triangle_v1
        add     rsp, 0x20
        jmp     .hide
.exact_face:
        mov     rcx, [rbp + 24]
        mov     rdx, r11
        mov     rax, [rbp + 24]
        lea     r8, [rax + RW_SCRATCH + RWS_P3 + P3_MATERIAL]
        call    face
.hide:
        pop     rsi
        pop     rcx
        add     rsi, 4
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
; temp table bases for show (module .data)
section .data
.conB: dq 0
.plB: dq 0
.nrB: dq 0
.posB: dq 0

section .text

; Exact replay adapter for the shared projected-triangle renderer. The source
; rasterizer sorts and mutates triangle vertices, so replay from worker-owned
; copies rather than the immutable renderer command.
global vk_p3_draw_triangle
vk_p3_draw_triangle:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        sub     rsp, 0x28
        mov     rax, [rbp + 16]
        lea     rdi, [rax + RW_SCRATCH + RWS_P3 + P3_TRIANGLE]
        mov     rsi, [rbp + 24]
        mov     ecx, RT_SIZE / 8
        rep movsq
        mov     rax, [rbp + 16]
        lea     rdi, [rax + RW_SCRATCH + RWS_P3 + P3_MATERIAL]
        mov     rsi, [rbp + 32]
        mov     ecx, RM_SIZE / 8
        rep movsq
        mov     rcx, [rbp + 16]
        mov     rax, [rbp + 16]
        lea     rdx, [rax + RW_SCRATCH + RWS_P3 + P3_TRIANGLE]
        lea     r8, [rax + RW_SCRATCH + RWS_P3 + P3_MATERIAL]
        call    face
        add     rsp, 0x28
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ---------------------------------------------------------------- face ------
; Dual-texture rasterizer. Port of tunel + wygibasy (P3)'s face with self-modifying steps ->
; explicit f_pstep/f_estep and resolved register bases.
%define p3_x_1       r12 + RT_XY + 0
%define p3_y_1       r12 + RT_XY + 4
%define p3_x_2       r12 + RT_XY + 8
%define p3_y_2       r12 + RT_XY + 12
%define p3_x_3       r12 + RT_XY + 16
%define p3_y_3       r12 + RT_XY + 20
%define p3_p_1       r12 + RT_ATTR0 + 0
%define p3_p_2       r12 + RT_ATTR0 + 4
%define p3_p_3       r12 + RT_ATTR0 + 8
%define p3_m_1       r12 + RT_ATTR1 + 0
%define p3_m_2       r12 + RT_ATTR1 + 4
%define p3_m_3       r12 + RT_ATTR1 + 8
%define p3_x_s       r15 + P3_XS
%define p3_dx_1      r15 + P3_DX1
%define p3_dy_1      r15 + P3_DY1
%define p3_dx_2      r15 + P3_DX2
%define p3_dy_2      r15 + P3_DY2
%define p3_dy_3      r15 + P3_DY3
%define p3_pd_1      r15 + P3_PD1
%define p3_md_1      r15 + P3_MD1
%define p3_pd_2      r15 + P3_PD2
%define p3_md_2      r15 + P3_MD2
%define p3_pom       r15 + P3_POM
%define p3_mem       r15 + P3_MEM
%define p3_f_pstep   r15 + P3_PSTEP
%define p3_f_estep   r15 + P3_ESTEP
face:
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

        mov     r12, rdx           ; immutable triangle record
        mov     r15, rcx
        add     r15, RW_SCRATCH + RWS_P3
        mov     rax, [rcx + RW_FRAME]
        mov     r9, [rax + RF_CURRENT_TARGET]
        mov     r13, [r8 + RM_TEXTURE0]
        mov     r14, [r8 + RM_TEXTURE1]

        VK_SCANLINE_SORT3_Y_V1 2, \
            [p3_x_1], [p3_y_1], [p3_p_1], [p3_m_1], \
            [p3_x_2], [p3_y_2], [p3_p_2], [p3_m_2], \
            [p3_x_3], [p3_y_3], [p3_p_3], [p3_m_3]
        cmp     word [p3_y_1], y2_max-1
        jge     .sk
        cmp     word [p3_y_3], y2_min
        jl      .sk
        VK_SCANLINE_EDGE_SETUP_V1 2, \
            p3_x_1, p3_y_1, p3_p_1, p3_m_1, \
            p3_x_2, p3_y_2, p3_p_2, p3_m_2, \
            p3_x_3, p3_y_3, p3_p_3, p3_m_3, \
            p3_dy_1, p3_dy_2, p3_dy_3, p3_dx_1, p3_dx_2, \
            p3_pd_1, p3_pd_2, p3_md_1, p3_md_2, \
            p3_pom, p3_x_s, p3_mem, p3_mem + 4
        mov     eax, [p3_y_1]
        imul    eax, 320
        mov     [p3_y_1], eax
        mov     eax, [p3_y_2]
        imul    eax, 320
        mov     [p3_y_2], eax
        mov     ax, word [p3_p_1]
        xchg    ax, word [p3_p_1+2]
        mov     word [p3_p_1], ax
        mov     ax, word [p3_m_1]
        xchg    ax, word [p3_m_1+2]
        mov     word [p3_m_1], ax

        cmp     dword [p3_y_3], y2_max-1
        jl      .no_da
        sub     dword [p3_y_3], y2_max-1
        mov     eax, [p3_y_3]
        mov     ebx, [p3_dy_3]
        sub     ebx, eax
        mov     [p3_dy_3], ebx
.no_da:
        xor     ebx, ebx
        mov     bx, word [p3_x_2]
        sub     bx, word [p3_pom]
        jnz     .okay
        inc     bx
.okay:
        jg      .norm
        neg     bx
        call    p3_slope
        jmp     .draw_1
.norm:
        ; x_2 > pom: middle vertex is RIGHT of the long edge -> the span runs
        ; left->right (draw_2). The original has a second raster path here
        ; (draw_2 with its own a2/v3/v4 patch); the port used to fall back to
        ; draw_1, which misreads x_1 as the left edge and x_s as the right,
        ; so `sub ebp,edi` came out negative and EVERY row of these faces was
        ; skipped (roughly half the hero object's faces never drew).
        call    p3_slope
        jmp     .draw_2

.draw_1:
        mov     ebx, [p3_y_1]
        cmp     [p3_y_2], ebx
        jne     .no_1
        mov     eax, [p3_x_3]
        sub     eax, [p3_x_2]
        shl     eax, 16
        cdq
        idiv    dword [p3_dy_2]
        mov     [p3_dx_1], eax
.no_1:
        cmp     ebx, y2_min*320
        jl      .go_1
        ; signed 16-bit edge reads like the original `mov di,w x_1+2` /
        ; `mov bp,w x_s+2` (movsx, not movzx): a left edge off-screen-LEFT has
        ; a negative integer part, which the signed compare keeps in the row
        ; (clamped to 0 below); movzx turned it into ~65000 and `je .go_1`
        ; dropped the whole row - visible missing geometry on the left side.
        movsx   edi, word [p3_x_1+2]
        movsx   ebp, word [p3_x_s+2]
        cmp     edi, x2_max
        jge     .go_1
        cmp     ebp, x2_min
        jl      .go_1
        mov     edx, dword [p3_p_1]
        mov     ecx, dword [p3_m_1]
        cmp     ebp, x2_max-1
        jl      .no_c3
.add_2:
        add     edx, [p3_f_pstep]
        add     ecx, [p3_f_estep]
        dec     ebp
        cmp     ebp, x2_max-1
        jg      .add_2
.no_c3:
        cmp     edi, x2_min
        jge     .no_c4
        mov     edi, x2_min
.no_c4:
        sub     ebp, edi
        jl      .go_1
        add     edi, ebp
        add     edi, [p3_y_1]
        inc     ebp
.fo_1:
        ; original fo_1/fo_2 (P3.ASM:1055/1168): al = lgmap[edx>>16] (es),
        ; ah = map[ecx>>16] (fs), sum -> screen. The port had these swapped
        ; (map sampled by the p/n_rot coordinate, lgmap by the m/pos
        ; coordinate), which changed the color of every shaded tunnel face.
        ; es = lgmap base is r14 (gsq), fs = map base is r13 (fsq).
        mov     bl, dh
        shld    ebx, edx, 8
        movzx   ebx, bx
        movzx   r8d, byte [r14 + rbx]    ; lgmap (es) sampled by p (edx)
        mov     bl, ch
        shld    ebx, ecx, 8
        movzx   ebx, bx
        movzx   eax, byte [r13 + rbx]    ; map (fs) sampled by m (ecx)
        add     al, r8b
        mov     r10, rdi
        mov     byte [r9 + r10], al
        dec     edi
        add     edx, [p3_f_pstep]
        add     ecx, [p3_f_estep]
        dec     ebp
        jnz     .fo_1
.go_1:
        mov     eax, [p3_dx_1]
        add     [p3_x_1], eax
        mov     eax, [p3_dx_2]
        add     [p3_x_s], eax
        mov     ax, word [p3_pd_2]
        add     word [p3_p_1], ax
        mov     ax, word [p3_pd_1]
        add     word [p3_p_1+2], ax
        mov     ax, word [p3_md_2]
        add     word [p3_m_1], ax
        mov     ax, word [p3_md_1]
        add     word [p3_m_1+2], ax
        add     dword [p3_y_1], 320
        dec     dword [p3_dy_3]
        jne     .draw_1
        jmp     .sk

; -------------------------------------------------------------- draw_2 ------
; Positive-span path (x_2 > pom): middle vertex is right of the long edge.
; Faithful port of the original draw_2 (P3.ASM:1106-1167). Here the LEFT edge
; is the v1->v3 interpolant x_s and the RIGHT edge is x_1 (v1->v2->v3), so:
;   .add_1  virtually scans the left edge inward while it is off-screen left,
;           stepping the texture so it stays aligned at x=0;
;   .fo_2   fills the span left->right (inc edi) from x_s to x_1.
; Both draw paths share the slope computed by p3_slope (f_pstep/f_estep) and
; the same per-row interpolant advance; the original kept two code copies only
; because the slope immediates/screen base were self-modifying.
; ABI: same 8-push prologue as face - so .sk (shared exit) is reachable.
.draw_2:
        mov     ebx, [p3_y_1]
        cmp     [p3_y_2], ebx
        jne     .no_2
        mov     eax, [p3_x_3]
        sub     eax, [p3_x_2]
        shl     eax, 16
        cdq
        idiv    dword [p3_dy_2]
        mov     [p3_dx_1], eax
.no_2:
        cmp     ebx, y2_min*320
        jl      .go_2
        movsx   edi, word [p3_x_s+2]
        movsx   ebp, word [p3_x_1+2]
        cmp     edi, x2_max
        jge     .go_2
        cmp     ebp, x2_min
        jl      .go_2
        mov     edx, dword [p3_p_1]
        mov     ecx, dword [p3_m_1]
        cmp     edi, x2_min
        jge     .no_c1
.add_1:
        ; virtual scan: step texture while the left edge is off-screen left
        add     edx, [p3_f_pstep]
        add     ecx, [p3_f_estep]
        inc     edi
        cmp     edi, x2_min
        jl      .add_1
.no_c1:
        cmp     ebp, x2_max-1
        jl      .no_c2
        mov     ebp, x2_max-1
.no_c2:
        sub     ebp, edi
        jl      .go_2
        add     edi, [p3_y_1]
        inc     ebp
.fo_2:
        ; fo_2 (P3.ASM:1168): same sample order as fo_1 -
        ; al = lgmap[edx>>16] (es/r14), ah = map[ecx>>16] (fs/r13), sum -> screen.
        mov     bl, dh
        shld    ebx, edx, 8
        movzx   ebx, bx
        movzx   r8d, byte [r14 + rbx]    ; lgmap (es) sampled by p (edx)
        mov     bl, ch
        shld    ebx, ecx, 8
        movzx   ebx, bx
        movzx   eax, byte [r13 + rbx]    ; map (fs) sampled by m (ecx)
        add     al, r8b
        mov     r10, rdi
        mov     byte [r9 + r10], al
        inc     edi
        add     edx, [p3_f_pstep]
        add     ecx, [p3_f_estep]
        dec     ebp
        jnz     .fo_2
.go_2:
        mov     eax, [p3_dx_1]
        add     [p3_x_1], eax
        mov     eax, [p3_dx_2]
        add     [p3_x_s], eax
        mov     ax, word [p3_pd_2]
        add     word [p3_p_1], ax
        mov     ax, word [p3_pd_1]
        add     word [p3_p_1+2], ax
        mov     ax, word [p3_md_2]
        add     word [p3_m_1], ax
        mov     ax, word [p3_md_1]
        add     word [p3_m_1+2], ax
        add     dword [p3_y_1], 320
        dec     dword [p3_dy_3]
        jne     .draw_2
        jmp     .sk
.sk:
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

; p3_slope: compute f_pstep/f_estep from mem vs p_2/m_2 (ebx = span diff)
p3_slope:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r9
        sub     rsp, 0x20
        ; the original packs (first_slope<<16) | second_slope here; the port
        ; had an extra `shl esi,16` + `or esi,edi` that dropped the first
        ; slope and ORed a stale face offset into the sub-pixel step.
        VK_SCANLINE_PACKED_UV_STEP_V1 \
            word [p3_mem], word [p3_mem+2], \
            word [p3_p_2], word [p3_p_2+2], ebx, si, esi
        mov     [p3_f_pstep], esi
        ; same packing fix as f_pstep above.
        VK_SCANLINE_PACKED_UV_STEP_V1 \
            word [p3_mem+4], word [p3_mem+6], \
            word [p3_m_2], word [p3_m_2+2], ebx, bp, ebp
        mov     [p3_f_estep], ebp
        add     rsp, 0x20
        pop     r9
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ---------------------------------------------------------------- roll ------
roll:
        push    rbp
        mov     rbp, rsp
        push    rcx
        push    rdx
        push    rsi
        push    rdi
        sub     rsp, 0x20
        lea     rsi, [rel scr_tab]
        ; first = scr_tab[0]
        mov     eax, [rsi]
        ; shift down: scr_tab[i] = scr_tab[i+1], for i in 0..ile-2
        xor     edi, edi
        mov     ecx, ile-1
.roll_loop:
        mov     edx, [rsi + rdi + 4]
        mov     [rsi + rdi], edx
        add     edi, 4
        dec     ecx
        jnz     .roll_loop
        ; last = first
        mov     [rsi + (ile-1)*4], eax
        add     rsp, 0x20
        pop     rdi
        pop     rsi
        pop     rdx
        pop     rcx
        pop     rbp
        ret

; ------------------------------------------------------- sloneczko ----------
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
        mov     eax, [rel sun_step]
        cmp     eax, 36
        jl      .ok1
        sub     eax, 35
.ok1:
        cmp     eax, 0
        jg      .ok2
        add     eax, 35
.ok2:
        mov     [rel sun_step], eax
        mov     eax, [rel sun_step]
        shl     eax, 12
        mov     esi, [rel sun]
        add     esi, eax
        add     rsi, qword [rel Code32_addr]
        mov     edi, [rel skrin]
        add     rdi, qword [rel Code32_addr]
        VOODKA_LEGACY_SPRITE_TARGET sprite_command
        mov     qword [rel sprite_command + LSB1_SOURCE], rsi
        mov     qword [rel sprite_command + LSB1_SOURCE_BYTES], 4096
        mov     qword [rel sprite_command + LSB1_TARGET], rdi
        mov     dword [rel sprite_command + LSB1_SOURCE_WIDTH], 64
        mov     dword [rel sprite_command + LSB1_SOURCE_HEIGHT], 64
        mov     dword [rel sprite_command + LSB1_SOURCE_STRIDE], 64
        mov     dword [rel sprite_command + LSB1_DESTINATION_X], 254
        mov     dword [rel sprite_command + LSB1_DESTINATION_Y], 142
        mov     dword [rel sprite_command + LSB1_KEY_INDEX], 0x60
        VOODKA_LEGACY_SPRITE_SUBMIT sprite_command
        mov     eax, [rel ramki]
        cmp     eax, 4
        jle     .plo
        shr     eax, 2
        jmp     .doit
.plo:
        mov     eax, 1
.doit:
        add     [rel sun_step], eax
        ; re-clamp (avoid huge overflow on large ramki)
        mov     eax, [rel sun_step]
        cmp     eax, 35
        jg      .wrap
        cmp     eax, 0
        jge     .ret
.wrap:
        xor     edx, edx
        mov     ecx, 36
        idiv    ecx
        mov     [rel sun_step], edx
.ret:
        add     rsp, 0x20
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; -------------------------------------------------------- engine setup ------
p3_engine_set:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    rcx
        sub     rsp, 0x20

        AllocateMemory p_num*3*2, shape_a
        mov     rdi, [rel shape_a]
        add     rdi, qword [rel Code32_addr]
        lea     rsi, [rel shape]
        mov     ecx, (p_num*3*2)>>2
        rep movsd

        AllocateMemory f_num*3*2, con_a
        mov     rdi, [rel con_a]
        add     rdi, qword [rel Code32_addr]
        lea     rsi, [rel con]
        mov     ecx, (f_num*3*2)>>2
        rep movsd

        AllocateMemory p_num*3*2, rcalc_a
        ; n_rot is 2 words per vertex (rotate_normals writes 4 bytes/vertex),
        ; so it needs p_num*4 bytes. p_num*2 under-allocated it, letting
        ; rotate_normals overflow into n_vert every frame and corrupt the
        ; first ~114 vertices' normals (scrambled texture coordinates).
        AllocateMemory p_num*4, n_rot_a
        AllocateMemory p_num*3*2, n_vert_a
        AllocateMemory p_num*2, n_add_a
        AllocateMemory p_num*4, plane_a
        AllocateMemory p_num*4, pos_a
        AllocateMemory f_num*4, zet_a

        mov     eax, [rel shape_a]
        mov     [rel shape_addr], eax
        mov     eax, [rel rcalc_a]
        mov     [rel srot_addr], eax
        mov     eax, [rel n_vert_a]
        mov     [rel n_addr], eax
        mov     eax, [rel n_rot_a]
        mov     [rel nrot_addr], eax
        mov     eax, [rel n_add_a]
        mov     [rel inc_addr], eax
        mov     eax, [rel con_a]
        mov     [rel con_addr], eax
        mov     eax, [rel zet_a]
        mov     [rel sort_addr], eax
        mov     dword [rel points], p_num
        mov     dword [rel faces], f_num

        call    prep_sort

        add     rsp, 0x20
        pop     rcx
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

