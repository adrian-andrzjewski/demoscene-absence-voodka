; object_rasterizer.asm - native x64 port of OBJECTS.PM DrawObject / DrawZielonyLudek,
; the per-object rasterizer used by the swiatynia city (P2) (and torus ustep village (P5)) render loop.
;
; Object struct (21 dwords, base-relative) matches object_loader.asm:
;   +0 type +4 nov +8 nof ... +36 vertexes +40 faces +44 textures
;   +48 normals +52 wersory +60 copy-vert +64 copy-wersory +72 texsel(word)
;   +76 2d-pts (wsp2d) +80 order.
;
; DrawObject: persp(copy-vert -> wsp2d, nov) then DrawZielonyLudek.
;   type 0 (PIXELS): pixel2d over wsp2d (color 64, screen=backbuffer).
;   type 1 (TEXTURE): walk `order` (kolej) face indices; texel from
;       textures(+44), per-vertex stride 8 bytes, shl8 -> p_1/2/3.
;   type 2 (PHONG):   same walk; texel from copy-wersory(+64), per-vertex
;       stride 12 bytes, /2 + 128 -> p_1/2/3.
;   For each face (1/2): set x_1..3/y_1..3/p_1..3 from the 3 face vertex
;   indices, z-clip each against ZetVisible(=1) via copy-vert, then a 16-bit
;   backface test (isvisible); skip when visible==1; then tm_face.
;
; Records (trace): per order entry a 10-dword record
;   { drawn, x1,y1,x2,y2,x3,y3, p1,p2,p3 } = 40 bytes.
;
; ABI prologue: 7 pushes + sub 0x20 -> RSP%16==0 at call sites.

BITS 64
DEFAULT REL

%include "eos.inc"
%include "render_state.inc"
%include "demo_render_contract.inc"
%include "render_profile.inc"
%include "voodka_legacy_sort_scratch.inc"

extern vk_persp
extern vk_tm_face
extern vk_enhanced_prepare_mesh_clip_outcodes_v1
extern vk_enhanced_submit_triangle_v3
extern vk_enhanced_prepare_vr_world_normals_v1
extern vk_enhanced_submit_vr_world_lighting_triangle_v1
extern vk_enhanced_vr_world_attribute_failure_v1
extern vk_enhanced_submit_point

; Mutable draw state and the current triangle are aliases into the worker.
%define pz_base       rbp + P2D_BASE
%define pz_rec        rbp + P2D_REC
%define pz_tex        rbp + P2D_TEX
%define pz_copy       rbp + P2D_COPY
%define pz_wsp        rbp + P2D_WSP
%define pz_mode       rbp + P2D_MODE
%define pz_skip       rbp + P2D_SKIP
%define pz_vis        rbp + P2D_VIS
%define pz_cnt        rbp + P2D_COUNT
%define pz_aface      rbp + P2D_AFACE
%define pz_order      rbp + P2D_ORDER
%define pz_render_mode rbp + P2D_RENDER_MODE
%define x_1           rbp + P2D_TRIANGLE + RT_XY + 0
%define y_1           rbp + P2D_TRIANGLE + RT_XY + 4
%define x_2           rbp + P2D_TRIANGLE + RT_XY + 8
%define y_2           rbp + P2D_TRIANGLE + RT_XY + 12
%define x_3           rbp + P2D_TRIANGLE + RT_XY + 16
%define y_3           rbp + P2D_TRIANGLE + RT_XY + 20
%define p_1           rbp + P2D_TRIANGLE + RT_ATTR0 + 0
%define p_2           rbp + P2D_TRIANGLE + RT_ATTR0 + 4
%define p_3           rbp + P2D_TRIANGLE + RT_ATTR0 + 8

%macro PZ_ENHANCED_VERTEX 4
        mov     ebx, [r14 + r12 + %1]
        movsxd  rcx, ebx
        lea     rcx, [rcx + rcx*2]
        shl     rcx, 2
        mov     rax, [pz_copy]
        mov     edx, [rax + rcx + 0]
        mov     [rdi + %2 + ERV_CAMERA_X], edx
        mov     edx, [rax + rcx + 4]
        mov     [rdi + %2 + ERV_CAMERA_Y], edx
        mov     edx, [rax + rcx + 8]
        mov     [rdi + %2 + ERV_CAMERA_Z], edx
        mov     eax, [rbp + P2D_TRIANGLE + RT_ATTR0 + %3]
        mov     [rdi + %2 + ERV_UV_8_8], eax
        xor     eax, eax
        cmp     dword [rbp + P2D_OUTCODES_READY], 0
        je      %%no_outcode
        mov     rdx, [rbp + P2D_OUTCODES]
        movzx   eax, byte [rdx + rbx]
%%no_outcode:
        mov     [rdi + %4], eax
%endmacro

section .text

; ---------------------------------------------------------------------------
global vk_draw_object
; void vk_draw_object(frame*, worker*, uint8_t* base, uint32_t objOff)
vk_draw_object:
        xor     r10d, r10d
        jmp     pz_entry

global vk_draw_object_trace
; test shim: void(frame*, worker*, uint8_t* base, uint32_t objOff, int32_t* rec)
vk_draw_object_trace:
        mov     r10, [rsp + 40]
pz_entry:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x38
        mov     rbp, rdx
        add     rbp, RW_SCRATCH + RWS_P2DRAW
        mov     [rbp + P2D_FRAME], rcx
        mov     [rbp + P2D_WORKER], rdx
        mov     [rbp + P2D_BASE], r8
        mov     eax, [rcx + RF_FLAGS]
        and     eax, VK_RENDER_FLAG_ENHANCED_ACTIVE
        mov     [pz_render_mode], eax
        mov     rax, [rcx + RF_TRACE_BUFFER]
        test    r10, r10
        cmovnz  rax, r10
        mov     [rbp + P2D_REC], rax
        lea     rax, [rbp + P2D_MATERIAL_RECORD]
        mov     [rbp + P2D_MATERIAL], rax
        mov     rax, [rbp + P2D_WORKER]
        lea     rax, [rax + RW_SCRATCH + RWS_SORT_ADDRS]
        mov     [rbp + P2D_SORT_ADDRS], rax

pz_common:
        mov     rax, [rbp + P2D_BASE]
        movsxd  rdx, r9d
        lea     r13, [rax + rdx]        ; r13 = real object ptr

        ; Point objects use copy-vert too, although their exact path only
        ; consumes wsp2d. Resolve it before dispatch for enhanced clipping.
        mov     rax, [rbp + P2D_BASE]
        mov     ebx, [r13 + 60]
        lea     rax, [rax + rbx]
        mov     [pz_copy], rax

        ; P2/P5 enhanced input gets true 3D normals derived from the indexed
        ; mesh. The legacy PHONG vectors only feed environment-map UVs.
        cmp     dword [rbp + P2D_VR_WORLD_LIGHTING_ENABLED], 0
        je      .p2_lighting_ready
        cmp     dword [r13], 0
        jne     .prepare_vr_world_normals
        mov     dword [rbp + P2D_VR_WORLD_LIGHTING_ENABLED], 0
        jmp     .p2_lighting_ready
.prepare_vr_world_normals:
        mov     rcx, [rbp + P2D_WORKER]
        mov     rdx, [rbp + P2D_BASE]
        mov     r8d, r9d
        call    vk_enhanced_prepare_vr_world_normals_v1
        test    eax, eax
        jnz     .p2_lighting_ready
        mov     rcx, [rbp + P2D_WORKER]
        call    vk_enhanced_vr_world_attribute_failure_v1
        mov     dword [rbp + P2D_VR_WORLD_LIGHTING_ENABLED], 0
.p2_lighting_ready:

        ; Camera-space positions are shared by the indexed face table. Build
        ; six-plane outcodes once per transformed vertex in worker-local
        ; scratch; this buffer is consumed before exact replay can reuse TXTR.
        mov     dword [rbp + P2D_OUTCODES_READY], 0
        mov     dword [rbp + P2D_INSTANCE_OUTCODE], 0
        cmp     dword [pz_render_mode], 0
        je      .outcodes_ready
        mov     rax, [rbp + P2D_WORKER]
        lea     r9, [rax + RW_SCRATCH + RWS_P2_OUTCODES]
        mov     [rbp + P2D_OUTCODES], r9
        mov     qword [rsp + 0x20], VK_ENHANCED_P2_OUTCODE_CAPACITY
        lea     rax, [rbp + P2D_INSTANCE_OUTCODE]
        mov     [rsp + 0x28], rax
        mov     rcx, [rbp + P2D_WORKER]
        mov     rdx, [pz_copy]
        mov     r8d, [r13 + 4]
        call    vk_enhanced_prepare_mesh_clip_outcodes_v1
        test    eax, eax
        jz      .outcodes_ready
        mov     dword [rbp + P2D_OUTCODES_READY], 1
.outcodes_ready:

        ; ---- project copy-vert(nov) -> wsp2d ----
        ; Keep the legacy projection for exact fallback eligibility and point
        ; coordinates. The enhanced triangles are clipped and projected again
        ; in the modern renderer.
        ; vk_persp(src, dst, count): rcx=copy-vert real, rdx=wsp2d real, r8d=nov
        mov     rax, [pz_base]
        mov     ebx, [r13 + 60]         ; copy-vert offset
        lea     rcx, [rax + rbx]
        mov     ebx, [r13 + 76]         ; wsp2d offset
        lea     rdx, [rax + rbx]
        mov     r8d, [r13 + 4]          ; nov
        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_PROJECTION
        call    vk_persp
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_PROJECTION

        ; ---- dispatch ----
        mov     eax, [r13 + 0]
        cmp     eax, 0
        je      pz_zpierniczkow
        cmp     eax, 1
        jne     .phong
        mov     dword [pz_mode], 1
        jmp     pz_walk
.phong:
        mov     dword [pz_mode], 0
        jmp     pz_walk

; ------------------------------------------------------------ type 0 --------
pz_zpierniczkow:
        mov     rax, [rbp + P2D_FRAME]
        mov     rdi, [rax + RF_BACKBUFFER]
        mov     esi, [r13 + 76]
        add     rsi, [pz_base]
        mov     ecx, [r13 + 4]          ; nov
        mov     al, 64                  ; colorPixla
        lea     r10, [rel pz_pom]
        xor     r12d, r12d
.pL:
        push    rcx
        mov     ebx, [rsi]
        mov     edx, [rsi + 4]
        cmp     dword [pz_render_mode], 0
        jne     .submit_enhanced_point
        cmp     ebx, 0
        jl      .skip
        cmp     ebx, 319
        jg      .skip
        cmp     edx, 0
        jl      .skip
        cmp     edx, 199
        jg      .skip
        mov     r11d, [r10 + rdx*4]
        add     r11d, ebx
        mov     byte [rdi + r11], al
        jmp     .skip
.submit_enhanced_point:
        movsxd  rax, r12d
        lea     rdx, [rax + rax*2]
        shl     rdx, 2                  ; vertex * 12
        mov     rax, [pz_copy]
        add     rdx, rax                ; camera-space XYZ
        mov     rcx, [rbp + P2D_WORKER]
        mov     r8, rsi                 ; projected screen XY (fallback)
        mov     r9d, 64
        sub     rsp, 0x28
        call    vk_enhanced_submit_point
        add     rsp, 0x28
.skip:
        pop     rcx
        add     rsi, 8
        inc     r12d
        dec     ecx
        jnz     .pL
        jmp     pz_end

; ----------------------------------------------- face walk (types 1/2) ------
pz_walk:
        ; resolve shared arena pointers
        mov     rax, [pz_base]
        mov     ebx, [r13 + 40]         ; aFaces
        lea     rsi, [rax + rbx]
        mov     [pz_aface], rsi
        mov     ebx, [r13 + 76]         ; wsp2d
        lea     rsi, [rax + rbx]
        mov     [pz_wsp], rsi
        mov     ebx, [r13 + 60]         ; copy-vert
        lea     rsi, [rax + rbx]
        mov     [pz_copy], rsi
        cmp     dword [pz_mode], 1
        jne     .ptex
        mov     ebx, [r13 + 44]         ; textures
        jmp     .ptab
.ptex:
        mov     ebx, [r13 + 64]         ; copy-wersory
.ptab:
        lea     rsi, [rax + rbx]
        mov     [pz_tex], rsi
        mov     ebx, [r13 + 80]         ; order
        lea     rsi, [rax + rbx]
        mov     [pz_order], rsi

        mov     eax, [r13 + 8]          ; nof
        mov     [pz_cnt], rax

        ; per-face painter's sort (BITSORT.PM Sort, called by DrawZielonyLudek
        ; for both texture and phong objects before walking the order table)
        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_SORT
        call    pz_sort
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_SORT

.face_loop:
        mov     rax, [pz_cnt]
        test    rax, rax
        jz      pz_end
        dec     qword [pz_cnt]

        ; face index from order table
        mov     r15, [pz_order]
        mov     ebx, [r15]              ; = face index
        mov     [rbp + P2D_CURRENT_FACE], ebx
        add     qword [pz_order], 4
        lea     edx, [rbx + rbx*2]      ; *3
        shl     edx, 2                  ; *12 byte offset into aFaces
        mov     r14, [pz_aface]
        mov     r12d, edx               ; keep face byte offset (callee-preserved r12)

        mov     byte [pz_skip], 0
        mov     dword [rbp + P2D_EXACT_FALLBACK], 1

        ; ---- vertex 0 ----
        mov     ebx, [r14 + r12]
        mov     [rbp + P2D_FACE_VERTEX_INDICES + 0], ebx
        mov     rcx, 0
        call    pz_vertex
        ; ---- vertex 1 ----
        mov     ebx, [r14 + r12 + 4]
        mov     [rbp + P2D_FACE_VERTEX_INDICES + 4], ebx
        mov     rcx, 1
        call    pz_vertex
        ; ---- vertex 2 ----
        mov     ebx, [r14 + r12 + 8]
        mov     [rbp + P2D_FACE_VERTEX_INDICES + 8], ebx
        mov     rcx, 2
        call    pz_vertex

        mov     al, [pz_skip]
        test    al, al
        jnz     .notdrawn

        ; ---- backface (isvisible); skip when visible==1 ----
        cmp     dword [pz_render_mode], 0
        jne     .enhanced_visibility
        call    pz_isvisible
        cmp     byte [pz_vis], 1
        je      .notdrawn
        jmp     .emit_triangle
.enhanced_visibility:
        ; The enhanced renderer is two-sided, but a failure fallback must
        ; reproduce the exact path's legacy 16-bit backface decision.
        call    pz_isvisible
        cmp     byte [pz_vis], 1
        jne     .emit_triangle
        mov     dword [rbp + P2D_EXACT_FALLBACK], 0

        ; ---- emit (record or tm_face) ----
.emit_triangle:
        mov     rdi, [pz_rec]
        test    rdi, rdi
        jz      .dotm
        mov     dword [rdi + 0], 1
        mov     ecx, [x_1]
        mov     [rdi + 4], ecx
        mov     ecx, [y_1]
        mov     [rdi + 8], ecx
        mov     ecx, [x_2]
        mov     [rdi + 12], ecx
        mov     ecx, [y_2]
        mov     [rdi + 16], ecx
        mov     ecx, [x_3]
        mov     [rdi + 20], ecx
        mov     ecx, [y_3]
        mov     [rdi + 24], ecx
        mov     ecx, [p_1]
        mov     [rdi + 28], ecx
        mov     ecx, [p_2]
        mov     [rdi + 32], ecx
        mov     ecx, [p_3]
        mov     [rdi + 36], ecx
        add     rdi, 40
        mov     [pz_rec], rdi
        jmp     .next
.dotm:
        ; Submit an immutable triangle and the per-object material to the
        ; shared exact scan converter.
        cmp     dword [pz_render_mode], 0
        jne     .do_enhanced
        mov     rcx, [rbp + P2D_WORKER]
        lea     rdx, [rbp + P2D_TRIANGLE]
        mov     r8, [rbp + P2D_MATERIAL]
        call    vk_tm_face
        jmp     .next
.do_enhanced:
        mov     eax, [rbp + P2D_EXACT_FALLBACK]
        mov     [rbp + P2D_TRIANGLE + RT_FLAGS], eax
        mov     eax, [rbp + P2D_TEXTURE_SLOT]
        mov     [rbp + P2D_TRIANGLE + RT_MATERIAL_INDEX], eax
        lea     rdi, [rbp + P2D_ENHANCED_INPUT]
        mov     dword [rdi + ERT_SIZE], ERT_V2_SIZE
        mov     dword [rdi + ERT_VERSION], ERT_V2_VERSION
        mov     dword [rdi + ERT_RESERVED], 0
        mov     dword [rdi + ERT_FLAGS], 0
        mov     dword [rdi + ERT_INSTANCE_OUTCODE], 0
        cmp     dword [rbp + P2D_OUTCODES_READY], 0
        je      .outcode_input_ready
        mov     dword [rdi + ERT_FLAGS], ERT_FLAG_CLIP_OUTCODES
        mov     eax, [rbp + P2D_INSTANCE_OUTCODE]
        mov     [rdi + ERT_INSTANCE_OUTCODE], eax
.outcode_input_ready:
        PZ_ENHANCED_VERTEX 0, ERT_VERTEX0, 0, ERT_OUTCODE0
        PZ_ENHANCED_VERTEX 4, ERT_VERTEX1, 4, ERT_OUTCODE1
        PZ_ENHANCED_VERTEX 8, ERT_VERTEX2, 8, ERT_OUTCODE2
        mov     rcx, [rbp + P2D_WORKER]
        lea     rdx, [rbp + P2D_TRIANGLE]
        mov     r8, [rbp + P2D_MATERIAL]
        lea     r9, [rbp + P2D_ENHANCED_INPUT]
        cmp     dword [rbp + P2D_VR_WORLD_LIGHTING_ENABLED], 0
        je      .submit_triangle_v3
        lea     r10, [rbp + P2D_VR_WORLD_LIGHTING_TRIANGLE]
        mov     dword [r10 + VRLT_SIZE], VRLT_BYTES
        mov     dword [r10 + VRLT_VERSION], VK_ENHANCED_VR_WORLD_LIGHTING_TRIANGLE_VERSION_1
        mov     eax, [rbp + P2D_FACE_VERTEX_INDICES + 0]
        mov     [r10 + VRLT_VERTEX_INDEX + 0], eax
        mov     eax, [rbp + P2D_FACE_VERTEX_INDICES + 4]
        mov     [r10 + VRLT_VERTEX_INDEX + 4], eax
        mov     eax, [rbp + P2D_FACE_VERTEX_INDICES + 8]
        mov     [r10 + VRLT_VERTEX_INDEX + 8], eax
        mov     dword [r10 + VRLT_RESERVED], 0
        mov     rax, [rbp + P2D_INSTANCE_ID]
        mov     [r10 + VRLT_INSTANCE_ID], rax
        mov     rdx, rax
        shl     rdx, 32
        mov     eax, [rbp + P2D_CURRENT_FACE]
        inc     eax
        or      rdx, rax
        mov     [r10 + VRLT_PRIMITIVE_ID], rdx
        mov     qword [r10 + VRLT_GEOMETRY_REVISION], 1
        mov     [rsp + 0x20], r10
        mov     rcx, [rbp + P2D_WORKER]
        lea     rdx, [rbp + P2D_TRIANGLE]
        mov     r8, [rbp + P2D_MATERIAL]
        lea     r9, [rbp + P2D_ENHANCED_INPUT]
        call    vk_enhanced_submit_vr_world_lighting_triangle_v1
        jmp     .submitted
.submit_triangle_v3:
        call    vk_enhanced_submit_triangle_v3
.submitted:
        jmp     .next
.notdrawn:
        mov     rdi, [pz_rec]
        test    rdi, rdi
        jz      .next
        mov     dword [rdi + 0], 0
        mov     dword [rdi + 4], 0
        mov     dword [rdi + 8], 0
        mov     dword [rdi + 12], 0
        mov     dword [rdi + 16], 0
        mov     dword [rdi + 20], 0
        mov     dword [rdi + 24], 0
        mov     dword [rdi + 28], 0
        mov     dword [rdi + 32], 0
        mov     dword [rdi + 36], 0
        add     rdi, 40
        mov     [pz_rec], rdi
.next:
        jmp     .face_loop

; ------------------------------------------------- per-face painter sort ----
; Faithful port of BITSORT.PM Sort (DrawZielonyLudek calls it for texture and
; phong objects alike): per face,
;   sumz16 = lo16(z1>>4)+lo16(z2>>4)+lo16(z3>>4) + 15000 (SortAdd), z from
;   copy-vert[face*12+8]; pack (faceIdx<<16)|sumz16 into the order table
;   (+80); radix sort DESCENDING by sumz16 (4 x 4-bit passes, buckets gathered
;   15..0 = far->near); then NaGut (shr eax,16 in place) leaves plain face
;   indices far->near. Uses Demo's shared addr_tab/sort_mem scratch, so
;   prep_sort must have run at part init (P2.AS^ calls SortMem likewise).
%macro PZ_SORT_PASS 1
        lea     rdi, [rbp + P2D_BUCKET_COUNTS]
        xor     eax, eax
        mov     ecx, VOODKA_SORT_BUCKET_COUNT
        rep stosd
        mov     rsi, [rbp + P2D_ORDER]
        mov     ecx, [r13 + 8]          ; nof
        lea     r14, [rbp + P2D_BUCKET_COUNTS]
        mov     r15, [rbp + P2D_SORT_ADDRS]
%%scatter:
        lodsd
        mov     ebx, eax
        shr     ebx, %1
        and     ebx, VOODKA_SORT_BUCKET_MASK
        mov     edx, [r14 + rbx*4]
        inc     dword [r14 + rbx*4]
        mov     rdi, [r15 + rbx*8]
        mov     [rdi + rdx*4], eax
        dec     ecx
        jnz     %%scatter
        ; gather buckets 15..0 back into the order table (descending keys)
        mov     rdi, [rbp + P2D_ORDER]
        mov     r12d, VOODKA_SORT_BUCKET_MASK
%%gather:
        lea     rax, [rbp + P2D_BUCKET_COUNTS]
        mov     ecx, [rax + r12*4]
        or      ecx, ecx
        jz      %%gnext
        mov     rax, [rbp + P2D_SORT_ADDRS]
        mov     rsi, [rax + r12*8]
        rep movsd
%%gnext:
        dec     r12d
        jns     %%gather
%endmacro

pz_sort:
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r14
        push    r15

        ; ---- SumZ packing (BITSORT SumZ): entry = (i<<16) | sumz16 ----
        mov     rsi, [pz_aface]         ; faces
        mov     rdx, [pz_copy]          ; copy-vert
        mov     rdi, [pz_order]         ; order/sumZ buffer (+80)
        mov     ecx, [r13 + 8]          ; nof
        xor     ebx, ebx
.sumz:
        mov     eax, [rsi]              ; face[0]
        lea     eax, [eax*2 + eax]
        mov     r8d, [rdx + rax*4 + 8]
        sar     r8d, 4
        mov     bx, r8w                 ; low16(z1>>4)
        mov     eax, [rsi + 4]          ; face[1]
        lea     eax, [eax*2 + eax]
        mov     r8d, [rdx + rax*4 + 8]
        sar     r8d, 4
        add     bx, r8w
        mov     eax, [rsi + 8]          ; face[2]
        lea     eax, [eax*2 + eax]
        mov     r8d, [rdx + rax*4 + 8]
        sar     r8d, 4
        add     bx, r8w
        add     bx, 15000               ; SortAdd
        mov     [rdi], ebx
        add     rdi, 4
        add     rsi, 12
        add     ebx, 010000h            ; next face index in the high word
        dec     ecx
        jnz     .sumz

        PZ_SORT_PASS 0
        PZ_SORT_PASS 4
        PZ_SORT_PASS 8
        PZ_SORT_PASS 12

        ; ---- NaGut: plain face indices far->near ----
        mov     rsi, [rbp + P2D_ORDER]
        mov     rdi, rsi
        mov     ecx, [r13 + 8]
.nagut:
        lodsd
        shr     eax, 16
        stosd
        dec     ecx
        jnz     .nagut

        pop     r15
        pop     r14
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        ret

; ------------------------------------------------- single vertex ------------
; in: ebx = vertex index, rcx = slot (0/1/2), pz_wsp/pz_tex/pz_copy set.
; Sets the matching x_?/y_? from wsp2d[v*8], p_? from texel table,
; z-clips copy-vert[v*12+8] < 1 -> sets pz_skip.
;
; NOTE: txtr.asm's globals are NOT uniformly laid out (x_1,x_s,y_1,p_1,
; x_2,y_2,p_2,x_3,y_3,p_3), so each slot uses explicit label targets.
pz_vertex:
        push    rbx
        push    rsi
        push    rdi
        push    r8
        push    r9
        push    rcx
        cmp     rcx, 1
        je      .v1
        cmp     rcx, 2
        je      .v2
        lea     rsi, [rbp + P2D_TRIANGLE + RT_XY + 0]
        lea     rdi, [rbp + P2D_TRIANGLE + RT_XY + 4]
        lea     r8, [rbp + P2D_TRIANGLE + RT_ATTR0 + 0]
        jmp     .have
.v1:
        lea     rsi, [rbp + P2D_TRIANGLE + RT_XY + 8]
        lea     rdi, [rbp + P2D_TRIANGLE + RT_XY + 12]
        lea     r8, [rbp + P2D_TRIANGLE + RT_ATTR0 + 4]
        jmp     .have
.v2:
        lea     rsi, [rbp + P2D_TRIANGLE + RT_XY + 16]
        lea     rdi, [rbp + P2D_TRIANGLE + RT_XY + 20]
        lea     r8, [rbp + P2D_TRIANGLE + RT_ATTR0 + 8]
.have:
        ; x,y from wsp2d[v*8]
        mov     r9, [pz_wsp]
        movsxd  rcx, ebx
        lea     rcx, [rcx*8]            ; v*8 bytes
        mov     eax, [r9 + rcx]
        mov     [rsi], eax
        mov     eax, [r9 + rcx + 4]
        mov     [rdi], eax

        ; ---- texel ----
        mov     r9, [pz_tex]
        cmp     dword [pz_mode], 1
        je      .tex_t
        ; phong: stride 12, /2+128; each <<8 kept as 16-bit (mov w [p],cx)
        movsxd  rcx, ebx
        lea     rcx, [rcx + rcx*2]      ; v*3
        shl     rcx, 2                  ; v*12
        mov     eax, [r9 + rcx]
        sar     eax, 1
        add     eax, 128
        shl     eax, 8
        movzx   edx, ax                 ; low word (u)
        mov     eax, [r9 + rcx + 4]
        sar     eax, 1
        add     eax, 128
        shl     eax, 8
        and     eax, 0xffff
        shl     eax, 16
        or      edx, eax
        mov     [r8], edx
        jmp     .zclip
.tex_t:
        ; texture: stride 8, shl8; each component 16-bit
        movsxd  rcx, ebx
        lea     rcx, [rcx*2]            ; v*2
        shl     rcx, 2                  ; v*8
        mov     eax, [r9 + rcx]
        shl     eax, 8
        movzx   edx, ax                 ; low word (u)
        mov     eax, [r9 + rcx + 4]
        shl     eax, 8
        and     eax, 0xffff
        shl     eax, 16
        or      edx, eax
        mov     [r8], edx
.zclip:
        mov     r9, [pz_copy]
        movsxd  rcx, ebx
        lea     rcx, [rcx + rcx*2]
        shl     rcx, 2                  ; v*12
        mov     eax, [r9 + rcx + 8]     ; z
        cmp     eax, 1
        jge     .keep
        cmp     dword [pz_render_mode], 0
        jne     .enhanced_near_clip
        mov     byte [pz_skip], 1
        jmp     .keep
.enhanced_near_clip:
        mov     dword [rbp + P2D_EXACT_FALLBACK], 0
.keep:
        pop     rcx
        pop     r9
        pop     r8
        pop     rdi
        pop     rsi
        pop     rbx
        ret

; --------------------------------------------------------- backface ----------
; 16-bit isvisible: reads x_1..y_3 (word), sets pz_vis=1 when not culled.
pz_isvisible:
        push    rbx
        push    rcx
        mov     byte [pz_vis], 0
        mov     ax, word [y_2]
        sub     ax, word [y_1]
        mov     bx, word [x_3]
        sub     bx, word [x_1]
        imul    ax, bx
        mov     cx, ax
        mov     ax, word [y_3]
        sub     ax, word [y_1]
        mov     bx, word [x_2]
        sub     bx, word [x_1]
        imul    ax, bx
        sub     cx, ax
        neg     cx
        js      .novis
        mov     byte [pz_vis], 1
.novis:
        pop     rcx
        pop     rbx
        ret

pz_end:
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

section .data align=16
pz_pom:
%assign t 0
%rep 200
        dd t
        %assign t t+320
%endrep

section .note.GNU-stack noalloc noexec nowrite progbits
