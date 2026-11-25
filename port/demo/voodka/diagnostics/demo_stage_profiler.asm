; demo_stage_profiler.asm - per-frame stage timing for the production demo core.
;
; Purpose
; -------
; Phase 0 of the "beyond 486/DOS" work needs a measured frame budget before any
; resolution, SIMD, or threading change is attempted.  This module provides
; that measurement with effectively zero cost in the default path and no new
; platform service:
;
;   * Timing uses the raw invariant TSC (rdtsc), calibrated once against
;     QueryPerformanceFrequency.  TSC is used instead of QueryPerformanceCounter
;     because the stages that matter most here (the 64000-byte Ekran copy, the
;     palette upload, one triangle span) run 1-10 us, which is at the edge of
;     QPC's practical resolution, whereas rdtsc resolves roughly 10 ns.
;
;   * Collection is unconditional and cheap: per stage there is one
;     count/total/max triple plus a single histogram bucket increment, so the
;     default path touches about ten cache lines per frame.
;
;   * Percentiles come from fixed-width histograms (16 us buckets, 4096 of
;     them, covering 0..65535 us) rather than from sorting a sample buffer, so
;     reporting is O(buckets) and needs no allocation.
;
;   * Collection is always on (it is free); the summary is emitted once at the
;     end of the run, so the cost is confined to shutdown.
;
; Attribution model
; -----------------
; Three instrumented choke points, chosen because all eight scenes pass through
; them regardless of which code path they take:
;
;   Ekran's `rep movsq`  -> COPY    (only the scenes that use the
;                                   backbuffer->framebuffer copy)
;   vk_present_frame     -> PRESENT (every scene: through the Ekran macro, or
;                                   called directly by tunel + wygibasy,
;                                   processorek Nevosolek and
;                                   nad czerwonym lampa)
;   waitVbl             -> WAIT, and its completion is the frame boundary.
;
; COMPOSE is derived: the frame period (boundary to boundary) minus everything
; accounted above.  Because WAIT absorbs the deliberate pacing sleep, COMPOSE
; is the number that describes demo cost, while TOTAL is what the viewer
; actually experiences.  By construction copy+present+wait+compose == total.
;
; Provenance: diagnostics only.  This introduces no platform service, changes
; no rendering or audio behavior, and all of its state lives in .bss, so it
; costs nothing in the shipped image.

BITS 64
DEFAULT REL

%include "win64_abi.inc"

extern QueryPerformanceFrequency
extern QueryPerformanceCounter
extern asm_log_vformat
extern vk_engine_win32_log_write_v1

; ---- stage ids -----------------------------------------------------------
%define PERF_STAGE_COPY              0
%define PERF_STAGE_PRESENT           1
%define PERF_STAGE_WAIT              2
%define PERF_STAGE_COMPOSE           3
%define PERF_STAGE_TOTAL             4
%define PERF_NSTAGES                 5
; The first three stages accumulate into the running per-frame staging slots;
; the last two are derived at the frame boundary and must not.
%define PERF_NSTAGED                 3

; ---- histogram geometry --------------------------------------------------
; 16 us buckets over 0..65535 us.  A frame that overruns the histogram
; saturates into the last bucket and is additionally counted in
; perf_stage_overflow, so a pathological frame cannot silently disappear.
%define PERF_BUCKET_SHIFT            4
%define PERF_BUCKET_US               16
%define PERF_NBUCKETS                4096
%define PERF_HIST_BYTES              (PERF_NBUCKETS*4)
%define PERF_HIST_RANGE_US           (PERF_NBUCKETS*PERF_BUCKET_US)
%define PERF_NSCENES                 8
%define PERF_NSCENES_ROWS            (PERF_NSCENES+1)

%define PERF_LINE_BYTES              512
%define PERF_NARGS                   8

global vk_perf_init
global vk_perf_tsc
global vk_perf_stamp_begin
global vk_perf_stamp_end
global vk_perf_record
global vk_perf_frame_close
global vk_perf_report
global perf_scene_id

; ------------------------------------------------------------------ state --
section .bss
align 8

perf_tsc_hz:            resq 1
perf_qpc_hz:            resq 1
perf_us_per_tsc:        resq 1              ; QWORD slot holding an IEEE double
perf_tsc_ready:         resd 1
perf_tsc_sane:          resd 1
perf_last_boundary:     resq 1
perf_frame_seq:         resq 1

; two-point calibration scratch
perf_cal_t0:            resq 1
perf_cal_t1:            resq 1
perf_cal_q0:            resq 1
perf_cal_q1:            resq 1
perf_cal_threshold:     resq 1

; histogram + counters, indexed by stage id
perf_stage_count:       times PERF_NSTAGES resq 1
perf_stage_total:       times PERF_NSTAGES resq 1
perf_stage_max:         times PERF_NSTAGES resq 1
perf_stage_overflow:    times PERF_NSTAGES resq 1
perf_hist:              times PERF_NSTAGES*PERF_HIST_BYTES resb 1

; running per-frame staging for the derived COMPOSE/TOTAL computation
perf_cur:               times PERF_NSTAGED  resq 1

; TSC stamps for the instrumented choke points; see vk_perf_stamp_begin.
perf_stamp:             times PERF_NSTAGES resq 1

; per-scene compose attribution (index 0 is "unattributed")
perf_scene_count:       times PERF_NSCENES_ROWS resq 1
perf_scene_total:       times PERF_NSCENES_ROWS resq 1
perf_scene_max:         times PERF_NSCENES_ROWS resq 1
perf_scene_hist:        times PERF_NSCENES_ROWS*PERF_HIST_BYTES resb 1

; written by demo_scene_orchestrator.asm immediately before each scene call
perf_scene_id:          resd 1

perf_report_done:       resd 1
perf_line:              resb PERF_LINE_BYTES

; Formatting scratch.  The MSVC x64 va_list is a pointer to a flat array of
; eight-byte argument slots (see demo_log_format.asm), so this block is filled
; by the caller and handed to asm_log_vformat directly.
perf_args:              times PERF_NARGS resq 1

section .data
align 8
perf_one_million:       dq 1000000.0

perf_stage_names:
        dq perf_name_copy
        dq perf_name_present
        dq perf_name_wait
        dq perf_name_compose
        dq perf_name_total
perf_scene_names:
        dq perf_name_scene0
        dq perf_name_scene1
        dq perf_name_scene2
        dq perf_name_scene3
        dq perf_name_scene4
        dq perf_name_scene5
        dq perf_name_scene6
        dq perf_name_scene7
        dq perf_name_scene8

perf_msg_calib:    db "[perf] tsc %llu Hz; qpc %llu Hz; probe dtsc=%llu dqpc=%llu; range %u us; buckets %u us", 10, 0
perf_msg_calib_len:  equ $ - perf_msg_calib
perf_msg_fmtfail:  db "[perf] INTERNAL: a perf report format string is outside the formatter grammar; that line was dropped", 10, 0
perf_msg_fmtfail_len: equ $ - perf_msg_fmtfail
perf_msg_badclock: db "[perf] TSC calibration FAILED (dtsc=%llu dqpc=%llu qpc_hz=%llu derived_hz=%llu); stage timings are unavailable and every value below is invalid", 10, 0
perf_msg_badclock_len: equ $ - perf_msg_badclock
perf_msg_open:      db "[perf] ---- stage timings (microseconds) ----", 10, 0
perf_msg_open_len:  equ $ - perf_msg_open
perf_msg_hdr:       db "[perf] %-8s %10llu %10llu %10llu %10llu %10llu %10llu", 10, 0
perf_msg_hdr_len:   equ $ - perf_msg_hdr
perf_msg_hdrnames:  db "[perf] stage       frames        mean          p50          p95          p99          max", 10, 0
perf_msg_hdrnames_len: equ $ - perf_msg_hdrnames
perf_msg_sceneopen: db "[perf] ---- per-scene compose (microseconds) ----", 10, 0
perf_msg_sceneopen_len: equ $ - perf_msg_sceneopen
perf_msg_scenenames: db "[perf] id        scene                     frames        mean          p50          p95          p99          max", 10, 0
perf_msg_scenenames_len: equ $ - perf_msg_scenenames
perf_msg_scene:     db "[perf] %-9llu %-24s %10llu %10llu %10llu %10llu %10llu %10llu", 10, 0
perf_msg_scene_len: equ $ - perf_msg_scene
perf_msg_totopen:   db "[perf] ---- totals ----", 10, 0
perf_msg_totopen_len: equ $ - perf_msg_totopen
perf_msg_total:     db "[perf] frames=%llu wall_us=%llu fps=%.2f budget_60hz_us=16667 mean_compose_us=%llu worst_compose_us=%llu overflow=%llu", 10, 0
perf_msg_total_len: equ $ - perf_msg_total

perf_name_copy:        db "copy", 0
perf_name_present:     db "present", 0
perf_name_wait:        db "wait", 0
perf_name_compose:     db "compose", 0
perf_name_total:       db "total", 0
perf_name_scene0:      db "unattributed", 0
perf_name_scene1:      db "oko + szklo", 0
perf_name_scene2:      db "swiatynia city", 0
perf_name_scene3:      db "tunel + wygibasy", 0
perf_name_scene4:      db "processorek Nevosolek", 0
perf_name_scene5:      db "torus ustep village", 0
perf_name_scene6:      db "gratki", 0
perf_name_scene7:      db "gratki + woda", 0
perf_name_scene8:      db "nad czerwonym lampa", 0

section .text

; --------------------------------------------------------------- helpers --

; uint64_t vk_perf_tsc(void)
; Leaf: no stack use, no calls, so callers need no particular RSP alignment
; and no shadow space.  Returns the 64-bit TSC in rax.
;
; RDTSC returns EDX:EAX.  The combination is a shift-left of EDX followed by
; an OR; note that SHRD rax,rdx,32 is NOT equivalent here, because it yields
; (RAX>>32)|(RDX<<32) = RDX:0 and throws the low half away.
vk_perf_tsc:
        rdtsc
        shl     rdx, 32
        or      rax, rdx
        ret

; ------------------------------------------------------------------------
; void vk_perf_record(uint32_t stage, uint32_t us)
;   ecx = stage id, edx = whole microseconds (already converted).
; Core accumulator: count / total / max plus one histogram bucket.  Stages
; below PERF_NSTAGED also stage into the running per-frame slots that the
; boundary handler uses to derive COMPOSE.
;
; Leaf.  No stack use and no calls, so caller alignment does not matter.
; ------------------------------------------------------------------------
vk_perf_record:
        cmp     dword [rel perf_tsc_ready], 0
        je      .ret
        mov     r8d, ecx                     ; r8d = stage
        mov     r9d, edx                     ; r9d = us
        cmp     r8d, PERF_NSTAGES
        jae     .ret
        test    r9d, r9d
        js      .ret

        ; ---- stage into the running frame slots ----
        cmp     r8d, PERF_NSTAGED
        jae     .no_stage
        lea     rax, [rel perf_cur]
        lea     rax, [rax + r8*8]
        add     [rax], r9
.no_stage:

        ; ---- count ----
        lea     rax, [rel perf_stage_count]
        lea     rax, [rax + r8*8]
        inc     qword [rax]

        ; ---- total ----
        lea     rax, [rel perf_stage_total]
        lea     rax, [rax + r8*8]
        movsxd  rcx, r9d
        add     [rax], rcx

        ; ---- max ----
        lea     rax, [rel perf_stage_max]
        lea     rax, [rax + r8*8]
        mov     ecx, [rax]
        cmp     r9d, ecx
        cmovg   ecx, r9d
        mov     [rax], ecx

        ; ---- histogram bucket ----
        mov     r11, r8
        imul    r11, PERF_NBUCKETS           ; scale 4096 is not encodable
        mov     eax, r9d
        shr     eax, PERF_BUCKET_SHIFT
        lea     rcx, [rel perf_hist]
        lea     rcx, [rcx + r11*4]
        cmp     eax, PERF_NBUCKETS-1
        jae     .overflow
        lea     rdx, [rcx + rax*4]
        inc     dword [rdx]
        ret
.overflow:
        lea     rax, [rel perf_stage_overflow]
        lea     rax, [rax + r8*8]
        inc     qword [rax]
        ret
.ret:
        ret

; ------------------------------------------------------------------------
; void vk_perf_stamp_begin(uint32_t slot)
;   ecx = slot.  Reads the TSC and parks it in this module's own slot table.
;
; The stamp deliberately does NOT live in the caller's frame.  The three
; instrumented call sites are large functions with hand-written prologues, and
; the only spare word at rsp+0x20 is the outgoing 5th-argument slot: a value
; parked there can be overwritten by any callee that takes five arguments, and
; an over-long sub rsp in a hand-counted frame silently breaks the ABI.  Keeping
; the stamps here means a choke point only has to set ecx and call.
; ------------------------------------------------------------------------
vk_perf_stamp_begin:
        push    rbx
        lea     rbx, [rel perf_stamp]
        rdtsc
        shl     rdx, 32
        or      rax, rdx
        mov     [rbx + rcx*8], rax
        pop     rbx
        ret

; ------------------------------------------------------------------------
; void vk_perf_stamp_end(uint32_t slot, uint32_t stage)
;   ecx = slot, edx = stage id.  Converts (now - stamp) to microseconds and
; forwards to vk_perf_record.
;
; The conversion result is clamped to the histogram range before it becomes an
; int32: a multi-second stall (debugger break, machine suspend) would otherwise
; overflow the signed microsecond field and be discarded, hiding exactly the
; frame an engineer is looking for.
; ------------------------------------------------------------------------
vk_perf_stamp_end:
        cmp     dword [rel perf_tsc_ready], 0
        je      .ret
        push    rbx
        push    r12
        push    r13
        sub     rsp, 0x20                    ; RSP%16 == 0 at the calls below
        mov     r12d, ecx                    ; r12d = slot
        mov     r13d, edx                    ; r13d = stage
        lea     rbx, [rel perf_stamp]
        mov     rbx, [rbx + r12*8]
        call    vk_perf_tsc
        sub     rax, rbx
        test    rax, rax
        js      .ret                         ; clock went backwards
        cvtsi2sd xmm0, rax
        mulsd   xmm0, [rel perf_us_per_tsc]
        cvttsd2si eax, xmm0
        test    eax, eax
        jns     .no_clamp
        xor     eax, eax                     ; conversion overflowed
        jmp     .emit
.no_clamp:
        cmp     eax, PERF_HIST_RANGE_US
        jbe     .emit
        mov     eax, PERF_HIST_RANGE_US
.emit:
        mov     ecx, r13d
        mov     edx, eax
        call    vk_perf_record
        add     rsp, 0x20
        pop     r13
        pop     r12
        pop     rbx
.ret:
        ret

; ------------------------------------------------------------------------
; void vk_perf_frame_close(void)
; Called from waitVbl once the pacing tick has completed; that instant is the
; frame boundary.  Derives TOTAL (boundary to boundary) and COMPOSE
; (boundary to boundary minus the staged copy/present/wait), then attributes
; COMPOSE to the active scene.
; ------------------------------------------------------------------------
vk_perf_frame_close:
        cmp     dword [rel perf_tsc_ready], 0
        je      .ret
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    r12
        push    r13
        push    r14
        push    r15
        sub     rsp, 0x28                    ; RSP%16 == 0 at every CALL

        call    vk_perf_tsc
        mov     rbx, rax                     ; rbx = now
        mov     r14, [rel perf_last_boundary]
        mov     [rel perf_last_boundary], rbx
        sub     rax, r14
        mov     r15, rax                     ; r15 = frame period, TSC counts

        ; TOTAL in microseconds -> r12d, clamped to the histogram range for
        ; the same overflow reason as vk_perf_add.
        cvtsi2sd xmm0, r15
        mulsd   xmm0, [rel perf_us_per_tsc]
        cvttsd2si eax, xmm0
        test    eax, eax
        jns     .total_no_clamp
        xor     eax, eax
        jmp     .total_done
.total_no_clamp:
        cmp     eax, PERF_HIST_RANGE_US
        jbe     .total_done
        mov     eax, PERF_HIST_RANGE_US
.total_done:
        mov     r12d, eax

        ; staged COPY + PRESENT + WAIT -> r13
        mov     rax, [rel perf_cur + PERF_STAGE_COPY*8]
        mov     rcx, [rel perf_cur + PERF_STAGE_PRESENT*8]
        add     rax, rcx
        mov     rcx, [rel perf_cur + PERF_STAGE_WAIT*8]
        add     rax, rcx
        mov     r13, rax

        ; COMPOSE = TOTAL - accounted, floored at zero -> ebx
        mov     eax, r12d
        sub     eax, r13d
        jns     .compose_ok
        xor     eax, eax
.compose_ok:
        mov     ebx, eax

        mov     ecx, PERF_STAGE_TOTAL
        mov     edx, r12d
        call    vk_perf_record
        mov     ecx, PERF_STAGE_COMPOSE
        mov     edx, ebx
        call    vk_perf_record

        ; ---- attribute COMPOSE to the active scene ----
        mov     r8d, [rel perf_scene_id]
        test    r8d, r8d
        jz      .reset
        cmp     r8d, PERF_NSCENES
        jbe     .scene_ok
        xor     r8d, r8d
.scene_ok:
        lea     rdx, [rel perf_scene_count]
        lea     rdx, [rdx + r8*8]
        inc     qword [rdx]
        lea     rdx, [rel perf_scene_total]
        lea     rdx, [rdx + r8*8]
        movsxd  rax, ebx
        add     [rdx], rax
        lea     rdx, [rel perf_scene_max]
        lea     rdx, [rdx + r8*8]
        mov     eax, [rdx]
        cmp     ebx, eax
        cmovg   eax, ebx
        mov     [rdx], eax
        mov     eax, ebx
        shr     eax, PERF_BUCKET_SHIFT
        cmp     eax, PERF_NBUCKETS-1
        jae     .reset
        mov     r11, r8
        imul    r11, PERF_NBUCKETS
        lea     rdx, [rel perf_scene_hist]
        lea     rdx, [rdx + r11*4]
        lea     rdx, [rdx + rax*4]
        inc     dword [rdx]
.reset:
        ; ---- reset the per-frame staging slots ----
        mov     qword [rel perf_cur], 0
        mov     qword [rel perf_cur + 8], 0
        mov     qword [rel perf_cur + 16], 0
        inc     qword [rel perf_frame_seq]

        add     rsp, 0x28
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbx
        pop     rbp
.ret:
        ret

; ------------------------------------------------------------------ init --
; void vk_perf_init(void)
;
; Calibrates the TSC against QueryPerformanceCounter by measuring both across a
; ~2 ms window.  Deriving the TSC rate this way rather than assuming it equals
; the QPC frequency matters: on machines where QPC is sourced from the HPET the
; two differ by a large factor (a 10 MHz HPET against a multi-GHz TSC), and
; assuming equality would silently scale every measurement by that factor.
;
; The sanity check exists because this module is a measurement tool: if the
; clock cannot be calibrated, the report says so instead of publishing zeros
; that read like real data.
vk_perf_init:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x40                    ; RSP%16 == 0 at every CALL

        ; QPC frequency (used as the time reference, and reported for context)
        lea     rcx, [rel perf_qpc_hz]
        call    QueryPerformanceFrequency
        mov     rax, [rel perf_qpc_hz]
        test    rax, rax
        jz      .not_sane

        ; threshold = qpc_hz / 500  (a ~2 ms measurement window)
        mov     rbx, rax
        xor     edx, edx
        mov     ecx, 500
        div     rcx
        mov     [rel perf_cal_threshold], rax
        test    rax, rax
        jz      .not_sane

        ; t0/q0
        call    vk_perf_tsc
        mov     [rel perf_cal_t0], rax
        lea     rcx, [rel perf_cal_q0]
        call    QueryPerformanceCounter

        ; spin until the QPC reference has advanced by the window
.wait:
        lea     rcx, [rel perf_cal_q1]
        call    QueryPerformanceCounter
        mov     rax, [rel perf_cal_q1]
        sub     rax, [rel perf_cal_q0]
        cmp     rax, [rel perf_cal_threshold]
        jb      .wait

        ; t1
        call    vk_perf_tsc
        mov     [rel perf_cal_t1], rax

        ; delta_tsc / delta_q  ->  TSC rate = that * qpc_hz
        mov     rax, [rel perf_cal_t1]
        sub     rax, [rel perf_cal_t0]
        mov     r14, rax                     ; r14 = delta_tsc
        test    r14, r14
        jz      .not_sane
        mov     rax, [rel perf_cal_q1]
        sub     rax, [rel perf_cal_q0]
        mov     r15, rax                     ; r15 = delta_q
        test    r15, r15
        jz      .not_sane

        cvtsi2sd xmm0, r14
        cvtsi2sd xmm1, r15
        divsd   xmm0, xmm1                   ; xmm0 = delta_tsc / delta_q
        cvtsi2sd xmm1, qword [rel perf_qpc_hz]    ; integer quantity: CVTSI2SD
        mulsd   xmm0, xmm1                   ; xmm0 = TSC Hz
        cvttsd2si rax, xmm0
        mov     [rel perf_tsc_hz], rax
        test    rax, rax
        js      .not_sane
        jz      .not_sane

        ; us_per_tsc = 1e6 / TSC Hz.  Elapsed microseconds are the TSC delta
        ; times this factor, i.e. a division by the TSC rate.  Storing the
        ; reciprocal rather than the rate keeps the per-mark work to one
        ; multiply, so the hot path never has to divide.
        ;
        ; MOVSD, not CVTSI2SD: CVTSI2SD converts its source *as a signed
        ; integer*, so it would interpret the double 1000000.0 as the integer
        ; 4696730166065498112 and yield a us-per-TSC factor of ~1.3e9 instead
        ; of ~2.8e-4, which silently scales every measurement to zero.
        movsd   xmm0, [rel perf_one_million]
        cvtsi2sd xmm1, rax
        divsd   xmm0, xmm1
        movsd   [rel perf_us_per_tsc], xmm0

        ; A real x64 TSC always runs in the megahertz-to-gigahertz range. This
        ; is an absolute band rather than a ratio against the QPC reference,
        ; because on machines where QPC is sourced from a 10 MHz HPET the two
        ; legitimately differ by hundreds of times.
        mov     rax, [rel perf_tsc_hz]
        mov     rbx, 10000000                 ; 10 MHz
        cmp     rax, rbx
        jb      .not_sane
        mov     rbx, 10000000000              ; 10 GHz
        cmp     rax, rbx
        ja      .not_sane
        call    vk_perf_tsc
        mov     [rel perf_last_boundary], rax
        mov     dword [rel perf_tsc_ready], 1
        mov     dword [rel perf_tsc_sane], 1
        jmp     .out
.not_sane:
        ; Emit the raw probe evidence so a failed calibration is debuggable
        ; instead of silent.
        mov     rax, [rel perf_cal_t1]
        sub     rax, [rel perf_cal_t0]
        mov     [rel perf_args], rax                     ; delta TSC counts
        mov     rax, [rel perf_cal_q1]
        sub     rax, [rel perf_cal_q0]
        mov     [rel perf_args + 8], rax                 ; delta QPC counts
        mov     rax, [rel perf_qpc_hz]
        mov     [rel perf_args + 16], rax
        mov     rax, [rel perf_tsc_hz]
        mov     [rel perf_args + 24], rax
        lea     rcx, [rel perf_msg_badclock]
        mov     edx, perf_msg_badclock_len
        call    perf_emit
.out:
        add     rsp, 0x40
        pop     rbp
        ret

; ------------------------------------------------------------- reporting --

; uint32_t perf_percentile(uint64_t histBase /*rcx*/, uint64_t count /*rdx*/,
;                          uint32_t permille /*r8d*/)
; Scans a histogram and returns the bucket's microsecond value for the
; requested percentile.  Returns 0 for an empty histogram.
perf_percentile:
        push    rbx
        test    rdx, rdx
        jz      .zero
        mov     rbx, rcx                     ; rbx = histogram base
        mov     rax, rdx
        movsxd  rcx, r8d
        imul    rax, rcx                      ; count * permille
        add     rax, 999                      ; ceil for the division below
        mov     ecx, 1000
        cqo
        idiv    rcx
        test    rax, rax
        jnz     .have_target
        mov     rax, 1
.have_target:
        xor     r9d, r9d                     ; bucket index
        xor     r10d, r10d                   ; running count
.scan:
        mov     r11d, [rbx + r9*4]
        test    r11d, r11d
        jz      .next
        add     r10d, r11d
        cmp     r10d, eax
        jae     .hit
.next:
        inc     r9d
        cmp     r9d, PERF_NBUCKETS
        jb      .scan
        mov     eax, PERF_HIST_RANGE_US      ; ran off the end
        pop     rbx
        ret
.hit:
        mov     eax, r9d
        shl     eax, PERF_BUCKET_SHIFT
        pop     rbx
        ret
.zero:
        xor     eax, eax
        pop     rbx
        ret

; void perf_emit(rcx = fmt, edx = fmtLen)
; Formats perf_args[] through the production formatter and writes one line.
; The formatter only accepts a proven grammar and signals anything outside it
; with -1.  A dropped line would otherwise look like an empty measurement, so
; a failure is reported explicitly rather than swallowed.
perf_emit:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x40                    ; RSP%16 == 0 at the CALL
        mov     r8, rcx
        lea     rcx, [rel perf_line]
        mov     edx, PERF_LINE_BYTES
        lea     r9, [rel perf_args]
        call    asm_log_vformat
        test    eax, eax
        jl      .failed
        mov     edx, eax
        lea     rcx, [rel perf_line]
        call    vk_engine_win32_log_write_v1
        jmp     .done
.failed:
        lea     rcx, [rel perf_msg_fmtfail]
        mov     edx, perf_msg_fmtfail_len
        call    vk_engine_win32_log_write_v1
.done:
        add     rsp, 0x40
        pop     rbp
        ret

; void perf_emit_raw(rcx = bytes, edx = length)
; Write a pre-formatted byte run to the log sink.  Used for the static
; section banners so they do not need a format string.
perf_emit_raw:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x20                    ; RSP%16 == 0 at the CALL
        mov     r10, rcx
        mov     r11d, edx
        cmp     r11d, PERF_LINE_BYTES
        jbe     .ok
        mov     r11d, PERF_LINE_BYTES
.ok:
        mov     rcx, r10
        mov     edx, r11d
        call    vk_engine_win32_log_write_v1
        add     rsp, 0x20
        pop     rbp
        ret

; uint64_t perf_stage_stat(uint32_t stage /*ecx*/, uint32_t which /*edx*/)
;   which: 0 count, 1 total, 2 max, 3 overflow
perf_stage_stat:
        lea     rax, [rel perf_stage_count]
        test    edx, edx
        jz      .have
        lea     rax, [rel perf_stage_total]
        dec     edx
        jz      .have
        lea     rax, [rel perf_stage_max]
        dec     edx
        jz      .have
        lea     rax, [rel perf_stage_overflow]
.have:
        lea     rax, [rax + rcx*8]
        mov     rax, [rax]
        ret

; void vk_perf_report(void)
; Idempotent.  Writes the calibration line, the per-stage table, the per-scene
; compose table, and the run totals to the log.
vk_perf_report:
        cmp     dword [rel perf_tsc_ready], 0
        je      .ret
        cmp     dword [rel perf_report_done], 0
        jne     .ret
        mov     dword [rel perf_report_done], 1

        push    rbp
        mov     rbp, rsp
        push    rbx
        push    r12
        push    r13
        push    r14
        push    r15
        ; Six pushes take RSP%16 from 8 to 8, so the frame must be 0x28 (not
        ; 0x30) to land on 0 at every CALL inside this function.
        sub     rsp, 0x28

        ; ---- calibration ----
        mov     rax, [rel perf_tsc_hz]
        mov     [rel perf_args], rax
        mov     rax, [rel perf_qpc_hz]
        mov     [rel perf_args + 8], rax
        mov     rax, [rel perf_cal_t1]
        sub     rax, [rel perf_cal_t0]
        mov     [rel perf_args + 16], rax
        mov     rax, [rel perf_cal_q1]
        sub     rax, [rel perf_cal_q0]
        mov     [rel perf_args + 24], rax
        mov     qword [rel perf_args + 32], PERF_HIST_RANGE_US
        mov     qword [rel perf_args + 40], PERF_BUCKET_US
        lea     rcx, [rel perf_msg_calib]
        mov     edx, perf_msg_calib_len
        call    perf_emit

        cmp     dword [rel perf_tsc_sane], 0
        jne     .clock_ok
        lea     rcx, [rel perf_msg_badclock]
        mov     edx, perf_msg_badclock_len
        call    perf_emit_raw
        jmp     .ret_done
.clock_ok:

        ; ================= per-stage table =================
        lea     rcx, [rel perf_msg_open]
        mov     edx, perf_msg_open_len
        call    perf_emit
        lea     rcx, [rel perf_msg_hdrnames]
        mov     edx, perf_msg_hdrnames_len
        call    perf_emit

        xor     r14d, r14d                   ; stage index
.stage_loop:
        cmp     r14d, PERF_NSTAGES
        jae     .stage_done

        ; r15 = frames, rbx = histogram base, r12 = mean
        mov     ecx, r14d
        xor     edx, edx
        call    perf_stage_stat
        mov     r15, rax                     ; r15 = frames

        mov     rax, r14
        imul    rax, PERF_HIST_BYTES
        lea     rbx, [rel perf_hist]
        add     rbx, rax                     ; rbx = hist base

        mov     ecx, r14d
        mov     edx, 1
        call    perf_stage_stat              ; rax = total
        test    r15, r15
        jz      .stage_mean_zero
        mov     rcx, rax
        xor     rdx, rdx
        div     r15
        jmp     .stage_mean_have
.stage_mean_zero:
        xor     eax, eax
.stage_mean_have:
        mov     r12, rax                     ; r12 = mean

        lea     rax, [rel perf_stage_names]
        mov     rax, [rax + r14*8]
        mov     [rel perf_args], rax
        mov     [rel perf_args + 8], r15
        mov     [rel perf_args + 16], r12

        mov     rcx, rbx
        mov     rdx, r15
        mov     r8d, 500
        call    perf_percentile
        mov     [rel perf_args + 24], rax
        mov     rcx, rbx
        mov     rdx, r15
        mov     r8d, 950
        call    perf_percentile
        mov     [rel perf_args + 32], rax
        mov     rcx, rbx
        mov     rdx, r15
        mov     r8d, 990
        call    perf_percentile
        mov     [rel perf_args + 40], rax

        mov     ecx, r14d
        mov     edx, 2
        call    perf_stage_stat
        mov     [rel perf_args + 48], rax

        lea     rcx, [rel perf_msg_hdr]
        mov     edx, perf_msg_hdr_len
        call    perf_emit

        inc     r14d
        jmp     .stage_loop
.stage_done:

        ; ================= per-scene compose =================
        lea     rcx, [rel perf_msg_sceneopen]
        mov     edx, perf_msg_sceneopen_len
        call    perf_emit
        lea     rcx, [rel perf_msg_scenenames]
        mov     edx, perf_msg_scenenames_len
        call    perf_emit

        xor     r14d, r14d                   ; scene row
.scene_loop:
        cmp     r14d, PERF_NSCENES_ROWS
        jae     .scene_done

        lea     rdx, [rel perf_scene_count]
        lea     rdx, [rdx + r14*8]
        mov     r15, [rdx]                    ; r15 = frames

        mov     rax, r14
        imul    rax, PERF_HIST_BYTES
        lea     rbx, [rel perf_scene_hist]
        add     rbx, rax                     ; rbx = hist base

        lea     rdx, [rel perf_scene_total]
        lea     rdx, [rdx + r14*8]
        mov     rax, [rdx]
        test    r15, r15
        jz      .scene_mean_zero
        mov     rcx, rax
        xor     rdx, rdx
        div     r15
        jmp     .scene_mean_have
.scene_mean_zero:
        xor     eax, eax
.scene_mean_have:
        mov     r12, rax                     ; r12 = mean

        mov     [rel perf_args], r14
        lea     rax, [rel perf_scene_names]
        mov     rax, [rax + r14*8]
        mov     [rel perf_args + 8], rax
        mov     [rel perf_args + 16], r15
        mov     [rel perf_args + 24], r12

        mov     rcx, rbx
        mov     rdx, r15
        mov     r8d, 500
        call    perf_percentile
        mov     [rel perf_args + 32], rax
        mov     rcx, rbx
        mov     rdx, r15
        mov     r8d, 950
        call    perf_percentile
        mov     [rel perf_args + 40], rax
        mov     rcx, rbx
        mov     rdx, r15
        mov     r8d, 990
        call    perf_percentile
        mov     [rel perf_args + 48], rax

        lea     rdx, [rel perf_scene_max]
        lea     rdx, [rdx + r14*8]
        mov     rax, [rdx]
        mov     [rel perf_args + 56], rax

        lea     rcx, [rel perf_msg_scene]
        mov     edx, perf_msg_scene_len
        call    perf_emit

        inc     r14d
        jmp     .scene_loop
.scene_done:

        ; ================= totals =================
        lea     rcx, [rel perf_msg_totopen]
        mov     edx, perf_msg_totopen_len
        call    perf_emit

        mov     ecx, PERF_STAGE_TOTAL
        xor     edx, edx
        call    perf_stage_stat
        mov     r15, rax                      ; r15 = frames
        mov     [rel perf_args], rax

        mov     ecx, PERF_STAGE_TOTAL
        mov     edx, 1
        call    perf_stage_stat
        mov     rbx, rax                      ; rbx = wall_us
        mov     [rel perf_args + 8], rax

        ; fps = frames * 1e6 / wall_us  (double)
        mov     rcx, r15                      ; frames
        cvtsi2sd xmm0, rcx
        movsd   xmm1, [rel perf_one_million]
        mulsd   xmm0, xmm1
        test    rbx, rbx                      ; wall_us
        jz      .fps_zero
        cvtsi2sd xmm1, rbx
        divsd   xmm0, xmm1
        jmp     .fps_have
.fps_zero:
        xorps   xmm0, xmm0
.fps_have:
        movsd   [rel perf_args + 16], xmm0

        ; mean compose
        mov     ecx, PERF_STAGE_COMPOSE
        xor     edx, edx
        call    perf_stage_stat
        mov     rbx, rax                      ; rbx = frames with a compose sample
        mov     ecx, PERF_STAGE_COMPOSE
        mov     edx, 1
        call    perf_stage_stat
        test    rbx, rbx
        jz      .compose_mean_zero
        mov     rcx, rax
        xor     rdx, rdx
        div     rbx
        jmp     .compose_mean_have
.compose_mean_zero:
        xor     eax, eax
.compose_mean_have:
        mov     [rel perf_args + 24], rax

        mov     ecx, PERF_STAGE_COMPOSE
        mov     edx, 2
        call    perf_stage_stat
        mov     [rel perf_args + 32], rax

        mov     ecx, PERF_STAGE_TOTAL
        mov     edx, 3
        call    perf_stage_stat
        mov     [rel perf_args + 40], rax

        lea     rcx, [rel perf_msg_total]
        mov     edx, perf_msg_total_len
        call    perf_emit

        add     rsp, 0x28
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbx
        pop     rbp
.ret_done:
.ret:
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
