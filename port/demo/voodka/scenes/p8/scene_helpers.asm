section .text

%include "software_sprite_compositor.inc"

extern vk_enhanced_begin_projected_scene_frame_v1
extern vk_enhanced_submit_projected_triangle_v1
extern vk_enhanced_begin_scene_input_frame_v1
extern vk_enhanced_submit_camera_triangle_v1
extern vk_enhanced_submit_camera_triangle_v2
extern vk_enhanced_transform_scene_vertices_v1
extern vk_enhanced_end_frame

section .rdata align=8
p8_inv256: dq 0.00390625

section .text

; ===================== prepare ================================================
prepare:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        sub     rsp, 0x20
        ; con1 (40*3): double each word
        mov     eax, [rel con_a8]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 40*3
.pr_lo1:
        lodsw
        add     ax, ax
        stosw
        loop    .pr_lo1
        ; c2 (48*3)
        mov     eax, [rel con_a8]
        add     eax, 40*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 48*3
.pr_lo2:
        lodsw
        add     ax, 40
        add     ax, ax
        stosw
        loop    .pr_lo2
        ; c3..c5 (224+256+256)*3
        mov     eax, [rel con_a8]
        add     eax, (40+48)*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, (224+256+256)*3
.pr_lo3:
        lodsw
        add     ax, ax
        stosw
        loop    .pr_lo3
        ; c6 (40*3)
        mov     eax, [rel con_a8]
        add     eax, (40+48+224+256+256)*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 40*3
.pr_lo4:
        lodsw
        add     ax, 40+33+114+128+128
        add     ax, ax
        stosw
        loop    .pr_lo4
        ; s6 (module static): 40 verts, y -= 1620
        lea     rsi, [rel s6]
        mov     rdi, rsi
        mov     ecx, 40
.as:
        movsw
        lodsw
        sub     ax, 1620
        stosw
        movsw
        loop    .as
        add     rsp, 0x20
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ===================== co_prepare ============================================
co_prepare:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        sub     rsp, 0x20
        ; c3 (224*3)
        mov     eax, [rel con_a8]
        add     eax, (40+48)*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 224*3
.copr_lo1:
        lodsw
        add     ax, (40+33)*2
        stosw
        loop    .copr_lo1
        ; c4 (256*3)
        mov     eax, [rel con_a8]
        add     eax, (40+48+224)*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 256*3
.copr_lo2:
        lodsw
        add     ax, (40+33+114)*2
        stosw
        loop    .copr_lo2
        ; c5 (256*3)
        mov     eax, [rel con_a8]
        add     eax, (40+48+224+256)*6
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        mov     rdi, rax
        mov     ecx, 256*3
.copr_lo3:
        lodsw
        add     ax, (40+33+114+128)*2
        stosw
        loop    .copr_lo3
        ; s3 (module static): 114 verts, y -= 640
        lea     rsi, [rel s3]
        mov     rdi, rsi
        mov     ecx, 114
.copr_lo4:
        movsw
        lodsw
        add     ax, -640
        stosw
        movsw
        loop    .copr_lo4
        add     rsp, 0x20
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ===================== make_pts ==============================================
make_pts:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        sub     rsp, 0x20
        ; con1 (all faces, arena) ; pts_tab
        mov     eax, [rel con_a8]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
        lea     rdi, [rel pts_tab]
        mov     bx, 3
        mov     ecx, f_len
.calc_pts:
        movzx   ebp, word [rsi]
        lea     r12d, [ebp*2+ebp]
        lea     r13, [rel shape]
        mov     ax, word [r13+r12]
        movzx   ebp, word [rsi+2]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r13+r12]
        movzx   ebp, word [rsi+4]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r13+r12]
        cwd
        idiv    bx
        stosw
        movzx   ebp, word [rsi]
        lea     r12d, [ebp*2+ebp]
        mov     ax, word [r13+r12+2]
        movzx   ebp, word [rsi+2]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r13+r12+2]
        movzx   ebp, word [rsi+4]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r13+r12+2]
        cwd
        idiv    bx
        stosw
        movzx   ebp, word [rsi]
        lea     r12d, [ebp*2+ebp]
        mov     ax, word [r13+r12+4]
        movzx   ebp, word [rsi+2]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r13+r12+4]
        movzx   ebp, word [rsi+4]
        lea     r12d, [ebp*2+ebp]
        add     ax, word [r13+r12+4]
        cwd
        idiv    bx
        stosw
        add     rsi, 6
        dec     ecx
        jnz     .calc_pts
        ; pts_src = pts_tab + ((40+48)*6)
        lea     rsi, [rel pts_tab+((40+48)*6)]
        lea     rdi, [rel pts_src]
        mov     ecx, (224+256+256)*3
        rep movsw
        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ===================== bit_sort ==============================================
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

; ===================== show ==================================================
; Iterates sorted faces into the worker's triangle/material records, then calls
; the serial fixed-point rasterizer with that worker's private edge-walk state.
show:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x28

        mov     rbp, rdx
        add     rbp, RW_SCRATCH + RWS_P8
        mov     [rbp + P8_FRAME], rcx
        mov     [rbp + P8_WORKER], rdx
        cmp     dword [rel ile], 0
        je      .zexit

        lea     r10, [rel camera_transform_request]
        mov     dword [r10 + EST_SIZE], EST_V1_SIZE
        mov     dword [r10 + EST_VERSION], EST_V1_VERSION
        mov     dword [r10 + EST_SCENE_ID], VK_RENDER_SCENE_P8
        mov     dword [r10 + EST_VERTEX_COUNT], p_len
        mov     dword [r10 + EST_SOURCE_STRIDE], 6
        mov     dword [r10 + EST_FLAGS], EST_FLAG_NORMAL_UV0
        lea     rax, [rel shape]
        mov     [r10 + EST_SOURCE_POSITIONS], rax
        lea     rax, [rel camera_xyz_double]
        mov     [r10 + EST_CAMERA_POSITIONS], rax
        mov     eax, [rel n_vert_a]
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
        mov     [rbp + P8_FLOAT_TRANSFORM], eax

        mov     rax, [rbp + P8_FRAME]
        mov     rdx, [rax + RF_BACKBUFFER]
        mov     [rax + RF_CURRENT_TARGET], rdx
        and     dword [rax + RF_FLAGS], ~VK_RENDER_FLAG_ENHANCED_ACTIVE
        lea     r10, [rbp + P8_CAMERA_PROFILE]
        mov     dword [r10 + ECP_SIZE], ECP_V1_SIZE
        mov     dword [r10 + ECP_VERSION], ECP_V1_VERSION
        mov     dword [r10 + ECP_SCENE_ID], VK_RENDER_SCENE_P8
        mov     dword [r10 + ECP_FLAGS], 0
        mov     eax, -(zoom+32)
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_FOCAL_X], xmm0
        mov     eax, zoom
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_FOCAL_Y], xmm0
        mov     eax, 160
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_CENTER_X], xmm0
        mov     eax, 100
        cvtsi2sd xmm0, eax
        movsd   [r10 + ECP_CENTER_Y], xmm0
        mov     eax, -1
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
        mov     rcx, [rbp + P8_FRAME]
        mov     rdx, [rbp + P8_WORKER]
        mov     r8, r10
        call    vk_enhanced_begin_scene_input_frame_v1
        mov     [rbp + P8_INPUT_MODE], eax
        test    eax, eax
        jz      .enhanced_begin_done
        mov     rax, [rbp + P8_FRAME]
        or      dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
.enhanced_begin_done:
        mov     dword [rbp + P8_MATERIAL + RM_KIND], 0
        ; con base in r13 (arena)
        mov     eax, [rel con_a8]
        add     rax, qword [rel Code32_addr]
        mov     r13, rax
        ; rsi = draw_tab (arena)
        mov     eax, [rel draw_a8]
        add     rax, qword [rel Code32_addr]
        mov     rsi, rax
.lop:
        push    rsi
        mov     dword [rbp + P8_NORMAL_UV_MODE], 0
        movzx   eax, word [rsi]
        mov     ebx, 6
        xor     edx, edx
        div     ebx
        shl     eax, 3
        ; con3[eax] : map idx (dd), col (+4, w), vis (+6), phong (+7)
        lea     rbx, [rel con3]
        mov     eax, [rbx+rax]            ; map index 0/1
        mov     [rbp + P8_MATERIAL + RM_KIND], eax
        lea     rdx, [rel map1_sel]
        movzx   eax, word [rdx + rax*2]
        lea     rbx, [rel sel_base_table]
        and     eax, 0x1ff
        mov     r14, [rbx + rax*8]        ; texture base (fs)
        mov     [rbp + P8_MATERIAL + RM_TEXTURE0], r14
        mov     r15d, [rel rcalc_a8]
        add     r15, qword [rel Code32_addr]   ; rcalc arena base
        lea     r11, [rel pkt]            ; pkt module base
        movzx   edi, word [rsi]           ; face index (byte offset into con)
.als:
        ; vis/phong from con3 once more (idempotent per record)
        movzx   eax, word [rsi]
        mov     ebx, 6
        xor     edx, edx
        div     ebx
        shl     eax, 3
        lea     rbx, [rel con3]
        movzx   edx, word [rbx+rax+4]      ; dx = {byte5=plane flag, byte4=color lo}
        mov     [rbp + P8_MATERIAL + RM_COLOR_OFFSET], edx
        movzx   ecx, byte [rbx+rax+6]
        mov     r9, rcx                    ; vis (cull gate, P8.ASM:1406)
        movzx   r10d, byte [rbx+rax+7]     ; phong (P8.ASM:1407)
        or      dh, dh                     ; plane flag = con3 byte[5] (P8.ASM:1411)
        jz      .no_plane
        ; ---- plane (sw object, map via pkt) ----
        movzx   ebx, word [r13+rdi]
        movsx   eax, word [r15 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 0], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 4], eax
        sub     ebx, 40*2
        mov     eax, dword [r11 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 0], eax
        movzx   ebx, word [r13+rdi+2]
        movsx   eax, word [r15 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 8], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 12], eax
        sub     ebx, 40*2
        mov     eax, dword [r11 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 4], eax
        movzx   ebx, word [r13+rdi+4]
        movsx   eax, word [r15 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 16], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 20], eax
        sub     ebx, 40*2
        mov     eax, dword [r11 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 8], eax
        jmp     .drawing
.no_plane:
        or      r10b, r10b
        jz      .nshading
        mov     dword [rbp + P8_NORMAL_UV_MODE], 1
        ; ---- phong shading (ob object, n_rot) ----
        mov     eax, [rel n_rot_a]
        add     rax, qword [rel Code32_addr]
        mov     r10, rax
        movzx   ebx, word [r13+rdi]
        movsx   eax, word [r15 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 0], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 4], eax
        sub     ebx, (40+33)*2
        movzx   eax, word [r10 + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 0], ax
        movzx   eax, word [r10 + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 2], ax
        movzx   ebx, word [r13+rdi+2]
        movsx   eax, word [r15 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 8], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 12], eax
        sub     ebx, (40+33)*2
        movzx   eax, word [r10 + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 4], ax
        movzx   eax, word [r10 + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 6], ax
        movzx   ebx, word [r13+rdi+4]
        movsx   eax, word [r15 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 16], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 20], eax
        sub     ebx, (40+33)*2
        movzx   eax, word [r10 + rbx*2]
        add     ax, 128
        shl     ax, 8
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 8], ax
        movzx   eax, word [r10 + rbx*2 + 2]
        add     ax, 108
        shl     ax, 8
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 10], ax
        jmp     .drawing
.nshading:
        ; flat shading (con2 + pos)
        movzx   ebx, word [r13+rdi]
        movsx   eax, word [r15 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 0], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 4], eax
        lea     r10, [rel con2]
movzx   ebx, word [r10 + rdi]
        lea     r11, [rel pos]
mov     eax, dword [r11 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 0], eax
        movzx   ebx, word [r13+rdi+2]
        movsx   eax, word [r15 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 8], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 12], eax
        lea     r10, [rel con2]
movzx   ebx, word [r10 + rdi+2]
        lea     r11, [rel pos]
mov     eax, dword [r11 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 4], eax
        movzx   ebx, word [r13+rdi+4]
        movsx   eax, word [r15 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 16], eax
        movsx   eax, word [r15 + rbx*2 + 2]
        mov     [rbp + P8_TRIANGLE + RT_XY + 20], eax
        lea     r10, [rel con2]
movzx   ebx, word [r10 + rdi+4]
        lea     r11, [rel pos]
mov     eax, dword [r11 + rbx*2]
        mov     [rbp + P8_TRIANGLE + RT_ATTR0 + 8], eax
.drawing:
        mov     eax, [rbp + P8_MATERIAL + RM_KIND]
        mov     [rbp + P8_TRIANGLE + RT_MATERIAL_INDEX], eax
        or      r9b, r9b
        jz      .draw
        ; backface cull (w x_1..y_3, 16-bit math)
        mov     ax, word [rbp + P8_TRIANGLE + RT_XY + 0]
        sub     ax, word [rbp + P8_TRIANGLE + RT_XY + 8]
        mov     bx, word [rbp + P8_TRIANGLE + RT_XY + 20]
        sub     bx, word [rbp + P8_TRIANGLE + RT_XY + 12]
        imul    bx, ax
        mov     ax, word [rbp + P8_TRIANGLE + RT_XY + 8]
        sub     ax, word [rbp + P8_TRIANGLE + RT_XY + 16]
        mov     cx, word [rbp + P8_TRIANGLE + RT_XY + 12]
        sub     cx, word [rbp + P8_TRIANGLE + RT_XY + 4]
        imul    cx, ax
        sub     bx, cx
        jle     .hide
.draw:
        mov     rax, [rbp + P8_FRAME]
        test    dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
        jz      .exact_draw
        mov     dword [rbp + P8_TRIANGLE + RT_FLAGS], 1
        cmp     dword [rbp + P8_INPUT_MODE], 2
        je      .camera_draw
        mov     rcx, [rbp + P8_WORKER]
        lea     rdx, [rbp + P8_TRIANGLE]
        lea     r8, [rbp + P8_MATERIAL]
        sub     rsp, 0x28
        call    vk_enhanced_submit_projected_triangle_v1
        add     rsp, 0x28
        jmp     .hide
.camera_draw:
        cmp     dword [rbp + P8_FLOAT_TRANSFORM], 1
        je      .camera_draw_v2
        lea     r9, [rbp + P8_CAMERA_INPUT]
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
        mov     eax, [rbp + P8_TRIANGLE + RT_ATTR0 + 0]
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
        mov     eax, [rbp + P8_TRIANGLE + RT_ATTR0 + 4]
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
        mov     eax, [rbp + P8_TRIANGLE + RT_ATTR0 + 8]
        mov     [r9 + ECT_VERTEX2 + ECV_UV0_8_8], eax
        mov     dword [r9 + ECT_VERTEX2 + ECV_UV1_8_8], 0

        mov     rcx, [rbp + P8_WORKER]
        lea     rdx, [rbp + P8_TRIANGLE]
        lea     r8, [rbp + P8_MATERIAL]
        sub     rsp, 0x28
        call    vk_enhanced_submit_camera_triangle_v1
        add     rsp, 0x28
        jmp     .hide
.camera_draw_v2:
        lea     r10, [rbp + P8_TRIANGLE]
        lea     r9, [rbp + P8_CAMERA_INPUT]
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
        cmp     dword [rbp + P8_NORMAL_UV_MODE], 1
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
        mulsd   xmm0, [rel p8_inv256]
        movsd   [r9 + ECT2_VERTEX0 + ECV2_UV0_U], xmm0
        movzx   eax, word [r10 + RT_ATTR0 + 2]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p8_inv256]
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
        cmp     dword [rbp + P8_NORMAL_UV_MODE], 1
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
        mulsd   xmm0, [rel p8_inv256]
        movsd   [r9 + ECT2_VERTEX1 + ECV2_UV0_U], xmm0
        movzx   eax, word [r10 + RT_ATTR0 + 6]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p8_inv256]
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
        cmp     dword [rbp + P8_NORMAL_UV_MODE], 1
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
        mulsd   xmm0, [rel p8_inv256]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV0_U], xmm0
        movzx   eax, word [r10 + RT_ATTR0 + 10]
        cvtsi2sd xmm0, eax
        mulsd   xmm0, [rel p8_inv256]
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV0_V], xmm0
.camera_uv1_zero_2:
        pxor    xmm0, xmm0
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV1_U], xmm0
        movsd   [r9 + ECT2_VERTEX2 + ECV2_UV1_V], xmm0

        mov     rcx, [rbp + P8_WORKER]
        mov     rdx, r10
        lea     r8, [rbp + P8_MATERIAL]
        sub     rsp, 0x28
        call    vk_enhanced_submit_camera_triangle_v2
        add     rsp, 0x28
        jmp     .hide
.exact_draw:
        sub     rsp, 0x28
        call    face
        add     rsp, 0x28
.hide:
        pop     rsi
        add     rsi, 4
        dec     dword [rel ile]
        jne     .lop
.zexit:
        mov     rax, [rbp + P8_FRAME]
        test    dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
        jz      .enhanced_end_done
        mov     rcx, [rbp + P8_FRAME]
        mov     rdx, [rbp + P8_WORKER]
        sub     rsp, 0x20
        call    vk_enhanced_end_frame
        add     rsp, 0x20
        mov     rax, [rbp + P8_FRAME]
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

; ===================== face ==================================================
; Textured triangle rasterizer. Triangle/material records and the frame target
; come from the worker context. Uses bp (16-bit) as span counter, si = texel step (16.16),
; di = screen offset, cx = col like the original TASM.
; Texture and destination pointers are resolved once for each face.
face:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        sub     rsp, 0x20
        mov     rax, [rbp + P8_FRAME]
        mov     r12, [rax + RF_CURRENT_TARGET]
        mov     r13, [rbp + P8_MATERIAL + RM_TEXTURE0]
        VK_SCANLINE_SORT3_Y_V1 1, \
            [rbp + P8_TRIANGLE + RT_XY + 0], [rbp + P8_TRIANGLE + RT_XY + 4], \
            [rbp + P8_TRIANGLE + RT_ATTR0 + 0], [rbp + P8_TRIANGLE + RT_ATTR0 + 0], \
            [rbp + P8_TRIANGLE + RT_XY + 8], [rbp + P8_TRIANGLE + RT_XY + 12], \
            [rbp + P8_TRIANGLE + RT_ATTR0 + 4], [rbp + P8_TRIANGLE + RT_ATTR0 + 4], \
            [rbp + P8_TRIANGLE + RT_XY + 16], [rbp + P8_TRIANGLE + RT_XY + 20], \
            [rbp + P8_TRIANGLE + RT_ATTR0 + 8], [rbp + P8_TRIANGLE + RT_ATTR0 + 8]
        cmp     word [rbp + P8_TRIANGLE + RT_XY + 4], y2_max-1
        jge     .sk
        cmp     word [rbp + P8_TRIANGLE + RT_XY + 20], y2_min
        jl      .sk
        VK_SCANLINE_EDGE_SETUP_V1 1, \
            rbp + P8_TRIANGLE + RT_XY + 0, rbp + P8_TRIANGLE + RT_XY + 4, \
            rbp + P8_TRIANGLE + RT_ATTR0 + 0, rbp + P8_TRIANGLE + RT_ATTR0 + 0, \
            rbp + P8_TRIANGLE + RT_XY + 8, rbp + P8_TRIANGLE + RT_XY + 12, \
            rbp + P8_TRIANGLE + RT_ATTR0 + 4, rbp + P8_TRIANGLE + RT_ATTR0 + 4, \
            rbp + P8_TRIANGLE + RT_XY + 16, rbp + P8_TRIANGLE + RT_XY + 20, \
            rbp + P8_TRIANGLE + RT_ATTR0 + 8, rbp + P8_TRIANGLE + RT_ATTR0 + 8, \
            rbp + P8_DY1, rbp + P8_DY2, rbp + P8_DY3, rbp + P8_DX1, rbp + P8_DX2, \
            rbp + P8_PD1, rbp + P8_PD2, rbp + P8_PD1, rbp + P8_PD2, \
            rbp + P8_POM, rbp + P8_XS, rbp + P8_MEM, rbp + P8_MEM
        mov     eax, [rbp + P8_TRIANGLE + RT_XY + 4]
        imul    eax, 320
        mov     [rbp + P8_TRIANGLE + RT_XY + 4], eax
        mov     eax, [rbp + P8_TRIANGLE + RT_XY + 12]
        imul    eax, 320
        mov     [rbp + P8_TRIANGLE + RT_XY + 12], eax
        mov     ax, word [rbp + P8_TRIANGLE + RT_ATTR0 + 0]
        xchg    word [rbp + P8_TRIANGLE + RT_ATTR0 + 2], ax
        mov     word [rbp + P8_TRIANGLE + RT_ATTR0 + 0], ax
        cmp     dword [rbp + P8_TRIANGLE + RT_XY + 20], y2_max-1
        jl      .no_da
        sub     dword [rbp + P8_TRIANGLE + RT_XY + 20], y2_max-1
        mov     eax, [rbp + P8_TRIANGLE + RT_XY + 20]
        sub     [rbp + P8_DY3], eax
.no_da:
        xor     ebx, ebx
        mov     bx, word [rbp + P8_TRIANGLE + RT_XY + 8]
        sub     bx, word [rbp + P8_POM]
        jnz     .okay
        inc     bx
.okay:
        jg      .norm
        neg     bx
        VK_SCANLINE_PACKED_UV_STEP_V1 \
            word [rbp + P8_MEM], word [rbp + P8_MEM + 2], \
            word [rbp + P8_TRIANGLE + RT_ATTR0 + 4], \
            word [rbp + P8_TRIANGLE + RT_ATTR0 + 6], ebx, si, esi
        mov     cx, word [rbp + P8_MATERIAL + RM_COLOR_OFFSET]
.draw_1:
        mov     ebx, [rbp + P8_TRIANGLE + RT_XY + 4]
        cmp     [rbp + P8_TRIANGLE + RT_XY + 12], ebx
        jne     .no_1
        mov     eax, [rbp + P8_TRIANGLE + RT_XY + 16]
        sub     eax, [rbp + P8_TRIANGLE + RT_XY + 8]
        shl     eax, 16
        cdq
        idiv    dword [rbp + P8_DY2]
        mov     [rbp + P8_DX1], eax
.no_1:
        cmp     ebx, y2_min*320
        jl      .go_1
        movsx   edi, word [rbp + P8_TRIANGLE + RT_XY + 2]
        movsx   r14d, word [rbp + P8_XS + 2]
        cmp     edi, x2_max
        jge     .go_1
        cmp     r14d, x2_min
        jl      .go_1
        mov     edx, dword [rbp + P8_TRIANGLE + RT_ATTR0 + 0]
        cmp     r14d, x2_max-1
        jl      .no_c3
.add_2:
        add     edx, esi
        dec     r14d
        cmp     r14d, x2_max-1
        jg      .add_2
.no_c3:
        cmp     edi, x2_min
        jge     .no_c4
        mov     edi, x2_min
.no_c4:
        sub     r14d, edi
        jl      .go_1
        add     edi, r14d
        add     edi, [rbp + P8_TRIANGLE + RT_XY + 4]
        inc     r14d
.fo_1:
        mov     bl, dh
        shld    ebx, edx, 8
        movzx   rbx, bx
        mov     al, [r13 + rbx]
        add     al, cl
        mov     r15d, edi
        mov     [r12 + r15], al
        dec     edi
        add     edx, esi
        dec     r14d
        jnz     .fo_1
.go_1:
        mov     eax, [rbp + P8_DX1]
        add     [rbp + P8_TRIANGLE + RT_XY + 0], eax
        mov     eax, [rbp + P8_DX2]
        add     [rbp + P8_XS], eax
        mov     ax, word [rbp + P8_PD2]
        add     word [rbp + P8_TRIANGLE + RT_ATTR0 + 0], ax
        mov     ax, word [rbp + P8_PD1]
        add     word [rbp + P8_TRIANGLE + RT_ATTR0 + 2], ax
        add     dword [rbp + P8_TRIANGLE + RT_XY + 4], 320
        dec     dword [rbp + P8_DY3]
        jne     .draw_1
.sk:
        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret
.norm:
        VK_SCANLINE_PACKED_UV_STEP_V1 \
            word [rbp + P8_MEM], word [rbp + P8_MEM + 2], \
            word [rbp + P8_TRIANGLE + RT_ATTR0 + 4], \
            word [rbp + P8_TRIANGLE + RT_ATTR0 + 6], ebx, si, esi
        mov     cx, word [rbp + P8_MATERIAL + RM_COLOR_OFFSET]
.draw_2:
        mov     ebx, [rbp + P8_TRIANGLE + RT_XY + 4]
        cmp     [rbp + P8_TRIANGLE + RT_XY + 12], ebx
        jne     .no_2
        mov     eax, [rbp + P8_TRIANGLE + RT_XY + 16]
        sub     eax, [rbp + P8_TRIANGLE + RT_XY + 8]
        shl     eax, 16
        cdq
        idiv    dword [rbp + P8_DY2]
        mov     [rbp + P8_DX1], eax
.no_2:
        cmp     ebx, y2_min*320
        jl      .go_2
        movsx   edi, word [rbp + P8_XS + 2]
        movsx   r14d, word [rbp + P8_TRIANGLE + RT_XY + 2]
        cmp     edi, x2_max
        jge     .go_2
        cmp     r14d, x2_min
        jl      .go_2
        mov     edx, dword [rbp + P8_TRIANGLE + RT_ATTR0 + 0]
        cmp     edi, x2_min
        jge     .no_c1
.add_1:
        add     edx, esi
        inc     edi
        jl      .add_1
.no_c1:
        cmp     r14d, x2_max-1
        jl      .no_c2
        mov     r14d, x2_max-1
.no_c2:
        sub     r14d, edi
        jl      .go_2
        add     edi, [rbp + P8_TRIANGLE + RT_XY + 4]
        inc     r14d
.fo_2:
        mov     bl, dh
        shld    ebx, edx, 8
        movzx   rbx, bx
        mov     al, [r13 + rbx]
        add     al, cl
        mov     r15d, edi
        mov     [r12 + r15], al
        inc     edi
        add     edx, esi
        dec     r14d
        jnz     .fo_2
.go_2:
        mov     eax, [rbp + P8_DX1]
        add     [rbp + P8_TRIANGLE + RT_XY + 0], eax
        mov     eax, [rbp + P8_DX2]
        add     [rbp + P8_XS], eax
        mov     ax, word [rbp + P8_PD2]
        add     word [rbp + P8_TRIANGLE + RT_ATTR0 + 0], ax
        mov     ax, word [rbp + P8_PD1]
        add     word [rbp + P8_TRIANGLE + RT_ATTR0 + 2], ax
        add     dword [rbp + P8_TRIANGLE + RT_XY + 4], 320
        dec     dword [rbp + P8_DY3]
        jne     .draw_2
        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; Exact replay adapter for immutable renderer commands. The face kernel mutates
; its triangle during edge setup, so stage records in the worker's P8 workspace.
global vk_p8_draw_triangle
vk_p8_draw_triangle:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r14
        push    r15
        sub     rsp, 0x20
        mov     r12, rcx
        lea     rdi, [r12 + RW_SCRATCH + RWS_P8 + P8_TRIANGLE]
        mov     rsi, rdx
        mov     ecx, RT_SIZE / 8
        rep movsq
        lea     rdi, [r12 + RW_SCRATCH + RWS_P8 + P8_MATERIAL]
        mov     rsi, r8
        mov     ecx, RM_SIZE / 8
        rep movsq
        mov     rax, [r12 + RW_FRAME]
        mov     [r12 + RW_SCRATCH + RWS_P8 + P8_FRAME], rax
        mov     [r12 + RW_SCRATCH + RWS_P8 + P8_WORKER], r12
        lea     rbp, [r12 + RW_SCRATCH + RWS_P8]
        call    face
        add     rsp, 0x20
        pop     r15
        pop     r14
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ===================== control ===============================================
speed   EQU 64
rot     EQU 8

control:
        cmp     byte [rel Key_Map + UP], On
        jne     .co_1
        add     dword [rel o_y], speed
.co_1:
        cmp     byte [rel Key_Map + DOWN], On
        jne     .co_2
        sub     dword [rel o_y], speed
.co_2:
        cmp     byte [rel Key_Map + LEFT], On
        jne     .co_3
        add     dword [rel o_x], speed
.co_3:
        cmp     byte [rel Key_Map + RIGHT], On
        jne     .co_4
        sub     dword [rel o_x], speed
.co_4:
        cmp     byte [rel Key_Map + KEY_C], On
        jne     .co_5
        add     dword [rel o_z], speed
.co_5:
        cmp     byte [rel Key_Map + KEY_X], On
        jne     .co_6
        sub     dword [rel o_z], speed
.co_6:
        cmp     byte [rel Key_Map + KEY_W], On
        jne     .co_7
        add     dword [rel o_z], speed
.co_7:
        cmp     byte [rel Key_Map + KEY_Q], On
        jne     .co_8
        sub     dword [rel o_z], speed
.co_8:
        cmp     byte [rel Key_Map + KEY_F1], On
        jne     .co_9
        sub     word [r_x], rot
.co_9:
        cmp     byte [rel Key_Map + KEY_F2], On
        jne     .co_10
        add     word [r_x], rot
.co_10:
        cmp     byte [rel Key_Map + KEY_F3], On
        jne     .co_11
        sub     word [r_y], rot
.co_11:
        cmp     byte [rel Key_Map + KEY_F4], On
        jne     .co_12
        add     word [r_y], rot
.co_12:
        cmp     byte [rel Key_Map + KEY_F5], On
        jne     .co_13
        sub     word [r_z], rot
.co_13:
        cmp     byte [rel Key_Map + KEY_F6], On
        jne     .co_14
        add     word [r_z], rot
.co_14:
        cmp     byte [rel Key_Map + KEY_F7], On
        jne     .co_15
        sub     word [rel cm_x], rot
.co_15:
        cmp     byte [rel Key_Map + KEY_F8], On
        jne     .co_16
        add     word [rel cm_x], rot
.co_16:
        cmp     byte [rel Key_Map + KEY_F9], On
        jne     .co_17
        sub     word [rel cm_y], rot
.co_17:
        cmp     byte [rel Key_Map + KEY_F10], On
        jne     .co_18
        add     word [rel cm_y], rot
.co_18:
        cmp     byte [rel Key_Map + KEY_F11], On
        jne     .co_19
        sub     word [rel cm_z], rot
.co_19:
        cmp     byte [rel Key_Map + KEY_F12], On
        jne     .exit
        add     word [rel cm_z], rot
.exit:
        ret

; ===================== fade ==================================================
fade:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    rcx
        sub     rsp, 0x20
        cmp     dword [rel ile_fade], 0
        jle     .plum
        lea     rsi, [rel pal]
        lea     rdi, [rel white]
        mov     ebx, [rel ile_fade]
        mov     ecx, 768
.astro:
        lodsb
        add     al, bl
        cmp     al, 3fh
        jle     .noa
        mov     al, 3fh
.noa:
        stosb
        loop    .astro
        lea     rsi, [rel white]
        call    pal_set
        mov     eax, [rel frames]
        sub     [rel ile_fade], eax
.plum:
        add     rsp, 0x20
        pop     rcx
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; ===================== brum ==================================================
brum:
        push    rbp
        mov     rbp, rsp
        push    rsi
        ; Keep RSP%16==0 for pal_flash's nested platform calls.  The old
        ; pal_set-only helper used 0x20, but its one-register prologue needs
        ; 0x28 when it calls the flash primitive.
        sub     rsp, 0x28
        mov     ax, [rel ModPos]
        and     eax, 03fh
        lea     r8, [rel tablica]
cmp     word [r8 + rax*4], 0
        je      .no_flash
        lea     r8, [rel tablica]
cmp     word [r8 + rax*4 + 2], 1
        je      .no_flash
        lea     r8, [rel tablica]
mov     word [r8 + rax*4 + 2], 1
        ; original: pal_set(bialy) [true white flash] then pal_set(white)
        ; [restore the mutable normal/fade palette]. Present both DAC states
        ; over the already displayed indexed frame.
        mov     ebx, 1
        lea     rsi, [rel bialy]
        lea     rdi, [rel white]
        call    pal_flash
.no_flash:
        add     rsp, 0x28
        pop     rsi
        pop     rbp
        ret

; ===================== sloneczko =============================================
sloneczko:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        sub     rsp, 0x20
        ; (module var sun_step)
        ; Clamp sun_step into the 19-frame table (log.inc = 19x4096 bytes).
        ; The original's one-shot +-18 assumed per-frame deltas of ~1; EOS
        ; wait_vbl returns the tick DELTA since the last call, which is huge
        ; on the first frame after a part stall (DOS read neighbouring memory
        ; and survived; the port's 64 MB arena does not), so wrap robustly.
        ; Steady-state behaviour is identical to the original.
.sun_dn:
        cmp     dword [rel sun_step], 19
        jl      .sun_ok1
        sub     dword [rel sun_step], 18
        jmp     .sun_dn
.sun_ok1:
        cmp     dword [rel sun_step], 0
        jg      .sun_ok2
        add     dword [rel sun_step], 18
        jmp     .sun_ok1
.sun_ok2:
        mov     esi, [rel sun_step]
        shl     esi, 12
        add     esi, [rel sun]
        add     rsi, qword [rel Code32_addr]
        mov     edi, [rel scr_addr]
        add     rdi, qword [rel Code32_addr]
        VOODKA_LEGACY_SPRITE_TARGET sprite_command
        mov     qword [rel sprite_command + LSB1_SOURCE], rsi
        mov     qword [rel sprite_command + LSB1_SOURCE_BYTES], 4096
        mov     qword [rel sprite_command + LSB1_TARGET], rdi
        mov     dword [rel sprite_command + LSB1_SOURCE_WIDTH], 64
        mov     dword [rel sprite_command + LSB1_SOURCE_HEIGHT], 64
        mov     dword [rel sprite_command + LSB1_SOURCE_STRIDE], 64
        mov     dword [rel sprite_command + LSB1_DESTINATION_X], 254
        mov     dword [rel sprite_command + LSB1_DESTINATION_Y], -2
        mov     dword [rel sprite_command + LSB1_KEY_INDEX], 0
        VOODKA_LEGACY_SPRITE_SUBMIT sprite_command
        mov     eax, [rel frames]
        cmp     eax, 4
        jle     .plo
        shr     eax, 2
        jmp     .doit
.plo:
        mov     eax, 1
.doit:
        add     [rel sun_step], eax
        add     rsp, 0x20
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

section .bss
sun_step: resd 1
sprite_command: resb LSB1_BYTES

