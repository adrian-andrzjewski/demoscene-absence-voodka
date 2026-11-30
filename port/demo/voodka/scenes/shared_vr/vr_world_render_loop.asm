; vr_world_render_loop.asm - native x64 port of the swiatynia city (P2) per-frame render loop
; (P2.AS^ Main / Main2): CalculateVisiblating -> VirSort -> WorldKol walk ->
; prepareObjectVirtual + drawObject.
;
; Composition over already-verified units:
;   - vk_calc_visibility (vvis.asm): packs each World record's XYZ, computes
;     camera-space z from cam_matrix + cam_cameraX/Y/Z, fills worldZet; the
;     profile applies the visibility threshold and writes its visible field.
;   - vk_virsort_profiled (vvis.asm): stable ordering with profile key shift
;     and direction.
;   - per WorldKol entry: map object/type slots and table strides through the
;     profile, then prepare/draw the selected object.
;
; Win64 C ABI uses vk_vr_world_render_frame_profiled with the original ten
; arguments plus `const VoodkaVrWorldProfileV1* profile` (arg 11 at [rbp+60h]).
; The legacy ten-argument vk_vr_world_render_frame wrapper builds a local copy
; of the P2 schema and applies the old virsort_shift global for compatibility.
;
; Trace (trace != 0): per record in WorldKol order writes 3 dwords
;   { drawn(0/1), recordIndex, objNumber } so the CTest can verify the
;   visibility gate + dispatch order deterministically without rasterizing.
;
; Real mode additionally sets fs_sel (texture) and calls prepare + draw, which
; write into the loaded object structs (gs_sel must be set by the caller).
;
; Frame: push rbp (frame) + 7 pushes + sub 0x28 -> RSP%16==0 at call sites.
; Loop state kept in callee-saved regs (all helpers preserve them):
;   r15 = WorldKol ptr, r14 = loop counter, r13 = record ptr, rbx = record idx.

BITS 64
DEFAULT REL

%include "eos.inc"
%include "render_state.inc"
%include "demo_render_contract.inc"
%include "demo_scene_ids.inc"
%include "render_profile.inc"

extern vk_calc_visibility
extern vk_virsort_profiled
extern vk_prepare_object
extern vk_draw_object
extern vk_enhanced_begin_frame
extern vk_enhanced_begin_scene_frame_v1
extern vk_enhanced_lighting_frame_active_v1
extern vk_enhanced_end_frame
extern sel_base_table
extern virsort_shift
extern cam_cameraX
extern cam_cameraY
extern cam_cameraZ
extern vk_vr_world_profile_p2

%define pl_base       r12 + PLS_BASE
%define pl_world      r12 + PLS_WORLD
%define pl_zet        r12 + PLS_ZET
%define pl_kol        r12 + PLS_KOL
%define pl_objects    r12 + PLS_OBJECTS
%define pl_textury    r12 + PLS_TEXTURY
%define pl_trace      r12 + PLS_TRACE
%define pl_count      r12 + PLS_COUNT
%define pl_recno      r12 + PLS_RECNO
%define pl_typ        r12 + PLS_TYPE
%define pl_frame      r12 + PLS_FRAME
%define pl_worker     r12 + PLS_WORKER
%define pl_render_flags r12 + PLS_RENDER_FLAGS
%define pl_enhanced_active r12 + PLS_ENHANCED_ACTIVE
%define pl_profile     r12 + PLS_PROFILE
%define pl_world_stride r12 + PLS_WORLD_STRIDE
%define pl_visible_offset r12 + PLS_VISIBLE_OFFSET
%define pl_x_offset    r12 + PLS_X_OFFSET
%define pl_y_offset    r12 + PLS_Y_OFFSET
%define pl_z_offset    r12 + PLS_Z_OFFSET
%define pl_object_offset r12 + PLS_OBJECT_SLOT_OFFSET
%define pl_texture_offset r12 + PLS_TEXTURE_SLOT_OFFSET
%define pl_min_visible r12 + PLS_MIN_VISIBLE_DEPTH
%define pl_sort_shift  r12 + PLS_SORT_DEPTH_SHIFT
%define pl_sort_direction r12 + PLS_SORT_DIRECTION
%define pl_object_stride r12 + PLS_OBJECT_TABLE_STRIDE
%define pl_object_bias r12 + PLS_OBJECT_SLOT_BIAS
%define pl_object_count r12 + PLS_OBJECT_SLOT_COUNT
%define pl_texture_stride r12 + PLS_TEXTURE_TABLE_STRIDE
%define pl_texture_bias r12 + PLS_TEXTURE_SLOT_BIAS
%define pl_texture_count r12 + PLS_TEXTURE_SLOT_COUNT
%define pl_object_slot r12 + PLS_OBJECT_SLOT
%define pl_texture_slot r12 + PLS_TEXTURE_SLOT
%define pl_object_value r12 + PLS_OBJECT_VALUE
%define pl_scene_adapter r12 + PLS_SCENE_ADAPTER
%define pl_lighting_active r12 + PLS_LIGHTING_ACTIVE
%define pl_xyz        r12 + RWLS_XYZ - RWLS_STATE
%define pl_vis        r12 + RWLS_VIS - RWLS_STATE

section .text

global vk_vr_world_render_frame
vk_vr_world_render_frame:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0xD0
        mov     [rsp + 0xB0], rcx
        mov     [rsp + 0xB8], rdx
        mov     [rsp + 0xC0], r8
        mov     [rsp + 0xC8], r9

        ; Use a caller-local copy so legacy users retain their selected global
        ; shift without mutating either immutable scene profile.
        lea     r10, [rel vk_vr_world_profile_p2]
        lea     r11, [rsp + 0x60]
        xor     r8d, r8d
.copy_legacy_profile:
        mov     rax, [r10 + r8*8]
        mov     [r11 + r8*8], rax
        inc     r8d
        cmp     r8d, VK_VR_WORLD_PROFILE_V1_SIZE/8
        jb      .copy_legacy_profile
        movzx   eax, byte [rel virsort_shift]
        and     eax, 31
        mov     [rsp + 0x60 + VRWP_SORT_DEPTH_SHIFT], eax
        ; The old ABI had no table lengths. Retain its unchecked direct lookup
        ; range, while native scene profiles supply their real table counts.
        mov     dword [rsp + 0x60 + VRWP_OBJECT_SLOT_COUNT], 65536
        mov     dword [rsp + 0x60 + VRWP_TEXTURE_SLOT_COUNT], 65536

        mov     rax, [rbp + 0x30]
        mov     [rsp + 0x20], rax
        mov     rax, [rbp + 0x38]
        mov     [rsp + 0x28], rax
        mov     rax, [rbp + 0x40]
        mov     [rsp + 0x30], rax
        mov     rax, [rbp + 0x48]
        mov     [rsp + 0x38], rax
        mov     rax, [rbp + 0x50]
        mov     [rsp + 0x40], rax
        mov     rax, [rbp + 0x58]
        mov     [rsp + 0x48], rax
        lea     rax, [rsp + 0x60]
        mov     [rsp + 0x50], rax
        mov     rcx, [rsp + 0xB0]
        mov     rdx, [rsp + 0xB8]
        mov     r8, [rsp + 0xC0]
        mov     r9, [rsp + 0xC8]
        call    vk_vr_world_render_frame_profiled
        add     rsp, 0xD0
        pop     rbp
        ret

global vk_vr_world_render_frame_profiled
vk_vr_world_render_frame_profiled:
        xor     r10d, r10d              ; preserve the legacy 11-argument ABI
        jmp     vk_vr_world_render_frame_profiled_entry

; Scene entry appends {scene_id, ModPos, retrace_delta} as arguments 12..14.
; P2/P5 use this version so timing and resource metadata are explicit at the
; scene boundary; validation and dispatch still share the same render loop.
global vk_vr_world_render_frame_scene_v1
vk_vr_world_render_frame_scene_v1:
        mov     r10d, 1
vk_vr_world_render_frame_profiled_entry:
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
        mov     r15d, r10d

        ; Validate the sized v1 profile and the bounded worker workspace before
        ; touching scene records. This setup check runs once per frame, not in
        ; the raster or per-face loops.
        mov     r10, [rbp + 0x60]      ; profile (11th argument)
        test    r10, r10
        jz      .invalid_profile
        cmp     dword [r10 + VRWP_SIZE], VK_VR_WORLD_PROFILE_V1_SIZE
        jb      .invalid_profile
        cmp     dword [r10 + VRWP_VERSION], VK_VR_WORLD_PROFILE_VERSION_1
        jne     .invalid_profile
        test    r8d, r8d
        js      .invalid_profile

        mov     eax, [r10 + VRWP_WORLD_STRIDE]
        cmp     eax, 12
        jb      .invalid_profile
        cmp     eax, 4096
        ja      .invalid_profile
        test    eax, 3
        jnz     .invalid_profile
        mov     r11d, eax              ; record stride for the offset checks

%macro CHECK_WORLD_DWORD_OFFSET 1
        mov     eax, [r10 + %1]
        test    eax, 3
        jnz     .invalid_profile
        add     eax, 4
        jc      .invalid_profile
        cmp     eax, r11d
        ja      .invalid_profile
%endmacro
        CHECK_WORLD_DWORD_OFFSET VRWP_VISIBLE_OFFSET
        CHECK_WORLD_DWORD_OFFSET VRWP_POSITION_OFFSETS
        CHECK_WORLD_DWORD_OFFSET VRWP_POSITION_OFFSETS + 4
        CHECK_WORLD_DWORD_OFFSET VRWP_POSITION_OFFSETS + 8
        CHECK_WORLD_DWORD_OFFSET VRWP_OBJECT_SLOT_OFFSET
        CHECK_WORLD_DWORD_OFFSET VRWP_TEXTURE_SLOT_OFFSET
        CHECK_WORLD_DWORD_OFFSET VRWP_ANGLE_OFFSET
%unmacro CHECK_WORLD_DWORD_OFFSET 1

        mov     eax, [r10 + VRWP_SORT_DEPTH_SHIFT]
        cmp     eax, 31
        ja      .invalid_profile
        mov     eax, [r10 + VRWP_SORT_DIRECTION]
        cmp     eax, VK_VR_WORLD_SORT_NEAR_TO_FAR
        je      .sort_direction_valid
        cmp     eax, VK_VR_WORLD_SORT_FAR_TO_NEAR
        jne     .invalid_profile
.sort_direction_valid:
        mov     eax, [r10 + VRWP_OBJECT_TABLE_STRIDE]
        cmp     eax, 4
        jb      .invalid_profile
        cmp     eax, 4096
        ja      .invalid_profile
        test    eax, 3
        jnz     .invalid_profile
        mov     eax, [r10 + VRWP_TEXTURE_TABLE_STRIDE]
        cmp     eax, 2
        jb      .invalid_profile
        cmp     eax, 4096
        ja      .invalid_profile
        test    eax, 1
        jnz     .invalid_profile
        mov     eax, [r10 + VRWP_OBJECT_SLOT_COUNT]
        test    eax, eax
        jz      .invalid_profile
        cmp     eax, 65536
        ja      .invalid_profile
        mov     eax, [r10 + VRWP_TEXTURE_SLOT_COUNT]
        test    eax, eax
        jz      .invalid_profile
        cmp     eax, 65536
        ja      .invalid_profile
        mov     eax, [r10 + VRWP_MAX_WORLD_RECORDS]
        test    eax, eax
        jz      .invalid_profile
        cmp     eax, 256               ; RWLS_VIS and scene sort tables
        ja      .invalid_profile
        cmp     r8d, eax
        ja      .invalid_profile
        cmp     qword [rbp + 0x58], 0  ; worker
        je      .invalid_profile
        mov     rax, [rbp + 0x58]
        cmp     dword [rax + RW_SCRATCH_BYTES], VK_RENDER_WORKER_SCRATCH_BYTES
        jb      .invalid_profile
        cmp     qword [rbp + 0x50], 0  ; frame
        je      .invalid_profile
        test    rdx, rdx                ; world
        jz      .invalid_profile
        test    r9, r9                  ; worldZet
        jz      .invalid_profile
        cmp     qword [rbp + 0x30], 0  ; worldKol
        je      .invalid_profile
        cmp     qword [rbp + 0x38], 0  ; objects
        je      .invalid_profile
        cmp     qword [rbp + 0x40], 0  ; textury
        je      .invalid_profile
        cmp     qword [rbp + 0x48], 0  ; trace
        jne     .base_not_required
        test    rcx, rcx                ; arena base is required by real rendering
        jz      .invalid_profile
.base_not_required:

        mov     r12, [rbp + 0x58]      ; worker (10th arg)
        mov     rax, r12
        add     r12, RW_SCRATCH + RWS_WORLD_STATE + RWLS_STATE
        mov     [r12 + PLS_SCENE_ADAPTER], r15d
        mov     dword [r12 + PLS_TEXTURE_BASES_READY], 0
        mov     dword [pl_lighting_active], 0
        mov     [pl_worker], rax
        mov     [pl_base], rcx
        mov     [pl_world], rdx
        mov     [pl_count], r8d
        mov     [pl_zet], r9
        mov     rax, [rbp + 0x30]      ; worldKol
        mov     [pl_kol], rax
        mov     rax, [rbp + 0x38]      ; objects
        mov     [pl_objects], rax
        mov     rax, [rbp + 0x40]      ; textury
        mov     [pl_textury], rax
        mov     rax, [rbp + 0x48]      ; trace
        mov     [pl_trace], rax
        mov     rax, [rbp + 0x50]      ; frame
        mov     [pl_frame], rax
        cmp     dword [pl_scene_adapter], 0
        je      .scene_camera_ready
        ; Clear stale camera metadata for unsupported scene adapters, then
        ; publish the P2/P5 camera in that scene's integer world units.
        mov     r11, rax
        mov     dword [r11 + RF_CAMERA_POSITION + 0], 0
        mov     dword [r11 + RF_CAMERA_POSITION + 4], 0
        mov     dword [r11 + RF_CAMERA_POSITION + 8], 0
        mov     ecx, [rbp + 0x68]      ; scene ID (12th argument)
        cmp     ecx, VK_RENDER_SCENE_P2
        je      .store_scene_camera
        cmp     ecx, VK_RENDER_SCENE_P5
        jne     .scene_camera_ready
.store_scene_camera:
        mov     eax, [rel cam_cameraX]
        mov     [r11 + RF_CAMERA_POSITION + 0], eax
        mov     eax, [rel cam_cameraY]
        mov     [r11 + RF_CAMERA_POSITION + 4], eax
        mov     eax, [rel cam_cameraZ]
        mov     [r11 + RF_CAMERA_POSITION + 8], eax
.scene_camera_ready:
        mov     [pl_profile], r10
        mov     eax, [r10 + VRWP_WORLD_STRIDE]
        mov     [pl_world_stride], eax
        mov     eax, [r10 + VRWP_VISIBLE_OFFSET]
        mov     [pl_visible_offset], eax
        mov     eax, [r10 + VRWP_POSITION_OFFSETS]
        mov     [pl_x_offset], eax
        mov     eax, [r10 + VRWP_POSITION_OFFSETS + 4]
        mov     [pl_y_offset], eax
        mov     eax, [r10 + VRWP_POSITION_OFFSETS + 8]
        mov     [pl_z_offset], eax
        mov     eax, [r10 + VRWP_OBJECT_SLOT_OFFSET]
        mov     [pl_object_offset], eax
        mov     eax, [r10 + VRWP_TEXTURE_SLOT_OFFSET]
        mov     [pl_texture_offset], eax
        mov     eax, [r10 + VRWP_MIN_VISIBLE_DEPTH]
        mov     [pl_min_visible], eax
        mov     eax, [r10 + VRWP_SORT_DEPTH_SHIFT]
        mov     [pl_sort_shift], eax
        mov     eax, [r10 + VRWP_SORT_DIRECTION]
        mov     [pl_sort_direction], eax
        mov     eax, [r10 + VRWP_OBJECT_TABLE_STRIDE]
        mov     [pl_object_stride], eax
        mov     eax, [r10 + VRWP_OBJECT_SLOT_BIAS]
        mov     [pl_object_bias], eax
        mov     eax, [r10 + VRWP_OBJECT_SLOT_COUNT]
        mov     [pl_object_count], eax
        mov     eax, [r10 + VRWP_TEXTURE_TABLE_STRIDE]
        mov     [pl_texture_stride], eax
        mov     eax, [r10 + VRWP_TEXTURE_SLOT_BIAS]
        mov     [pl_texture_bias], eax
        mov     eax, [r10 + VRWP_TEXTURE_SLOT_COUNT]
        mov     [pl_texture_count], eax

        ; P2/P5 scene adapters resolve their ten selector-backed texture slots
        ; once per frame into worker-owned pointers. Unused zero slots remain
        ; null; object dispatch then selects a pointer without resolving a
        ; selector for every visible object.
        cmp     dword [pl_scene_adapter], 0
        je      .texture_bases_ready
        cmp     dword [pl_texture_count], VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY
        jne     .invalid_profile
        mov     rsi, [pl_textury]
        xor     ecx, ecx
.resolve_texture_bases:
        mov     eax, [pl_texture_stride]
        imul    rax, rcx
        movzx   eax, word [rsi + rax]
        cmp     eax, 512
        jae     .invalid_profile
        lea     rdx, [rel sel_base_table]
        mov     rax, [rdx + rax*8]
        mov     [r12 + PLS_TEXTURE_BASES + rcx*8], rax
        inc     ecx
        cmp     ecx, VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY
        jb      .resolve_texture_bases
        mov     dword [r12 + PLS_TEXTURE_BASES_READY], 1
.texture_bases_ready:

        mov     dword [pl_enhanced_active], 0
        mov     rax, [pl_frame]
        mov     eax, [rax + RF_FLAGS]
        mov     [pl_render_flags], eax
        cmp     qword [pl_trace], 0
        jne     .no_enhanced_frame
        mov     rcx, [pl_frame]
        mov     rdx, [pl_worker]
        cmp     dword [pl_scene_adapter], 0
        je      .begin_legacy_enhanced_frame
        mov     r8d, [rbp + 0x68]       ; scene ID supplied by P2/P5
        mov     r9d, [rbp + 0x70]       ; scene-supplied ModPos
        sub     rsp, 0x40               ; home area + four stack arguments
        mov     eax, [rbp + 0x78]       ; scene-supplied retrace delta
        mov     [rsp + 0x20], rax
        lea     rax, [r12 + PLS_TEXTURE_BASES]
        mov     [rsp + 0x28], rax
        mov     eax, [pl_texture_count]
        mov     [rsp + 0x30], rax
        mov     rax, [pl_profile]
        mov     [rsp + 0x38], rax
        call    vk_enhanced_begin_scene_frame_v1
        add     rsp, 0x40
        jmp     .enhanced_begin_complete
.begin_legacy_enhanced_frame:
        call    vk_enhanced_begin_frame
.enhanced_begin_complete:
        test    eax, eax
        jz      .no_enhanced_frame
        mov     dword [pl_enhanced_active], 1
        mov     rax, [pl_frame]
        or      dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
        mov     rcx, [pl_worker]
        call    vk_enhanced_lighting_frame_active_v1
        mov     [pl_lighting_active], eax
.no_enhanced_frame:

        ; ---- pack profile-selected World positions -> contiguous xyz ----
        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_TRANSFORM
        mov     rsi, [pl_world]
        lea     rdi, [pl_xyz]
        xor     ecx, ecx
.pack:
        cmp     ecx, [pl_count]
        jae     .packdone
        mov     eax, [pl_x_offset]
        mov     edx, [rsi + rax]
        mov     [rdi + 0*4], edx
        mov     eax, [pl_y_offset]
        mov     edx, [rsi + rax]
        mov     [rdi + 1*4], edx
        mov     eax, [pl_z_offset]
        mov     edx, [rsi + rax]
        mov     [rdi + 2*4], edx
        mov     eax, [pl_world_stride]
        add     rsi, rax
        add     rdi, 12
        inc     ecx
        jmp     .pack
.packdone:

        ; ---- visibility: zet + vis flags ----
        lea     rcx, [pl_xyz]
        mov     edx, [pl_count]
        mov     r8, [pl_zet]
        lea     r9, [pl_vis]
        call    vk_calc_visibility

        ; Existing P2/P5 profiles retain the original zet>=1 gate. Other
        ; profiles reuse the exact depth result and remake only visibility.
        cmp     dword [pl_min_visible], 1
        je      .visibility_ready
        mov     rsi, [pl_zet]
        lea     rdi, [pl_vis]
        xor     ecx, ecx
.threshold:
        cmp     ecx, [pl_count]
        jae     .visibility_ready
        mov     eax, [rsi + rcx*4]
        cmp     eax, [pl_min_visible]
        setge   al
        mov     [rdi + rcx], al
        inc     ecx
        jmp     .threshold
.visibility_ready:

        ; ---- write visibility into the profile-selected World field ----
        mov     rsi, [pl_world]
        lea     rdi, [pl_vis]
        xor     ecx, ecx
.visback:
        cmp     ecx, [pl_count]
        jae     .visdone
        movzx   eax, byte [rdi + rcx]
        mov     edx, [pl_visible_offset]
        mov     [rsi + rdx], eax
        mov     eax, [pl_world_stride]
        add     rsi, rax
        inc     ecx
        jmp     .visback
.visdone:

        ; ---- stable profile-selected WorldKol depth ordering ----
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_TRANSFORM
        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_SORT
        mov     rcx, [pl_zet]
        mov     edx, [pl_count]
        mov     r8, [pl_kol]
        mov     r9d, [pl_sort_shift]
        mov     eax, [pl_sort_direction]
        mov     [rsp + 0x20], eax       ; 5th arg to vk_virsort_profiled
        call    vk_virsort_profiled
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_SORT

        ; ---- walk WorldKol ----
        mov     r15, [pl_kol]           ; r15 = WorldKol
        xor     r14, r14                ; loop counter (32-bit)
.walk:
        cmp     r14d, [pl_count]        ; pl_count is a dword (32-bit compare!)
        jae     .done
        mov     ebx, [r15 + r14*4]      ; record index
        inc     r14
        mov     eax, [pl_world_stride]
        mov     edx, ebx
        imul    rdx, rax
        mov     rsi, [pl_world]
        lea     r13, [rsi + rdx]        ; r13 = this profile-sized record

        ; visible flag at the profile-selected dword
        mov     edx, [pl_visible_offset]
        mov     eax, [r13 + rdx]
        test    eax, eax
        je      .skip

        ; Map the record's object and texture slots through the profile.
        mov     eax, [pl_object_offset]
        mov     eax, [r13 + rax]
        mov     [pl_recno], eax         ; retain the raw slot for trace output
        add     eax, [pl_object_bias]
        jo      .skip
        test    eax, eax
        js      .skip
        cmp     eax, [pl_object_count]
        jae     .skip
        mov     [pl_object_slot], eax

        mov     eax, [pl_texture_offset]
        mov     eax, [r13 + rax]
        mov     [pl_typ], eax           ; raw type retained for trace output
        add     eax, [pl_texture_bias]
        jo      .skip
        test    eax, eax
        js      .skip
        cmp     eax, [pl_texture_count]
        jae     .skip
        mov     [pl_texture_slot], eax

        mov     rax, [pl_trace]
        test    rax, rax
        jnz     .trace

        ; ---- real render ----
        ; Resolve the profile-selected world type into the worker material.
        mov     ecx, [pl_texture_slot]
        cmp     dword [r12 + PLS_TEXTURE_BASES_READY], 0
        je      .resolve_texture_selector
        mov     rax, [r12 + PLS_TEXTURE_BASES + rcx*8]
        jmp     .texture_base_ready
.resolve_texture_selector:
        mov     rdi, [pl_textury]
        mov     eax, [pl_texture_stride]
        imul    rcx, rax
        movzx   ecx, word [rdi + rcx]
        lea     rax, [rel sel_base_table]
        mov     rax, [rax + rcx*8]
.texture_base_ready:
        mov     rdi, [pl_worker]
        mov     [rdi + RW_SCRATCH + RWS_P2DRAW + P2D_MATERIAL_RECORD + RM_TEXTURE0], rax
        mov     eax, [pl_texture_slot]
        mov     [rdi + RW_SCRATCH + RWS_P2DRAW + P2D_TEXTURE_SLOT], eax
        ; vk_prepare_object(base, object offset, compact position, angles,
        ;                   optional P2 world-position scratch)
        mov     rdi, [pl_objects]
        mov     ecx, [pl_object_slot]
        mov     eax, [pl_object_stride]
        imul    rcx, rax
        mov     edx, [rdi + rcx]
        mov     [pl_object_value], edx
        mov     eax, [pl_x_offset]
        mov     ecx, [r13 + rax]
        mov     [pl_xyz], ecx
        mov     eax, [pl_y_offset]
        mov     ecx, [r13 + rax]
        mov     [pl_xyz + 4], ecx
        mov     eax, [pl_z_offset]
        mov     ecx, [r13 + rax]
        mov     [pl_xyz + 8], ecx
        lea     r8, [pl_xyz]
        mov     rax, [pl_profile]
        mov     eax, [rax + VRWP_ANGLE_OFFSET]
        lea     r9, [r13 + rax]
        mov     rcx, [pl_base]
        mov     qword [rsp + 0x20], 0
        mov     rdi, [pl_worker]
        mov     dword [rdi + RW_SCRATCH + RWS_VR_WORLD_POSITIONS + VRW_COUNT], 0
        mov     dword [rdi + RW_SCRATCH + RWS_VR_WORLD_POSITIONS + VRW_STATUS], 0
        mov     qword [rdi + RW_SCRATCH + RWS_P2DRAW + P2D_INSTANCE_ID], 0
        mov     dword [rdi + RW_SCRATCH + RWS_P2DRAW + P2D_VR_WORLD_LIGHTING_ENABLED], 0
        cmp     dword [pl_enhanced_active], 0
        je      .prepare_object
        cmp     dword [pl_scene_adapter], 0
        je      .prepare_object
        cmp     dword [rbp + 0x68], VK_RENDER_SCENE_P2
        je      .camera_light_scene
        cmp     dword [rbp + 0x68], VK_RENDER_SCENE_P5
        jne     .prepare_object
.camera_light_scene:
        cmp     dword [pl_lighting_active], 0
        je      .prepare_object
        mov     eax, ebx
        inc     rax
        mov     [rdi + RW_SCRATCH + RWS_P2DRAW + P2D_INSTANCE_ID], rax
        mov     dword [rdi + RW_SCRATCH + RWS_P2DRAW + P2D_VR_WORLD_LIGHTING_ENABLED], 1
        lea     rax, [rdi + RW_SCRATCH + RWS_VR_WORLD_POSITIONS]
        mov     [rsp + 0x20], rax
.prepare_object:
        VK_PROFILE_STAGE_BEGIN VK_ENHANCED_PROFILE_STAGE_TRANSFORM
        call    vk_prepare_object
        VK_PROFILE_STAGE_END VK_ENHANCED_PROFILE_STAGE_TRANSFORM
        ; vk_draw_object(frame, worker, base, mapped object offset)
        mov     r9d, [pl_object_value]
        mov     rcx, [pl_frame]
        mov     rdx, [pl_worker]
        mov     r8, [pl_base]
        call    vk_draw_object
        jmp     .next

.trace:
        mov     dword [rax + 0], 1
        mov     dword [rax + 4], ebx
        mov     ecx, [pl_recno]
        mov     [rax + 8], ecx
        add     rax, 12
        mov     [pl_trace], rax
        jmp     .next
.skip:
        mov     rax, [pl_trace]
        test    rax, rax
        jz      .next
        mov     dword [rax + 0], 0
        mov     dword [rax + 4], ebx
        mov     dword [rax + 8], 0
        add     rax, 12
        mov     [pl_trace], rax
.next:
        jmp     .walk
.done:
        cmp     dword [pl_enhanced_active], 0
        je      .return_success
        mov     rcx, [pl_frame]
        mov     rdx, [pl_worker]
        call    vk_enhanced_end_frame
        mov     rax, [pl_frame]
        mov     ecx, [pl_render_flags]
        mov     [rax + RF_FLAGS], ecx
.return_success:
        mov     eax, 1
        jmp     .epilogue
.invalid_profile:
        xor     eax, eax
.epilogue:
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
