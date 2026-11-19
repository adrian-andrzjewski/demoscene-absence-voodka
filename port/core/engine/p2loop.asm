; p2loop.asm - native x64 port of the swiatynia city (P2) per-frame render loop
; (P2.AS^ Main / Main2): CalculateVisiblating -> VirSort -> WorldKol walk ->
; prepareObjectVirtual + drawObject.
;
; Composition over already-verified units:
;   - vk_calc_visibility (vvis.asm): packs each World record's XYZ, computes
;     camera-space z from cam_matrix + cam_cameraX/Y/Z, fills worldZet and
;     sets the record's +0 visible flag.
;   - vk_virsort (vvis.asm): stable sort of zet low16 -> WorldKol of record
;     indices far->near.
;   - per WorldKol entry: skip invisible; dispatch obj# (+16) and fs texture
;     via record +44 type -> textury[type] selector, then
;     vk_prepare_object(base, objects[obj], &rec[+4], &rec[+20]) and
;     vk_draw_object(base, objects[obj]).
;
; Win64 C ABI:
;   void vk_vr_world_render_frame(
;       uint8_t* base,                [rcx]    arena base
;       const int32_t* world,         [rdx]    World records (48B each, real ptr)
;       int count,                    [r8d]    number of records
;       int32_t* worldZet,            [r9]     4B/record z output
;       int32_t* worldKol,            [rbp+0x10]  sorted index output
;       const uint32_t* objects,      [rbp+0x18]  object struct offset table
;       const uint16_t* textury,      [rbp+0x20]  type -> texture-sel table
;       int32_t* trace,               [rbp+0x28]  0 = real render, else record
;       VoodkaRenderFrameContext*,    [rbp+0x30]
;       VoodkaRenderWorkerContext*)   [rbp+0x38]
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

extern vk_calc_visibility
extern vk_virsort
extern vk_prepare_object
extern vk_draw_object
extern vk_enhanced_begin_frame
extern vk_enhanced_end_frame
extern sel_base_table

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
%define pl_xyz        r12 + RWLS_XYZ - RWLS_STATE
%define pl_vis        r12 + RWLS_VIS - RWLS_STATE

section .text

global vk_vr_world_render_frame
vk_vr_world_render_frame:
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

        mov     r12, [rbp + 0x58]      ; worker (10th arg)
        mov     rax, r12
        add     r12, RW_SCRATCH + RWS_WORLD_STATE + RWLS_STATE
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

        mov     dword [pl_enhanced_active], 0
        mov     eax, [rax + RF_FLAGS]
        mov     [pl_render_flags], eax
        cmp     qword [pl_trace], 0
        jne     .no_enhanced_frame
        mov     rcx, [pl_frame]
        mov     rdx, [pl_worker]
        call    vk_enhanced_begin_frame
        test    eax, eax
        jz      .no_enhanced_frame
        mov     dword [pl_enhanced_active], 1
        mov     rax, [pl_frame]
        or      dword [rax + RF_FLAGS], VK_RENDER_FLAG_ENHANCED_ACTIVE
.no_enhanced_frame:

        ; ---- pack World records (48B) -> contiguous xyz (12B) ----
        mov     rsi, [pl_world]
        lea     rdi, [pl_xyz]
        xor     ecx, ecx
.pack:
        cmp     ecx, [pl_count]
        jae     .packdone
        mov     eax, [rsi + 4]          ; X
        mov     [rdi + 0*4], eax
        mov     eax, [rsi + 8]          ; Y
        mov     [rdi + 1*4], eax
        mov     eax, [rsi + 12]         ; Z
        mov     [rdi + 2*4], eax
        add     rsi, 48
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

        ; ---- write visible flag into each World record +0 ----
        mov     rsi, [pl_world]
        lea     rdi, [pl_vis]
        xor     ecx, ecx
.visback:
        cmp     ecx, [pl_count]
        jae     .visdone
        movzx   eax, byte [rdi + rcx]
        mov     [rsi], eax              ; record +0
        add     rsi, 48
        inc     ecx
        jmp     .visback
.visdone:

        ; ---- VirSort -> WorldKol (record indices far->near, descending zet) ----
        mov     rcx, [pl_zet]
        mov     edx, [pl_count]
        mov     r8, [pl_kol]
        call    vk_virsort

        ; ---- walk WorldKol ----
        mov     r15, [pl_kol]           ; r15 = WorldKol
        xor     r14, r14                ; loop counter (32-bit)
.walk:
        cmp     r14d, [pl_count]        ; pl_count is a dword (32-bit compare!)
        jae     .done
        mov     ebx, [r15 + r14*4]      ; record index
        inc     r14
        lea     rdx, [rbx + rbx*2]      ; *3
        shl     rdx, 4                  ; *48
        mov     rsi, [pl_world]
        lea     r13, [rsi + rdx]        ; r13 = this record (48B)

        ; visible flag at +0
        mov     eax, [r13]
        test    eax, eax
        je      .skip

        ; dispatch obj# / type
        mov     eax, [r13 + 16]         ; obj#
        mov     [pl_recno], eax
        mov     eax, [r13 + 44]         ; type
        mov     [pl_typ], eax
        test    eax, eax
        js      .skip                   ; negative type guard

        mov     rax, [pl_trace]
        test    rax, rax
        jnz     .trace

        ; ---- real render ----
        ; Resolve the world-type selector into the worker-owned material.
        mov     rdi, [pl_textury]
        mov     ecx, [pl_typ]
        movzx   ecx, word [rdi + rcx*2]
        lea     rax, [rel sel_base_table]
        mov     rax, [rax + rcx*8]
        mov     rdi, [pl_worker]
        mov     [rdi + RW_SCRATCH + RWS_P2DRAW + P2D_MATERIAL_RECORD + RM_TEXTURE0], rax
        ; vk_prepare_object(base, objects[obj], &rec[+4], &rec[+20])
        mov     rdi, [pl_objects]
        mov     ecx, [pl_recno]
        mov     edx, [rdi + rcx*4]      ; objects[obj] = arena offset
        ; r8 = &rec[+4], r9 = &rec[+20]
        lea     r8, [r13 + 4]
        lea     r9, [r13 + 20]
        mov     rcx, [pl_base]
        call    vk_prepare_object
        ; vk_draw_object(frame, worker, base, objects[obj])
        mov     rdi, [pl_objects]
        mov     ecx, [pl_recno]
        mov     r9d, [rdi + rcx*4]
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
        je      .return
        mov     rcx, [pl_frame]
        mov     rdx, [pl_worker]
        call    vk_enhanced_end_frame
        mov     rax, [pl_frame]
        mov     ecx, [pl_render_flags]
        mov     [rax + RF_FLAGS], ecx
.return:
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
