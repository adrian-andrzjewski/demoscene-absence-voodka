; p4.asm - NASM x64 port of CODE/P4/P4.ASM  (processorek Nevosolek:
; multi-object 3D viewer).
;
; Scene: 4 sub-objects (222+81+8+256 verts, 440+158+12+384 faces) in one
; 567-vertex model space. Per-face texture mapping over 4 textures (sw.inc,
; v_txr1.inc, proc.inc, metal.inc) with three mapping modes (plane-pkt,
; phong-n_rot, standard-pos). P4's active bounded textured-triangle rasterizer
; is in the Demo scene module `demo/voodka/scenes/p4/textured_triangle_rasterizer.asm`.
; Euler-angle object (ob1..9) + camera (ca1..9) rotation matrices, a 2,964-key
; camera path (VOODKA_ASSET_TRASA_DAT; swing-clamp ruchow=2,951), a scrolling
; logo overlay and a picture + flash outro.
;
; Memory model: stored dwords are arena offsets; deref via `add r, Code32_addr`.
; The raw 567-vertex source block (shape[222] + src1[81] + src2[8] +
; src3[256], src1..3 PREPARED in place) lives in the arena as shape_a8 for
; n_calc and make_chip. The renderer's logical shape+s1+s2+s3 view is rebuilt
; in processorek_nevosolek_render_shape after make_chip, matching the original contiguous data
; layout. The con1..c3 face tables (994x6, modified by prepare/co_prepare)
; live in one arena block (con_a8) - n_calc's con_addr and show()/rotate()
; both index it. n_vert_src/n_add/n_vert/n_rot are engine working arrays
; (arena). draw_tab (sort_addr) is arena. rcalc/check live in module .bss
; (small, only this part touches them).
;
; selectors: map1_sel..processorek_nevosolek_map4_sel = textures. con3 stores the
; texture MAP INDEX (0..3), resolved into a worker material for each face.
; Screen output comes from the frame's current_target; triangle/material records
; and the P4 bridge arguments live in worker-owned scratch.
;
; ABI: 8-push prologue + sub 0x28 -> RSP%16==0 at every NASM->platform call.

BITS 64
DEFAULT REL

%include "eos.inc"
%include "indexed_video.inc"
%include "palette_operations.inc"
%include "archive_asset_lookup.inc"
%include "render_state.inc"
%include "software_sprite_compositor.inc"
%include "demo_render_contract.inc"
%include "demo_scene_ids.inc"
%include "render_profile.inc"
%include "processor_mesh_plan.inc"
%include "projection_math.inc"

extern _screen
extern _scr_Addr
extern _scrSel
extern framebuffer_off
extern ModPos
extern GetModPos
extern Code32_addr
extern eos_dispatch
extern white
extern sinus
extern sel_base_table
extern len

; engine surfaces (n_calc / rotate_normals / sort / prep_sort)
extern shape_addr
extern n_addr
extern inc_addr
extern con_addr
extern sort_addr
extern points
extern faces
extern r_x, r_y, r_z
extern nrot_addr
extern n_calc
extern rotate_normals
extern prep_sort
extern sort
extern vk_processorek_nevosolek_draw_triangle
extern vk_enhanced_begin_projected_scene_frame_v1
extern vk_enhanced_submit_projected_triangle_v1
extern vk_enhanced_begin_scene_input_frame_v1
extern vk_enhanced_submit_camera_triangle_v1
extern vk_enhanced_submit_camera_triangle_v2
extern vk_enhanced_transform_scene_vertices_v1
extern vk_enhanced_end_frame

p_len   EQU P4_MESH_TOTAL_VERTICES
f_len   EQU P4_MESH_TOTAL_FACES

x1_min  EQU -4600
x1_max  EQU 4600
y1_min  EQU -4600
y1_max  EQU 4600
z1_min  EQU -6600
z1_max  EQU 4000

zoom    EQU 160
ruchow  EQU 2951

; --------------------------------------------------------------------- .bss
section .bss align=16
global scene_processorek_nevosolek

scr_addr:    resd 1
scr_sel:     resw 1
map1_sel:    resw 1
map2_sel:    resw 1
map3_sel:    resw 1
processorek_nevosolek_map4_sel:    resw 1

_m1off: resd 1
_m2off: resd 1
_m3off: resd 1
_m4off: resd 1

; arena offsets
con_a8:      resd 1      ; con1..c3 (f_len*6)
shape_a8:    resd 1      ; shape + src1..src3 (p_len*6)
n_vert_src8: resd 1      ; n_vert_src (256*6)
n_add_a8:    resd 1      ; n_add (256*2)
n_vert_a8:   resd 1      ; n_vert (256*6)
n_rot_a8:    resd 1      ; n_rot  (256*4)
draw_a8:     resd 1      ; draw_tab (f_len*4)

ruchy:       resd 1
logo:        resd 1
pic_data:    resd 1
pic_pal:     resd 1

cm_x: resw 1
cm_y: resw 1
cm_z: resw 1

s_x: resd 1
c_x: resd 1
s_y: resd 1
c_y: resd 1
s_z: resd 1
c_z: resd 1

ob1: resd 1
ob2: resd 1
ob3: resd 1
ob4: resd 1
ob5: resd 1
ob6: resd 1
ob7: resd 1
ob8: resd 1
ob9: resd 1

ca1: resd 1
ca2: resd 1
ca3: resd 1
ca4: resd 1
ca5: resd 1
ca6: resd 1
ca7: resd 1
ca8: resd 1
ca9: resd 1

t_x: resd 1
t_y: resd 1
t_z: resd 1
p_x: resd 1
p_y: resd 1
p_z: resd 1
o_x: resd 1
o_y: resd 1
o_z: resd 1

pkt: resw 81*2

pts_src: resw (158+12+384)*3
pts_tab: resw f_len*3
; rcalc/check module .bss (only this part reads them; sizes = original)
rcalc: resw p_len*2
camera_xyz: resd p_len*3       ; source camera XYZ retained before projection
align 8
camera_xyz_double: resq p_len*3
camera_uv0_double: resq p_len*2
camera_transform_request: resb EST_V1_SIZE
check: resw p_len
ile:   resd 1

frames:    resd 1
ruchy_ptr: resd 1
jcount:    resd 1
znacznik:  resd 1
znacznik2: resd 1
znacznik3: resd 1
sun_step:  resd 1
sprite_command: resb LSB1_BYTES
ciota:     resd 1
ile_fade:  resd 1
mnoznik:   resd 1
ro_z:      resw 1
z_offs:    resw 1
j_offs:    resd 1
j_add:     resd 1
stary:     resw 1

; make_chip scratch targets. The original's shape pointer is followed by the
; rotated s1/s2/s3 working vertices; sync_render_shape rebuilds that logical
; contiguous view after every make_chip call.
processorek_nevosolek_s1: resw 81*3
processorek_nevosolek_s2: resw (8+256)*3
processorek_nevosolek_render_shape: resw p_len*3
align 8
; Per-face P4 raster submission now lives in the caller's worker scratch.

; --------------------------------------------------------------------- .data
section .data align=16

; palettes (raw 6-bit, as included by the original).
; Scene palettes are stored as RGB6 payloads under Demo.Content.
spal1:
        incbin "processor_surface.rgb6"
spal2:
        incbin "processor_texture_grayscale.rgb6"
spal3:
        incbin "processor_object.rgb6"
spal4:
        incbin "shared_metal.rgb6"
; working palette buffer (make_pal results land here)
pal:    times 256*3 db 0

map_sel_tab: times 4 dw 0
p4_inv256: dq 0.00390625

; raw vertex block (source of the arena copy)
sw_shape:
%include "model_vertices_01.inc"   ; 222
%include "model_vertices_02.inc"   ; 81
%include "model_vertices_03.inc"   ; 8
%include "model_vertices_04.inc"   ; 256

; raw face tables (copied to the arena; prepare/co_prepare modify the copies)
con1:
%include "model_faces_01.inc"   ; 440
c1:
%include "model_faces_02.inc"   ; 158
c2:
%include "model_faces_03.inc"   ; 12
c3:
%include "model_faces_04.inc"   ; 384

; con2 - per-face UV connectivity (pos pair index * 2), 440+158+14 faces x 3
con2:
        %rep 440/8
        dw 0*2,1*2,2*2
        dw 0*2,2*2,3*2
        dw 4*2,5*2,6*2
        dw 4*2,6*2,7*2
        dw 8*2,9*2,10*2
        dw 8*2,10*2,11*2
        dw 12*2,13*2,14*2
        dw 12*2,14*2,15*2
        %endrep
        %rep 158/2
        dw 0*2,1*2,2*2
        dw 0*2,2*2,3*2
        %endrep
        dw 16*2,17*2,18*2
        dw 16*2,18*2,19*2
        dw 20*2,21*2,22*2
        dw 20*2,22*2,23*2
        dw 20*2,21*2,22*2
        dw 20*2,22*2,23*2
        dw 20*2,21*2,22*2
        dw 20*2,22*2,23*2
        dw 20*2,21*2,22*2
        dw 20*2,22*2,23*2
        dw 20*2,21*2,22*2
        dw 20*2,22*2,23*2

; con3 - per-face render record (8 bytes): dd map index (0..3), db color/plane
; word ({color,plane}), db visibility, db phong. The same source constants
; define the read-only P4 group/material adapter in processor_mesh_plan.inc.
con3:
        %rep P4_MESH_BASE_FACES/2
        dd P4_TEX_SW
        db P4_OFFSET_SW,0
        db 0,0
        dd P4_TEX_SW
        db P4_OFFSET_SW,0
        db 0,0
        %endrep
        %rep P4_MESH_PLATE_FACES/2
        dd P4_TEX_V_TXR1
        db P4_OFFSET_V_TXR1,0
        db 1,0
        dd P4_TEX_V_TXR1
        db P4_OFFSET_V_TXR1,0
        db 1,0
        %endrep
        %rep P4_MESH_PLANE_FACES/2
        dd P4_TEX_SW
        db P4_OFFSET_SW_PLANE,1
        db 1,0
        dd P4_TEX_SW
        db P4_OFFSET_SW_PLANE,1
        db 1,0
        %endrep
        %rep P4_MESH_CPU_FACES/2
        dd P4_TEX_PROC
        db P4_OFFSET_PROC,0
        db 1,0
        dd P4_TEX_PROC
        db P4_OFFSET_PROC,0
        db 1,0
        %endrep
        %rep P4_MESH_CHROME_FACES/2
        dd P4_TEX_METAL
        db P4_OFFSET_METAL,0
        db 1,1
        dd P4_TEX_METAL
        db P4_OFFSET_METAL,0
        db 1,1
        %endrep

pos:
        dw 10*256,8*256, 10*256,112*256, 63*256,112*256, 63*256,8*256
        dw 63*256,8*256, 63*256,112*256, 126*256,112*256, 126*256,8*256
        dw 126*256,8*256, 126*256,112*256, 189*256,112*256, 189*256,8*256
        dw 189*256,8*256, 189*256,112*256, 248*256,112*256, 248*256,8*256
        dw 8*256,26*256, 8*256,92*256, 236*256,92*256, 236*256,26*256
        dw 8*256,84*256, 8*256,154*256, 236*256,154*256, 236*256,84*256

tablica:
        dw 64-6 dup (0,0)
        dw 1,0
        dw 1,0
        dw 1,0
        dw 0,0
        dw 1,0
        dw 0,0

; --------------------------------------------------------------------- .text
section .text

; ------------------------------------------------------------------- scene_processorek_nevosolek --
global scene_processorek_nevosolek
scene_processorek_nevosolek:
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

        ; The DOS entry begins with CLD; keep all REP copies and string
        ; operations independent of the direction flag left by the prior part.
        cld

        ; original .data initializers
        mov     dword [rel mnoznik], 1
        mov     dword [rel ile_fade], 64
        mov     dword [rel j_offs], 1
        mov     dword [rel j_add], 9
        mov     dword [rel ciota], 1
        mov     word  [rel stary], 1

        ; white screen at part start
        lea     rsi, [rel white]
        call    pal_set
        v_sync
        v_sync
        v_sync
        v_sync

        ; screen setup (backbuffer)
        mov     ax, [_scrSel]
        mov     [rel scr_sel], ax
        mov     eax, [_scr_Addr]
        mov     [rel scr_addr], eax
        mov     [_screen], eax

        ; ---- load assets --------------------------------------------------
        ; Load P4 model textures, logo/picture data, and the camera path by
        ; their generated IDs so manifest positions are never handwritten.
        vodka   VOODKA_ASSET_SW_INC, _m1off
        vodka   VOODKA_ASSET_V_TXR1_INC, _m2off
        vodka   VOODKA_ASSET_PROC_INC, _m3off
        vodka   VOODKA_ASSET_METAL_INC, _m4off
        vodka   VOODKA_ASSET_LOGO_A_DAT, logo
        vodka   VOODKA_ASSET_TULL_INC, pic_data
        vodka   VOODKA_ASSET_TULL_PAL, pic_pal
        vodka   VOODKA_ASSET_TRASA_DAT, ruchy

        ; ---- texture selectors --------------------------------------------
        mov     esi, [rel _m1off]
        add     rsi, qword [rel Code32_addr]
        mov     edi, 320*160
        mov     eax, EOS_ALLOCATE_SELECTOR
        call    eos_dispatch
        mov     [rel map1_sel], ax
        movzx   edx, ax
        mov     [rel map_sel_tab+0], dx

        mov     esi, [rel _m2off]
        add     rsi, qword [rel Code32_addr]
        mov     edi, 320*160
        mov     eax, EOS_ALLOCATE_SELECTOR
        call    eos_dispatch
        mov     [rel map2_sel], ax
        movzx   edx, ax
        mov     [rel map_sel_tab+2], dx

        mov     esi, [rel _m3off]
        add     rsi, qword [rel Code32_addr]
        mov     edi, 320*160
        mov     eax, EOS_ALLOCATE_SELECTOR
        call    eos_dispatch
        mov     [rel map3_sel], ax
        movzx   edx, ax
        mov     [rel map_sel_tab+4], dx

        mov     esi, [rel _m4off]
        add     rsi, qword [rel Code32_addr]
        mov     edi, 320*160
        mov     eax, EOS_ALLOCATE_SELECTOR
        call    eos_dispatch
mov     [rel processorek_nevosolek_map4_sel], ax
        movzx   edx, ax
        mov     [rel map_sel_tab+6], dx

        ; screen selector for the rasterizer's es writes
        mov     esi, [rel scr_addr]
        add     rsi, qword [rel Code32_addr]
        mov     edi, 320*200
        mov     eax, EOS_ALLOCATE_SELECTOR
        call    eos_dispatch
        mov     [rel scr_sel], ax

        ; ---- arena allocations --------------------------------------------
        ; con1..c3 (f_len*6)
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, f_len*6
        call    eos_dispatch
        mov     [rel con_a8], edx
        mov     rdi, rdx
        add     rdi, qword [rel Code32_addr]
        lea     rsi, [rel con1]
        mov     ecx, (f_len*6)>>2
        rep movsd

        ; shape block (p_len*6)
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, p_len*6
        call    eos_dispatch
        mov     [rel shape_a8], edx
        mov     rdi, rdx
        add     rdi, qword [rel Code32_addr]
        lea     rsi, [rel sw_shape]
        mov     ecx, (p_len*6)>>2
        rep movsd
        ; p_len*6 is 3402 bytes. Preserve the final two bytes of src3's
        ; last vertex; the original assembler image contains them as part of
        ; the static shape block, while a dword-only copy would drop them.
        mov     ecx, (p_len*6)&3
        rep movsb

        ; n_vert_src / n_add / n_vert / n_rot
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, 256*6
        call    eos_dispatch
        mov     [rel n_vert_src8], edx
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, 256*2
        call    eos_dispatch
        mov     [rel n_add_a8], edx
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, 256*6
        call    eos_dispatch
        mov     [rel n_vert_a8], edx
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, 256*4
        call    eos_dispatch
        mov     [rel n_rot_a8], edx

        ; draw_tab (f_len dwords) - the sort target (arena offset)
        mov     eax, EOS_ALLOCATE_MEMORY
        mov     edx, f_len*4
        call    eos_dispatch
        mov     [rel draw_a8], edx

        ; sort scratch
        mov     eax, [rel draw_a8]
        mov     [rel sort_addr], eax
        call    prep_sort

        ; prepare() halves src1..src3 and rebuilds con1..c3 (arena, in place)
        call    prepare

        ; source-3 normals via the engine n_calc
        mov     eax, [rel shape_a8]
        add     eax, (222+81+8)*6
        mov     [rel shape_addr], eax
        mov     eax, [rel n_vert_src8]
        mov     [rel n_addr], eax
        mov     eax, [rel n_add_a8]
        mov     [rel inc_addr], eax
        mov     eax, [rel con_a8]
        add     eax, (440+158+12)*6
        mov     [rel con_addr], eax
        mov     dword [rel len], 80
        mov     dword [rel points], 256
        mov     dword [rel faces], 384
        call    n_calc

        mov     eax, [rel n_vert_a8]
        mov     [rel n_addr], eax
        mov     eax, [rel n_rot_a8]
        mov     [rel nrot_addr], eax

        call    co_prepare
        call    make_chip
        call    sync_render_shape
        call    make_pts
        call    make_pos

        ; working palette (VGA 0..255 from the 4 spal blocks)
        lea     rsi, [rel spal1]
        lea     rdi, [rel pal+(64*3)]
        mov     bh, -2
        mov     bl, 4
        mov     dl, 6
        mov     ecx, 64
        call    make_pal

        lea     rsi, [rel spal2]
        lea     rdi, [rel pal+(128*3)]
        mov     bh, -22
        mov     bl, -22
        mov     dl, -22
        mov     ecx, 22
        call    make_pal

        ; ---------------------------------------------------------- m_loop
.main_loop:
        mov     eax, EOS_WAIT_VBL
        call    eos_dispatch
        mov     [rel frames], eax

        call    GetModPos

        movzx   eax, word [rel ModPos]
        cmp     eax, 1200h
        jge     .spadaj

        mov     ax, word [rel ModPos]
        cmp     [rel stary], ax
        je      .bolek

        and     ax, 3fh
        cmp     ax, 1
        jne     .prs1
        mov     dword [rel znacznik3], 1
        neg     dword [rel ciota]
.prs1:
        cmp     dword [rel znacznik2], 1
        je      .noz
        cmp     dword [rel znacznik], 1
        jne     .noz

.bolek:
        mov     ax, word [rel ModPos]
        mov     [rel stary], ax

        v_sync
        set_pal pal, 0, 256
        ; processorek Nevosolek (P4)'s sw texture reserves texel 0 for the black clear/unused value.
        ; Keep palette entry 0 black, place the meaningful warm ramp at 1..63,
        ; and leave entry 64 as the generated shaded sw ramp used by the
        ; plane faces (con3 color offset 64).
        set_pal spal1, 1, 63
        set_pal spal3, 128+16, 33
        set_pal spal4, 256-64, 64
        mov     dword [rel znacznik2], 1

.noz:
        mov     eax, [rel ruchy_ptr]
        cmp     eax, ruchow
        jl      .no_out
        mov     dword [rel ruchy_ptr], ruchow
        neg     dword [rel mnoznik]
        jmp     .no_out2
.no_out:
        cmp     eax, 0
        jg      .no_out2
        mov     dword [rel ruchy_ptr], 0
        neg     dword [rel mnoznik]
.no_out2:
        ; load the camera record: ruchy + ruchy_ptr*36
        mov     eax, [rel ruchy_ptr]
        imul    eax, 36
        add     eax, [rel ruchy]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax

        lodsd
        mov     [rel o_x], eax
        lodsd
        mov     [rel o_y], eax
        lodsd
        mov     [rel o_z], eax

        lodsd
        mov     [r_x], ax
        lodsd
        mov     [r_y], ax
        lodsd
        mov     [r_z], ax

        lodsd
        mov     [rel cm_x], ax
        lodsd
        mov     [rel cm_y], ax
        lodsd
        mov     [rel cm_z], ax

        mov     eax, [rel frames]
        shl     eax, 1
        mov     ebx, [rel mnoznik]
        imul    ebx
        add     [rel ruchy_ptr], eax

        call    swap
        call    prep_rot1
        call    prep_rot2
        call    make_chip
        call    sync_render_shape
        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_TRANSFORM_PROJECT
        call    rotate
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_TRANSFORM_PROJECT
        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_TRANSFORM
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
        mov     rcx, [rsp + 0x20]
        mov     rdx, [rsp + 0x28]
        call    show
        call    show_logo

        mov     eax, [rel frames]
        shl     eax, 1
        add     [rel ro_z], ax

        inc     dword [rel jcount]
        mov     dword [rel znacznik], 1
        jmp     .main_loop

; ---------------------------------------------------- outro (spadaj) ---------
.spadaj:
        lea     rsi, [rel white]
        call    pal_set

        mov     esi, [rel pic_data]
        add     rsi, qword [rel Code32_addr]
        mov     edi, [rel framebuffer_off]
        add     rdi, qword [rel Code32_addr]
        mov     ecx, 16000
        rep movsd

        ; the original wrote straight to VGA; the port must present
        sub     rsp, 0x20
        extern  vk_present_frame
        call    vk_present_frame
        add     rsp, 0x20

.pic_lo:
        v_sync
        sub     rsp, 0x20
        call    vk_present_frame
        add     rsp, 0x20

        lea     rsi, [rel white]
        mov     edi, [rel pic_pal]
        add     rdi, qword [rel Code32_addr]
        mov     ecx, 768
.co:
        lodsb
        cmp     [rdi], al
        je      .zkip
        dec     al
        mov     [rsi-1], al
.zkip:
        inc     rdi
        loop    .co

        lea     rsi, [rel white]
        call    pal_set

        dec     dword [rel ile_fade]
        jnz     .pic_lo

        ; white buffer back to full brightness for the flash window
        lea     rdi, [rel white]
        mov     al, 3fh
        mov     ecx, 768
        rep stosb

.wa:
        mov     eax, EOS_WAIT_VBL
        call    eos_dispatch
        sub     rsp, 0x20
        call    vk_present_frame
        add     rsp, 0x20
        call    GetModPos
        movzx   eax, word [rel ModPos]
        cmp     eax, 1338h
        jl      .wa

.brum:
        call    GetModPos
        movzx   eax, word [rel ModPos]
        and     eax, 03fh
        lea     r11, [rel tablica]
        cmp     word [r11 + rax*4], 0
        je      .no_flash
        cmp     word [r11 + rax*4 + 2], 1
        je      .no_flash
        mov     word [r11 + rax*4 + 2], 1
        mov     ebx, 2
        lea     rsi, [rel white]
        mov     edi, [rel pic_pal]
        add     rdi, qword [rel Code32_addr]
        call    pal_flash
.no_flash:
        mov     eax, EOS_WAIT_VBL
        call    eos_dispatch
        call    GetModPos
        movzx   eax, word [rel ModPos]
        cmp     eax, 1400h
        jl      .brum

        ; free the texture selectors
        mov     eax, EOS_DEALLOCATE_SELECTOR
        movzx   ebx, word [rel map1_sel]
        call    eos_dispatch
        mov     eax, EOS_DEALLOCATE_SELECTOR
        movzx   ebx, word [rel map2_sel]
        call    eos_dispatch
        mov     eax, EOS_DEALLOCATE_SELECTOR
        movzx   ebx, word [rel map3_sel]
        call    eos_dispatch
        mov     eax, EOS_DEALLOCATE_SELECTOR
movzx   ebx, word [rel processorek_nevosolek_map4_sel]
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

; ================================================================= make_pos
; Rotate src1 (81 verts, halved) by the ob1..9 matrix built from r_x=328 into
; pkt (16.16 u/v texel pairs). Runs once at init.
make_pos:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        sub     rsp, 0x20

        mov     word [r_x], 0
        call    prep_rot1
        mov     word [r_x], 328

        ; src1 starts at shape_a8 + 222*6
        mov     eax, [rel shape_a8]
        add     eax, 222*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        lea     rdi, [rel pkt]
        mov     ecx, 81
.pp_ro:
        movsx   eax, word [rsi]
        imul    dword [rel ob1]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [rsi+2]
        imul    dword [rel ob2]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [rsi+4]
        imul    dword [rel ob3]
        sar     eax, 15
        add     ebp, eax
        mov     [rel p_x], ebp

        movsx   eax, word [rsi]
        imul    dword [rel ob4]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [rsi+2]
        imul    dword [rel ob5]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [rsi+4]
        imul    dword [rel ob6]
        sar     eax, 15
        add     ebp, eax
        mov     [rel p_y], ebp

        movsx   eax, word [rsi]
        imul    dword [rel ob7]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [rsi+2]
        imul    dword [rel ob8]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [rsi+4]
        imul    dword [rel ob9]
        sar     eax, 15
        add     ebp, eax

        sub     ebp, 8000
        mov     eax, 226+16
        imul    dword [rel p_x]
        idiv    ebp
        add     ax, 96
        shl     ax, 8
        mov     [rdi], ax

        mov     eax, 226
        imul    dword [rel p_y]
        idiv    ebp
        add     ax, 60
        shl     ax, 8
        mov     [rdi+2], ax

        add     rsi, 6
        add     rdi, 4
        dec     ecx
        jnz     .pp_ro

        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ================================================================= make_pal
; Build pal bytes from a source by adding signed 6-bit clamps (bh,bl,dl).
make_pal:
.f_lo:
        lodsb
        add     al, bh
        jns     .pa_1
        xor     al, al
.pa_1:
        cmp     al, 63
        jle     .pa_2
        mov     al, 63
.pa_2:
        stosb
        lodsb
        add     al, bl
        jns     .pa_3
        xor     al, al
.pa_3:
        cmp     al, 63
        jle     .pa_4
        mov     al, 63
.pa_4:
        stosb
        lodsb
        add     al, dl
        jns     .pa_5
        xor     al, al
.pa_5:
        cmp     al, 63
        jle     .pa_6
        mov     al, 63
.pa_6:
        stosb
        loop    .f_lo
        ret

; =================================================================== prepare
; Modify the arena copies in place (the original did it in module data):
;   con1[*] *= 2            (440 faces x 3 w)
;   src1[*] = /2            (81 verts x 3 w)   [shape block 222..303)
;   c1[*]   = (x+222)*2     (158 faces)
;   src2[*] = /2                               [shape block 303..311)
;   c2[*]   = (x+222+81)*2  (12 faces)
;   src3[*] = /2                               [shape block 311..567)
;   c3[*]   = x*2           (384 faces)
prepare:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        sub     rsp, 0x20
        mov     eax, [rel con_a8]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 440*3
.pr_lo1:
        lodsw
        add     ax, ax
        stosw
        loop    .pr_lo1

        mov     eax, [rel shape_a8]
        add     eax, 222*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 81*3
.pr_lo2:
        lodsw
        sar     ax, 1
        stosw
        loop    .pr_lo2

        mov     eax, [rel con_a8]
        add     eax, 440*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 158*3
.pr_lo3:
        lodsw
        add     ax, 222
        add     ax, ax
        stosw
        loop    .pr_lo3

        mov     eax, [rel shape_a8]
        add     eax, (222+81)*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 8*3
.pr_lo4:
        lodsw
        sar     ax, 1
        stosw
        loop    .pr_lo4

        mov     eax, [rel con_a8]
        add     eax, (440+158)*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 12*3
.pr_lo5:
        lodsw
        add     ax, 222+81
        add     ax, ax
        stosw
        loop    .pr_lo5

        mov     eax, [rel shape_a8]
        add     eax, (222+81+8)*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 256*3
.pr_lo6:
        lodsw
        sar     ax, 1
        stosw
        loop    .pr_lo6

        mov     eax, [rel con_a8]
        add     eax, (440+158+12)*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 384*3
.pr_lo7:
        lodsw
        add     ax, ax
        stosw
        loop    .pr_lo7
        add     rsp, 0x20
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ============================================================== co_prepare
; c3[*] += (222+81+8)*2  (src3 verts are off the combined 567 space)
co_prepare:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        sub     rsp, 0x20
        mov     eax, [rel con_a8]
        add     eax, (440+158+12)*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 384*3
.ps_lo:
        lodsw
        add     ax, (222+81+8)*2
        stosw
        loop    .ps_lo
        add     rsp, 0x20
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ================================================================== make_pts
; Face-vertex centroid tables: pts_tab (440 from con1 via the whole arena
; shape block) and pts_src (554). calc_pts reads the arena shape block.
make_pts:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        sub     rsp, 0x20

        mov     eax, [rel con_a8]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        lea     rdi, [rel pts_tab]
        mov     bx, 3
        mov     ecx, 440
        call    calc_pts

        mov     eax, [rel con_a8]
        add     eax, 440*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        lea     rdi, [rel pts_src]
        mov     bx, 3
        mov     ecx, 158+12+384
        call    calc_pts

        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; calc_pts - centroid of the 3 face vertices from the arena shape block,
;            idiv by bx(=3), write x,y,z words. rsi = face table (arena),
;            rdi = pts out, ecx = faces.
calc_pts:
        lea     r14, [rel processorek_nevosolek_render_shape]
.cp:
        movzx   ebp, word [rsi]
        lea     r12d, [ebp*2+ebp]
        mov     ax, word [r14 + r12]
        movzx   ebp, word [rsi+2]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r14 + r12]
        movzx   ebp, word [rsi+4]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r14 + r12]
        cwd
        idiv    bx
        stosw

        movzx   ebp, word [rsi]
        lea     r12d, [ebp*2+ebp]
        mov     ax, word [r14 + r12 + 2]
        movzx   ebp, word [rsi+2]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r14 + r12 + 2]
        movzx   ebp, word [rsi+4]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r14 + r12 + 2]
        cwd
        idiv    bx
        stosw

        movzx   ebp, word [rsi]
        lea     r12d, [ebp*2+ebp]
        mov     ax, word [r14 + r12 + 4]
        movzx   ebp, word [rsi+2]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r14 + r12 + 4]
        movzx   ebp, word [rsi+4]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r14 + r12 + 4]
        cwd
        idiv    bx
        stosw

        add     rsi, 6
        dec     ecx
        jnz     .cp
        ret

; ===================================================================== swap
; Present: backbuffer(scr_addr) -> framebuffer + vk_present, then clear the
; backbuffer. (Original: scr_addr -> _0a0000h, then memset 0.)
swap:
        push    rbp
        mov     rbp, rsp
        push    rsi
        push    rdi
        push    rcx
        sub     rsp, 0x28
        mov     esi, [rel scr_addr]
        add     rsi, qword [rel Code32_addr]
        mov     edi, [rel framebuffer_off]
        add     rdi, qword [rel Code32_addr]
        mov     ecx, 16000
        rep movsd
        extern vk_present_frame
        xor     ecx, ecx
        call    vk_present_frame
        mov     edi, [rel scr_addr]
        add     rdi, qword [rel Code32_addr]
        xor     eax, eax
        mov     ecx, 16000
        rep stosd
        add     rsp, 0x28
        pop     rcx
        pop     rdi
        pop     rsi
        pop     rbp
        ret

; ====================================================== sync_render_shape
; Build the original logical shape+s1+s2+s3 view used by calc_pts and rotate.
; The raw arena source block remains separate because make_chip reads those
; prepared morph targets on every frame.
sync_render_shape:
        push    rsi
        push    rdi

        mov     eax, [rel shape_a8]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        lea     rdi, [rel processorek_nevosolek_render_shape]
        mov     ecx, 222*6
        rep movsb

        lea     rsi, [rel processorek_nevosolek_s1]
        lea     rdi, [rel processorek_nevosolek_render_shape+222*6]
        mov     ecx, 81*6
        rep movsb

        lea     rsi, [rel processorek_nevosolek_s2]
        lea     rdi, [rel processorek_nevosolek_render_shape+(222+81)*6]
        mov     ecx, (8+256)*6
        rep movsb

        pop     rdi
        pop     rsi
        ret

; ================================================================== make_chip
; ro_z-rotate the moving sub-objects / centroids / normals:
;   src1(81) -> s1, src2+src3(264) -> s2+s3,
;   pts_src(554) -> pts_tab+440*6, n_vert_src(256) -> n_vert.
make_chip:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        sub     rsp, 0x20

        movsx   ebx, word [rel ro_z]
        and     ebx, 3ffh

        mov     word [rel z_offs], 0

        ; sinus base in r12 for ro_chip (no [rel sym + reg] -> ADDR32)
        lea     r12, [rel sinus]

        mov     eax, [rel shape_a8]
        add     eax, 222*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        lea     rdi, [rel processorek_nevosolek_s1]
        mov     ecx, 81
        call    ro_chip

        cmp     dword [rel znacznik3], 1
        jne     .pj_2

        push    rbx
        mov     ebp, [rel j_offs]
        mov     ebx, 1320
        movsx   eax, word [r12 + rbp*2]
        imul    ebx
        sar     eax, 15
        mov     [rel z_offs], ax
        pop     rbx

        mov     eax, [rel j_add]
        imul    eax, dword [rel frames]
        add     [rel j_offs], eax

        cmp     dword [rel j_offs], 0
        jge     .pj_1
        mov     dword [rel znacznik3], 0
        mov     dword [rel j_offs], 0
        neg     dword [rel j_add]
.pj_1:
        cmp     dword [rel j_offs], 256-1
        jl      .pj_2
        mov     dword [rel j_offs], 256-1
        neg     dword [rel j_add]

.pj_2:
        mov     eax, [rel shape_a8]
        add     eax, (222+81)*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        lea     rdi, [rel processorek_nevosolek_s2]
        mov     ecx, 8+256
        call    ro_chip

        mov     word [rel z_offs], 0

        lea     rsi, [rel pts_src]
        lea     rdi, [rel pts_tab+(440*6)]
        mov     ecx, 158+12+384
        call    ro_chip

        mov     eax, [rel n_vert_src8]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     eax, [rel n_vert_a8]
        add     rax, qword [rel Code32_addr]
        mov     rdi, rax
        mov     ecx, 256
        call    ro_chip

        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ro_chip - rotate a (x,y,z) table by the 2D ro_z angle (sinus[ebx]).
; r12 = sinus table base (set by make_chip).
ro_chip:
        mov     ax, [rsi]
        imul    word [r12 + rbx*2 + 512]
        mov     bp, dx
        mov     ax, [rsi+2]
        imul    word [r12 + rbx*2]
        sub     bp, dx
        add     bp, bp
        mov     [rdi], bp

        mov     ax, [rsi]
        imul    word [r12 + rbx*2]
        mov     bp, dx
        mov     ax, [rsi+2]
        imul    word [r12 + rbx*2 + 512]
        add     bp, dx
        add     bp, bp
        mov     [rdi+2], bp

        mov     ax, [rsi+4]
        add     ax, [rel z_offs]
        mov     [rdi+4], ax

        add     rsi, 6
        add     rdi, 6
        loop    ro_chip
        ret

; ================================================================ prep_rot1
; Build object rotation matrix ob1..9 from r_x/r_y/r_z (word sine table).
prep_rot1:
        lea     rsi, [rel sinus]
        lea     rdi, [rel sinus+512]

        movsx   ebx, word [r_x]
        and     ebx, 3ffh
        movsx   eax, word [rsi+rbx*2]
        mov     [rel s_x], eax
        movsx   eax, word [rdi+rbx*2]
        mov     [rel c_x], eax

        movsx   ebx, word [r_y]
        and     ebx, 3ffh
        movsx   eax, word [rsi+rbx*2]
        mov     [rel s_y], eax
        movsx   eax, word [rdi+rbx*2]
        mov     [rel c_y], eax

        movsx   ebx, word [r_z]
        and     ebx, 3ffh
        movsx   eax, word [rsi+rbx*2]
        mov     [rel s_z], eax
        movsx   eax, word [rdi+rbx*2]
        mov     [rel c_z], eax

        mov     eax, [rel c_y]
        imul    dword [rel c_z]
        sar     eax, 15
        mov     [rel ob1], eax
        mov     eax, [rel c_x]
        imul    dword [rel s_z]
        mov     ebx, [rel s_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel c_z]
        sub     ebx, eax
        sar     ebx, 15
        mov     [rel ob2], ebx
        mov     eax, [rel s_x]
        imul    dword [rel s_z]
        mov     ebx, [rel c_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel c_z]
        add     ebx, eax
        sar     ebx, 15
        mov     [rel ob3], ebx
        mov     eax, [rel c_y]
        imul    dword [rel s_z]
        sar     eax, 15
        mov     [rel ob4], eax
        mov     eax, [rel c_x]
        imul    dword [rel c_z]
        mov     ebx, [rel s_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel s_z]
        add     ebx, eax
        sar     ebx, 15
        mov     [rel ob5], ebx
        mov     eax, [rel s_x]
        imul    dword [rel c_z]
        mov     ebx, [rel c_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel s_z]
        sub     ebx, eax
        sar     ebx, 15
        mov     [rel ob6], ebx
        mov     eax, [rel s_y]
        neg     eax
        mov     [rel ob7], eax
        mov     eax, [rel s_x]
        imul    dword [rel c_y]
        sar     eax, 15
        mov     [rel ob8], eax
        mov     eax, [rel c_x]
        imul    dword [rel c_y]
        sar     eax, 15
        mov     [rel ob9], eax
        ret

; ================================================================ prep_rot2
; Build camera rotation matrix ca1..ca9 from cm_x/cm_y/cm_z.
prep_rot2:
        lea     rsi, [rel sinus]
        lea     rdi, [rel sinus+512]

        movsx   ebx, word [rel cm_x]
        and     ebx, 3ffh
        movsx   eax, word [rsi+rbx*2]
        mov     [rel s_x], eax
        movsx   eax, word [rdi+rbx*2]
        mov     [rel c_x], eax

        movsx   ebx, word [rel cm_y]
        and     ebx, 3ffh
        movsx   eax, word [rsi+rbx*2]
        mov     [rel s_y], eax
        movsx   eax, word [rdi+rbx*2]
        mov     [rel c_y], eax

        movsx   ebx, word [rel cm_z]
        and     ebx, 3ffh
        movsx   eax, word [rsi+rbx*2]
        mov     [rel s_z], eax
        movsx   eax, word [rdi+rbx*2]
        mov     [rel c_z], eax

        mov     eax, [rel c_y]
        imul    dword [rel c_z]
        sar     eax, 15
        mov     [rel ca1], eax
        mov     eax, [rel c_x]
        imul    dword [rel s_z]
        mov     ebx, [rel s_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel c_z]
        sub     ebx, eax
        sar     ebx, 15
        mov     [rel ca2], ebx
        mov     eax, [rel s_x]
        imul    dword [rel s_z]
        mov     ebx, [rel c_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel c_z]
        add     ebx, eax
        sar     ebx, 15
        mov     [rel ca3], ebx
        mov     eax, [rel c_y]
        imul    dword [rel s_z]
        sar     eax, 15
        mov     [rel ca4], eax
        mov     eax, [rel c_x]
        imul    dword [rel c_z]
        mov     ebx, [rel s_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel s_z]
        add     ebx, eax
        sar     ebx, 15
        mov     [rel ca5], ebx
        mov     eax, [rel s_x]
        imul    dword [rel c_z]
        mov     ebx, [rel c_x]
        imul    ebx, dword [rel s_y]
        sar     ebx, 15
        imul    ebx, dword [rel s_z]
        sub     ebx, eax
        sar     ebx, 15
        mov     [rel ca6], ebx
        mov     eax, [rel s_y]
        neg     eax
        mov     [rel ca7], eax
        mov     eax, [rel s_x]
        imul    dword [rel c_y]
        sar     eax, 15
        mov     [rel ca8], eax
        mov     eax, [rel c_x]
        imul    dword [rel c_y]
        sar     eax, 15
        mov     [rel ca9], eax
        ret

; ==================================================================== rotate
; Full 3D pass over the face centroids (pts_tab): object+view+project+clip.
; Visible faces go into draw_tab ((zet+12000)<<16 | face byte offset), so the
; full-width radix sort prioritizes depth and the low word carries the face.
; Project each referenced vertex once into rcalc. Uses the ob/ca matrices from
; prep_rot1/prep_rot2 and the render shape + arena con block.
rotate:
        ; clear check
        lea     rdi, [rel check]
        xor     eax, eax
        mov     ecx, p_len
        rep stosw

        mov     dword [rel ile], 0

        ; r13 = con block base, r14 = render shape + rotated morph targets
        ; r8 = check base, r9 = rcalc base (register bases, not [rel sym+reg])
        mov     eax, [rel con_a8]
        add     rax, qword [rel Code32_addr]
        mov     r13, rax
        lea     r14, [rel processorek_nevosolek_render_shape]
        lea     r8, [rel check]
        lea     r9, [rel rcalc]
        lea     r11, [rel camera_xyz]
        lea     rsi, [rel pts_tab]
        mov     eax, [rel draw_a8]
        add     rax, qword [rel Code32_addr]
        mov     rdi, rax
        xor     ebx, ebx
        mov     ecx, f_len

.ro:
        ; object rotate (ob1..9) of the centroid
        movsx   eax, word [rsi]
        imul    dword [rel ob1]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [rsi+2]
        imul    dword [rel ob2]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [rsi+4]
        imul    dword [rel ob3]
        sar     eax, 15
        add     ebp, eax
        mov     [rel t_x], ebp

        movsx   eax, word [rsi]
        imul    dword [rel ob4]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [rsi+2]
        imul    dword [rel ob5]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [rsi+4]
        imul    dword [rel ob6]
        sar     eax, 15
        add     ebp, eax
        mov     [rel t_y], ebp

        movsx   eax, word [rsi]
        imul    dword [rel ob7]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [rsi+2]
        imul    dword [rel ob8]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [rsi+4]
        imul    dword [rel ob9]
        sar     eax, 15
        add     ebp, eax
        mov     [rel t_z], ebp

        ; camera rotate (ca1..9) + object offset
        mov     eax, [rel t_x]
        imul    dword [rel ca1]
        sar     eax, 15
        mov     ebp, eax
        mov     eax, [rel t_y]
        imul    dword [rel ca2]
        sar     eax, 15
        add     ebp, eax
        mov     eax, [rel t_z]
        imul    dword [rel ca3]
        sar     eax, 15
        add     ebp, eax
        add     ebp, [rel o_x]
        mov     [rel p_x], ebp

        mov     eax, [rel t_x]
        imul    dword [rel ca4]
        sar     eax, 15
        mov     ebp, eax
        mov     eax, [rel t_y]
        imul    dword [rel ca5]
        sar     eax, 15
        add     ebp, eax
        mov     eax, [rel t_z]
        imul    dword [rel ca6]
        sar     eax, 15
        add     ebp, eax
        add     ebp, [rel o_y]
        mov     [rel p_y], ebp

        mov     eax, [rel t_x]
        imul    dword [rel ca7]
        sar     eax, 15
        mov     ebp, eax
        mov     eax, [rel t_y]
        imul    dword [rel ca8]
        sar     eax, 15
        add     ebp, eax
        mov     eax, [rel t_z]
        imul    dword [rel ca9]
        sar     eax, 15
        add     ebp, eax
        add     ebp, [rel o_z]
        mov     [rel p_z], ebp

        cmp     dword [rel p_x], x1_min
        jl      .no_face
        cmp     dword [rel p_x], x1_max
        jg      .no_face
        cmp     dword [rel p_y], y1_min
        jl      .no_face
        cmp     dword [rel p_y], y1_max
        jg      .no_face
        cmp     dword [rel p_z], z1_min
        jl      .no_face
        cmp     dword [rel p_z], z1_max
        jg      .no_face

        add     bp, 12000
        mov     [rdi], bx
        mov     [rdi+2], bp
        add     rdi, 4
        inc     dword [rel ile]

        ; vertex fill (once per vertex via check)
        push    rsi
        push    rdi
        push    rbx
        push    rcx

        mov     ecx, 3
.lo:
        movzx   esi, word [r13 + rbx]        ; con1[ebx] (face vertex, byte form)
        cmp     word [r8 + rsi], 0
        jne     .skip
        inc     word [r8 + rsi]

        ; rcalc[esi*2] destination
        lea     r15, [r9 + rsi*2]
        lea     r10, [rsi + rsi*2]           ; 3*vertex byte offset into shape

        movsx   eax, word [r14 + r10]
        imul    dword [rel ob1]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [r14 + r10 + 2]
        imul    dword [rel ob2]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [r14 + r10 + 4]
        imul    dword [rel ob3]
        sar     eax, 15
        add     ebp, eax
        mov     [rel t_x], ebp

        movsx   eax, word [r14 + r10]
        imul    dword [rel ob4]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [r14 + r10 + 2]
        imul    dword [rel ob5]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [r14 + r10 + 4]
        imul    dword [rel ob6]
        sar     eax, 15
        add     ebp, eax
        mov     [rel t_y], ebp

        movsx   eax, word [r14 + r10]
        imul    dword [rel ob7]
        sar     eax, 15
        mov     ebp, eax
        movsx   eax, word [r14 + r10 + 2]
        imul    dword [rel ob8]
        sar     eax, 15
        add     ebp, eax
        movsx   eax, word [r14 + r10 + 4]
        imul    dword [rel ob9]
        sar     eax, 15
        add     ebp, eax
        mov     [rel t_z], ebp

        mov     eax, [rel t_x]
        imul    dword [rel ca1]
        sar     eax, 15
        mov     ebp, eax
        mov     eax, [rel t_y]
        imul    dword [rel ca2]
        sar     eax, 15
        add     ebp, eax
        mov     eax, [rel t_z]
        imul    dword [rel ca3]
        sar     eax, 15
        add     ebp, eax
        add     ebp, [rel o_x]
        mov     [rel p_x], ebp

        mov     eax, [rel t_x]
        imul    dword [rel ca4]
        sar     eax, 15
        mov     ebp, eax
        mov     eax, [rel t_y]
        imul    dword [rel ca5]
        sar     eax, 15
        add     ebp, eax
        mov     eax, [rel t_z]
        imul    dword [rel ca6]
        sar     eax, 15
        add     ebp, eax
        add     ebp, [rel o_y]
        mov     [rel p_y], ebp

        mov     eax, [rel t_x]
        imul    dword [rel ca7]
        sar     eax, 15
        mov     ebp, eax
        mov     eax, [rel t_y]
        imul    dword [rel ca8]
        sar     eax, 15
        add     ebp, eax
        mov     eax, [rel t_z]
        imul    dword [rel ca9]
        sar     eax, 15
        add     ebp, eax
        add     ebp, [rel o_z]
        mov     [rel p_z], ebp

        ; Keep camera-space values beside the legacy projected pair. rsi is
        ; the source vertex's word offset (2 * vertex index).
        lea     r10, [rsi + rsi*2]
        shl     r10, 1
        mov     eax, [rel p_x]
        mov     [r11 + r10], eax
        mov     eax, [rel p_y]
        mov     [r11 + r10 + 4], eax
        mov     eax, [rel p_z]
        mov     [r11 + r10 + 8], eax

        ; project
        VK_P4_PROJECT_XY_V1 dword [rel p_x], dword [rel p_y], \
            dword [rel p_z], r15

.skip:
        add     rbx, 2
        dec     ecx
        jnz     .lo

        pop     rcx
        pop     rbx
        pop     rdi
        pop     rsi

.no_face:
        add     rsi, 6
        add     rbx, 6
        dec     ecx
        jnz     .ro
        ret

; ================================================================= bit_sort
bit_sort:
        cmp     dword [rel ile], 0
        je      .exit
        mov     eax, [rel faces]
        push    rax
        mov     eax, [rel ile]
        mov     [rel faces], eax
        call    sort
        pop     rax
        mov     [rel faces], eax
.exit:
        ret

; ===================================================================== show
; Iterate the sorted draw_tab (far -> near); resolve the per-face texture
; selector, gather the 3 vertices (rcalc) + texels (pkt / n_rot / pos), and
; submit to the bounded platform rasterizer. Backface-cull flagged faces here.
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

        mov     r12, rdx
        add     r12, RW_SCRATCH + RWS_P4
        mov     [r12 + P4_FRAME], rcx
        mov     [r12 + P4_WORKER], rdx
        cmp     dword [rel ile], 0
        je      .zexit

        lea     r10, [rel camera_transform_request]
        mov     dword [r10 + EST_SIZE], EST_V1_SIZE
        mov     dword [r10 + EST_VERSION], EST_V1_VERSION
        mov     dword [r10 + EST_SCENE_ID], VK_RENDER_SCENE_P4
        mov     dword [r10 + EST_VERTEX_COUNT], p_len
        mov     dword [r10 + EST_SOURCE_STRIDE], 6
        mov     dword [r10 + EST_FLAGS], EST_FLAG_NORMAL_UV0
        lea     rax, [rel processorek_nevosolek_render_shape]
        mov     [r10 + EST_SOURCE_POSITIONS], rax
        lea     rax, [rel camera_xyz_double]
        mov     [r10 + EST_CAMERA_POSITIONS], rax
        mov     eax, [rel n_vert_a8]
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
        movsx   eax, word [rel cm_x]
        mov     [r10 + EST_CAMERA_ANGLE_X], eax
        movsx   eax, word [rel cm_y]
        mov     [r10 + EST_CAMERA_ANGLE_Y], eax
        movsx   eax, word [rel cm_z]
        mov     [r10 + EST_CAMERA_ANGLE_Z], eax
        mov     eax, [rel o_x]
        cvtsi2sd xmm0, eax
        movsd   [r10 + EST_TRANSLATION_X], xmm0
        mov     eax, [rel o_y]
        cvtsi2sd xmm0, eax
        movsd   [r10 + EST_TRANSLATION_Y], xmm0
        mov     eax, [rel o_z]
        cvtsi2sd xmm0, eax
        movsd   [r10 + EST_TRANSLATION_Z], xmm0
        mov     eax, 128
        cvtsi2sd xmm0, eax
        movsd   [r10 + EST_NORMAL_UV_BIAS_U], xmm0
        mov     eax, 108
        cvtsi2sd xmm0, eax
        movsd   [r10 + EST_NORMAL_UV_BIAS_V], xmm0
        mov     rcx, r10
        call    vk_enhanced_transform_scene_vertices_v1
        mov     [r12 + P4_FLOAT_TRANSFORM], eax

        mov     rax, [r12 + P4_FRAME]
        mov     rdx, [rax + RF_BACKBUFFER]
        mov     [rax + RF_CURRENT_TARGET], rdx
        and     dword [rax + RF_FLAGS], ~VK_RENDER_FLAG_ENHANCED_ACTIVE
        lea     r10, [r12 + P4_CAMERA_PROFILE]
        mov     dword [r10 + ECP_SIZE], ECP_V1_SIZE
        mov     dword [r10 + ECP_VERSION], ECP_V1_VERSION
        mov     dword [r10 + ECP_SCENE_ID], VK_RENDER_SCENE_P4
        mov     dword [r10 + ECP_FLAGS], 0
        mov     eax, 192
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_FOCAL_X], xmm0
        mov     eax, 160
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_FOCAL_Y], xmm0
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_CENTER_X], xmm0
        mov     eax, 100
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_CENTER_Y], xmm0
        mov     eax, 1
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_DEPTH_SCALE], xmm0
        mov     eax, 7600
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_DEPTH_OFFSET], xmm0
        mov     eax, 1
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_NEAR_DEPTH], xmm0
        mov     eax, 262144
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_FAR_DEPTH], xmm0
        mov     rcx, [r12 + P4_FRAME]
        mov     rdx, [r12 + P4_WORKER]
        mov     r8, r10
        call    vk_enhanced_begin_scene_input_frame_v1
        mov     [r12 + P4_INPUT_MODE], eax
        test    eax, eax
        jz      .enhanced_begin_done
        mov     rax, [r12 + P4_FRAME]
        or      dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
.enhanced_begin_done:

        ; r13 = con block base
        mov     eax, [rel con_a8]
        add     rax, qword [rel Code32_addr]
        mov     r13, rax

        ; rsi = draw_tab arena, walking from the END (far first)
        mov     eax, [rel draw_a8]
        add     rax, qword [rel Code32_addr]
        mov     ecx, [rel ile]
        lea     rsi, [rax + rcx*4 - 4]

        ; r15 = rcalc base (module .bss)
        lea     r15, [rel rcalc]

        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_P4_SCENE_SUBMIT
.lop:
        push    rsi
        mov     dword [r12 + P4_NORMAL_UV_MODE], 0

        ; ---- con3 record for this face ----
        movzx   eax, word [rsi]
        mov     edi, eax                 ; retain byte offset for con1/con2
        VK_P4_FACE_INDEX_FROM_OFFSET_V1 eax
        mov     r11d, eax                ; shared con3 record index
        shl     eax, 3
        lea     rbx, [rel con3]
        mov     eax, [rbx+rax]              ; map index 0..3
        mov     [r12 + P4_MATERIAL + RM_KIND], eax
        lea     rdx, [rel map_sel_tab]
        movzx   eax, word [rdx + rax*2]
        lea     rbx, [rel sel_base_table]
        and     eax, 0x1ff
        mov     r14, [rbx + rax*8]          ; texture base (fs)
        mov     [r12 + P4_MATERIAL + RM_TEXTURE0], r14

        lea     rbx, [rel con3]
        movzx   edx, word [rbx+r11*8+4]     ; {plane hi, color lo}
        mov     [r12 + P4_MATERIAL + RM_COLOR_OFFSET], edx
        movzx   ecx, byte [rbx+r11*8+6]     ; vis
        mov     r9, rcx
        movzx   r10d, byte [rbx+r11*8+7]    ; phong

        or      dh, dh
        jz      .no_plane
        ; ---- plane (map1-14 faces: pkt texels, verts in src1) ----
        lea     rbp, [rel pkt]
        movzx   ebx, word [r13+rdi]
        movsx   eax, word [r15 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 0], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 4], eax
        sub     ebx, 222*2
        mov     eax, dword [rbp + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 0], eax
        movzx   ebx, word [r13+rdi+2]
        movsx   eax, word [r15 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 8], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 12], eax
        sub     ebx, 222*2
        mov     eax, dword [rbp + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 4], eax
        movzx   ebx, word [r13+rdi+4]
        movsx   eax, word [r15 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 16], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 20], eax
        sub     ebx, 222*2
        mov     eax, dword [rbp + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 8], eax
        jmp     .drawing
.no_plane:
        or      r10b, r10b
        jz      .nshading
        mov     dword [r12 + P4_NORMAL_UV_MODE], 1
        ; ---- phong (map4 faces: n_rot texels, verts in src3) ----
        mov     eax, [rel n_rot_a8]
        add     rax, qword [rel Code32_addr]
        mov     rbp, rax
        movzx   ebx, word [r13+rdi]
        movsx   eax, word [r15 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 0], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 4], eax
        sub     ebx, (222+81+8)*2
        movzx   eax, word [rbp + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 0], ax
        movzx   eax, word [rbp + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 2], ax
        movzx   ebx, word [r13+rdi+2]
        movsx   eax, word [r15 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 8], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 12], eax
        sub     ebx, (222+81+8)*2
        movzx   eax, word [rbp + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 4], ax
        movzx   eax, word [rbp + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 6], ax
        movzx   ebx, word [r13+rdi+4]
        movsx   eax, word [r15 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 16], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 20], eax
        sub     ebx, (222+81+8)*2
        movzx   eax, word [rbp + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 8], ax
        movzx   eax, word [rbp + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 10], ax
        jmp     .drawing
.nshading:
        ; ---- standard (map1 + map2 + map3 faces: pos UVs from con2) ----
        lea     r10, [rel con2]
        lea     r11, [rel pos]
        movzx   ebx, word [r13+rdi]
        movsx   eax, word [r15 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 0], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 4], eax
        movzx   ebx, word [r10 + rdi]
        mov     eax, dword [r11 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 0], eax
        movzx   ebx, word [r13+rdi+2]
        movsx   eax, word [r15 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 8], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 12], eax
        movzx   ebx, word [r10 + rdi+2]
        mov     eax, dword [r11 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 4], eax
        movzx   ebx, word [r13+rdi+4]
        movsx   eax, word [r15 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 16], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [r12 + P4_TRIANGLE + RT_XY + 20], eax
        movzx   ebx, word [r10 + rdi+4]
        mov     eax, dword [r11 + rbx*2]
        mov     [r12 + P4_TRIANGLE + RT_ATTR0 + 8], eax
.drawing:
        mov     eax, [r12 + P4_MATERIAL + RM_KIND]
        mov     [r12 + P4_TRIANGLE + RT_MATERIAL_INDEX], eax
        or      r9b, r9b
        jz      .draw
        ; backface cull (16-bit cross product), negative = hidden
        mov     ax, word [r12 + P4_TRIANGLE + RT_XY + 0]
        sub     ax, word [r12 + P4_TRIANGLE + RT_XY + 8]
        mov     bx, word [r12 + P4_TRIANGLE + RT_XY + 20]
        sub     bx, word [r12 + P4_TRIANGLE + RT_XY + 12]
        imul    bx, ax
        mov     ax, word [r12 + P4_TRIANGLE + RT_XY + 8]
        sub     ax, word [r12 + P4_TRIANGLE + RT_XY + 16]
        mov     cx, word [r12 + P4_TRIANGLE + RT_XY + 12]
        sub     cx, word [r12 + P4_TRIANGLE + RT_XY + 4]
        imul    cx, ax
        sub     bx, cx
        js      .hide
.draw:
        mov     rax, [r12 + P4_FRAME]
        test    dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
        jz      .exact_draw
        mov     dword [r12 + P4_TRIANGLE + RT_FLAGS], 1
        cmp     dword [r12 + P4_INPUT_MODE], 2
        jne     .projected_draw
        cmp     dword [r12 + P4_FLOAT_TRANSFORM], 1
        je      .camera_draw_v2
        jmp     .camera_draw
.projected_draw:
        mov     rcx, [r12 + P4_WORKER]
        lea     rdx, [r12 + P4_TRIANGLE]
        lea     r8, [r12 + P4_MATERIAL]
        sub     rsp, 0x28
        call    vk_enhanced_submit_projected_triangle_v1
        add     rsp, 0x28
        jmp     .hide
.camera_draw_v2:
        lea     r10, [r12 + P4_TRIANGLE]
        lea     r9, [r12 + P4_CAMERA_INPUT]
        mov     dword [r9 + ECT2_SIZE], ECT_V2_SIZE
        mov     dword [r9 + ECT2_VERSION], ECT_V2_VERSION
        mov     dword [r9 + ECT2_FLAGS], 0
        mov     dword [r9 + ECT2_RESERVED], 0
        mov     r8d, edi
        lea     r11, [rel camera_xyz_double]
        lea     rsi, [rel camera_uv0_double]
        mov     eax, [r12 + P4_NORMAL_UV_MODE]
        mov     [r12 + P4_NORMAL_UV_MODE + 4], eax

        movzx   ebx, word [r13 + r8]
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 2
        movsd   xmm0, [r11 + rdi]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_CAMERA_X], xmm0
        movsd   xmm0, [r11 + rdi + 8]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_CAMERA_Y], xmm0
        movsd   xmm0, [r11 + rdi + 16]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_CAMERA_Z], xmm0
        cmp     dword [r12 + P4_NORMAL_UV_MODE + 4], 1
        jne     .camera_uv0_legacy_0
        lea     rdi, [rbx*8]
        movsd   xmm0, [rsi + rdi]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_UV0_U], xmm0
        movsd   xmm0, [rsi + rdi + 8]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_UV0_V], xmm0
        jmp     .camera_uv1_zero_0
.camera_uv0_legacy_0:
        movzx   eax, word [r10 + RT_ATTR0 + 0]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p4_inv256]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_UV0_U], xmm0
        movzx   eax, word [r10 + RT_ATTR0 + 2]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p4_inv256]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_UV0_V], xmm0
.camera_uv1_zero_0:
        pxor    xmm0, xmm0
        movsd   [r9 + ECT2_VERTEX0 + ECV2_UV1_U], xmm0
        movsd   [r9 + ECT2_VERTEX0 + ECV2_UV1_V], xmm0

        movzx   ebx, word [r13 + r8 + 2]
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 2
        movsd   xmm0, [r11 + rdi]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_CAMERA_X], xmm0
        movsd   xmm0, [r11 + rdi + 8]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_CAMERA_Y], xmm0
        movsd   xmm0, [r11 + rdi + 16]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_CAMERA_Z], xmm0
        cmp     dword [r12 + P4_NORMAL_UV_MODE + 4], 1
        jne     .camera_uv0_legacy_1
        lea     rdi, [rbx*8]
        movsd   xmm0, [rsi + rdi]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_UV0_U], xmm0
        movsd   xmm0, [rsi + rdi + 8]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_UV0_V], xmm0
        jmp     .camera_uv1_zero_1
.camera_uv0_legacy_1:
        movzx   eax, word [r10 + RT_ATTR0 + 4]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p4_inv256]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_UV0_U], xmm0
        movzx   eax, word [r10 + RT_ATTR0 + 6]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p4_inv256]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_UV0_V], xmm0
.camera_uv1_zero_1:
        pxor    xmm0, xmm0
        movsd   [r9 + ECT2_VERTEX1 + ECV2_UV1_U], xmm0
        movsd   [r9 + ECT2_VERTEX1 + ECV2_UV1_V], xmm0

        movzx   ebx, word [r13 + r8 + 4]
        lea     rdi, [rbx + rbx*2]
        shl     rdi, 2
        movsd   xmm0, [r11 + rdi]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_CAMERA_X], xmm0
        movsd   xmm0, [r11 + rdi + 8]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_CAMERA_Y], xmm0
        movsd   xmm0, [r11 + rdi + 16]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_CAMERA_Z], xmm0
        cmp     dword [r12 + P4_NORMAL_UV_MODE + 4], 1
        jne     .camera_uv0_legacy_2
        lea     rdi, [rbx*8]
        movsd   xmm0, [rsi + rdi]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV0_U], xmm0
        movsd   xmm0, [rsi + rdi + 8]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV0_V], xmm0
        jmp     .camera_uv1_zero_2
.camera_uv0_legacy_2:
        movzx   eax, word [r10 + RT_ATTR0 + 8]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p4_inv256]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV0_U], xmm0
        movzx   eax, word [r10 + RT_ATTR0 + 10]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p4_inv256]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV0_V], xmm0
.camera_uv1_zero_2:
        pxor    xmm0, xmm0
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV1_U], xmm0
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV1_V], xmm0

        mov     rcx, [r12 + P4_WORKER]
        mov     rdx, r10
        lea     r8, [r12 + P4_MATERIAL]
        sub     rsp, 0x28
        call    vk_enhanced_submit_camera_triangle_v2
        add     rsp, 0x28
        jmp     .hide
.camera_draw:
        lea     r9, [r12 + P4_CAMERA_INPUT]
        mov     dword [r9 + ECT_SIZE], ECT_V1_SIZE
        mov     dword [r9 + ECT_VERSION], ECT_V1_VERSION
        mov     dword [r9 + ECT_FLAGS], 0
        mov     dword [r9 + ECT_RESERVED], 0
        mov     r8d, edi                ; preserve face's con byte offset
        lea     r10, [rel camera_xyz]

        movzx   ebx, word [r13 + r8]
        lea     edi, [rbx + rbx*2]
        shl     edi, 1
        mov     eax, [r10 + rdi]
        mov     [r9 + ECT_VERTEX0 + ECV_CAMERA_X], eax
        mov     eax, [r10 + rdi + 4]
        mov     [r9 + ECT_VERTEX0 + ECV_CAMERA_Y], eax
        mov     eax, [r10 + rdi + 8]
        mov     [r9 + ECT_VERTEX0 + ECV_CAMERA_Z], eax
        mov     eax, [r12 + P4_TRIANGLE + RT_ATTR0 + 0]
        mov     [r9 + ECT_VERTEX0 + ECV_UV0_8_8], eax
        mov     dword [r9 + ECT_VERTEX0 + ECV_UV1_8_8], 0

        movzx   ebx, word [r13 + r8 + 2]
        lea     edi, [rbx + rbx*2]
        shl     edi, 1
        mov     eax, [r10 + rdi]
        mov     [r9 + ECT_VERTEX1 + ECV_CAMERA_X], eax
        mov     eax, [r10 + rdi + 4]
        mov     [r9 + ECT_VERTEX1 + ECV_CAMERA_Y], eax
        mov     eax, [r10 + rdi + 8]
        mov     [r9 + ECT_VERTEX1 + ECV_CAMERA_Z], eax
        mov     eax, [r12 + P4_TRIANGLE + RT_ATTR0 + 4]
        mov     [r9 + ECT_VERTEX1 + ECV_UV0_8_8], eax
        mov     dword [r9 + ECT_VERTEX1 + ECV_UV1_8_8], 0

        movzx   ebx, word [r13 + r8 + 4]
        lea     edi, [rbx + rbx*2]
        shl     edi, 1
        mov     eax, [r10 + rdi]
        mov     [r9 + ECT_VERTEX2 + ECV_CAMERA_X], eax
        mov     eax, [r10 + rdi + 4]
        mov     [r9 + ECT_VERTEX2 + ECV_CAMERA_Y], eax
        mov     eax, [r10 + rdi + 8]
        mov     [r9 + ECT_VERTEX2 + ECV_CAMERA_Z], eax
        mov     eax, [r12 + P4_TRIANGLE + RT_ATTR0 + 8]
        mov     [r9 + ECT_VERTEX2 + ECV_UV0_8_8], eax
        mov     dword [r9 + ECT_VERTEX2 + ECV_UV1_8_8], 0

        mov     rcx, [r12 + P4_WORKER]
        lea     rdx, [r12 + P4_TRIANGLE]
        lea     r8, [r12 + P4_MATERIAL]
        sub     rsp, 0x28
        call    vk_enhanced_submit_camera_triangle_v1
        add     rsp, 0x28
        jmp     .hide
.exact_draw:
        lea     rax, [r12 + P4_DRAW_ARGS]
        mov     edx, [r12 + P4_TRIANGLE + RT_XY + 0]
        mov     [rax], edx
        mov     edx, [r12 + P4_TRIANGLE + RT_XY + 4]
        mov     [rax + 4], edx
        mov     edx, [r12 + P4_TRIANGLE + RT_XY + 8]
        mov     [rax + 8], edx
        mov     edx, [r12 + P4_TRIANGLE + RT_XY + 12]
        mov     [rax + 12], edx
        mov     edx, [r12 + P4_TRIANGLE + RT_XY + 16]
        mov     [rax + 16], edx
        mov     edx, [r12 + P4_TRIANGLE + RT_XY + 20]
        mov     [rax + 20], edx
        mov     edx, [r12 + P4_TRIANGLE + RT_ATTR0 + 0]
        mov     [rax + 24], edx
        mov     edx, [r12 + P4_TRIANGLE + RT_ATTR0 + 4]
        mov     [rax + 28], edx
        mov     edx, [r12 + P4_TRIANGLE + RT_ATTR0 + 8]
        mov     [rax + 32], edx
        mov     rdx, [r12 + P4_MATERIAL + RM_TEXTURE0]
        mov     [rax + 40], rdx
        mov     rdx, [r12 + P4_FRAME]
        mov     rdx, [rdx + RF_CURRENT_TARGET]
        mov     [rax + 48], rdx
        mov     edx, [r12 + P4_MATERIAL + RM_COLOR_OFFSET]
        mov     [rax + 56], edx
        mov     rcx, rax
        ; One per-face push is active, so reserve 0x28 to keep RSP aligned.
        sub     rsp, 0x28
        call    vk_processorek_nevosolek_draw_triangle
        add     rsp, 0x28
.hide:
        pop     rsi
        sub     rsi, 4
        dec     dword [rel ile]
        jne     .lop
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_P4_SCENE_SUBMIT
.zexit:
        mov     rax, [r12 + P4_FRAME]
        test    dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
        jz      .enhanced_end_done
        mov     rcx, [r12 + P4_FRAME]
        mov     rdx, [r12 + P4_WORKER]
        sub     rsp, 0x20
        call    vk_enhanced_end_frame
        add     rsp, 0x20
        mov     rax, [r12 + P4_FRAME]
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

; Exact replay adapter for renderer-owned projected mesh commands. Rebuild the
; established P4 bridge record from immutable command storage in worker scratch.
global vk_p4_draw_triangle
vk_p4_draw_triangle:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        sub     rsp, 0x20
        mov     r12, [rbp + 16]
        lea     r12, [r12 + RW_SCRATCH + RWS_P4]
        lea     rdi, [r12 + P4_DRAW_ARGS]
        mov     rsi, [rbp + 24]
        mov     ecx, 6
        rep movsd
        mov     rsi, [rbp + 24]
        add     rsi, RT_ATTR0
        mov     ecx, 3
        rep movsd
        mov     rax, [rbp + 32]
        mov     rax, [rax + RM_TEXTURE0]
        mov     [r12 + P4_DRAW_ARGS + 40], rax
        mov     rax, [rbp + 16]
        mov     rax, [rax + RW_FRAME]
        mov     rax, [rax + RF_CURRENT_TARGET]
        mov     [r12 + P4_DRAW_ARGS + 48], rax
        mov     rax, [rbp + 32]
        mov     eax, [rax + RM_COLOR_OFFSET]
        mov     [r12 + P4_DRAW_ARGS + 56], eax
        lea     rcx, [r12 + P4_DRAW_ARGS]
        call    vk_processorek_nevosolek_draw_triangle
        add     rsp, 0x20
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret


; ================================================================ show_logo
; Scroll a 64x50 logo frame (from the arena logo buffer + sun_step*3200) at
; screen (4,255). sun_step advances by frames/2 * ciota.
show_logo:
        cmp     dword [rel sun_step], 15
        jl      .sun_ok1
        sub     dword [rel sun_step], 14
.sun_ok1:
        cmp     dword [rel sun_step], 0
        jg      .sun_ok2
        add     dword [rel sun_step], 14
.sun_ok2:
        mov     eax, [rel sun_step]
        imul    eax, 64*50
        add     eax, [rel logo]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     edi, [rel scr_addr]
        add     rdi, qword [rel Code32_addr]
        VOODKA_LEGACY_SPRITE_TARGET sprite_command
        mov     qword [rel sprite_command + LSB1_SOURCE], rsi
        mov     qword [rel sprite_command + LSB1_SOURCE_BYTES], 3200
        mov     qword [rel sprite_command + LSB1_TARGET], rdi
        mov     dword [rel sprite_command + LSB1_SOURCE_WIDTH], 64
        mov     dword [rel sprite_command + LSB1_SOURCE_HEIGHT], 50
        mov     dword [rel sprite_command + LSB1_SOURCE_STRIDE], 64
        mov     dword [rel sprite_command + LSB1_DESTINATION_X], 255
        mov     dword [rel sprite_command + LSB1_DESTINATION_Y], 4
        mov     dword [rel sprite_command + LSB1_KEY_INDEX], 0
        sub     rsp, 0x28
        VOODKA_LEGACY_SPRITE_SUBMIT sprite_command
        add     rsp, 0x28

        mov     eax, [rel frames]
        cmp     eax, 2
        jle     .plo
        shr     eax, 1
        jmp     .doit
.plo:
        mov     eax, 1
.doit:
        imul    dword [rel ciota]
        add     [rel sun_step], eax
        ret
