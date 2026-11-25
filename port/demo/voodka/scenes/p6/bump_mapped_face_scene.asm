; p6.asm - NASM x64 port of CODE/P6/P6.AS^  (2D bump-mapped face, part 6).
;
; Translation notes:
;   - Original is flat 32-bit (no selectors); math kept 32-bit operand width.
;   - The original used SELF-MODIFYING code: it patched the immediates of
;     "mov [bump_x],00010001h" via labels BUMPXXX/BUMPYYY.  W^X (DEP) forbids
;     that on modern Windows, so patching is replaced by writing the dword
;     variables bump_x/bump_y directly.  Arithmetic/clipping is identical.
;   - tablica3 loads per-frame X/Y offsets into bump_x/bump_y.
;   - white = 768 bytes of 63 (max VGA 6-bit brightness).

BITS 64
DEFAULT REL

%include "eos.inc"
%include "indexed_video.inc"
%include "palette_operations.inc"
%include "archive_asset_lookup.inc"
%include "render_state.inc"
%include "demo_render_contract.inc"

extern _screen
extern _scr_Addr
extern ModPos
extern GetModPos
extern Code32_addr
extern eos_dispatch
extern white

section .bss
; per-frame scratch
global scene_gratki

section .data
ramki:       dd 0
_pic:        dd 0
_pal:        dd 0
_bump:       dd 0
_jaszczur:   dd 0
plee:        dd 0
licznik:     dd 40
znika:       dd 0

section .text

; ---------------------------------------------------------------- part6 ----
global scene_gratki
scene_gratki:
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

        ; _screen = _scr_Addr  (arena offset of the backbuffer)
        extern _scr_Addr
        mov     eax, dword [rel _scr_Addr]
        mov     [rel _screen], eax

        vodka   VOODKA_ASSET_MAPA_DAT, _bump
        vodka   VOODKA_ASSET_DEATH_DAT, _pic
        vodka   VOODKA_ASSET_DEATH_PAL, _pal
        vodka   VOODKA_ASSET_JASZCZUR_DAT, _jaszczur

        ; Explicit effect resources live in the serial worker's effect record.
        mov     r10, [rsp + 0x28]
        add     r10, RW_SCRATCH + RWS_EFFECT
        mov     dword [r10 + RE_KIND], 6
        mov     eax, [rel _bump]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + RE_RESOURCE0], rax
        mov     eax, [rel _pic]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + RE_RESOURCE1], rax
        mov     eax, [rel _jaszczur]
        add     rax, qword [rel Code32_addr]
        mov     [r10 + RE_RESOURCE2], rax

        ; palette = white, set once
        lea     rsi, [rel white]
        call    SetPal

        WaitVbl

.keye:
        cmp     dword [rel znika], 63
        jg      .ssss
        inc     dword [rel znika]
        mov     eax, [rel znika]
        movzx   ebx, al
        ; edi = real pointer to the target palette (from archive)
        mov     edi, [rel _pal]
        add     rdi, qword [rel Code32_addr]
        call    pal_fadein10
.ssss:

        Screen0

        inc     dword [rel plee]
        mov     eax, [rel ramki]
        cmp     eax, 4
        jg      .sarrr
        inc     dword [rel licznik]
        jmp     .ooss
.sarrr:
        shr     eax, 2
        add     [rel licznik], eax
.ooss:
        mov     ebx, [rel licznik]
        and     ebx, 127
        extern tablica3
        lea     rsi, [rel tablica3]
        mov     eax, [rsi + rbx*8]
        mov     r10, [rsp + 0x28]
        add     r10, RW_SCRATCH + RWS_EFFECT
        mov     [r10 + RE_PARAM], eax
        mov     eax, [rsi + rbx*8 + 4]
        mov     [r10 + RE_PARAM + 4], eax

        mov     rcx, [rsp + 0x20]
        mov     rdx, [rsp + 0x28]
        mov     r8, r10
        sub     rsp, 0x20
        call    CalculateBump
        add     rsp, 0x20

        WaitVbl
        mov     [rel ramki], eax        ; wait_vbl returns frame-tick delta
        Ekran

        call    GetModPos
        cmp     word [rel ModPos], 0x1c3f   ; word var (a dword cmp reads the
        jle     .keye                       ; low half of framebuffer_off too)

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

; --------------------------------------------------------- CalculateBump ---
CalculateBump:
        push    rbp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        push    r15

        mov     rbp, rdx
        add     rbp, RW_SCRATCH + RWS_EFFECT + P6_STATE
        mov     r13, [rcx + RF_CURRENT_TARGET]
        mov     r14, [r8 + RE_RESOURCE0]
        mov     r15, [r8 + RE_RESOURCE1]
        mov     r12, [r8 + RE_RESOURCE2]
        mov     eax, [r8 + RE_PARAM]
        mov     [rbp + P6_BUMP_X_BASE], eax
        mov     eax, [r8 + RE_PARAM + 4]
        mov     [rbp + P6_BUMP_Y_BASE], eax
        mov     rdi, r13

        xor     esi, esi               ; esi = linear index (0..)
        add     rdi, 321
        add     rsi, 321

        ; bump_y starts at bump_y_base each CalculateBump call; bump_x is
        ; re-initialized to bump_x_base at each row (mirrors the original's
        ; per-row immediate reset); both then increment as in the original.
        mov     eax, [rbp + P6_BUMP_Y_BASE]
        mov     [rbp + P6_BUMP_Y], eax
        mov     ecx, 197
.yloop:
        push    rcx
        mov     eax, [rbp + P6_BUMP_X_BASE]
        mov     [rbp + P6_BUMP_X], eax
        mov     ecx, 318
.xloop:
        push    rcx

        ; clipping
        cmp     dword [rbp + P6_BUMP_X], -128
        jl      .nbump
        cmp     dword [rbp + P6_BUMP_X], +128
        jg      .nbump
        cmp     dword [rbp + P6_BUMP_Y], -128
        jl      .nbump
        cmp     dword [rbp + P6_BUMP_Y], +128
        jg      .nbump

        xor     ebx, ebx
        xor     ecx, ecx
        ; eax = pic[i+1]-pic[i-1]; ecx = pic[i+320]-pic[i-320]
        movzx   eax, byte [r15 + rsi + 1]
        movzx   ebx, byte [r15 + rsi - 1]
        movzx   ecx, byte [r15 + rsi + 320]
        movzx   edx, byte [r15 + rsi - 320]
        sub     eax, ebx
        sub     ecx, edx
        sub     eax, [rbp + P6_BUMP_X]
        jge     .oke1
        neg     eax
.oke1:
        sub     ecx, [rbp + P6_BUMP_Y]
        jge     .oke2
        neg     ecx
.oke2:
        mov     ebx, 120
        mov     edx, 120
        sub     ebx, eax
        jge     .oke3
        xor     ebx, ebx
.oke3:
        sub     edx, ecx
        jge     .oke4
        xor     edx, edx
.oke4:
        shl     ebx, 7
        add     ebx, edx
        movzx   eax, byte [r14 + rbx]
        movzx   ebx, byte [r12 + rsi]
        or      ebx, ebx
        jz      .ddd
        add     eax, 128
.ddd:
        mov     [r13 + rsi], al
.nbump:
        inc     rdi
        inc     rsi
        inc     dword [rbp + P6_BUMP_X]
        pop     rcx
        dec     ecx
        jnz     .xloop

        inc     dword [rbp + P6_BUMP_Y]
        pop     rcx
        add     rdi, 2
        add     rsi, 2
        dec     ecx
        jnz     .yloop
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
%include "bump_map_table.asm"   ; global 'tablica3' (129 x two dwords)
