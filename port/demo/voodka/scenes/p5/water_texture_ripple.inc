; water_texture_ripple.inc - NASM x64 port of CODE/P5/water.pm (the 128x128 ripple sim that
; feeds the reflective 256x256 waterWorld used under torus ustep village (P5)'s 3D world).
;
; Different from the gratki + woda (P7) water (water_ripple.inc) which upscales a 160x100 picture
; to the screen: this one runs the pure 128x128 page ripple (calculateWaterTorusUstepVillage)
; and renders each cell as a 2x2 block into the 256x256 _waterWorld buffer
; (drawWaterTorusUstepVillage) by sampling _obrazek.
;
; Self-modifying immediates (WaterX/WaterY/innerWater/DESTINY) are replaced by
; explicit state vars with identical arithmetic.

%ifndef WATER_TORUS_USTEP_VILLAGE_INC
%define WATER_TORUS_USTEP_VILLAGE_INC

%include "eos.inc"
%include "water_ripple_step.inc"
%include "water_types.inc"

extern Code32_addr
extern _bufor1
extern _bufor2
extern _obrazek
extern _waterWorld

section .bss
torus_ustep_village_water_x:  resw 1
torus_ustep_village_water_y:  resw 1
torus_ustep_village_inner:    resb 1
torus_ustep_village_water_state: resb VK_WATER_SCENE_STATE_V1_SIZE

section .text

; ----------------------------------------------------- calculateWaterTorusUstepVillage ----
; 128x128 16-bit page ripple. edi = write page, esi = read page (page parity).
; The original opens with `INCLUDE rip` (P5/RIP): a drop injection into
; _bufor1 on EVERY call, crawling the P5/TABLICA3 drop path. Faithfully
; reproduced here, including the original's duplicated `[esi+256]` poke (the
; fourth poke was presumably meant to be +257) and the odd byte offsets
; (+1 = high byte of word 0, +256 = low byte of word 128).
calculateWaterTorusUstepVillage:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x28

        ; ---- rip (drop injection, always into _bufor1) ----
        mov     eax, [rel torus_ustep_village_water_state + WST1_DROP_CURSOR]
        and     eax, 127
        lea     rbx, [rel tablica3]
        mov     ebx, [rbx + rax*4]
        mov     esi, [rel _bufor1]
        add     rsi, qword [rel Code32_addr]
        add     rsi, rbx
        mov     byte [rsi], 0xff
        mov     byte [rsi+1], 0xff
        mov     byte [rsi+256], 0xff
        mov     byte [rsi+256], 0xff    ; duplicate offset, as the original
        inc     dword [rel torus_ustep_village_water_state + WST1_DROP_CURSOR]

        mov     eax, [rel torus_ustep_village_water_state + WST1_PAGE]
        and     eax, 1
        test    eax, eax
        jnz     .ches1
        mov     edi, [rel _bufor1]
        mov     esi, [rel _bufor2]
        jmp     .ches2
.ches1:
        mov     edi, [rel _bufor2]
        mov     esi, [rel _bufor1]
.ches2:
        add     rdi, qword [rel Code32_addr]
        add     rsi, qword [rel Code32_addr]
        add     rsi, 129*2
        add     rdi, 129*2
        inc     dword [rel torus_ustep_village_water_state + WST1_PAGE]

        mov     r12d, 126                 ; outer (x Count)
.outer:
        mov     r13, 126                  ; inner (y Count)
.inner:
        ; 16-bit signed ripple arithmetic, faithful to the original TASM:
        ; the field values are signed int16 oscillating around zero; movzx/
        ; 32-bit ops would zero-extend negatives and corrupt the sim. Use
        ; ax/dx exactly as torus ustep village (P5)'s water.pm does (DESTINY = 6).
        VK_WATER_RIPPLE_STEP_I16_V1 rdi, rsi, 128*2, 6
        add     rsi, 2
        add     rdi, 2
        dec     r13
        jnz     .inner
        add     rsi, 4
        add     rdi, 4
        dec     r12d
        jnz     .outer

        add     rsp, 0x28
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

; --------------------------------------------------------- drawWaterTorusUstepVillage ----
; r13 = _obrazek (160x100 picture), rdi = _waterWorld (256x256).
; For each 128x128 cell writes a 2x2 block into _waterWorld.
drawWaterTorusUstepVillage:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    rsi
        push    rdi
        push    r12
        push    r13
        push    r14
        sub     rsp, 0x28

        xor     ebx, ebx
        xor     r12d, r12d
        mov     r13d, [rel _obrazek]
        add     r13, qword [rel Code32_addr]
        mov     edi, [rel _waterWorld]
        add     rdi, qword [rel Code32_addr]

        ; rsi = read page
        mov     eax, [rel torus_ustep_village_water_state + WST1_PAGE]
        and     eax, 1
        test    eax, eax
        jz      .vamp1
        mov     esi, [rel _bufor2]
        jmp     .drw
.vamp1:
        mov     esi, [rel _bufor1]
.drw:
        add     rsi, qword [rel Code32_addr]

        mov     word [rel torus_ustep_village_water_y], 0
        mov     rcx, -128*65536
.loop0:
        ; low 16 of ecx = 128 (columns); count rows via high word sign.
        mov     cx, 128
        mov     word [rel torus_ustep_village_water_x], 0
        cmp     r12d, 127
        sete    r14b
        movzx   r14d, r14b
.loop1:
        movzx   eax, word [rsi]
        movzx   edx, word [rsi + 128*2]
        mov     r8w, ax
        sub     ax, dx                 ; ax = vdiff
        movzx   edx, word [rsi + 2]
        mov     r9w, r8w
        sub     dx, r9w                ; dx = hdiff (r8w held the original ax)
        ; NOTE: use preserved copies: r8w = original [esi], r9w stays orig.
        ; recompute vdiff/hdiff cleanly:
        movzx   eax, word [rsi]
        movzx   r10d, word [rsi + 128*2]
        movzx   r11d, word [rsi + 2]
        mov     r8d, eax
        sub     ax, r10w               ; ax = vdiff
        sub     r8w, r11w              ; r8w = hdiff (orig - [esi+2])

        ; inner = (128 - vdiff) & 0xff
        mov     ebx, 128
        sub     bx, ax
        and     ebx, 0xFFFF
        mov     [rel torus_ustep_village_inner], bl

        ; torus ustep village (P5)'s self-modifying WaterY/WaterX immediates are reset to zero at
        ; the start of each row/line, then incremented; these are the runtime
        ; offsets (the source's literal 0101h is only the patch-site default).
        ; bx = (vdiff>>3) + water_y ; dx = (hdiff>>3) + water_x
        movsx   r9d, ax
        sar     r9d, 3
        movzx   r10d, word [rel torus_ustep_village_water_y]
        add     r9d, r10d
        movsx   r10d, r8w
        sar     r10d, 3
        movzx   r11d, word [rel torus_ustep_village_water_x]
        add     r10d, r11d

        ; sample = _obrazek[ row*128 + col ]  (base 0101h style: +1,+1)
        ; The original computes the index in 16-BIT (shl ax,7 / add ax,dx):
        ; out-of-range ripple cells wrap mod 65536 and read neighbouring data
        ; (harmless in DOS flat memory). In x64 a negative 32-bit index would
        ; zero-extend to +4GB and fault, so reproduce the 16-bit wrap.
        mov     eax, r9d
        shl     eax, 7
        add     eax, r10d
        and     eax, 0xffff
        movzx   eax, byte [r13 + rax]

        ; ah = (sample * inner) & 31
        movzx   ebx, byte [rel torus_ustep_village_inner]
        imul    ax, bx
        movzx   eax, ax
        shr     eax, 8
        and     eax, 31
        mov     [rdi+256], al
        mov     [rdi+257], al
        test    r14d, r14d
        jnz     .no_second_row
        mov     [rdi+256+256], al
        mov     [rdi+257+256], al
.no_second_row:

        add     rdi, 2
        add     rsi, 2
        inc     word [rel torus_ustep_village_water_x]
        dec     cx
        jnz     .loop1

        add     rdi, 256
        inc     word [rel torus_ustep_village_water_y]
        inc     r12d
        add     rcx, 0x10000
        js      .loop0

        add     rsp, 0x28
        pop     r14
        pop     r13
        pop     r12
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret

section .data align=16
%include "torus_village_water_drop_table.asm"   ; P5/TABLICA3: RIP drop path (label tablica3), 128-wide buffer offsets

%endif ; WATER_TORUS_USTEP_VILLAGE_INC
