# CPU Lighting and Shadow Architecture

- **Document type:** target architecture and staged implementation record.
- **Review date:** 2026-12-04.
- **Scope:** optional enhanced CPU renderer and future reusable software-rendering core.
- **Compatibility boundary:** the DOS renderer and shipped exact VOODKA product remain unchanged. New physically based lighting belongs to the enhanced/reference path.
- **Local artifact availability:** `port/build/...` paths below identify provenance at the time of capture. They are ignored, disposable outputs and are not guaranteed to remain in a checkout; the 2026-12-03 finalization removed the entire local build tree (§12.154). Checked-in review images remain under `docs/lighting-shadow-captures/`.
- **Current milestone:** L0-L14 are implemented in the opt-in enhanced/reference renderer; L15 scene integration is active. The default `camera-source-legacy-look-preview` preserves P1's palette-authored glass/ring, P5's palette-authored world response, and P8's metallic palette response while applying camera-source lighting to P2/P3/P4. Matched-trace P5 and P8 phase comparisons show lower exact-image error with palette response retained; `camera-source-preview` remains the explicit all-lit profile, and `camera-source-legacy-p1-preview` preserves the earlier P1-only policy. P1 and P8 use the legacy camera transform by default; P3/P4 keep the floating transform. The exact and shipped classic renderers are unchanged. Full live playback has reached the pinned P1-P5 endpoints and the P8 same-host exact-control endpoint on one Ryzen 5 3600 host with zero renderer fallback/audio underruns. Historical full-scene parity, endpoint-audible synchronization, visual sign-off, and representative-CPU frame-time qualification remain open. Recorded P5 overall p99 near 42.9 ms and the P2 GGX specialization's raster-stage win are not whole-frame 60 Hz qualifications; see §§12.28-12.29 and current P1/P8 checkpoints in §§12.184, 12.194, and 12.198. Temporal shadow-query reuse passes synthetic correctness/query-count gates; BRDF work remains per frame and no whole-frame timing gain is established.
- **Latest worker-scaling evidence:** On one Ryzen 5 3600, P2 at eight workers had presentation p99 of 14.699–16.269 ms across three full runs; one and two workers were slower. P5 at eight workers still had scene-wide p99 of 42.919–42.936 ms, while new lit frames stayed at 14.416–14.447 ms p99 because 111 of 112 long gaps per run were compatibility presentations. These prior single-host measurements used the build/settings described in §12.29 and do not qualify other CPU classes.
- **Earlier P2/P5 full-scene repeat (pre-paired-GGX binary):** On one Ryzen 5 3600, P2 fixed-quality renderer p99 medians were 23.788 ms at four workers and 20.228 ms at eight workers; all six samples missed 16.667 ms. P5 four-worker new-renderer p99 median/max was 16.037/21.460 ms; overall presentation p99 near 42.9 ms was dominated by compatibility presentations. Every run matched same-host exact presentation/audio endpoints with zero gaps, renderer fallbacks, and audio underruns. See §12.140; newer P2 measurements are in §12.149.
- **Latest current-binary P3 repeat:** Three paired four-worker fixed-quality full-scene runs reached `0x0D3E`, matched exact-control presentation/audio endpoints, and had zero gaps, fallbacks, or underruns. Presentation p99 was 15.103–15.168 ms and lit-renderer p99 was 15.126–15.280 ms on the Ryzen 5 3600. All six p99 values were below 16.667 ms; this qualifies only this P3 profile and CPU. See §12.148.
- **Latest current-binary P2 repeat:** Three paired six-worker fixed runs all reached `0x0B3F` and matched exact-control presentation/audio endpoints with zero gaps, fallbacks, or underruns; lit-renderer p99 was 19.352–20.887 ms. Three recording-free eight-worker adaptive runs did activate the lighting-rate action and complete the P2/audio window, but presentation p99 was 23.702–26.231 ms. Neither setting meets the 16.667 ms target on this run series; see §12.149.
- **Latest P2 camera-light scheduler check (2026-12-04):** Lowering the generic tile-parallel primitive threshold from 48 to 32 allows the 38-primitive P2 camera-light span to use the tile executor. Three eight-worker live runs reached `0x0B3F`, matched exact-control presentation/audio endpoints, and had zero gaps, fallbacks, or audio underruns; renderer p99 was 16.152, 14.557, and 14.870 ms. An eight-worker unpaced replay produced the same enhanced sample hash as the earlier four-worker replay, and full Release CTest passed 202/204 with zero failures and two environment-dependent skips. This meets the 16.667 ms renderer p99 target on one Ryzen 5 3600, but no alternating same-binary baseline repeats or other-CPU validation are available, so no frame-time improvement or general performance qualification is claimed (§12.202).
- **Latest current-binary P2 pair-mode evidence:** A same-trace eight-worker unpaced replay produced byte-identical full presentation streams in paired and scalar modes; median QPC presentation-interval p99 was 18.678 ms paired and 23.265 ms scalar. Both still miss 16.667 ms. Paced live runs vary with worker count and scheduling (four-worker p99 medians 18.966/20.810 ms paired/scalar; eight-worker 17.973/14.435 ms), so the paired advantage is workload-specific and does not qualify live playback. See §§12.185–12.187.
- **Earlier adaptive P2 playback (pre-paired-GGX binary):** Three paired full-scene runs used eight workers, scale 1, and live audio. The adaptive controller activated the lower-lighting-rate action for 368–639 frames per run. New-renderer p99 was 16.378, 16.431, and 17.822 ms, versus 21.924, 19.803, and 15.905 ms for the same-binary fixed-quality runs. Adaptive median p99 was 17.0% lower, but one of three samples still exceeded the 16.667 ms target. All runs reached `0x0B3F`, matched exact-control presentation/audio endpoints, and had zero gaps, fallbacks, and underruns. This is historical one-CPU evidence; the current paired-GGX binary results are in §12.149 and still miss the target. Earlier scale-2 startup comparisons remain in §§12.31 and 12.36.
- **Latest paired lighting-kernel result:** The allocation-free two-lane SSE2 co-aligned GGX evaluator passes 73,728 scalar-oracle math cases with maximum absolute error `1.42e-14`. It is now integrated behind material/light/feature eligibility gates, preserves byte-identical full-frame RGBA against the scalar P2 fixture at one and four workers, and lowers the paired fixture median at both worker counts. Three profiled full P2 paired/scalar runs show 26.9% lower median worker CPU nanoseconds per shaded sample and 14.1% lower median raster wall nanoseconds per shaded sample. Paced presentation p99 remains noisy and no whole-scene frame-time target is claimed. See §§12.143–12.147.
- **Latest paired local-light kernel:** The two-lane SSE2 point/spot sampler is integrated into the eligible camera-source pair path, with scalar fallback for invalid or numerically unsafe inputs. Across three alternating Release microbenchmark processes on a Ryzen 5 3600, paired sampling measured 10.81–11.07 ns/sample versus 13.20–13.59 ns/sample for two scalar calls (median-of-process medians 10.85/13.54 ns, 19.9% lower). A same-binary P2 exact-trace A/B aligned 3,511 presentations through `0x0B3F`, with zero mismatches/fallbacks and identical enhanced sample hashes. The paced four-worker P2 replay matched exact presentation/audio endpoints with zero gaps, fallbacks, or underruns, but presentation p99 was 18.243 ms, above 16.667 ms. Release All passed 202 tests and skipped the AVX2-only and absent-OMF checks. See §12.188.
- **Latest paced P2 pair/scalar repeat:** Three four-worker audio-enabled runs per mode all completed `0x0B3F` with zero gaps, fallbacks, or underruns. Median presentation/new-renderer p99 was 18.669/18.786 ms paired and 16.830/16.951 ms scalar; the run ranges overlap and both modes remain above the renderer p99 budget. This does not support a scene-level paired speedup or a 60 Hz P2 qualification. See §12.189.
- **Latest P2 lighting attribution:** At scale 1 with eight workers on one Release build, the matched unlit P2 run measured presentation p50/p95/p99 of 14.283/14.369/14.417 ms; the camera-source run measured 14.283/14.380/20.902 ms. All 39 over-target lit intervals came from new renderer frames; none came from compatibility presentations. Three follow-up camera-source runs after an exact co-aligned GGX simplification measured p99 20.670–20.824 ms. The repeated 38-triangle hot segment remains the frame-time bottleneck; no 60 Hz p99 claim is made. See §12.32.
- **Latest P2 attribute-work measurement:** The camera-source pixel path now skips tangent and UV interpolation when no bound surface or occlusion map consumes those attributes. Across three before/after full P2 runs at scale 1 and eight workers, median-of-run aggregate material-worker p95/p99 fell from 38.331/44.007 ms to 36.339/40.078 ms. Presentation p99 stayed effectively unchanged at 20.723/20.721 ms, above the 16.667 ms target. See §12.33; no whole-frame performance claim is made.
- **Evidence boundary:** measurements below include synthetic pilots, full live camera-source playback for P1-P5/P8, and paired exact/profile replays for P1/P3/P8 on one host. They establish implementation and same-host timeline comparison, not historical-baseline parity, cross-CPU performance, full-phase art review, or endpoint-audible qualification.
- **Latest selected-scene look-parity results:** P1 defaults to its classic integer transform and retains its palette-authored materials, nearest texture sampling, and ordered red/blue pane spans. P8 defaults to its classic integer transform and uses neutral camera-source ambient fill to preserve its authored gray metal. On a matched P8 trace at `0x240C`, the scene-aware transform reduced RGB MAE from 12.82/255 to 11.78/255 versus explicit floating transform (8.1% lower overall; 20.2% lower in the ring ROI). P1's four-checkpoint same-trace A/B reduced MAE from 2.333 to 1.130/255 (51.5%). Four P1 live runs and the final current-binary P8 live run matched same-host exact-control audio terminals with zero fallbacks/underruns; P8 presentation p99 was 14.514 ms on one Ryzen 5 3600. P3/P4 retain floating transforms. See §§12.191–12.194.
- **P5/P8 legacy-look defaults:** Current same-trace four-worker pairs show that retaining palette response is closer to exact P5 at active torus `0x1620` (7.843 vs 8.888/255), mirror `0x1900` (8.386 vs 10.318), water/ring `0x1A00` (13.207 vs 16.217), and gold exit `0x1B3F` (9.416 vs 11.384); and P8 at `0x240C` (8.696 vs 13.173) and `0x2600` (9.292 vs 13.726). The `camera-source-legacy-look-preview` default now preserves P1/P5/P8 palette response while explicit `camera-source-preview` still enables lighting across all supported 3D scenes. All event-aligned samples had zero presentation mismatches and fallbacks. See §§12.197–12.198.
- **P5 GTAO scale diagnostic:** A bounded `--lighting-gtao-radius-meters` control now tunes the existing opt-in GTAO radius from 0.01 to 100 m; it does not change the default 0.25 m or enable GTAO. On the same current P5 trace at `0x1A00`, low GTAO at 0.25 m changed 1,222 pixels by at most one channel value and left exact-image MAE effectively unchanged (16.2172 vs 16.2171/255). A 50 m radius raised MAE to 16.2656/255. Keep GTAO off for P5 legacy-look matching until a radius and sample policy demonstrates repeatable visual benefit and acceptable timing. See §12.196.
- **Latest P5 look-parity check:** The default profile now preserves P5's authored palette response. On one current exact trace, its MAE improved 11.8–18.7% over the camera-source light preview at active torus, mirror, water/ring, and gold-exit checkpoints (§12.197). The 1,048,576 W/sr P5 camera-light preview remains explicitly selectable and produces surface form, but moves every tested full frame farther from the exact image; full-phase art approval remains open.
- **Latest camera-source determinism:** Fixed P2/P5 replays using the unified camera-source profile produced identical CPU RGBA and indexed-stream hashes across 1, 4, and automatic worker selections, with zero fallbacks or audio underruns. See §12.34.
- **Latest current-build scene playback:** Earlier full live, audio-enabled camera-source-preview runs covered each supported 3D scene on one Release binary and four workers; all six reached their pinned endpoint or paired exact-control endpoint without renderer fallback or audio underruns. The current default P5 legacy-look run reached `0x1B3F` with zero fallback, frame gaps, or audio underruns; new-renderer p99 was 14.576 ms while overall p99 was 42.915 ms due to compatibility presentations, so no 60 Hz qualification is claimed. See §§12.35 and 12.197.
- **Latest point/spot hot-path work:** The enhanced renderer now computes local light direction, distance, and inverse-square attenuation in one fused call. Three paired 500,000-sample runs on the Ryzen 5 3600 measured a 6.8–7.6% median kernel reduction against the prior two-call path. Deterministic P2/P5 replays matched prior CPU RGBA and indexed hashes across 1, 4, and 8 workers. Current-build full live runs covered all six lit scenes; each reached its pinned or same-host exact-control endpoint with zero renderer fallbacks and audio underruns. In three repeated P2 runs, new-renderer p99 was 20.355–21.452 ms; three P5 scene-wide p99 values were 42.919–42.928 ms, dominated by compatibility intervals. See §12.36; no whole-scene improvement is claimed.
- **Latest guarded point/spot length path:** Finite, normal squared lengths now use a direct square root, while zero, subnormal, and overflowed squared lengths retain robust `hypot`. Three paired Release processes measured 14.02–14.21 ns p50 versus 19.36–19.71 ns for the two-call reference with matching checksums. P2/P5 fixed replay hashes remain identical across 1/4/8 workers. Three full live P2 runs still measured new-renderer p99 of 20.321–20.510 ms, overlapping the prior runs and remaining above 16.667 ms; no scene-level gain is claimed. See §12.37.
- **Latest P2 tile-scheduling comparison:** A corrected, same-executable sweep applied tile claim batches 1/2/4/8 after renderer configuration and measured three full P2 runs per value. Batch 1 had the tightest p99 range (22.008–22.252 ms); batch 2 had the lowest median p99 (20.171 ms) but a 25.988 ms outlier; batch 8 median p99 was 21.427 ms. All options missed the 16.667 ms target. The small-stage default stays at one tile to favor repeatability; the 8-tile large-stage policy remains. A final automatic-policy P2 run reached `0x0B3F` with zero fallback/underruns but measured 27.824 ms p99. See §§12.85 and 12.87; no 60 Hz qualification is claimed.
- **Latest live raster-stage profile:** Two automatic-policy P2 profiles completed through `0x0B3F` with zero renderer fallbacks and audio underruns. The latest run measured presentation p50/p95/p99 of 14.286/14.289/15.810 ms, while its renderer-stage sum p99 was 22.384 ms and raster-stage p99 was 20.889 ms. The earlier run's presentation p99 was 19.642 ms; the variation and internal stage timings do not establish sustained performance. See §12.88.

**Latest adaptive lighting-rate trial:** The explicit `--enhanced-quality=adaptive` scale-1 camera-source mode activated the lower-rate action at frame 16 in all three one-worker P2 runs, with zero renderer fallbacks and audio underruns. Across three fixed and three adaptive runs on one Ryzen 5 3600, median presentation p50/p95/p99 was 32.916/39.801/51.140 ms fixed and 33.151/39.082/51.418 ms adaptive. These results do not show a reliable frame-time improvement and remain above 16.667 ms at p99. The tier therefore remains explicit opt-in; default scale-1 enhanced rendering keeps full-rate lighting. Its synthetic work and image gates pass. See §12.38.

**Latest recording-free adaptive timing:** Three P2 runs per mode at scale 1 and eight workers measured median presentation p50/p95/p99 of 14.286/14.288/21.001 ms fixed and 14.286/14.289/21.629 ms adaptive on the same Ryzen 5 3600. The adaptive mode showed no frame-time gain; both p99 medians exceed the 16.667 ms target. The lower-rate action remains opt-in. This only covers one worker count and CPU model. See §12.38.

**Latest four-worker timing:** Three alternating fixed/adaptive P2 runs per mode measured median presentation p50/p95/p99 of 14.286/15.505/22.565 ms fixed and 14.286/15.573/22.512 ms adaptive on the same Ryzen 5 3600 and Release binary. The p99 medians differ by 0.053 ms and the run ranges overlap; this does not establish a timing win. Both p99 medians exceed 16.667 ms. See §12.39.

**Prior P3 camera-source and screen-roll review at 16 W/sr:** Three paced P3 runs reached `0x0D3E`, matched each same-host exact-control metadata/audio endpoint, and had zero underruns and renderer fallbacks. Median presentation p50/p95/p99 was 14.260/14.546/14.969 ms; median new-renderer p99 was 15.047 ms on one Ryzen 5 3600. The seven-checkpoint direct-readback review and the full event-trace replay/byte-identical white-palette endpoint are recorded in §§12.106–12.107. These runs precede the 32 W/sr profile selection; full-phase coverage, scene-art approval, historical comparison, endpoint-audible sync, and target-class performance remain open.

**Latest P3 full event replay at 32 W/sr:** Final Release Reference build `c6e7f81be26216239fa7bb9ec14f0dd21fce5b859c907745659e5e6aa49d72dc` replayed the frozen exact trace through 931 presentations and 2,498 ModPos reads, with zero presentation metadata mismatches and byte-identical indexed frame/palette stream SHA-256 `2d3b0e90390c7c9afa6ab5d7f70e97d4b814c480c30d6f725e92554cccbb7530`. The paired exact/camera D3D readback at `0x0D10` is retained under `port/build/lighting_p3_current_32wsr_validate_0d10_20261203/`; this validates replay and presentation alignment, not visual approval or performance qualification.

**Latest current-build P3 recheck (2026-12-04):** The exact live run and its ModPos event replay matched byte-for-byte across 932 presentations and 2,501 reads. Three same-binary, four-worker live camera-source runs reached `0x0D3E`, matched exact-control presentation/audio endpoints, and had zero gaps, fallbacks, or underruns; presentation p99 median/range was 15.183/14.856–15.209 ms. A separate exact/camera event replay aligned the full 932-presentation sequence and captured the 1280x800 D3D target at `0x0D10`; its full-frame RGB MAE was 3.44/255 (maximum channel delta 37). Both images and details are in §12.193. This is a current-host check, not full-phase art approval or target-class qualification.

**Latest P3 32 W/sr paced playback:** Three two-worker fixed-quality runs on the final Release binary reached `0x0C02..0x0D3E`, matched exact-control presentation/audio endpoints, and had zero gaps, fallbacks, or audio underruns. Median presentation p99 was 16.779 ms and new-renderer p99 was 18.124 ms; two of three runs exceeded 16.667 ms, so the frame-time gate remains open (§12.129).

**Latest P3 32 W/sr four-worker playback:** Three same-binary fixed-quality runs on the Ryzen 5 3600 reached `0x0C02..0x0D3E`, each matched exact-control presentation and audio endpoints, and reported zero gaps, fallbacks, and underruns. Median presentation p50/p95/p99 was 14.272/14.489/14.958 ms; median new-renderer p50/p95/p99 was 14.275/14.508/14.985 ms. All six p99 measurements were below 16.667 ms (§12.136). This qualifies this P3 profile/worker setting on this host only; two-worker, other-scene, and other-CPU results remain in scope.

**Latest P3 camera-light tuning and phase review:** The enhanced P3 profile is 32 W/sr, selected from a controlled 16/32/64 W/sr replay at `0x0D10` using one frozen exact timeline and per-read ModPos trace. Against the same exact D3D readback, mean per-pixel max-channel differences were 2.77/4.72/8.17 bytes and pixels with any channel at 254+ were 48,064/53,904/70,704. Eight current-build exact/camera D3D checkpoint pairs now cover `0x0C02`, `0x0C1E`, `0x0C37`, `0x0C3D`, `0x0D10`, `0x0D20`, `0x0D2E`, and `0x0D3E`, replayed from the same frozen source trace; the last two are byte-identical at presented D3D output. The 32 W/sr profile adds a measured response with a smaller near-clipped-pixel increase than 64 W/sr. This is a technical tuning and broader visual-evidence update, not scene-art approval; exact rendering is unchanged (§§12.128–12.130).

**Latest P3 worker-scaling follow-up:** The default worker policy selected eight workers on a Ryzen 5 3600. Three paced P3 runs completed `0x0C02..0x0D3E`, matched exact-control metadata/audio endpoints, and had zero fallbacks or underruns. Median presentation p50/p95/p99 was 14.263/14.615/15.155 ms; median new-renderer p99 was 15.174 ms (§12.111). A later three-run fixed-quality, two-worker repeat also completed `0x0C02..0x0D3E` with matching exact-control metadata/audio endpoints and no gaps, fallback, or underruns; its median presentation/new-renderer p99 was 14.944/14.979 ms (§12.127). These results qualify those settings for this P3 workload on this CPU only.

**Latest adaptive P3 work reduction:** The P3 coarse-lighting cache now obtains its palette-independent and diffuse response from one actual-albedo BRDF evaluation per cache miss instead of separate black/white evaluations. Three paced one-worker adaptive runs show 35.6% fewer evaluations per active lighting-rate frame than the earlier prewarm run. Presentation p99 varied from 16.093 to 19.379 ms (median 17.409 ms), so adaptive one-worker timing remains unqualified. Earlier two-worker startup misses were resolved for fixed quality after the pre-roll optimization; adaptive two-worker startup and timing remain unqualified. See §§12.112–12.113, 12.123, and 12.127.

**Latest P3 resolve follow-up:** A prewarmed, two-range tone-map table keeps the scalar path above 64 exposed linear radiance. Its dense scalar comparison stays within one final sRGB byte for linear-clamp, Reinhard, and ACES. Three paced one-worker adaptive runs measured median resolve p99 3.329 ms versus 3.705 ms in the prior three-run set; median presentation p99 was 15.591 ms and renderer p99 15.656 ms. One run remained an outlier at 19.977/20.805 ms, and all three still began at `0x0C04`, missing the exact `0x0C02` entry. The performance and entry gates remain open (§12.114).

**Rejected P3 adaptive lighting-rate grouping experiment:** Three one-worker paced 4×4 runs had a lower median renderer p99 than 2×2 runs, but their ranges overlapped and one run still exceeded budget. More importantly, median active-frame lighting evaluations increased 2.6% and reused samples fell 9.3%. The 4×4 change is reverted; the 2×2 grouping remains. See §12.116.

**Latest P3 adaptive surface-reuse trial:** Adaptive cache misses now pass their already interpolated position and oriented normal into BRDF evaluation, avoiding a second perspective interpolation and cull-side calculation. Three paced one-worker P3 runs measured median presentation p99 16.633 ms and renderer p99 17.053 ms, compared with 17.157/17.760 ms in the prior 2×2 set. The ranges overlap, one run remained above 16.667 ms, and all missed entry `0x0C02` (§12.119). A subsequent pre-roll change restored the entry on three repeated runs; steady-state timing remains unqualified (§12.123).

**Latest P3 pre-roll startup trial:** The 32 exact rolling-ring updates and waits remain, while enhanced camera transform/frame setup is skipped for their discarded frames. Three one-worker paced runs all began at `0x0C02`, reached `0x0D3E`, matched exact-control metadata/audio endpoints, and had zero underruns or renderer fallbacks. Initialization measured 7.979–11.848 ms versus a prior single-run 449.991 ms measurement. Presentation p99 was 16.750/24.222/15.629 ms; this does not establish a sustained frame-time gain, and representative-CPU qualification remains open (§12.123).

**Latest P3 white-transition recheck:** A one-worker exact/camera event replay aligned all 931 presentations with no sequence, palette, or renderer-fallback mismatches. At `0x0D3B`, both final D3D readbacks were byte-identical solid white. Tail CPU RGBA PNGs are pre-presentation diagnostics and must not be used as evidence for the final displayed frame (§12.115).

**Status note:** The earlier black `0x0D2E` P3 readback was caused by indexed-frame loss across a uniform-to-nonuniform palette transition. The renderer now preserves the indexed frame through that transition. A fresh exact/camera replay and byte-identical D3D readback are recorded in §12.97; the historical black capture remains documented in §12.94.

**Latest P3 renderer corrections:** The P3 enhanced path restores exact face rasterization to the `scr_tab[0]` rolling-ring head after enhanced-frame setup temporarily redirects the target to the backbuffer. A second correction preserves the current indexed frame when a uniform palette invalidates a camera-source enhanced frame, preventing index-zero replacement from turning black when a nonuniform palette returns before the next draw. Camera-source diffuse response is now retained in the screen-roll history at binary16 precision and recomposed with the current palette; P3 now uses the selected 32 W/sr camera-light intensity while other camera-source profiles retain their existing settings. Seven historical 16 W/sr geometry checkpoints plus the forced `0x0D2E` transition have matching event replays and active depth; the current profile replay is recorded in §12.128. Lit-phase mean maximum-channel deltas range from 1.061 to 2.789/255, with localized maxima of 21–30/255; the forced transition is byte-identical. Full-phase review, scene-art approval, historical comparison, endpoint-audible sync, and representative-CPU performance remain open. See §12.106.

## 0. Current implementation status

L0–L14 are complete for the synthetic, opt-in enhanced renderer. L15 is active:
the enhanced P1/P3/P4/P8 meshes and P2/P5 worlds now share a camera-source
profile selection, while the enhanced P2 and P5 scenes can also opt in to their
dedicated camera-light profiles
documented in [`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md#p2-daylight-preview-profile)
and [`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md#p5-camera-light-preview-profile).
Each profile supplies scene-scoped dielectric preview materials, ambient fill,
and a dynamic point light at the active camera position. The camera contract
has no orientation basis, so each source is omnidirectional. Neither profile
requests shadow rays: for a depth-tested opaque visible sample, the segment to
a camera-coincident source is the reverse camera visibility ray, so an opaque
blocker on that segment would contradict the depth test. The P2 and P5 values
are art-directed rather than reconstructed from historical authored values;
other scenes retain their existing palette routes. The exact renderer baseline for P1–P8 is retained in
[`reference/captures/renderer-contract-baseline`](../reference/captures/renderer-contract-baseline/README.md).
Fresh enhanced scene-entry captures and synchronized P2/P5 replay runs were
made under the ignored `port/build/lighting-baseline-20261129/` directory. The
capture commands are reproducible with the existing validation scripts; the
full raw runs are intentionally not checked in.

The enhanced-only V1 lighting contract now fixes coordinate, unit, radiometry,
material, light, surface-identity, and metric-depth semantics. Its layout and
invalid-input behavior are checked by `renderer_contract.lighting`; these types
are consumed by the enhanced render pass. L3 adds double-precision scalar
reference kernels in `port/engine/core/render/lighting_math.*`, exercised by
`renderer_lighting.math`. L4-L10 now connect opaque P2 lighting geometry to the
opt-in HDR evaluator, forward-plus, visibility, cached hard shadows, cascades,
PCF, rectangle LTC, tangent-space surface mapping, environment lighting, and
indirect-only ambient occlusion. The implementation and remaining validation
limits are recorded under Review status and the L4-L14
sections below. The assembly-only exact renderer remains on the original path.

P3's exact dual-map adapter now uses the source sampler's row-major address
`V * 256 + U`, with `attr1` feeding `map` and `attr0` feeding `lgmap`. On the
current corrected build, full live camera-source playback reaches `0x0D3E` and
matches exact-control metadata/audio endpoints; paired unlit checkpoints
through `0x0D10` visually align with exact output. The lit image remains under
visual review despite passing timeline and fallback checks. Forced nonuniform
palette checkpoints at `0x0C02`, `0x0C37`, and `0x0D20` now match exact indexed
hashes. Selected forced-transition coverage now spans P1–P5/P8; broader palette-phase coverage remains open (§§12.71–12.72). See §12.43.

The checked-in exact manifest covers entry, middle, transition, and exit
samples across all eight scenes. The fresh enhanced scene-entry pass exercised
geometry in P1/P2/P3/P4/P5/P8 and the intended indexed-effect handoff in P6/P7.
For timeline-sensitive comparisons, the existing P2/P5 trace harness captured
exact, enhanced, and coverage4 output at matching VBL and ModPos values. Each
mode repeated deterministically, and all enhanced frames retained the exact
scene palette. P2 indexed pixels differed from exact on all 474 frames; P5
differed on 219 of 222 frames. These differences describe existing renderer
behavior and are not evidence of a lighting change.

| Scene | Fresh enhanced capture | Geometry frames | Coverage and gap |
|---|---|---:|---|
| P1 | Full live exact-control match through 0x0400; current exact/camera D3D readbacks at 0x0200 and 0x0300 | 1,452–1,453 lit/depth-tested enhanced frames in the new event replays | The two frames show the torus/ring from different camera viewpoints with the authored text overlays. Mean max-channel deltas are 14.708/255 and 11.405/255; both full runs replay without sequence/palette mismatches or fallbacks (§§12.102, 12.135). |
| P2 | Full current exact/camera replay through 0x0B3F; D3D readbacks at 0x0700, 0x073E, 0x0900, 0x0A00, and 0x0B3F | 3,385–3,387 lit/depth-tested enhanced frames in the new event replays | The 0x0700 cave wall and 0x0A00 close-up prop phase are paired with exact controls; mean max-channel deltas are 29.503/255 and 41.829/255. Existing 0x0900/0x0B3F samples show cave/centerpiece and final cave/ring geometry. Broader P2 phase and scene-art review remain open (§§12.100, 12.104, 12.133). |
| P3 | Smooth-normal full live run and exact event-trace replay through `0x0D3E`; seven current presented-frame readbacks and forced exact/camera palette-transition replay at `0x0D2E` | 772–774 lit/depth-tested frames per selected phase replay | Rolling-ring target, diffuse history, and uniform-palette indexed-frame transition fixes are implemented. The historical 16 W/sr profile added a measured camera-source response while preserving visible tunnel/ring/gear geometry; 32 W/sr is the selected current intensity (§12.128). Full phase review, scene-art approval, and historical image comparison remain open. See §§12.43–12.46, 12.94, 12.97–12.99, 12.105–12.106, and 12.128. |
| P4 | Full live exact-control match through 0x133E; current exact/camera D3D readbacks at 0x0E18, 0x0F10, 0x100E, and the 0x1200 white flash | 1,737–1,738 depth-tested camera-source frames in current event replays | The 0x0F10/0x100E targets show the textured P4 scene with a localized camera-source change (mean max-channel deltas 27.495/255 and 24.005/255); 0x1200 is solid white and byte-identical to exact. Broader phase/art review remains open (§§12.100, 12.131). |
| P5 | Full current exact/camera replay through 0x1B3F; paired presented-frame readbacks at 0x1620, 0x1900, 0x1A00, and 0x1B3F | 2,628 lit/depth-tested frames in the new 0x1900 event replay | 0x1600 is a solid-white, unsuitable art checkpoint; 0x1620 shows village/water, 0x1900 shows the torus over a red textured surface, 0x1A00 shows the mirror ring, and 0x1B3F shows final tunnel/ring geometry. New 0x1900 mean max-channel delta is 17.163/255. Broader P5 phase and art review remains open (§§12.100, 12.103, 12.134). |
| P6 | Entry window | 0 | Indexed 2D effect, as designed; later phase coverage remains open. |
| P7 | Entry window | 0 | Indexed 2D effect, as designed; later phase coverage remains open. |
| P8 | Full live exact-control match through 0x2706; current-binary paired phase readbacks at 0x2102, 0x240C, and 0x2600 | 2,615–2,618 lit/depth-tested enhanced frames in the phase replays | The entry target 0x2102 shows the 3D ring and planet in both routes; 0x240C and 0x2600 show changing ring/planet geometry with visible camera-source shading. Historical endpoint remains two rows later (§§12.42, 12.100, 12.132). |

The recorded P1/P4/P8 live runs used Release executable SHA-256
`30b974ae6eb78ccf88d35cb86be7c15080823e439d946af896a364d7ad899851`. The
current corrected P3 samples and full live run use SHA-256
`d40e6645df74269b4b777ce260be780759d973fe6e49e605965108a98cca8090` (see
§12.43). Other rows retain their previously recorded build and capture scope.

The Release tile-sweep benchmark now reports total-frame p50/p95/p99 and median
setup, raster, material-worker, resolve, and post-filter timings. Its fixed
synthetic workload validates byte-identical pixels and work counts across
tile sizes and worker counts. The table below records 16x16 tile results on an
AMD Ryzen 5 3600 (6 cores, 12 logical processors), Release build, linear output,
audio disabled, four warmup frames, and five alternating QPC pairs. `Samples`
is the measured per-frame population used for total percentiles. Stage medians
come from one instrumented diagnostic frame per pair. Material-worker time is
the sum of worker CPU times, not a wall-clock stage, and is not added to the
other columns. Post-filter time is zero because this workload does not enable a
post-filter.

| Scale | Workers | Samples | Total p50 / p95 / p99 (ms) | Setup / raster / material-worker / resolve p50 (ms) |
|---:|---:|---:|---:|---:|
| 1 | 1 | 35 | 11.3576 / 14.0824 / 14.1199 | 0.1248 / 10.5074 / 8.2663 / 0.0069 |
| 1 | 2 | 65 | 5.8554 / 6.7318 / 6.9915 | 0.1151 / 5.3723 / 8.2205 / 0.0060 |
| 1 | 4 | 102 | 3.7612 / 4.1114 / 4.2084 | 0.1303 / 3.3655 / 9.9453 / 0.0058 |
| 1 | 8 | 151 | 2.4370 / 2.9659 / 3.5017 | 0.1157 / 1.9769 / 10.2719 / 0.0032 |
| 2 | 1 | 15 | 50.4664 / 93.6454 / 93.6454 | 0.2315 / 45.7964 / 36.4459 / 2.2227 |
| 2 | 2 | 20 | 22.4200 / 24.8327 / 25.8178 | 0.1659 / 19.2966 / 32.3550 / 0.9608 |
| 2 | 4 | 30 | 13.1318 / 14.8071 / 14.9473 | 0.1714 / 11.5045 / 36.6110 / 0.6181 |
| 2 | 8 | 44 | 9.0447 / 9.9361 / 10.4615 | 0.1778 / 7.1342 / 41.9638 / 0.3965 |
| 4 | 1 | 15 | 310.5860 / 372.5002 / 372.5002 | 0.4988 / 279.7347 / 215.6714 / 6.0476 |
| 4 | 2 | 15 | 107.5589 / 180.6026 / 180.6026 | 0.4629 / 99.0394 / 167.5152 / 3.0685 |
| 4 | 4 | 15 | 57.5525 / 61.6492 / 61.6492 | 0.4272 / 47.9314 / 153.3694 / 1.3909 |
| 4 | 8 | 15 | 35.9156 / 40.2173 / 40.2173 | 0.3984 / 28.3775 / 171.0221 / 1.0534 |

All 45 tile/scale/worker rows completed with a stable per-scale checksum:
`b7db3d7add33ae80` at scale 1, `c0e552d086dc011d` at scale 2, and
`25b1434e1b96d166` at scale 4. The scale-4 p99 equals p95 for several rows
because only 15 frames were sampled; treat these as baseline estimates, not a
tail-latency qualification. At scale 4, even the eight-worker p50 is 35.92 ms,
above a 30 Hz frame period; this synthetic workload does not meet a 30 Hz budget
at that scale on this CPU. It does not model new lighting or shadows.

Per-scene enhanced geometry timing was collected at scale 1. P1/P3/P4/P8 use
the scene-entry run's automatic eight workers; P2/P5 use the synchronized
capture harness at one worker. `Core` is the per-frame sum of setup, raster,
and resolve wall time. It excludes scene construction, presentation waits,
audio, and D3D work.

| Scene | Geometry frames | Core p50 / p95 / p99 (ms) | Raster p50 / p95 / p99 (ms) |
|---|---:|---:|---:|
| P1 | 122 | 1.5694 / 1.8592 / 2.0903 | 1.1987 / 1.4553 / 1.7089 |
| P2 | 474 | 18.7031 / 38.4047 / 46.6305 | 18.0163 / 36.8819 / 45.9768 |
| P3 | 264 | 1.4751 / 3.5539 / 6.0075 | 1.2490 / 3.2350 / 5.8595 |
| P4 | 253 | 3.1201 / 4.1918 / 4.9834 | 2.7464 / 3.8413 / 4.6286 |
| P5 | 219 | 5.9499 / 13.6356 / 20.9783 | 5.8771 / 13.4249 / 20.7903 |
| P8 | 283 | 1.8856 / 2.4656 / 3.2780 | 1.6505 / 2.2143 / 2.9733 |

The P3 entry in this geometry-cost table predates the corrected UV selectors;
the current full live run in §12.43 is not a matched before/after timing study.

Reproduce the baseline with `aa_scene_capture.ps1` for scene entries,
`filter_capture.ps1` for synchronized P2/P5 cases, and
`enhanced_renderer_bench.exe --tile-sweep --color-space linear` for the scale
and worker matrix. P1/P3/P4/P8 natural mid-scene, transition, and exit captures,
plus P6/P7 phase captures, remain explicitly unqualified and are required
before those enhanced scene profiles can be promoted. The Release benchmark
target rebuilt without warnings, the 45-row tile sweep completed with checksum
and work equality, and CTest `enhanced_renderer.performance` passed in 142.44 s.

## 1. Executive summary

The target is a **linear-light, per-pixel material system scheduled by screen tiles**, with two opaque execution paths sharing one geometry, material, BRDF, shadow, and output contract:

1. **Tiled forward-plus is the default.** It keeps material evaluation fused with the existing raster pass, bins conservative light lists once per screen tile, avoids a full-frame material G-buffer, and supports arbitrary materials, transparency, and legacy-compatible kernels.
2. **A compact visibility-buffer path is an opt-in dense-light/overdraw path.** It records depth, primitive/material identity, and barycentrics; material and lighting work runs only for final visible samples. It avoids the bandwidth of a wide G-buffer and is selected only when measured light count, overdraw, or material cost repays the extra visibility pass.
3. **Clustered light lists are an extension of tiled lists, not a separate renderer.** Add depth slices only when tile lists are demonstrably too broad for scenes with many lights at different depths.
4. **GGX microfacet PBR is the high-quality material model.** A scalar reference implementation defines correctness. Specialized scalar, SSE2, AVX2, and, only if benchmarked, AVX-512 kernels implement the same model.
5. **Shadow maps are the stable general solution.** Use stable directional cascades where one map cannot cover the receiver frustum, perspective maps for spots, and opt-in cube maps or BVH queries for point and area lights. Hard compare and small PCF are the balanced path; PCSS or sparse BVH visibility samples provide soft penumbrae at higher tiers.
6. **Use BVH ray queries selectively, not as the sole raster replacement.** They provide accurate contact visibility, area-light samples, and incremental indirect-light samples without shadow-map projection artifacts. Adaptive sampling and temporal reuse are optional and require surface identity, motion, disocclusion, and history-reset contracts.
7. **Approximate indirect light with authored lightmaps/probes first, then low-order spherical harmonics and a bounded dynamic probe cache.** Full path tracing, full-resolution screen-space GI, and per-frame voxel propagation are not the default CPU budget.
8. **Keep lighting in scene-linear HDR until compositing and post-processing are complete.** Palette lookup/index arithmetic remains a separate legacy material operation; palette resolve happens once at the end when indexed output is requested.

This is an adaptive hybrid architecture, not a requirement to run every advanced feature at once. It provides a high-quality path when content and CPU budget allow, and deterministic fallbacks when they do not. Every expensive feature is independently enabled, measured, and quality-managed.

### Recommended default direction

For a general enhanced software renderer, begin with:

- per-pixel perspective-correct surface attributes;
- tiled forward-plus with depth-tested opaque geometry;
- Cook-Torrance GGX for new PBR materials and a named legacy palette-shade material for existing scene art;
- linear RGB lighting with a compact HDR accumulation target;
- diffuse SH or irradiance probes and prefiltered environment reflections;
- one shadow-casting directional or spot light per initial scene, with a stable depth map and optional small PCF;
- baked AO or no AO initially; half-resolution GTAO only after depth and normal buffers are dependable;
- a CPU BVH used for opt-in contact and area-light samples;
- no temporal accumulation unless stable motion and surface identities exist;
- CPU-only execution with a scalar correctness path and runtime-dispatched SIMD.

Do not enable the new material mode for a scene until its world-space position, normal, depth, material, and pass-order contracts are explicit. Preserve exact rendering as the fidelity and recovery path.

## 2. Existing implementation assessment

### 2.1 Product and scene boundaries

| Path | Current behavior | Architectural consequence |
|---|---|---|
| DOS and shipped exact product | Assembly-oriented indexed-color scene kernels, palette animation, ordered faces, and scene-specific effects. | This remains the authenticity contract. Do not add PBR, shadows, or new palette math to this route. |
| VOODKA_REFERENCE enhanced renderer | Shared tiled C++ triangle preparation and rasterization, bounded frame storage, palette-aware output, configurable filtering/AA, and worker scheduling. | This is the integration point for the new system. Reuse its frame and tile orchestration rather than introducing a second renderer or a general-purpose scene graph. |
| P1/P3/P4/P8 enhanced camera adapters | Camera-space triangles use common clipping/projection, perspective-correct attributes, and per-pixel inverse-depth tests for opaque geometry. Painter order remains for stable depth ties and separate passes. The adapters still do not provide a reusable world-space caster contract. | General light-space shadow maps or world-space BVH shadows need authoritative world positions and stable object/primitive identity. Camera-space positions alone cannot support those queries. |
| P2/P5 enhanced world adapters | Q15 world transforms, perspective-correct world positions/normals, and enhanced depth-tested geometry coexist with ordered water, mirror, palette, and scene-effect passes. | Main opaque world geometry is integrated with the camera-source profile. P5's morphed mirror reflection remains a separate legacy painter pass; keep water and scene passes at their declared schedule positions. |
| P6/P7 | Indexed 2D bump/environment lookup and ripple/effect kernels; no general 3D mesh-lighting inputs. | Keep these on their existing indexed paths. Their names or effects do not imply mesh normals, material BRDFs, or 3D shadow receivers. |
| Water subsystem | Specialized reflection, refraction, absorption, scatter, caustic, foam, and specular behavior with scene profiles. | Preserve its domain and scheduling. Share color-space helpers or environment inputs only through a tested contract; do not replace water with a generic mesh material. |

The enhanced renderer currently defaults to tiled rendering in VOODKA_REFERENCE, supports scale 1–4, caps workers at eight, uses 16-pixel raster tiles, and bounds owned frame storage at 96 MiB. Existing SIMD dispatch includes scalar, SSE2, and AVX2 paths. Eligible opaque metallic-roughness samples now use a capability-gated paired SSE2 GGX raster path; other lighting inputs retain the scalar evaluator. The paired path lowers P2 lighting-worker cost in the profiled comparison, but has not produced stable whole-scene p99 qualification. No AVX2/AVX-512 lighting kernel has been justified by measurement. These are implementation constraints, not proof that a complete PBR or shadow workload meets a frame budget.

Useful source anchors:

- [Enhanced renderer implementation](../port/platform/enhanced_renderer.cpp#L129) contains tile, storage, primitive, and depth policy.
- [Current face-shade calculation](../port/platform/enhanced_renderer.cpp#L3424) computes a camera-relative, two-sided, quantized shade.
- [Palette shade table](../port/platform/enhanced_palette_quantizer.cpp#L52) maps 16 shade levels over the 256-entry palette.
- [SIMD dispatch](../port/platform/enhanced_filter_dispatch.cpp#L136) shows the existing scalar/SSE2/AVX2 dispatch boundary.
- [Enhanced renderer contract](../port/platform/enhanced_renderer.h) defines versioned camera, geometry, quality, depth, timing, and fallback interfaces.
- [Enhanced renderer scene matrix](ENHANCED_RENDERER.md#per-scene-backend-and-fallback-capabilities) records current per-scene data and fallback rules.
- [Renderer architecture](RENDERER_ARCHITECTURE.md), [geometry processing](GEOMETRY_PROCESSING_ARCHITECTURE.md), [depth ordering](DEPTH_ORDERING_ARCHITECTURE.md), and [water system](WATER_RENDERING_SYSTEM_ARCHITECTURE.md) define adjacent ownership boundaries.

### 2.2 Source-backed scene capability audit

The audit follows the actual scene submit records and pass plans, not asset
filenames or legacy feature names. The important boundary is that source scene
data can contain useful attributes while the current enhanced triangle ABI
still omits them.

| Scene | Authoritative position and enhanced input | Normal and tangent data | Winding and visibility | Identity available to the renderer |
|---|---|---|---|---|
| P1 | Source mesh transforms feed camera-space XYZ and two UV lanes; no authoritative world-space positions reach the renderer. | The camera-source profile uses geometric face normals; legacy rotated normals still contribute to source UV generation. No tangent frame is submitted. | Exact uses its signed screen-space cull and painter order. Enhanced uses shared clipping/projection and per-pixel opaque depth while retaining scene submission order for ties. | Face order and `draw_sequence` are frame-local ordering aids, not persistent caster IDs. |
| P2 | World records and V3D meshes provide world and camera positions; the enhanced world adapter supplies indexed UVs, per-vertex world normals, and stable instance/primitive/revision identity. | Authored V3D normals feed enhanced smooth-normal lighting; no tangent-space frame is submitted. | Exact retains the legacy visibility and painter order. Enhanced main-world opaque geometry uses per-pixel depth; ordered water and indexed effects remain separate. | World instance, primitive, and geometry revision are submitted through the V1 lighting-triangle contract. |
| P3 | Mesh transforms feed camera-space XYZ, two UV lanes, and the camera-space shading normals carried by enhanced V3; no authoritative world-space positions reach the renderer. | Authored normals are transformed through object and camera rotations and perspective-correctly interpolated. The legacy normal-derived `lgmap` coordinates retain their existing transform. No tangent frame is submitted. | Exact retains its signed screen-space cull and painter order. Enhanced uses common clipping/projection and per-pixel opaque depth. | Face order and `draw_sequence` are frame-local; no stable world-space caster identity reaches the renderer. |
| P4 | Composite mesh transforms feed camera-space XYZ and UVs; no authoritative world-space positions reach the renderer. | The camera-source profile uses geometric face normals; rotated source normals continue to derive the legacy environment UVs. No tangent frame is submitted. | Scene visibility flags and explicit exceptions retain their source decisions. Enhanced opaque geometry uses per-pixel depth, with painter order retained for ties. | Static group/face descriptors are not persistent per-instance caster IDs on submitted triangles. |
| P5 | World records and morphed V3D geometry feed the enhanced world adapter with world positions, normals, indexed UVs, and stable instance/primitive/revision identity. | Authored world normals feed enhanced smooth-normal lighting; no tangent-space frame is submitted. | Exact retains shared VR visibility/order. Enhanced main-world opaque geometry uses per-pixel depth; the separate torus mirror/reflection pass remains a legacy painter render. | Instance, primitive, and geometry revision are submitted through the V1 lighting-triangle contract. |
| P6 | No 3D position input; the scene is a bounded screen-space bump-map traversal. | Bump gradients are pixel offsets into an indexed lookup, not surface normals or a tangent-space normal map. | No triangle winding, face culling, or depth test. | No mesh, instance, or primitive identity; phase and pixel coordinates belong to the effect state. |
| P7 | No 3D position input; a 160x100 indexed source image and two signed ripple pages feed a 320x200 output. | Ripple gradients alter image lookup; no geometric normal or tangent frame exists. | No triangle winding or depth test; the current page is drawn before the next page is updated. | No mesh identity; phase, page index, and pixel location are effect-local state. |
| P8 | Composite mesh transforms feed camera-space XYZ and UV lanes; no authoritative world-space positions reach the renderer. | Camera-source lighting uses geometric face normals. Metal/PHONG groups still derive the legacy environment UVs from rotated source normals. No tangent frame is submitted. | Per-face center bounds and visibility flags retain the source submission choices, including the two-sided ring exception. Enhanced opaque geometry uses per-pixel depth. | Static group/face indices and `draw_sequence` are not persistent world-space caster IDs. |

| Scene | Current material, texture, palette, and alpha behavior | Ordered pass contract |
|---|---|---|
| P1 | INDEX8 256x200 head texture; palette-ramp shade offsets and DAC palette events are scene operations. Triangle texels are opaque. Logo sprites use their separate zero-index key. | Present the completed mesh frame, then process the next transform/draw; logo and palette/dissolve operations stay at the authored ModPos boundaries. |
| P2 | Indexed world textures with color/illumination baked into source palette ranges. The world texture slot is separate from sun, water-picture, and palette data. No geometry alpha. | World draw, sun and palette operations, then the separately ordered transition/water stages. The descriptive pass plan does not schedule these operations. |
| P3 | Two INDEX8 lanes (`map`, `lgmap`) whose samples are added modulo 256; palette ramps occupy the jup and tunnel ranges. No geometry alpha. | Tunnel/screen and sun presentation, dual-map mesh preparation/draw, screen-roll and palette events retain source order. |
| P4 | Indexed `sw`, `v_txr1`, `proc`, and metal/environment groups with face index offsets and scene palette ramps. Triangle texels are opaque; logo zero-keying is separate. | Geometry, logo, and presentation remain ordered; palette and outro image stages execute at their source boundaries. |
| P5 | Indexed world texture slots and palette-baked surface colors; slot 0 is the live water target. No geometry alpha. | Torus draw and mirror bake precede the main world draw; water composite/update, sun, palette, and present remain ordered. Reflection is outside the enhanced main-world frame. |
| P6 | Indexed bump table and mask select palette indices/banks; the mask controls lookup selection, not mesh opacity. | Fade palette, bump effect, present, and ModPos exit checks follow the authored loop. |
| P7 | Indexed phase images and ripple result; phase mixing selects nonzero image indices rather than alpha blending. | Load/mix phase, draw current ripple page, update the other page, present, then perform flash/fade events. |
| P8 | Indexed `sw` and metal/environment groups with palette offsets and separate palette ramps. Triangle texels are opaque; sun/logo keying remains a separate 2D operation. | Geometry, sun and scene control remain in their authored order; outro image and palette operations are explicit presentation passes. |

Cross-scene interface facts verified in
[`enhanced_renderer.h`](../port/platform/enhanced_renderer.h),
[`render_state.h`](../port/engine/core/render/render_state.h), and
[`demo_render_contract.h`](../port/demo/voodka/render/demo_render_contract.h):

- `VoodkaEnhancedCameraTriangleInputV2` carries camera-space XYZ and two UV
  lanes. P3's V3 extension also carries camera-space shading normals; neither
  ABI carries world position, tangent, material identity, or object identity.
  P2/P5's V2 triangle input remains camera-space XYZ plus UVs.
- `VoodkaRenderTriangle` carries screen XY, two attribute lanes,
  `material_index`, `raster_kind`, `draw_sequence`, and flags. It has no
  primitive or instance ID. `draw_sequence` is an ordering key, not a temporal
  identity.
- P4/P8 mesh plans expose group and transform-group IDs with face/vertex
  ranges. P2/P5 world records expose per-instance transforms and slots. Neither
  structure currently propagates a stable per-frame instance/primitive ID into
  the shared raster input.
- `VoodkaRenderMaterialViewV1` has indexed/RGB texture views, palette, lookup,
  sampler, wrap, and legacy index-offset operations. Material flags are
  reserved; it has no opacity, cutout, emissive, roughness, metallic, or
  tangent-space normal-map fields. Current scene geometry is opaque. Index-zero
  transparency is implemented by separate sprite/composite operations.
- `scene_pass_plan.cpp` describes immutable pass metadata but explicitly does
  not schedule work. NASM scene loops remain the execution authority; new
  lighting must attach to declared opaque geometry steps and leave water,
  palette, sprite, and presentation ordering in place.

Historical PHONG/type-2 flags in P2/P5 and PHONG groups in P4/P8 select
normal-derived environment-map UVs. P3's `lgmap` lane is an indexed light-map
lookup. None of these operations evaluates a diffuse/specular BRDF or supplies
general light visibility. Keep them classified as legacy texture operations.

Source files reviewed for this matrix include the scene loops for [P1](../port/demo/voodka/scenes/p1/eye_glass_scene.asm), [P2](../port/demo/voodka/scenes/p2/temple_city_scene.asm), [P3](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm), [P4](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm), [P5](../port/demo/voodka/scenes/p5/torus_village_scene.asm), [P6](../port/demo/voodka/scenes/p6/bump_mapped_face_scene.asm), [P7](../port/demo/voodka/scenes/p7/water_ripple_scene.asm), and [P8](../port/demo/voodka/scenes/p8/red_lamp_scene.asm), plus the shared [VR world walker](../port/demo/voodka/scenes/shared_vr/vr_world_render_loop.asm), [object rasterizer](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm), [P2/P5 profiles](../port/demo/voodka/scenes/shared_vr/world_profile.asm), [projected material profiles](../port/demo/voodka/reference/projected_scene_profile.cpp), and [scene pass metadata](../port/demo/voodka/reference/scene_pass_plan.cpp). The existing [`RENDERER_ARCHITECTURE.md`](RENDERER_ARCHITECTURE.md), [`WORLD_ARCHITECTURE.md`](WORLD_ARCHITECTURE.md), [`P4_P8_SCENES.md`](P4_P8_SCENES.md), and [`DEPTH_ORDERING_ARCHITECTURE.md`](DEPTH_ORDERING_ARCHITECTURE.md) record the source-level coordinate, normal, palette, culling, and ordering details.

**Pilot decision:** P2's main opaque world draw is the first lighting pilot.
It has source-authored instance transforms and reusable V3D geometry, avoids
P5's deformed torus/mirror path, and allows the water-picture/transition passes
to remain outside the experiment. The P2 adapter must still preserve world
positions and provide a new normal/identity contract before lighting begins.
P5 follows only after the P2 attribute, material, and pass contracts have
passed their fixture gates.

### 2.3 Current enhanced lighting and material limits

The current enhanced face-shading path forms a face normal from camera-space triangle edges, normalizes it, dots it against a fixed camera-relative direction, takes the absolute value, applies a 25-percent brightness floor, and quantizes to 16 levels. A degenerate/very small face is assigned full brightness. The shade is folded into indexed texture sampling and then palette resolution.

This is a cheap compatibility effect, but it is not a scene-lighting system:

- there is no general light list, radiometric units, light culling, or light visibility;
- lighting is fixed to camera space and is flat per triangle;
- absolute dot shading lights both sides without an explicit material policy;
- color is reduced to a palette shade before final resolve;
- no general albedo/emissive/roughness/metallic/opacity/normal-map material contract exists;
- no general shadow-caster, receiver, or light-space depth contract exists;
- scene adapters do not all expose stable world position, normals, object identity, and depth;
- there are no lighting-specific quality counters or lighting-output quality fixtures. L0 supplies existing renderer route/stage baselines, not a new lighting workload.

Keep the current shade path as a named **LegacyPaletteShade** operation. Do not rename or reinterpret historical “Phong” lookup modes as a modern Phong or GGX BRDF. Preserve P3 dual-index modulo-256 texture combination and P4/P8 palette offsets before any optional RGB material resolve.

### 2.4 Existing assets and evidence limits

The audit confirms that current scene data is palette-oriented and effect-specific. P2/P5 world records and V3D objects provide authoritative transforms and some normal data, but current submissions reduce those to camera XYZ and UV. P1/P4/P8 provide camera-space geometry and legacy normal-derived UVs; P3 additionally carries smooth camera-space shading normals. These camera adapters still lack a shared world-space shading frame. No scene authors tangent frames or PBR parameter textures, and there is no general alpha-cutout or persistent caster identity contract. Closed caster topology must be verified per candidate mesh before shadows use it.

Existing multiworker, geometry, AA, and water documents provide useful baselines for the current renderer. L5 now has a separate synthetic directional-light benchmark and reviewed color-chart output; those measurements apply only to that opt-in 64,000-sample workload. No scene-wide lighting or shadow performance claim is established yet.

### 2.5 Versioned enhanced lighting contract (L2)

[`enhanced_lighting_contract.h`](../port/platform/enhanced_lighting_contract.h)
defines a separate V1 ABI for the enhanced renderer. V1 structures require an
exact `struct_size` and version. Reserved fields and flags are zero; a future
layout uses a new versioned record rather than silently extending V1. The
contract is included by [`enhanced_renderer.h`](../port/platform/enhanced_renderer.h)
and its validator is compiled only into the reference renderer and its
validation executable. The assembly-only `VOODKA.exe` platform target does not
include these objects or modify any exact entry point.

| Contract | Layout | Fixed meaning |
|---|---:|---|
| `VoodkaEnhancedLightingFrameV1` | 144 bytes | Immutable frame snapshot; frame, scene, and lighting revisions; read-only material/light arrays with byte lengths; embedded depth policy. |
| `VoodkaEnhancedLightingResolveV1` | 40 bytes | Camera world position, fixed exposure multiplier, and explicit linear-clamp, Reinhard, or ACES-fitted tone curve. |
| `VoodkaEnhancedLightingDepthV1` | 48 bytes | Camera-view or light-view distance in meters; positive forward depth; smaller wins, lower stable primitive ID wins ties; unoccupied samples are separate from finite depth. |
| `VoodkaEnhancedLightingMaterialV1` | 104 bytes | Linear RGBA base factor, linear emissive RGB, metallic/roughness, IOR, alpha mode/cutoff, cull mode, stable ID and revision. |
| `VoodkaEnhancedLightingLightV1` | 144 bytes | Ambient, directional, point, spot, or rectangular emitter; static/dynamic mobility; shadow intent; stable ID and revision; typed radiometric value. |
| `VoodkaEnhancedLightingVertexV1` | 56 bytes | World position in meters, unit world normal, optional orthonormal tangent/handedness, and two normalized unwrapped UV lanes. |
| `VoodkaEnhancedLightingTriangleV1` | 224 bytes | Three V1 vertices, material-array index, stable instance/primitive identity, and geometry/deformation revision. |

V1 fixes a right-handed world frame with +Y up and +Z forward, meters for all
positions/distances, SI radiometric quantities, and linear RGB for light/material
color. Scene adapters must convert source coordinates into this frame; source
camera-space coordinates are not accepted as world positions. Material base
color and light chromaticity components are bounded to [0,1]; metallic,
perceptual roughness, alpha, and alpha cutoff are [0,1]; IOR is [1,3]. Emissive
factor is bounded to 1,000,000 and typed radiometric values to 1,000,000,000.
World positions/ranges and absolute UV values are capped by named ABI constants
at 10,000,000 meters and 1,048,576 UV units. Unit vectors must be within 0.001
length error. These are explicit input safety limits, not hidden shader clamps.

Directional and spot direction points along emitted light travel. A rectangle's
normal is `cross(axis_u, axis_v)` and its axes must be unit and orthogonal. Point
and spot sources require a positive source radius. V1 uses it as the named
minimum-distance regularizer: point/spot attenuation is
`1 / max(d^2, source_radius^2)`, and the same radius supplies source size for
shadow penumbra estimation. A nonzero finite range uses the smooth window
`w = max(1 - (d / range)^4, 0)^2`, multiplied into attenuation; zero range
means no finite cutoff. The window is an explicit renderer policy, not physical
attenuation. Ambient and directional delta-light values are irradiance in
W/m^2; directional light stores the coefficient integrated over its delta
solid angle. Rectangle emitters store radiance in W/(m^2 sr), integrated over
their subtended solid angle. Point and spot values are radiant intensity in
W/sr and combine with the inverse-square geometry term in 1/m^2. Thus direct
directional shading uses `L_o = f_r * E_i * max(N dot L, 0) * visibility`,
while rectangle shading integrates `f_r * L_i * cos(theta)` over solid angle.
Spot response uses `mu = clamp((cos_theta - outer_cos) /
(inner_cos - outer_cos), 0, 1)` and `mu^2 (3 - 2 mu)`, where `cos_theta` is the
dot product of emission direction and source-to-receiver direction. Rectangle
sizes are full side lengths, and `cross(axis_u, axis_v)` defines the emitting
front side.

Surface normals are unit world-space vectors. A zero tangent vec4 at all three
vertices means the triangle frame is unavailable; otherwise every vertex has a
unit tangent xyz perpendicular to its normal, with handedness exactly -1 or +1.
A missing frame disables normal mapping for that triangle. Material alpha modes
are opaque, mask, or blend;
opaque requires alpha one and no cutoff. The P2 pilot initially uses opaque
materials. Stable material/light IDs are strictly increasing within each frame
array, giving uniqueness and deterministic order; revisions are nonzero and
change when corresponding content changes. Instance and primitive IDs are
nonzero and stable across frames, while geometry revision changes with
deformation/topology. Arrays stay immutable through frame completion and each
declared byte length must cover its element count.

Validation rejects null, mismatched, or misaligned storage, unknown
versions/enums, nonzero reserved data, non-finite values, out-of-range numeric
inputs, invalid tangent frames, inconsistent type-specific light fields,
unsorted/duplicate frame IDs, and incomplete array storage. A rejected lighting
frame must take the explicit enhanced fallback before any lighting output is
written; it is never partially shaded. The validator cannot prove that a caller-owned pointer is mapped or
alive, so pointer validity and frame lifetime remain caller obligations. Its
test fixes sizes and offsets and covers valid ambient/directional/point/spot/
rectangle lights, alpha/material ranges, depth, surface data, revisions, array
lengths, and NaN/Inf rejection. The contract performs no heap allocation.

Depth is a finite positive linear distance measured along the +Z view axis in
camera or light space. The nearest smaller distance wins; equal depths choose
the lower stable primitive ID to make visibility independent of draw arrival
order. Empty coverage is carried by a separate invalid identity, rather than
by a numeric depth sentinel that could collide with valid geometry. Shadow
bias values are in meters and capped by the profile's `max_bias_m`; V1 caps
slope scale at 16.
The renderer must fit near/far bounds tightly and use a camera/light-relative
origin when scene coordinates would lose float precision.

L2 and L3 have no runtime raster or lighting effect. L5 adds the first opt-in
runtime consumer through `vk_enhanced_set_lighting_frame_v1`; L6 expands its
opaque forward path to ambient, directional, point, and spot lights. Both
require the enhanced renderer's linear-light color-space mode. P2 world
geometry can reach the evaluator through
`vk_enhanced_submit_p2_lighting_triangle_v1`. At the L5/L6 checkpoint,
`LegacyPaletteShade` remained the production P2 operation; §12.18 records the
later opt-in preview integration. The completed L5 and L6 scopes and limits
are recorded in §15.

### 2.6 L5 linear-HDR directional-light pilot

The renderer copies validated frame/material/light arrays and resolve controls
before geometry submission, precomputes GGX material constants and the incoming
direction once, then perspective-interpolates world position and normal for
each covered sample. Indexed texture samples are decoded through the current
palette to linear Q16 and multiplied by the material base factor. Opaque
metallic-roughness GGX and material emission accumulate as linear float RGB;
the logical output resolve averages raster/AA samples, applies exposure and
the selected tone curve, then emits sRGB RGBA8 or quantizes through the active
palette. The old palette-shade path is unchanged when no lighting frame is
active.

The implementation stores RGB float radiance plus a 32-bit generation tag per
internal sample (16 bytes). That is 0.977 MiB at 320x200 and 15.625 MiB at
1280x800, before other renderer buffers. Adaptive refinement may add up to its
explicit sample budget times 16 bytes. The frame-storage preflight includes
these arrays; the shading kernel itself does not allocate. Material and light
arrays, prepared GGX records, and shadow-free frame state are copied/prepared
before the first triangle.

### 2.7 L6 tile-bounded forward-plus and local-light pilot

The same opt-in frame accepts up to 4,096 unshadowed ambient-irradiance,
directional, point, and spot lights. It still requires opaque materials.
Material GGX constants and directional incoming vectors are prepared once;
the sample kernel applies ambient Lambert irradiance, directional GGX,
regularized inverse-square point/spot attenuation, a smooth finite-range
window, and smooth spot-cone falloff. Emission is accumulated before direct
lighting. Rectangle/area emitters, shadow queries, normal maps, transparency,
and scene-wide promotion remain later milestones.

After geometry is prepared and screen-tile primitive bins are built, each tile
clips lighting-capable triangle footprints against its fixed-point screen
rectangle. Sutherland-Hodgman clipping produces the tile's receiver polygon;
the renderer evaluates perspective-correct world position at its clipped
vertices and unions those points into one outward-expanded world AABB per
tile. Local point/spot influence spheres are tested against these tile bounds.
Ambient, directional, and unbounded-range local lights are global candidates
for every tile containing a lit receiver. This union is conservative for all
visible receivers in the tile; depth-separated triangles may add false
positives, but no finite-range light affecting a receiver may be removed.

Candidate lists use a count/prefix/scatter build, stable frame-array order,
32-bit offsets and indices, and the existing disjoint tile worker ownership.
Count and scatter share the same candidate predicate. The total pairwise
intersection work is capped at 8 Mi tests, references at 8 Mi entries, and
all arrays participate in the renderer's 96 MiB frame-storage preflight. If
work, references, memory, or list allocation exceed those bounds, the frame
uses the all-lights-per-covered-sample path; it never truncates a list or drops
a source. The public frame contract caps the source array at 4,096 lights.
Lighting output remains private until rasterization succeeds, matching the
existing enhanced-frame fallback semantics.

The tile receiver bound occupies `sizeof(TileReceiverBounds)` bytes and is
reused across frames. At the default 16-pixel tile size, 320x200 uses 260
bounds (about 14.2 KiB); at 1280x800 it uses 4,000 (about 219 KiB). The
maximum supported 8-pixel tile grid at 4x scale uses 16,000 bounds (about
875 KiB). Light-list storage adds 4 bytes per offset/reference, bounded by the
8 Mi reference cap (32 MiB) plus at most 16,001 offsets. Persistent vector
capacity, not only current vector size, is included in memory accounting.

The unit and integration fixtures verify deterministic order, no false
negatives for every captured receiver and finite-range test light, analytic
point attenuation and spot cone response against the double-precision oracle,
and byte-identical binned/brute-force output after forced reference overflow.
The Release `--lighting` benchmark alternates binned and brute-force runs of
the same point-light workload and verifies identical RGBA checksums at one and
four workers. Results and remaining time-budget limits are in §15.

## 3. Architecture choice

### 3.1 Candidate opaque architectures

| Architecture | CPU work and bandwidth | Strengths | Main risks | Decision |
|---|---|---|---|---|
| Forward shading | Evaluate every light for every visible or overdrawn fragment. Cost is approximately O(F × L), where F is shaded fragments and L is lights. | Small memory footprint, simple materials, transparency is natural, one pass. | Hidden fragments may sample textures and evaluate BRDFs; large light counts scale poorly. | Keep for compatibility, unlit effects, and very small fixed light counts. |
| Full deferred G-buffer | Rasterize material attributes and depth, then shade visible pixels. Cost is O(F + P × L), with G-buffer traffic proportional to P. | Avoids shading hidden surfaces; efficient for many lights; lighting is decoupled from material pass. | Wide buffers consume memory bandwidth; material flexibility and transparency require separate paths; large buffers scale as resolution squared. | Candidate for genuinely dense light/overdraw workloads, but not the default. |
| Tiled forward-plus | Build per-tile light lists, then shade rasterized fragments against only relevant lights. | Reuses tile ownership, keeps materials flexible, avoids full G-buffer, supports transparency, and bounds light work spatially. | Overdraw repeats shading; tile lists can contain depth-disjoint lights; bins need safe overflow behavior. | **Default opaque and transparent path.** |
| Clustered forward-plus | Subdivide screen tiles by depth and build local light lists per tile/depth cell. | Reduces false-positive lights for many depth-separated local lights. | Cluster construction, depth bounds, and list storage add overhead; low-resolution scenes may not amortize it. | Add only when measured tile-list length justifies it. |
| Visibility buffer | Store primitive/instance ID, barycentrics, and depth, then recover material attributes and shade visible samples. | Small visibility record; avoids texture and material work on hidden fragments; supports complex materials. | Requires stable primitive data, extra pass, indirection, material replay, and a correct transparency path. | Opt-in high-light/high-overdraw path sharing the same material and BRDF code. |
| Tile-local deferred | Keep a tile-sized compact G-buffer in worker scratch and shade it before releasing the tile. | Limits G-buffer working set to cache-sized storage; can avoid a full-frame attribute target. | A tile must see all relevant opaque geometry before lighting; scheduling and later transparency need explicit phases. | Useful implementation of the visibility/deferred mode when full-frame memory is the bottleneck. |

The visibility-buffer approach was proposed specifically to reduce the size and material work of a conventional G-buffer; it stores visibility identity and reconstructs attributes later. This is a good fit for a CPU renderer when the extra pass wins against triangle and material costs. [Burns and Hunt, *The Visibility Buffer*](https://jcgt.org/published/0002/02/04/)

Forward-plus established the core pattern of building local light lists before material shading and retaining forward material flexibility. Its GPU execution model is not copied directly; the CPU version uses the existing tile-job system and cache-local lists. [Harada, McKee, and Yang, *Forward+: Bringing Deferred Lighting to the Next Level*](https://doi.org/10.2312/conf/EG2012/short/005-008)

### 3.2 Workload-driven hybrid policy

Use one render graph with per-frame opaque-mode selection:

- **Legacy/indexed scene or one cheap light:** direct tiled forward path.
- **Moderate local lights:** tiled forward-plus with one compact list per screen tile.
- **Many lights across depth:** clustered forward-plus only if average and high-percentile tile list lengths exceed a configured threshold and the build cost is repaid.
- **High overdraw plus expensive materials/shadows:** visibility buffer or tile-local deferred shading, selected from measured opaque overdraw and light/material work.
- **Transparent primitives:** forward-plus, because they do not have a single final opaque visibility record.
- **Fallback:** if a mode exceeds its preflighted storage or primitive limits, switch the whole enhanced frame to a documented lower tier or exact callback before publishing partial output. Never drop lights or shadow casters silently.

The selector must be deterministic for fixed scene inputs and quality settings. Start with an explicit user/scene quality choice. Promote an automatic selector only after reproducible paired benchmarks establish its cost thresholds.

### 3.3 Why this balance is appropriate

A full G-buffer can spend more time moving attributes than evaluating the small number of lights expected in the initial scenes. Pure forward rendering wastes work as soon as overdraw and light count rise. Tiled forward-plus obtains the main spatial culling benefit with much lower memory traffic and reuses existing per-tile ownership. A compact visibility path covers the workload where material and lighting cost dominate, without forcing every scene to pay deferred bandwidth. The same surface evaluator, shadow query, and color resolve are shared across all paths.

## 4. Mathematical and color foundations

### 4.1 Coordinates and perspective-correct attributes

Define right-handed or left-handed coordinates once for the enhanced scene contract and document the sign of forward depth. Use world space for light positions, directions, shadow maps, BVHs, and probe lookup; use view space only for camera projection and screen-space effects.

For projected triangle vertices with reciprocal clip-space W values qᵢ = 1 / wᵢ and screen barycentrics λᵢ, perspective-correct attribute a is:

    a = (Σ λᵢ aᵢ qᵢ) / (Σ λᵢ qᵢ)

Interpolate world position, normal, tangent, UV, and other perspective attributes with the same rule. Interpolate normal components, then normalize at the shading sample. The current camera-input path already has reciprocal-depth and UV-over-depth machinery, but the new material path must carry every needed attribute with a single documented convention.

Transform normals by the inverse transpose of the object-to-world linear transform when non-uniform scale is possible. Transform tangent vectors by the ordinary linear transform, orthogonalize against the normal, preserve tangent handedness, and reconstruct the bitangent. A degenerate tangent frame falls back to the geometric normal and disables the normal map for that sample; it must not read invalid memory or emit NaNs.

Normal maps provide a sampled tangent-space direction. Bump maps perturb the tangent-space normal from a height gradient; with height h(u,v), tangent basis T/B, and scale s, use a documented sign convention such as:

    n_ts = normalize(-s ∂h/∂u, -s ∂h/∂v, 1)
    n_world = normalize(T n_ts.x + B n_ts.y + N n_ts.z)

Estimate height gradients from the texture footprint or a bounded finite difference, not an arbitrary screen-space pixel step. Normal and height textures are linear data. Keep the historical P6 indexed environment/bump lookup as a separate legacy operation; it does not become a mesh height map.

Back-face policy is material data: one-sided materials use consistent winding and normal orientation; explicitly two-sided materials may flip the shading normal toward the view. Never use absolute dot products as a hidden two-sided policy.

### 4.2 Linear color and radiometry

Albedo, emissive, environment radiance, and light color are linear RGB. Decode sRGB or VGA display values before BRDF evaluation. Normal, roughness, metallic, masks, depth, and palette indices are data, not gamma-encoded colors.

Represent light intensity in a documented scale. For physically meaningful values, use radiance or radiant intensity with explicit emitter size and consistent world units. A point source follows inverse-square falloff:

    E(d) = I / d²

Avoid a singularity at zero by modeling a finite-radius source or using a named minimum-distance regularizer. If a finite range is used for performance, define it as an explicit smooth cutoff window and treat that window as an artist/rendering policy rather than “physical attenuation.” Directional lights have constant incident direction and radiance over the scene. Spot lights multiply point falloff by a smooth angular profile between outer and inner cone cosines.

Composite and accumulate in linear light. Preserve HDR values above display white until post-processing and exposure. Convert to sRGB or quantize to the active palette only once at final output. Fixed exposure is the deterministic default. Optional auto exposure uses a frame histogram and a bounded, separately controlled temporal adaptation; it must be disabled or fixed in benchmark/replay captures.

### 4.3 Direct-light BRDF

For surface position x, outgoing view direction v, normal n, light direction l, incoming radiance Li, and visibility V, outgoing direct radiance is:

    Lo(x,v) = Le(x) + sum_l V(x,l) Li(x,l) max(n dot l,0) fr(x,l,v)

The BRDF fr is evaluated only when NoL = n dot l > 0 and NoV = n dot v > 0.

**Lambert diffuse** is:

    fd = baseColor / pi

This is the first scalar correctness kernel and a useful low-cost mode, but it has no specular response.

**Cook-Torrance GGX** is the target PBR model:

    fr,c = fd,c + fs,c
    fd,c = baseColor_c / pi * (1 - Fmix,c(V dot H))
           * (1 - metallic) * (1 - Fdielectric(NoV)) * (1 - Fdielectric(NoL))
    fs,c = Fmix,c(V dot H) * D_GGX(NoH) * Gcorr(NoL,NoV)

where:

    H = normalize(l + v)
    alpha = max(perceptualRoughness^2, minimumGgxAlpha)
    D_GGX = alpha^2 / (pi * [NoH^2 * (alpha^2 - 1) + 1]^2)
    FSchlick(F0,c) = F0 + (1 - F0) * (1 - c)^5
    F0_dielectric = ((IOR - 1) / (IOR + 1))^2
    F0_mix,c = (1 - metallic) * F0_dielectric + metallic * baseColor_c
    Fmix,c = FSchlick(F0_mix,c, V dot H)
    Fdielectric(c) = FSchlick(F0_dielectric, c)

The scalar oracle uses height-correlated Smith-GGX masking-shadowing. Its direct-light scale is:

    Gcorr = G2 / (4 * NoL * NoV)
          = 1 / (2 * [NoL * sqrt(alpha^2 + (1-alpha^2) * NoV^2)
                     + NoV * sqrt(alpha^2 + (1-alpha^2) * NoL^2)])

The diffuse Fresnel transmission is applied symmetrically at both interfaces to preserve reciprocity. A white-furnace test caught energy above unity with the simpler one-sided diffuse weighting; the selected approximation passes its documented test grid, but that finite grid is not a proof of global energy conservation. This is a conservative reciprocal diffuse approximation, not an exact multiple-scattering or subsurface transmission solution; visual material calibration remains an integration gate. Emissive is added separately. The double reference defines the supported input domain; optimized kernels must pass the same material and grazing-angle fixtures.

The reference API names its numeric limits: minimum GGX alpha is 1e-4 and the cosine floor is 1e-12. The material domain is linear base color in [0,1], metallic and perceptual roughness in [0,1], and IOR in [1,3]. A microfacet BRDF is only as physically meaningful as its geometric masking-shadowing and material conventions. [Heitz, *Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs*](https://jcgt.org/published/0003/02/03/)

### 4.4 Point, spot, and area-light evaluation

- Static lights and their environment/probe data are immutable scene state with stable revisions; prepare their transforms, bounds, and shadow views once and reuse them until an input revision changes.
- Dynamic lights are copied into a frame snapshot before worker dispatch. Update position, direction, intensity, cone, source size, and revisions atomically at the frame boundary; never mutate a light array while raster or shadow workers read it.
- **Directional:** one light vector and radiance per light; no distance attenuation.
- **Point:** inverse-square radiant intensity with the source-radius floor as an explicit near-field regularizer; optional finite range window. This is not a finite-area emitter integral.
- **Spot:** point-light terms multiplied by a smooth, precomputed cone response.
- **Rectangle/disk/line area:** integrate radiance over emitter area. The balanced path uses a precomputed LTC fit for the BRDF integral of a polygonal emitter, with separately evaluated visibility. A quality path samples the actual emitter and averages weighted BRDF × visibility contributions. A small fixed stratified sample count is deterministic but approximate; adaptive samples concentrate work near visible penumbrae and glossy variation.
- **Ambient/environment:** represent diffuse incoming illumination with irradiance rather than adding an arbitrary constant color. A constant/hemisphere fallback may exist for low tier, but is clearly labeled non-physical.

Linearly Transformed Cosines are a useful CPU adaptation for a small number of polygonal area lights because they replace many integration samples with table lookup and polygon integration; they still need an explicit visibility approximation. [Heitz et al., *Real-Time Polygonal-Light Shading with Linearly Transformed Cosines*](https://www.jcgt.org/published/0011/01/01/)

### 4.5 Image-based lighting and indirect light

**Diffuse IBL:** prefilter an environment into nine real spherical-harmonic coefficients per color channel (or a measured higher order if the environment contains important high-frequency lighting). Evaluate irradiance as a low-cost polynomial of the normal, then multiply by the diffuse BRDF. Nine coefficients provide an efficient low-frequency irradiance representation, not sharp reflections. [Ramamoorthi and Hanrahan, *An Efficient Representation for Irradiance Environment Maps*](https://aperture.stanford.edu/papers/envmap/)

**Specular IBL:** keep a prefiltered environment pyramid indexed by roughness and view reflection direction. A compact split-sum BRDF lookup is acceptable when its fit error and color space are tested. At high quality, use CPU importance sampling offline to build environment lobes. Combine screen-space reflection only as a confidence-weighted supplement; off-screen, disoccluded, or invalid screen hits fall back to the environment.

**Static indirect:** prefer baked lightmaps, vertex irradiance, or irradiance probes when the content pipeline supports them. These provide predictable cost and stable results.

**Dynamic indirect:** add a sparse world-space probe/radiance cache only after direct lighting, materials, and motion contracts are stable. Update a bounded number of probes per frame with BVH rays or screen-space samples, store low-order SH irradiance plus validity/confidence, and invalidate by geometry/light revision and scene region. This amortizes work while keeping memory proportional to cache cells rather than pixels.

#### Indirect-light candidate evaluation

| Technique | CPU cost/quality | Limitations | Decision |
|---|---|---|---|
| Baked lightmaps and AO | Lowest runtime cost; stable high-frequency static indirect detail. | Requires UVs/bake data; dynamic lights and geometry need a separate path. | Preferred for static content when authored data exists. |
| Vertex irradiance or SH probes | A few coefficient multiplies at each pixel or vertex; low memory and stable diffuse color bleed. | Low-frequency only; interpolation can leak across walls without visibility-aware placement. | First reusable dynamic/ambient approximation. |
| Screen-space GI | Reuses depth/material buffers for near-field bounce. | View-dependent, misses off-screen surfaces, noisy at low samples, requires temporal history for stability. | Optional short-range enhancement, never the only indirect source. |
| Reflective shadow maps / light propagation volumes | Injects approximate first-bounce energy into a coarse grid and propagates it with neighborhood operations. | Grid memory and update bandwidth; light leaks, directional smearing, and coarse spatial resolution. | Research candidate only if scenes have broad diffuse bounce needs and a CPU grid benchmark justifies it. |
| Voxel cone tracing | Mipmapped voxel radiance supports diffuse and rough reflection queries. | Voxelization, mip construction, update cost, memory, and thin-geometry leakage are substantial on CPU. | Not a default; consider only for mostly static, voxel-friendly scenes. |
| Sparse irradiance-probe cache | Amortizes selected rays over time; spatially reusable, compact SH storage. | Requires placement, visibility/confidence, update scheduling, and transition invalidation. | Recommended dynamic GI phase after stable motion and BVH contracts. |
| BVH one-bounce/path tracing | Most direct geometric visibility and physically grounded reference. | Rays, BVH maintenance, sample noise, and denoising; full-resolution multi-bounce work is expensive. | Use as a sparse probe updater, quality reference, or offline bake source. |
| Reservoir-based spatiotemporal reuse | Reuses selected direct/indirect samples and can reduce fresh visibility queries. | Complex weighting, spatial/temporal bias control, history, and denoising; published throughput is GPU-specific. | Advanced experiment after identity/motion prerequisites, not a core dependency. |

Light-propagation methods are useful when the scene is mostly diffuse and static enough to amortize a coarse 3D representation. They are not automatically cheaper than sparse probes on CPU: the propagation grid must be cleared/updated and traversed, and its memory traffic competes with cache-resident raster work. Compare probes, LPV/RSM-style grids, and sparse BVH-updated probes on the same scenes and report leakage as well as time.

**Advanced experiment:** reservoir-based spatiotemporal resampling can reuse light samples to reduce the number of new visibility queries. It is a later high tier because reuse requires stable motion vectors, surface IDs, disocclusion handling, unbiased/controlled weighting, history reset rules, and denoising. Its published real-time results rely on GPU execution; they do not establish CPU performance. Treat it as an algorithm to measure, not a promised win. [Bitterli et al., *Spatiotemporal Reservoir Resampling for Real-Time Ray Tracing*](https://research.nvidia.com/publication/2020-07_spatiotemporal-reservoir-resampling-real-time-ray-tracing-dynamic-direct)

Avoid full per-pixel path tracing or full-resolution voxel-cone tracing as the baseline. Both can be valuable offline or in a high-end experiment, but their sampling, structure build/update, bandwidth, and denoising costs compete directly with the frame-time stability requirement.

### 4.6 Ambient occlusion and contact detail

Ambient occlusion approximates missing local indirect visibility, not direct-light visibility. Apply it only to diffuse indirect illumination (or a separately defined ambient term); do not multiply all direct light by SSAO.

Candidate order:

1. authored/baked AO or probe visibility;
2. optional half-resolution screen-space horizon AO from a sampleable depth and normal buffer, with depth-aware bilateral upsample;
3. short-range screen-space contact shadows as a small supplement to shadow maps;
4. BVH visibility for high-confidence contact or selected area-light samples.

Scalable ambient obscurance demonstrates that screen-space AO can reconstruct and evaluate obscurance from depth with bounded sample work; it remains view-dependent and cannot see off-screen occluders. [McGuire, Mara, and Luebke, *Scalable Ambient Obscurance*](https://research.nvidia.com/sites/default/files/pubs/2012-06_Scalable-Ambient-Obscurance/McGuire12SAO.pdf)

### 4.7 HDR, exposure, tone map, and output

The L5 enhanced material path owns a 16-byte linear HDR record per internal shaded sample: RGB float32 plus a generation tag that distinguishes lit samples from palette-resolved legacy samples. It uses per-sample storage rather than worker-local accumulation so coverage4 and adaptive refinement can resolve consistently after rasterization. At 320x200 this costs 0.977 MiB; at 4x linear scale (1280x800) it costs 15.625 MiB, excluding AA refinement records and other buffers. Frame storage is preflighted against the existing 96 MiB cap. A compact HDR format or worker-local accumulation remains a future option only if measured bandwidth justifies the conversion and preserves the scalar oracle tolerance.

Order:

1. evaluate scene-linear direct and indirect light;
2. add emissive;
3. composite transparent color in linear light;
4. run linear-light bloom/atmosphere and other HDR effects;
5. apply fixed or explicitly configured exposure;
6. apply a named tone curve/output transform;
7. encode to display RGB or quantize to the active palette;
8. present.

Legacy indexed rendering does not go through this PBR pipeline. If enhanced RGB output is disabled, the final linear value can be quantized using the active palette and palette epoch. P3 performs its source-prescribed modulo-256 index combination before material color resolution; the legacy indexed result remains unchanged.

### 4.8 L3 scalar reference kernels and measurements

port/engine/core/render/lighting_math.* provides allocation-free, double-precision correctness oracles for Lambert and Cook-Torrance GGX BRDFs, regularized point/spot attenuation, smooth spot cones, real SH9 basis and diffuse irradiance, linear metric shadow comparison, and IEC sRGB transfer. Directions are normalized at the API boundary; invalid or non-finite inputs return a typed error and zero output.

The point/spot oracle evaluates:

    A(d) = 1 / max(d, sourceRadius)^2
    W(d) = [max(1 - (d/range)^4, 0)]^2, when range > 0
    attenuation = A(d) * W(d)

The range window is disabled when range is zero. The source-radius floor is an explicit singularity regularizer for a point source, not a finite-area emitter integration model. SH9 uses real basis order [Y00,Y1-1,Y10,Y11,Y2-2,Y2-1,Y20,Y21,Y22] and Lambert band factors pi, 2*pi/3, and pi/4; negative reconstructed irradiance is clamped to zero to contain truncated-series ringing. The shadow oracle defines empty texels as visible and compares metric depths as receiver - bias <= caster.

renderer_lighting.math passed with these deterministic gates: GGX reciprocity within 1e-12 + 1e-11 relative over its fixture set; white-furnace reflectance no greater than 1.002 over the tested IOR/metal/roughness/view grid; Lambert hemispherical integral error at most 1e-13; doubled-distance attenuation at one quarter within 1e-15; analytic SH constant/linear checks within 1e-13; metric shadow compare cases; all 256 sRGB byte decode/round trips and all 65,536 Q16 output values against the shared palette lookup; and all 64 VGA DAC values against the established 6-bit expansion rule. These are correctness fixtures, not an exhaustive proof for every possible BRDF input.

On the AMD Ryzen 5 3600 / Windows 10 Pro host, MSBuild 18.12.3 Release binaries were measured in three independent executions of lighting_math_bench, each using nine timed samples per kernel. The table reports the median across the three run-level medians and the observed min-max range across runs:

| Scalar kernel | Iterations/run | Median p50 ns/call (run range) | Median reported p95 ns/call (run range) |
|---|---:|---:|---:|
| Cook-Torrance GGX | 200,000 | 128.18 (125.68-136.85) | 147.52 (139.25-152.34) |
| Point/spot attenuation | 1,000,000 | 5.32 (5.27-5.40) | 6.36 (5.69-11.04) |
| Diffuse SH9 | 500,000 | 47.65 (47.34-49.15) | 61.06 (57.45-64.31) |
| Reference sRGB decode | 1,000,000 | 31.87 (31.18-32.15) | 34.79 (33.14-35.58) |

Build with cmake --build port/build/Release --config Release --target lighting_math_bench. Run port/build/Release/bin/Release/lighting_math_bench.exe. The benchmark reports the nine-sample median as p50 but labels the largest of those nine samples as p95; that maximum is not a statistically reliable 95th percentile. Results are standalone scalar microbenchmark costs with fixed deterministic inputs. Each ns/call includes the tight loop, result check, and checksum accumulation; it is not cycle-isolated function latency. Rasterization, light-list traversal, threading, and renderer memory traffic are excluded. Checksums matched exactly across runs. They establish a reproducible kernel baseline only and do not demonstrate a renderer or frame-time speedup. The exact renderer does not link these kernels; no new image output exists for visual review at L3.

## 5. Shadow architecture

### 5.1 Candidate comparison

| Technique | Cost shape and benefits | Failure modes / limits | Target role |
|---|---|---|---|
| Hard shadow map | One depth raster pass per view, then one compare per receiver. Cache-friendly; general for rasterized casters. | Resolution aliasing, bias, projection coverage. | Default first implementation for directional and spot key lights. |
| Cascaded directional maps | N light-space maps over camera-frustum depth ranges; improves near-camera texel density. | Multiple caster passes, split seams, shimmer, far-cascade waste. | Balanced/high tier when one stable map cannot cover the receiver frustum. |
| Spot map | One perspective light frustum and depth target. | FOV/depth precision trade-off; requires light bounds. | Local spot lights. |
| Cube omnidirectional map | Six projections and six map faces per point light. | High raster/caster cost and seam/filtering complexity. | Limited shadow-casting point lights only. |
| Dual-paraboloid/octahedral map | One or two warped projections reduce face count. | Warp distortion, folds/seams, clipping and filtering complexity. | Benchmark alternative; not the first correctness path. |
| PCF | Average binary depth tests over a small kernel; robust and simple. | N dependent reads; larger fixed kernels cost more and do not model emitter geometry. | Small fixed filter for balanced shadows. |
| PCSS | Blocker search, penumbra estimate, variable PCF radius; plausible area-light soft edges. | Variable sample cost and noisy blocker estimates; still a map approximation. | High tier for large directional/spot source radii. |
| VSM/EVSM | Filterable depth moments permit broad separable/mip filtering. | Light bleeding, precision/exponent issues, moment buffers and filtering passes. | Candidate for large soft kernels only if measured faster than PCF/PCSS at acceptable bleed. |
| Moment shadow maps | More moments can tighten probability bounds and reduce some leaks. | Larger storage and numerical reconstruction; not free CPU work. | High-quality filtering experiment, not default. |
| Shadow volumes | Geometry silhouettes and per-pixel count/stencil-style work; can produce hard geometric boundaries. | Closed-manifold/topology requirement, near-plane caps, z-fail complexity, screen fill and robustness. | Reject as general default; possible specialized exact hard-shadow mode for controlled meshes. |
| Screen-space/contact shadows | Short depth march over camera depth; adds fine contact detail cheaply at low resolution. | Cannot see off-screen or hidden camera geometry; depth leaks and temporal noise. | Optional short-range supplement only. |
| Distance-field shadows | Sphere tracing over signed distance fields; efficient for coarse/procedural shapes. | Requires high-quality fields, memory/update work, thin features and sign errors. | Specialized procedural/voxel content path, not arbitrary triangles. |
| CPU BVH ray shadows | Ray visibility over scene geometry; exact point visibility for supported triangles and no shadow-map texel aliasing. | BVH build/refit and incoherent rays; soft area lights need multiple samples; alpha/transmission policies matter. | High-tier contact and area-light sampling, plus oracle for shadow-map fixtures. |
| Baked maps/probes | Near-zero runtime visibility cost. | Static lighting/content pipeline, bake invalidation, limited dynamic response. | First choice for static indirect and AO; retain as a scalable tier. |

PCSS estimates a blocker distance, derives a penumbra width, then filters depth comparisons. The original method is an approximation based on area-light geometry, not a physically exact visibility integral. [Fernando, *Percentage-Closer Soft Shadows*](https://developer.download.nvidia.com/shaderlibrary/docs/shadow_PCSS.pdf)

VSM and moment methods trade additional map channels/filter work for broad prefilterable visibility bounds; their characteristic light-bleeding and precision issues must be measured against PCF. [GPU Gems 3, *Summed-Area Variance Shadow Maps*](https://developer.nvidia.com/gpugems/gpugems3/part-ii-light-and-shadows/chapter-8-summed-area-variance-shadow-maps), [Peters and Klein, *Moment Shadow Mapping*](https://cg.cs.uni-bonn.de/backend/v1/files/publications/MomentShadowMapping.pdf)

### 5.2 Selected shadow combination

Use a **hybrid of cached rasterized depth maps and selective BVH rays**:

- Directional lights: one stable orthographic map in low tier; configurable cascades in balanced/high tiers. Fit to visible receivers plus a conservative caster margin, use practical split distribution, and snap light-space bounds to texels.
- Spot lights: one perspective depth map, clipped to explicit near/far and cone bounds.
- Point lights: no map by default on low-tier CPUs. Balanced/high may use one selected cube map or BVH visibility samples for a small number of lights. Select cube projection first for correctness; consider dual-paraboloid only if measured savings exceed seam/debug costs.
- Area lights: LTC for the unoccluded BRDF integral plus low-sample BVH visibility in high tier; PCSS is an alternate approximation when map reuse is materially faster.
- Static geometry/light pairs: cache shadow maps with explicit revision keys.
- Dynamic geometry/lights: update only affected maps/tiles if the renderer can prove spatial invalidation; otherwise rebuild the bounded map. Never reuse a stale map to meet the frame budget.
- Contact: short screen-space ray march at reduced resolution as an optional refinement. Use BVH rays when off-screen correctness matters and the cost fits.
- Fallback: drop filter radius, reduce shadow-map resolution, disable secondary shadow lights, then disable optional shadows. Keep the key shadow stable; do not silently drop casters.

### 5.3 CSM, filtering, and stability

For near distance n, far distance f, cascade count N, cascade i split can blend logarithmic and uniform placement:

    sᵢ = λ n (f/n)^(i/N) + (1 - λ) [n + (f - n)i/N]

The blend λ is a quality/profile setting. Each cascade fits the camera-frustum slice in light space, expands for caster bounds, and snaps its light-space origin to the shadow texel grid. Blend only across a narrow configured overlap, and keep the same split/fitting policy between frames to avoid shimmering.

Start with D32F or another explicitly tested linear/monotonic light-depth representation. Keep light-depth comparison independent of camera inverse-depth. With conventional zero-near/one-far light depth:

    shadowed = receiverDepth > storedDepth + bias
    visible = 1 - shadowed

PCF visibility is:

    V = (1/K) Σⱼ step(receiverDepth - bias <= depthMap(uv + offsetⱼ))

Use a fixed deterministic sample pattern per pixel/frame seed. Do not average depth values and compare once; PCF averages comparison results.

PCSS estimates blocker depth d_b and receiver depth d_r; for a finite emitter, penumbra radius grows approximately with emitter radius times (d_r - d_b) / d_b for a perspective light. Clamp the search and filter radii to the map's valid footprint. Treat PCSS as an approximation and validate against multiple actual emitter samples.

Bias addresses numeric self-intersection, not insufficient resolution. Combine a small constant depth bias with a slope-scaled term derived from receiver depth gradients and light angle. A world-space normal offset can be added only after validating contact detachment. Test front-facing, grazing, thin, coplanar, and near-contact geometry. Define out-of-map and invalid-depth samples as lit or outside-frustum according to an explicit policy; never read uninitialized borders.

Choose map resolution per light from projected receiver demand, not one global constant. Estimate screen pixels per shadow texel for visible receivers; raise resolution for the key-light near field, lower it for low-coverage/distant views, and apply hysteresis so camera motion does not churn allocations. Keep resolution, cascade count, and filter footprint as independent settings. An atlas allocation must include filter guard texels and must not let one light sample its neighbor.

### 5.4 Acne, peter-panning, aliasing, and precision

- **Self-shadowing/acne:** verify correct depth convention, clip planes, polygon offset equivalent, slope bias, and optionally conservative normal offset. Compare receiver and caster depth in the same space and precision.
- **Peter Panning:** cap bias from both world-space and depth-space bounds; contact fixtures measure receiver separation in pixels/world units.
- **Spatial aliasing:** improve light projection fit and texel density before enlarging blur kernels. Use cascades where needed and small deterministic PCF.
- **Temporal shimmer:** stable light-space fitting, texel snapping, fixed split boundaries, and no per-frame random filter rotation unless temporal history is validated.
- **Light bleeding:** do not use moment maps by default; use bleed reduction only with a measured error report and reference fixtures.
- **Depth precision:** near/far fit tightly; use float depth for initial validation; compare 16/24-bit or packed variants only against grazing/long-range tests.
- **Silhouette quality:** use scene AA/coverage samples at edges where affordable. A softer filter must not hide a wrongly rasterized caster silhouette.

### 5.5 Shadow cache and invalidation

Every shadow-map cache key must contain stable revisions for:

- light type, transform, source size, radiometric settings that alter filtering, projection, near/far, cascade splits, and resolution;
- caster membership and transforms, mesh/deformation pose, two-sided/cull policy, alpha cutoff, and alpha texture content revision;
- receiver/camera bounds used to fit a directional map;
- world-scale/origin and shadow-depth convention;
- selected filter and bias configuration where those affect stored data.

Palette RGB changes do not alter opaque depth. Alpha-cutout eligibility only depends on palette state if the source alpha/cutout policy explicitly derives coverage from palette values; otherwise key the texture/index revision and cutoff. A cache hit requires all key fields to match. Pointer identity alone is not a revision. Count hits, invalidations by reason, map renders, and stale-key rejects.

Dynamic update frequency is a separate quality policy from caching. Update a key light whenever its transform or a relevant caster changes. A lower-priority distant light may reuse a previous map for a bounded age only while a conservative projected-motion bound stays below its configured shadow-error threshold; otherwise refresh immediately. Track map age and maximum projected movement. Do not label an old map current or allow unlimited staleness. Deterministic playback uses fixed update rules and records every delayed update.

Static geometry can share object-space acceleration and raster preparation across frames. Dynamic geometry should use object BLAS plus a top-level instance structure or refitted world BVH. Rebuild when measured traversal degradation crosses a configured threshold; avoid rebuilding all static leaves because one object moved.

## 6. End-to-end rendering pipeline

### 6.1 Stage diagram

~~~mermaid
flowchart TD
    A[Scene adapter: immutable frame snapshot] --> B[Validate lights, materials, revisions and quality budget]
    B --> C[Update transforms, world bounds, normals and temporal identities]
    C --> D[Frustum and hierarchy culling; prepare clipped primitives]
    C --> E[Invalidate or reuse static BVH and shadow cache]
    D --> F[Build per-light caster lists and light-space depth maps]
    E --> G[Build tile bins and optional depth clusters]
    F --> G
    G --> H{Opaque execution mode}
    H --> I[Tiled forward plus: depth test, material sample, PBR and visibility]
    H --> J[Visibility buffer: primitive ID, barycentrics, depth]
    J --> K[Visible-only material and PBR shading]
    I --> L[Linear HDR opaque target]
    K --> L
    L --> M[Indirect light, AO and optional reflection refinement]
    M --> N[Sorted transparency and explicit water/effect schedule]
    N --> O[Linear post: bloom, atmosphere, exposure]
    O --> P[HDR resolve and AA, tone map, display encode or palette resolve]
    P --> Q[CPU presentation handoff]
~~~

Shadow pass scheduling can overlap independent light-space maps or tile regions only when it does not oversubscribe the shared worker pool. Use one job scheduler across stages; establish a stage fence before a consumer reads its output. Do not run nested per-light and per-tile pools.

### 6.2 Frame-stage contract and synchronization

| Stage | Reads | Writes | Synchronization / owner |
|---|---|---|---|
| Scene snapshot | Scene timeline, immutable asset views, prior revisions | Frame-owned light/material/instance views | Scene adapter owns input creation; freeze before workers begin. |
| Transform/cull | Mesh inputs, camera, previous transforms where supported | Prepared geometry, world bounds, normal/tangent data, motion/surface IDs | Preparation jobs own disjoint instance/primitive ranges; join before binning. |
| BVH/shadow update | Caster bounds, light transforms, cache keys | BVH revisions, shadow-map depth/moment tiles | One writer per BVH/map region; cache publication after complete build. |
| Tile/light binning | Prepared primitive and conservative light bounds | Primitive ranges, per-tile/cluster light ranges | Prefix-sum or equivalent bounded preflight; stable IDs/order. |
| Opaque visibility/material | Primitive bins, light bins, shadow maps, textures | Depth and linear HDR or compact visibility records | One worker owns each camera tile; no per-pixel locks. |
| AO/reflection | Depth, normal, material ID, motion/surface data | AO/SSR result and confidence | Separate job phase; edge-aware reads; scratch owned by output tile. |
| Transparency/effects | Opaque color/depth, sorted transparent commands, water and scene schedule | Composite HDR color/depth as specified | Explicit ordered pass barriers; legacy scene effects remain at their declared points. |
| Post/resolve | HDR, palette epoch, exposure/AA settings | Display or indexed backbuffer | Deterministic reductions; final write owner is tile or row. |
| Present | Completed output surface | Host presentation | Main/host thread only; CPU rendering is complete before presentation API use. |

### 6.3 Transparency, water, sprites, and post-processing

- Opaque geometry writes the authoritative depth and material identity.
- Alpha-cutout materials write depth and may cast shadows using the same texture and cutoff in both passes.
- Alpha-blended geometry is forward-plus and depth-tests against opaque depth; composite in scene order or a documented back-to-front order.
- Weighted blended order-independent transparency is an optional approximation for many transparent layers, requiring separate accumulation/revealage targets and linear HDR blending. It must not replace authored ordered overlays or water composition.
- Water remains a separate scheduled renderer with its own optical inputs and profile semantics. It may consume the same environment radiance and common shadow query only after an explicit adapter preserves current water output modes.
- Sprites and particles default to unlit/emissive, can optionally receive a low-cost tile light list, and do not cast shadows unless their material declares cutout/volume policy.
- Resolve multisamples and perform radiance-averaging antialiasing before final tone mapping and quantization. Post-AA on encoded output remains an explicitly different filter.
- Bloom, fog, and color grading consume linear HDR values. Palette conversion, dithering, and display encoding occur after all radiometric composition.

## 7. Components, responsibilities, and interfaces

These are architectural interfaces, not proposed source edits or frozen ABI layouts. External scene submission remains versioned and append-only where assembly callers are involved. Internal renderer data can use private C++ types.

| Component | Responsibility | Interface/output |
|---|---|---|
| Scene lighting adapter | Converts scene-authored records into stable instances, materials, lights, and ordered passes. | Immutable SceneFrameSnapshot; stable IDs and revision counters; no per-pixel work. |
| Geometry preparation | Transform, clip, cull, prepare normal/tangent frames and perspective interpolation planes. | PreparedPrimitive records with world/view data and material ID. |
| Material table | Defines shading model, linear factors, texture bindings, normal source, alpha/culling, and legacy operation. | Frame-stable material IDs; decoded constants and validated texture views. |
| Light preparation | Validates units/directions/range, projects bounds, groups shadow resources. | Compact sorted light arrays and conservative screen/tile bounds. |
| Tile/cluster builder | Builds contiguous primitive and light references with bounded memory. | TileRange and optional ClusterRange into immutable index arrays. |
| Shadow manager | Selects map projection/resolution, prepares caster lists, applies cache keys, builds maps, exposes query functions. | ShadowView metadata and typed depth/moment storage. |
| BVH manager | Maintains static object-space trees and dynamic top-level/refit tree. | Coherent/packet and scalar ray query interfaces; explicit revision lifetime. |
| Visibility pass | Chooses forward-plus or compact visibility/deferred mode and writes final opaque visibility. | Depth/material/linear HDR or compact primitive+barycentric+depth record. |
| BRDF/material evaluator | Scalar reference plus specialized per-material/per-light kernels. | evaluate(surface, material, light, visibility) in linear RGB. |
| IBL/AO/indirect manager | Supplies SH/probe irradiance, prefiltered environment, baked AO, optional screen AO and cache updates. | Confidence-tagged indirect radiance and bent-normal/AO data. |
| Transparency/effect scheduler | Preserves pass order, depth behavior, and domain-specific water/sprite policy. | Ordered pass records and explicit blend modes. |
| Frame quality controller | Enforces memory, worker, and time budgets with hysteresis and fallbacks. | Resolved per-frame quality profile; deterministic fixed profile for tests. |
| Output resolver | Applies exposure/tone transform, AA, palette quantization or display encoding. | Final indexed or RGB surface with palette epoch. |

### 7.1 Data layouts

Use immutable SoA/AoSoA for hot light and shading data. Avoid virtual calls and pointer chasing inside a sample loop.

**LightSoA** groups fields by component: position xyz, direction xyz, color/intensity rgb, range and inverse-range terms, cone cosines, source size, type/flags, shadow view ID, stable light ID. Directional and point/spot groups may be separated to avoid per-lane type branches.

**MaterialAoSoA** groups one material property across a small SIMD packet: albedo factors, emissive, roughness, metallic, alpha cutoff, texture IDs, normal-map ID, shading model, and flags. Keep cold asset pointers/metadata outside hot arrays. Palette/legacy materials use a separate operation tag.

**PreparedVertex / PreparedPrimitive** carry screen position, reciprocal clip depth, UV-over-depth, world position-over-depth, normal-over-depth, tangent/handedness-over-depth, vertex color-over-depth, material ID, bounds, and stable primitive ID. Store only attributes used by the frame's enabled features; a per-frame layout mask prevents carrying unused tangent or motion values.

**TileHeader** is offset/count into contiguous primitive and light index arrays. A tile may additionally hold conservative depth bounds and opaque coverage count for hierarchy/cluster decisions. Overflow is a setup failure or slower exact list fallback, never truncation.

**VisibilitySample** contains depth, primitive/instance identity, and two barycentric coordinates. An example compact layout is R32F depth + R32U identity + two 16-bit barycentrics = 12 bytes/sample. Barycentric precision must be tested at thin/large triangles; full float barycentrics are a correctness/debug alternative.

**ShadowMapRecord** contains projection type/matrix, normalized depth convention, map dimensions/format, texel/world scale, bias parameters, filter configuration, light ID, cache revisions, and valid bounds. Atlas tiles require padded borders matching their maximum filter footprint.

**TemporalSurfaceRecord** is optional: stable instance/primitive ID, linear depth, normal, motion vector, material/lighting revision, confidence, and history age. Do not allocate or enable it until temporal features have a valid reprojection source.

All scratch storage is allocated/preflighted at frame or scene setup and reused. Per-pixel/per-light loops perform no heap allocation.

## 8. CPU execution, SIMD, and memory behavior

### 8.1 Tile jobs and thread ownership

- Retain one bounded worker pool and tile ownership model. A worker owns every color/depth/visibility sample in its output tile for a pass.
- Use stable tile and light ordering, contiguous bin lists, and worker-local counters/scratch. Reduce counters at stage boundaries; avoid hot atomics.
- Dynamic work stealing may distribute tiles according to estimated cost, but output must not depend on assignment. Use cost estimates from tile primitive count, expected covered samples, material class, and light-list length.
- Shadow passes use the same scheduler. Independent maps may execute concurrently, but the global CPU budget is shared; do not oversubscribe each light with a private pool.
- Keep pass fences at actual producer/consumer boundaries: prepared geometry → bins → shadow maps and opaque lighting → AO/SSR → transparency/effects → post/resolve.
- Partition output and scratch to reduce cache-line false sharing. Align hot arrays and per-worker counters.
- Explore NUMA or hybrid-core affinity only after measurements show migration/topology costs. Do not pin threads by default.

### 8.2 SIMD strategy

The scalar implementation is the oracle. Dispatch once at startup based on CPU and OS state; keep ISA-specific code isolated. SSE2 is the broad x64 baseline for simple vector kernels; AVX2 is the first useful wide path. AVX-512 is optional because support is uneven, masks/gathers vary, and wide execution can reduce frequency on some CPUs.

Vectorize across adjacent pixels/samples or material-compatible packets:

- perspective attribute plane evaluation and normal normalization;
- dot products, clamps, Fresnel, GGX distribution/geometry and light accumulation;
- point/spot attenuation and cone terms;
- shadow depth compare batches where map accesses are coherent;
- fixed small PCF comparison kernels and color resolve.

Use AoSoA lane blocks sized by selected kernel width, scalar tails, and explicit validity masks. Avoid complex gather-heavy kernels until measured. Bin or packet-sort compatible work only when the additional setup is cheaper than branch divergence. Keep texture gather, random BVH traversal, and arbitrary material indirection as separate measured costs.

Test reciprocal-square-root and approximate power/Fresnel implementations against the scalar oracle over the full supported domain, especially low roughness and grazing angles. Control fused multiply-add and rounding behavior for reproducible captures; use tolerances for optimized float paths, but require deterministic integer/index output.

### 8.3 BVH and hierarchical rejection

Use a two-level acceleration structure where there are reusable meshes:

- object-space BLAS for static mesh triangles;
- TLAS over transformed instance bounds;
- refit dynamic instance bounds each frame;
- rebuild static BLAS only on geometry revision;
- use a wide, cache-conscious node layout (BVH4/BVH8 is a benchmark candidate) and compact leaf triangle data;
- use a scalar watertight triangle query as the oracle, then packet/SIMD traversal for coherent rays.

A custom BVH avoids adding a mandatory dependency and supports triangle, alpha-cutout, and scene revision semantics. A library such as Embree can be used as an optional development oracle/benchmark, not a runtime requirement.

For raster visibility, build a conservative hierarchical depth structure only after a complete opaque depth pass exists. Use it to reject object/tile bounds that are provably occluded; never reject on approximate depth. P1-P5/P8 enhanced camera/world mesh routes now produce the required per-pixel depth surface. HZB remains unimplemented; adding it still requires conservative scene bounds, explicit handling of ordered overlays/partial passes, and repeated measurements showing its pyramid/build/test cost is lower than the geometry and raster work it removes.

### 8.4 Frame-time and memory budgeting

Let W×H be the requested internal pixel extent and P = W×H. Every full-resolution target scales as O(P), and supersampling scale s multiplies P by s².

Illustrative storage for the current 320×200 logical frame:

| Per-sample target | Bytes/sample | Scale 1 | Scale 2 | Scale 4 |
|---|---:|---:|---:|---:|
| D32 depth | 4 | 0.24 MiB | 0.98 MiB | 3.91 MiB |
| RGBA16F HDR | 8 | 0.49 MiB | 1.95 MiB | 7.81 MiB |
| RGBA32F HDR oracle | 16 | 0.98 MiB | 3.91 MiB | 15.63 MiB |
| Example visibility record | 12 | 0.73 MiB | 2.93 MiB | 11.72 MiB |
| Example compact G-buffer | 24 | 1.46 MiB | 5.86 MiB | 23.44 MiB |

These are single-target estimates, excluding pitch padding, alignment, tile bins, textures, worker scratch, shadow maps, AO, temporal history, and presentation buffers. D32 512² and 1024² maps occupy about 1 MiB and 4 MiB per view; three 1024² cascades occupy about 12 MiB before atlas padding. A four-moment 32-bit shadow target costs 16 bytes per texel, four times D32 storage, plus filter scratch.

Budget every target by formula before allocation. The existing 96 MiB renderer cap is a current policy, not an available lighting budget. New targets must be charged to one explicit frame budget and scale/resolution selection. On a budget miss, reduce quality in a documented order before frame commit.

### 8.5 Complexity model

Let P be shaded samples, F be submitted fragments, T be tile count, Lₜ be average lights in a tile, C be shadow casters, M be shadow-map texels, Q be ray queries, and V be average BVH node visits per ray.

| Work | Approximate cost driver |
|---|---|
| Triangle preparation | O(triangles + clipping output) |
| Tile/primitive binning | O(primitives × overlapped tiles) plus reference storage |
| Tile forward-plus shading | O(F × Lₜ × BRDFCost), reduced by depth/opaque rejection |
| Full deferred shading | O(F + P × Lₜ × BRDFCost) plus O(P × GBufferBytes) traffic |
| Visibility-buffer shading | O(F + P × MaterialReplay + P × Lₜ × BRDFCost) plus compact visibility traffic |
| Shadow-map build | O(caster fragments per view + M clear/write) per invalidated view |
| PCF | O(Pshadow × K) depth comparisons |
| PCSS | O(Pshadow × (Kblocker + Kfilter)) comparisons, variable footprint |
| BVH hard shadows | O(Q × (V + triangle tests)) |
| Area-light BVH shadows | O(Psample × emitter samples × BVH query) |
| Screen AO/contact march | O(Pfeature × march steps) and depth/normal reads |
| SH diffuse IBL | O(P × coefficient count) with small fixed count |
| Tone map/resolve | O(P) |

No table entry is a benchmark result. Work counters must validate the cost model before choosing defaults.

## 9. Quality tiers and adaptive control

Quality is a product of independent settings, not one all-or-nothing preset: material BRDF, per-pixel/per-vertex rate, light-list mode, shadow views/resolution/filter, AO, environment, indirect cache, internal scale, and transparency policy.

Keep output extent, geometry/render extent, lighting/shading extent, AO extent, and each shadow-view extent independent. Resolve lower-resolution diffuse/AO work with depth/normal/material-aware upsampling; keep glossy highlights, material boundaries, and shadow silhouettes at full sample rate unless a measured adaptive-rate classifier proves the region is low frequency. Dynamic resolution changes only internal work and preserves output dimensions and projection conventions.

| Tier | Lighting | Shadows | Indirect/AO | Use |
|---|---|---|---|---|
| Compatibility | Existing indexed operations and legacy palette shade only. | Existing scene-authored effects. | Existing scene-specific output. | Exact fidelity and fallback. |
| CPU Low | Per-pixel Lambert or rough GGX direct key light; tile forward-plus; compact palette/RGB resolve. | One key-light map or baked shadow; hard compare or smallest filter. | SH diffuse or baked probes; no dynamic AO. | Slow/older CPU. |
| Balanced | Per-pixel GGX; tile/cluster lists based on measured occupancy; IBL diffuse and rough specular. | Stable cascades or spot map; small PCF; optional contact refinement. | Half-resolution horizon AO; static probes/lightmaps. | General enhanced rendering. |
| High | GGX, area lights via LTC, dense light lists, optional visibility-buffer mode. | Adaptive-resolution cascades, PCSS for large sources, BVH area/contact samples. | Probe-cache updates, confidence-weighted SSR/indirect, temporal denoise if contracts exist. | Modern multi-core CPU with measured headroom. |
| Reference/diagnostic | Full float scalar or selected high-precision kernels and visualizations. | CPU BVH ray oracle, map/depth/bias overlays. | Debug irradiance/AO views. | Correctness and offline comparison, not frame-rate target. |

No preset should ship as “60 FPS” until it passes p95/p99 gates on named low, mid, and high CPU classes. “Adaptive” must not mean changing quality every frame. Use a smoothed cost window and discrete thresholds with hysteresis; when over budget, degrade in this order:

1. remove optional secondary shadow lights;
2. lower PCSS/PCF sample count or switch to hard compare;
3. lower distant cascade/map resolution or update frequency if the cached result remains valid;
4. reduce AO/SSR/probe update work;
5. choose forward-plus over visibility replay if deferred overhead is higher, or vice versa based on prior measured selector results;
6. lower internal lighting/shading resolution while preserving final output size;
7. lower general scene render scale only as a final step.

Do not lower geometry correctness, drop local lights silently, reuse invalid shadows, or alter deterministic benchmark settings. Quality recovery uses a slower cadence and hysteresis.

## 10. Architectural decisions and rejected alternatives

| Decision | Reason |
|---|---|
| Keep exact renderer unchanged and isolate new work in enhanced mode. | Preserves the indexed authenticity path and makes visual differences attributable. |
| One material/BRDF evaluator shared by forward, visibility, transparency, and scalar/SIMD implementations. | Prevents duplicated lighting semantics and optimization drift. |
| Tiled forward-plus is default; compact visibility is selected by evidence. | Balances current low resolution and cache limits against scaling to many lights and expensive materials. |
| Use per-pixel shading for normal maps, glossy response, shadows, and discontinuities; allow per-vertex/coarse diffuse only as an explicit lower tier. | Small specular lobes and shadow edges cannot be safely interpolated from vertices. |
| Use GGX for PBR and preserve legacy palette shade under a separate operation ID. | Provides energy-aware roughness/metallic behavior without changing existing indexed material semantics. |
| Use shadow maps for stable broad coverage and BVH rays for selected samples. | Shadow maps amortize visibility for coherent raster shading; BVH rays avoid map aliasing for contact/area-light refinement. |
| Use baked/probe indirect first and sparse dynamic radiance cache later. | Stable performance and lower data requirements than full dynamic path tracing. |
| Keep AO off direct lighting; keep screen-space techniques supplemental. | Preserves their intended approximation and avoids darkening direct light indiscriminately. |
| No mandatory third-party rendering library. | Keeps release builds reproducible and portable; external ray libraries may be optional validation tools. |
| No runtime GPU compute or GPU shading dependency. | All material, visibility, shadow, and post work runs on CPU; host presentation remains a separate boundary. |
| No full-resolution wide G-buffer by default. | Avoids unnecessary memory traffic at higher internal scales. |
| No ReSTIR/temporal history until motion identity and reset contracts exist. | Prevents stale history, disocclusion leaks, and nondeterministic quality behavior. |
| Version and validate a separate enhanced lighting frame snapshot. | Fixes world units, radiometry, IDs/revisions, alpha/culling, and depth semantics before scene adapters or worker jobs consume them. |

Rejected as defaults: full path tracing; full-frame deferred G-buffer; six-face point shadow maps for every point light; VSM/MSM before PCF cost/quality comparison; shadow volumes for arbitrary scene topology; screen-space shadows as the only visibility source; and unbounded per-pixel light/ray loops.

## 11. Incremental migration plan and prioritized checklist

Items are ordered by dependency. L0-L14 are complete for the synthetic enhanced renderer; all unchecked items remain implementation requirements. Mark an item complete only after its listed acceptance gates have evidence.

| ID | Priority and action | Dependencies | Measurable acceptance criteria |
|---|---|---|---|
| L0 | **[x] P0 — Freeze current baselines and workload matrix (2026-11-29).** Capture exact and enhanced outputs, scene timelines, frame-time distributions, storage, and worker counts. | None | Exact P1–P8 representative samples and enhanced scene-entry samples are retained; P2/P5 are replayed at matching VBL/ModPos; missing enhanced routes are listed above. The verified Release scale/worker sweep reports p50/p95/p99 and per-stage medians at scales 1/2/4 and workers 1/2/4/8. |
| L1 | **[x] P0 — Audit scene geometry and material inputs (2026-11-29).** Identify authoritative world positions, vertex/face normals, winding, transforms, stable IDs, textures, palette operations, alpha, and pass order per scene. | L0 | The scene matrices above name each field's source availability and enhanced-input status; P6/P7 are identified as 2D effects; PHONG/environment lookups and P3 light-map UVs are explicitly not BRDFs. |
| L2 | **[x] P0 — Define versioned lighting/material/depth contracts (2026-11-29).** Specify units, normal spaces, radiometry, alpha/culling, revisions, depth direction, and fallback semantics. | L1 | Header fixes V1 sizes/versions/reserved fields and the coordinate/radiometry/depth conventions; `renderer_contract.lighting` passes valid-type, layout, NaN/Inf, enum, range, revision, tangent, and array-length cases; both Release targets build; exact capture-integrity test passes. Invalid frames reject before shading. |
| L3 | **[x] P0 - Establish scalar math and color oracles (2026-11-29).** Add allocation-free double reference kernels and deterministic fixtures. | L2 | renderer_lighting.math passes; GGX reciprocity error <=1e-12 + 1e-11*max(abs(lhs),abs(rhs)); sampled white-furnace values <=1.002; Lambert integral error <=1e-13; inverse-square doubling error <=1e-15; SH analytic checks <=1e-13; sRGB/Q16/DAC checks cover all documented entries. Both Release targets build and renderer_contract_baseline.integrity passes. No renderer visual/performance gate is claimed before integration. |
| L4 | **[x] P1 — Add world-space position, normals, and opaque depth to the P2 pilot adapter (2026-11-30).** Keep exact mode unchanged. | L2, L3 | Analytic plane/sphere fixtures preserve reference normals and depth; overlapping geometry is order-independent; the authored 346-vertex/688-face torus and production P2 timeline run enhanced without fallback; exact indexed captures match baseline; P2/P5 repeated captures are deterministic. |
| L5 | **[x] P1 — Add opt-in linear HDR material resolve and one directional light (2026-11-30).** Keep LegacyPaletteShade separately selectable. | L3, L4 | Release `renderer_lighting.math`, `renderer_contract.lighting`, and `enhanced_renderer.unit` pass. Prepared GGX differs from the double oracle by at most 4.91e-7 absolute/scaled over 2,592 cases (limit 1e-6); P1 color-chart and P2 adapter samples match the scalar oracle within 2e-5·max(1, expected), ACES/sRGB chart output is within one byte, and coverage4/adaptive fixtures pass without fallback (adaptive work ≤262,144 samples). P3 modulo-256/palette code is untouched and its existing scene test passes. `evaluateLightingRadiance`/`storeLightingSample` allocate nothing per sample; all lighting vectors are sized and frame-budget checked before rasterization. |
| L6 | **[x] P1 — Add tile light bounds/list building and forward-plus kernels (2026-11-30).** Use existing tile scheduler and bounded preflight. | L5 | Release `renderer_contract.lighting` and `enhanced_renderer.unit` pass. Every captured receiver/light pair with nonzero finite-range influence is present; the three-tile point/spot fixture has stable sorted lists; analytic directional/point/spot/ambient radiance matches the double oracle within `2e-5 * max(1, expected)`. Forced reference overflow takes all-lights fallback, retains every light, and matches the binned RGBA frame byte for byte. Benchmark checks binned/brute-force checksum equality at workers 1 and 4 for 8/32/64 local lights. Paired p50 binned/brute ratios are 0.891/0.870, 0.738/0.706, and 0.648/0.684 respectively; all p95 values remain above 16.67 ms and are not a real-time qualification. |
| L7 | **[x] P1 — Add opt-in depth-tested visibility-buffer mode (2026-11-30).** Share material and BRDF code with forward-plus; keep the frame selector explicit. | L4–L6 | R32 inverse depth plus 32-bit prepared-primitive identity and two UNORM16 barycentrics (12 bytes/sample including depth) stay within the full-float position interpolation bound; equal-depth `LESS_STABLE_ID` results match across raster modes and submit orders; unsupported mixed primitives fall back to forward-plus; 8-layer hidden-fragment fixture drops shaded samples from 134,400 to 16,800 and indexed texel reads by 117,600; 4/8/16-layer paired Release benchmarks on Ryzen 5 3600 show lower p50 and p95 at workers 1/4; maximum RGB output delta is 1 sRGB byte. The mode remains explicit and off by default. |
| L8 | **[x] P1 — Add one cached directional/spot D32 map and bounded texel-footprint bias (2026-11-30).** Hard compare, opaque casters, no temporal filtering; exact/DOS path unchanged. | L2–L6 | Directional/spot front, grazing, thin, coplanar, border, near/far, and moving-light fixtures pass; static map reuse is byte-identical and light/caster changes invalidate; map and cache storage are preflighted; a 96,641-sample oblique receiver scan drops self-shadow from 48,441 samples to zero with bounded bias; the pilot image's 15 px shadow offset differs from the 15.7 px geometric prediction by <1 px. The repeated Release benchmark reports map-build cost separately and matching hard-shadow output checksums. |
| L9 | **[x] P1 — Add texel-stable directional cascades and small deterministic PCF (2026-11-30).** V2 API, 1–4 practical splits, snapped directional fit, 0/1 radius PCF, overlap blend; V1 retains its hard-compare behavior. | L8 | Practical split endpoints and uniform/log blend match scalar equations within 1e-14; half-texel camera pan preserves snapped XY bounds and a 0.75-texel pan moves by at most one texel; synthetic 6/9 comparisons produce exactly 2/3 visibility and 9 taps, radius 0 produces one hard compare, and split midpoint blends to 0.5; 1/4-worker frames are byte-identical; oblique capture centroid is 15.29 px versus 15.72 px predicted (0.43 px delta, <2 px limit); bias produces no receiver striping or >2 px detachment in the fixture; cache hit and invalidation are verified; three-run Release paired benchmark reports checksums, work counts, frame distributions, and map-build time separately. |
| L10 | **[x] P2 — Add point/spot/area-light profiles, normal/height mapping, and LTC area lights (2026-11-30).** | L5–L9 | Point attenuation, smooth range/cone, and source-radius regularizer match analytic fixtures; RGB8/R8 map ABI, invalid ranges, tangent frame, mirrored handedness, and a height-ramp slope pass; a four-worker rectangle-lit render matches the scalar LTC oracle and repeated RGBA/HDR output is deterministic; 4×4 roughness/view grid against 192×192 area quadrature has max 0.04863 absolute radiance and 37.55% relative error with a 0.02 floor (gates 0.05 and 38%); fast edge fit differs from exact integration by at most 2.14e-5 radiance; exact renderer integrity and Release All pass. Kernel-only benchmark is recorded in §12.7 and does not qualify a full frame-time tier. |
| L11 | **[x] P2 — Add BVH oracle and adaptive ray-shadow refinement (2026-11-30).** Keep it optional and bounded. | L1, L2, L8 | Release `renderer_lighting.bvh` agrees with brute force on 2,401 deterministic rays before and after deformation; 100 unchanged updates reuse one build; dynamic stable-identity deformation refits without rebuilding; four-worker area-shadow capture is repeatable; point/area ray, area-sample, per-tile maximum, and saturation counters are checked; Release All passes. Three-process BVH benchmark has matching checksums and 0.0100–0.0126 BVH/brute p50 query-time ratios; kernel-only results are recorded in §12.8. |
| L12 | **[x] P2 — Add diffuse/specular IBL, baked/probe AO, then optional half-resolution GTAO (2026-11-30).** | L3–L5 | SH irradiance differs from the deterministic 32,768-direction convolution oracle by at most 0.0004416 absolute RGB; the 64×64 split-sum GGX DFG table differs from its 32,768-sample oracle by at most 0.0231831 (gate <0.035); roughness mip selection is monotonic; baked AO and GTAO reduce indirect diffuse while preserving direct and specular terms; flat-plane GTAO has no self-occlusion; depth and normal discontinuity fixtures preserve the near-side AO value with no cross-edge bleed; one/four-worker range output is identical; capture, benchmark, exact-path integrity, and Release All pass. Production-scene adoption and frame-time qualification are explicitly not part of L12. |
| L13 | **[x] P2 — Add stable motion/surface identity and opt-in temporal HDR history (2026-11-30).** | L4, L8, L11, L12 | Reprojection oracles cover camera/object motion, disocclusion, scene/material/light/palette/environment/caller revisions, explicit reset, missing motion input, and unsupported modes; a moving checker has no retained ghost and reproduces a fixed checksum; renderer tests cover static and camera-motion reuse, idempotent configuration, 1/4-worker parity, history invalidation, and preflighted memory; synthetic captures, Release benchmark, and Release All test run are recorded in §12.10. This pilot accumulates final HDR radiance; it does not skip current shading or shadow queries and is not a performance win. |
| L13b | **[x] P2 — Reuse validated temporal shadow visibility to avoid repeated shadow queries (2026-12-03).** | L11, L13 | The renderer shares temporal resolve's reprojection, surface identity, depth, normal, motion, and frame-key checks. A static point-shadow fixture is byte-identical with 1,205 first-frame BVH rays reduced to 0 on the reuse frame; it reuses 3,399 samples at both one and four workers. A 60-pixel reprojection into mismatched prior surfaces restores 1,169 BVH rays; scene and light revision changes each restore 1,244 rays. The optional visibility array is charged in preflight only for temporal frames with eligible shadow lights and is released on temporal fallback. Three independent 320×200 Release benchmark runs report history-lookup p50 of 1.935–1.974 ms across 64,000 samples (30.2–30.8 ns/sample); these are lookup costs, not frame-time gains. Exact-path integrity and the full 204-test Release suite pass (202 passed, two environment skips, zero failed). Evidence: §§12.10 and 12.10a. |
| L14 | **[x] P2 — Add configurable frame-time controller and memory fallback ladder (2026-11-30).** | L0, L6–L13 | Fixed p95 windows defer tier changes to the next frame; overload/recovery hysteresis and return to tier 0 pass scripted tests; all five ordered actions apply; and budget pressure selects temporal/GTAO/visibility/lighting-cache/AA/raster fallbacks before explicit mandatory-storage rejection with observable diagnostics. Storage is budgeted before geometry/raster work; geometry is retained or frame startup is rejected. The added lighting-rate tier passes its synthetic image and work gates, but its P2 frame-time gate is not met; it remains explicit opt-in and is not reported as a performance improvement. Validation is in §§12.11 and 12.38. |
| L15 | **In Progress — P3 — Integrate scene-by-scene; promote defaults after review except for explicit user direction.** | L0–L14 | P1–P8 capability/pass profiles and exact fallback routes are explicit; checked-in P2/P5 replay windows preserve frame order, repeatability, palettes, and exact baseline samples. The default `camera-source-legacy-look-preview` preserves P1/P5/P8 palette response while P2/P3/P4 use camera-source adapters; explicit `camera-source-preview` lights all six scenes, and `camera-source-legacy-p1-preview` preserves the earlier P1-only policy. The point emitter is co-located with the active camera and ambient irradiance remains fill. `--lighting-profile=disabled` retains unlit enhanced output. P6/P7 remain indexed effects, and exact/classic rendering is unchanged. Renderer unit fixtures verify camera-space light origin, P3 normal transforms/interpolation, and camera-following P2/P5 world lights. Captured metadata confirms every lit camera-source renderer frame in P1/P2/P3/P4/P5/P8 uses active per-pixel depth; §12.64 records the invariant. The P3 full paced run reached `0x0D3E` with 787 lit frames and 153 compatibility presentations, zero frame-ID gaps/fallbacks/audio underruns, and matching same-host exact metadata/audio endpoints. Separately, an earlier exact/camera-source event replay aligned 930 presentations across 2,492 ModPos reads, with 772 lit and depth-tested frames, zero sequence mismatch, and zero fallback (§§12.62–12.64). Event-aligned full-scene captures confirm the white uniform-palette transitions resolve to the exact-control RGB result; the P3 indexed screen-roll response history is now integrated (§12.80), and P3 art approval remains open pending broader review. P1–P5 full paced runs reached their pinned presentation endpoints with no renderer fallback/audio underruns. P8 profile playback matches a same-host current exact Reference control through `0x2706`, and both audio timelines reach `0x2709`; the historical pinned endpoint `0x2708` remains unmatched because its audio backend differs. Per-read ModPos event traces now reproduce every selected P1–P8 current exact capture range byte-for-byte; historical baseline parity remains open. P5 full-scene p99 remained about 42.9 ms in the recorded run, so no frame-time target is claimed. Still required: P2/P5/P8 scene-art approval, P3 camera-source-lit art approval for its indexed 32-slot screen-roll history, per-scene visual sign-off, P8 comparison against a historical baseline captured with compatible audio inputs, endpoint-audible synchronization, historical full P1–P8 exact comparisons against suitable frozen inputs, repeated timing sweeps for remaining scenes and quality profiles, and p95/p99 qualification on representative target CPU classes. P2's current-binary fixed/adaptive repeats are recorded in §12.141; adaptive lighting rate improves the median here but one of three renderer p99 samples still misses 16.667 ms. The deterministic P1/P3/P4/P8 two-command production fallback parity fixture is validated in §12.59; selected forced-transition checkpoints now cover P1–P5 and P8; broader palette-phase coverage; scene-art review; historical playback parity; endpoint-audible sync; and target-class timing remain open. Current evidence and open gates are in §12.12, §12.15–§12.29, and §§12.31–12.81. |

**Latest P3 integration gate (2026-12-02):** The bounded response history is
now wired into the Reference P3 `copy`/`roll` lifecycle. The 32-slot ring
retains palette-independent dielectric GGX response per logical source pixel;
the compositor follows the source span and selected ring slot, preserves
transparent index zero, and resolves against the current linear palette. The
exact product has no-op providers, so its indexed path is unchanged. History
allocation is optional: unsupported output modes or storage pressure disable
history only and keep camera-source lighting active. The P3 assembly callback
review found and fixed a caller-saved `R11` sinus-table pointer across the C
ABI callback. The first full unit run then exposed an allocation-pressure
fallback path; retaining P3 lighting while disabling only history removed that
failure. After the fix, the focused renderer/history/ABI/P3 checks passed 5/5.

A fresh Release `-Area All` build and full-suite rerun completed: 202 passed,
two were skipped, and none failed. The final post-guard result is recorded in §12.81. The
current paced P3 capture reached `0x0D3E` in 947 presentations, with 794 lit
frames, zero shading/fallback frames, zero frame-ID gaps, matching same-host
exact-control metadata/audio endpoints, and zero audio underruns. Presentation
p50/p95/p99 was 14.249/14.732/18.193 ms; new-renderer intervals were
14.253/14.839/19.037 ms. This single Ryzen 5 3600 run does not meet the
16.667 ms p99 goal and is not a performance improvement claim. Two retained
tail frames show the moving tunnel-eye geometry, but broader P3 art review,
history-phase review, and historical baseline parity remain open. See §12.80.

L6-L14 are synthetic opt-in renderer pilots. The P2 and P5 camera-light
adapters now serve the enhanced renderer's default unified camera-source
profile; their separate scene-specific profiles remain selectable. Exact and
shipped classic rendering retain their historical palette operations.
L7-L14 timings cover synthetic
fixtures and kernel microbenchmarks on one CPU class and do not establish
production-scene thresholds or a 60 Hz budget. The bounded P2 results in §12.18
also do not qualify full-scene playback or other CPU classes. L13 temporally
filters complete HDR radiance after the current lighting pass. L13b can reuse
validated prior visibility to skip eligible point/directional/spot ray or map
queries; it does not skip BRDF work and has no demonstrated whole-frame timing
gain. Adaptive control is implemented but not enabled by production profiles.
Broader GI and production promotion remain gated by their listed dependencies
and acceptance criteria.

## 12. Benchmark and visual-regression methodology

### 12.1 Deterministic benchmark inputs

- Use saved scene inputs and frame/timeline traces; match both ModPos and presentation/VBL phase where overlays or palette transitions depend on it.
- Record source revision, binary hash, compiler/version/flags, CPU model and microcode, OS, selected ISA, core count, worker count, memory configuration, internal/output resolution, renderer mode, filter/AA, scene and frame IDs.
- Use Release builds, warm caches, alternate baseline/variant order, and enough paired runs to report confidence intervals. Separate instrumented profiles from clean timing.
- Report wall time and summed worker CPU time separately. Never call total process time “FPS.”
- Capture p50/p95/p99 frame time and each stage: scene/geometry prep, culling/binning, shadow build, opaque visibility, material/BRDF, AO/SSR, transparency/effects, tone-map/resolve, present handoff.
- Record work counters: submitted/prepared/clipped triangles, tile references, light-list lengths, shaded samples, material texture samples, shadow-map texels rendered, PCF/PCSS comparisons, BVH rays/nodes/triangles, cache hits/misses, allocations, and peak bytes.
- On supported systems record cycles, instructions, branch misses, LLC misses, bandwidth, and per-core frequency; mark unavailable counters rather than estimating them.

### 12.2 Test scenes and sweeps

Use both scene captures and synthetic deterministic workloads:

- low/medium/high triangle count and overdraw;
- one directional, many point/spot lights, depth-separated lights, and overlapping light bounds;
- static/dynamic casters, alpha-cutout, thin geometry, near/far depth, light motion and camera motion;
- flat diffuse, rough dielectric, sharp dielectric, metal, emissive, normal-mapped, area-lit and transparent materials;
- map sizes and cascade counts as explicit profile sweeps, not hidden constants;
- PCF kernel, PCSS blocker/filter sample count, and BVH sample count;
- internal resolution scale, AO scale, worker count, SIMD path and render architecture mode.

Report crossover points: at what light-list size, overdraw, material cost, and resolution does forward-plus lose to visibility shading? At what shadow footprint does moment filtering beat PCF? At what ray coherence/sample budget does BVH visibility beat shadow maps? Do not hard-code a mode selector until these curves are stable on low-, mid-, and high-core CPUs.

### 12.3 Correctness and visual review

**Numeric fixtures:** BRDF finite values and reciprocity, energy checks, point/spot falloff, emitter integration, SH convolution, perspective attribute interpolation, normal/tangent transforms, and depth comparisons.

**Shadow fixtures:** acne, peter-panning, contact, thin/alpha-cutout casters, map borders, cascade splits, light bleeding, PCSS blocker search, PCF kernel, cache invalidation, and BVH-vs-raster visibility.

**Determinism fixtures:** scalar versus SIMD tolerance; one/two/four/eight workers; stable light ordering; repeated fixed seed; fixed exposure; identical indexed index and palette hashes in compatibility modes.

**Visual regression:**

- Keep exact indexed color and palette-state captures as byte-level invariants.
- Keep pre-lighting enhanced captures as a compatibility baseline; do not demand new PBR output to match an intentionally flat/legacy image.
- For new lighting, compare linear HDR reference buffers and final display images; record mean, RMS, 95th percentile, and maximum error for oracle scenes.
- Include diagnostic views for world normals, linear albedo, roughness/metallic, depth, material ID, light tile occupancy, shadow depth/cascade, shadow bias, visibility, AO, SH irradiance, and temporal confidence.
- Review representative native-resolution and high-resolution captures for contact, silhouettes, highlight stability, shadow softness, palette transitions, and water/overlay order.
- Validate full playback and scene changes separately from isolated math fixtures. Preserve audio/timeline alignment; a capture hash alone does not qualify playback, and a successful build does not qualify visual quality.

### 12.4 Proposed performance gates

The first capture set establishes baseline; these are proposed promotion gates, not measurements:

- For configured target rate R, define frame period T = 1000/R milliseconds. Reserve 20 percent for host/audio/scheduling variation; target renderer p95 at or below 0.8T and p99 at or below T. At 60 Hz this is a 13.33 ms renderer p95 budget and 16.67 ms p99 ceiling; at 30 Hz it is 26.67 ms and 33.33 ms. The application selects R; these examples are budget arithmetic, not qualified hardware claims.
- Initially allocate the renderer p95 allowance as geometry/cull/prepare 20 percent, shadow-map build/update 15 percent, opaque visibility/material/lighting 40 percent, AO/reflection/transparency/effects 15 percent, and post/resolve/present 10 percent. Rebalance from measured stage costs; do not borrow budget without reporting it.

- No per-sample heap allocation, global synchronization, or unbounded list growth.
- New one-directional PBR path: target no more than 15% p95 frame-time increase over the enhanced baseline in its pilot scene at the same scale and worker count; otherwise make the quality mode opt-in and investigate stage cost.
- One hard-shadow key light: target no more than 25% p95 increase over the same one-light path in the pilot scene. PCF/PCSS/ray refinement must publish separate incremental costs.
- At least 1.5× speedup from one worker to the selected multiworker tier on a compute-heavy stress scene, without worse p95/p99 or starvation. This is a promotion target, not a universal scaling claim.
- One/four/eight worker outputs are identical for integer/index operations and within declared floating tolerance for RGB paths.
- Memory is below the preflight cap at every supported resolution; the failure path chooses a lower tier before partial output is visible.
- Quality-mode crossover selectors beat the simpler mode by at least 10% p95 over repeated paired runs before becoming automatic defaults.
- No default temporal feature until motion/disocclusion tests pass with reviewed image quality and fixed-seed reproducibility.

If the selected CPU class cannot meet a target, adjust quality presets and disclose the supported workload. Do not disguise misses through frame generation, host/GPU work, or timing only the raster stage.

## 13. Risks and open dependencies

| Risk or dependency | Required response |
|---|---|
| No universal world-space position/normal/material source across current scene adapters. | Audit and extend enhanced adapters per scene; keep unsupported scenes on current material path. |
| Camera-input geometry has frame-local draw order but no persistent surface identity or world-space position. | Opaque depth testing is active in enhanced mode. Add stable world-space identity and light-space caster data only for a shadow feature that consumes them; keep exact mode's painter output unchanged. |
| Palette assets are not automatically linear albedo. | Treat indexed palette resolution as a legacy material; only author or convert new PBR data with documented color interpretation. |
| No proven texture/asset contract for normal, roughness, metallic, emissive, or alpha maps. | Define formats and color/data flags before adding shader features. |
| Shadow-map update can exceed CPU frame budget for animated casters. | Cull per light, measure cached versus rebuilt views, set per-light update policy, and degrade filter/resolution before dropping casters. |
| Temporal reuse can ghost through timeline transitions or palette/material animation. | Require stable IDs, motion, revision invalidation, disocclusion and reset tests before enabling. |
| High worker counts may contend with host/audio threads or make small workloads slower. | Benchmark total wall time and audio/timeline stability across worker counts; use one shared pool and minimum work thresholds. |
| AVX-512 may not improve throughput on all CPUs. | Isolate dispatch and accept only measured p95 benefit without thermal/frequency regression. |
| Screen-space techniques miss off-screen geometry. | Keep them supplemental and retain environment/BVH/map fallbacks. |
| Full quality target is broader than current scene content. | Separate architecture capability from content qualification; do not claim PBR/soft shadows on scenes without suitable data. |

## 14. Primary references and project sources

### Research and algorithm references

- Burns and Hunt, [The Visibility Buffer: A Cache-Friendly Approach to Deferred Shading](https://jcgt.org/published/0002/02/04/).
- Harada, McKee, and Yang, [Forward+: Bringing Deferred Lighting to the Next Level](https://doi.org/10.2312/conf/EG2012/short/005-008).
- Heitz, [Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs](https://jcgt.org/published/0003/02/03/).
- Heitz et al., [Real-Time Polygonal-Light Shading with Linearly Transformed Cosines](https://www.jcgt.org/published/0011/01/01/).
- Ramamoorthi and Hanrahan, [An Efficient Representation for Irradiance Environment Maps](https://aperture.stanford.edu/papers/envmap/).
- Fernando, [Percentage-Closer Soft Shadows](https://developer.download.nvidia.com/shaderlibrary/docs/shadow_PCSS.pdf).
- Peters and Klein, [Moment Shadow Mapping](https://cg.cs.uni-bonn.de/backend/v1/files/publications/MomentShadowMapping.pdf).
- IEC, [61966-2-1 sRGB standard publication](https://webstore.iec.ch/en/publication/6169).
- McGuire, Mara, and Luebke, [Scalable Ambient Obscurance](https://research.nvidia.com/sites/default/files/pubs/2012-06_Scalable-Ambient-Obscurance/McGuire12SAO.pdf).
- Bitterli et al., [Spatiotemporal Reservoir Resampling for Real-Time Ray Tracing with Dynamic Direct Lighting](https://research.nvidia.com/publication/2020-07_spatiotemporal-reservoir-resampling-real-time-ray-tracing-dynamic-direct).

### VOODKA sources and architecture

- [Enhanced renderer implementation](../port/platform/enhanced_renderer.cpp), [public renderer contract](../port/platform/enhanced_renderer.h), [palette quantizer](../port/platform/enhanced_palette_quantizer.cpp), [filter dispatch](../port/platform/enhanced_filter_dispatch.cpp), [tile executor](../port/platform/enhanced_tile_executor.cpp), and [tile binner](../port/platform/enhanced_tile_binner.h).
- [Enhanced renderer scene matrix](ENHANCED_RENDERER.md).
- [Renderer architecture](RENDERER_ARCHITECTURE.md).
- [Geometry processing architecture](GEOMETRY_PROCESSING_ARCHITECTURE.md) and [numeric contracts](GEOMETRY_NUMERIC_CONTRACTS.md).
- [Depth ordering architecture](DEPTH_ORDERING_ARCHITECTURE.md).
- [Multithreading performance](MULTITHREADING_PERFORMANCE.md).
- [Software antialiasing architecture](SOFTWARE_ANTIALIASING_ARCHITECTURE.md).
- [Water rendering system architecture](WATER_RENDERING_SYSTEM_ARCHITECTURE.md).
- Scene sources under [port/demo/voodka/scenes](../port/demo/voodka/scenes/).

## 15. Review status

### Tracker status rollup (2026-12-03)

| Work item | Status | Evidence and remaining work |
|---|---|---|
| L0-L3 — baselines, source/material audit, contracts, and scalar oracles | **Done** | Acceptance evidence is recorded in the dependency-ordered checklist in §11. |
| L4-L14 — enhanced lighting, visibility, shadows, materials, indirect light, temporal pilot, and quality control | **Done for the original documented synthetic/reference acceptance scope** | Each original item has its acceptance evidence in §11. L13b's separate shadow-query reuse extension is now Done for its synthetic scope; production-scene and target-class qualification remains under L15. |
| L13b — temporal shadow-visibility query reuse | **Done for the synthetic enhanced-renderer scope** | Static point-shadow output is byte-identical while BVH rays fall from 1,205 to 0; one/four-worker reuse produces the same 3,399 reused samples and identical RGBA. Disocclusion rejects 1,169 rays for fresh queries; scene/light revision invalidation each restores 1,244 rays (§12.10a). The optional visibility map is budgeted and omitted when no eligible shadow light is present. Three Release benchmark processes measure only the validated lookup cost (p50 1.935–1.974 ms per 64,000 samples); no end-to-end frame-time benefit is claimed. Focused temporal/renderer tests and Release All pass. Exact/classic renderer sources remain unchanged. |
| L15a — camera-source lighting profiles for supported 3D scenes | **P1/P2/P3/P4/P5/P8 implemented; P3 broad visual validation in progress** | Camera-source lighting remains supported for P1/P2/P3/P4/P5/P8; the default profile preserves P1/P5/P8 palette response while P2/P3/P4 are lit, and explicit camera-source-preview lights all six scenes. P6/P7 remain indexed 2D effects. The current 32 W/sr P3 profile has a full aligned event replay and eight exact/camera D3D checkpoint pairs from one frozen trace, plus repeated paced two- and four-worker playback through the exact endpoint (§§12.128–12.130, 12.136, 12.148). Geometry remains present throughout; `0x0D2E` and `0x0D3E` are byte-identical at final D3D output. Human scene-art approval and historical comparison remain open. |
| L15b — P3 indexed screen-roll response history | **Diffuse history implemented; selected D3D checkpoints validated** | The bounded palette-recomposable history is integrated and the exact/classic path retains no-op callbacks (§§12.80, 12.106; `7de45d2`, `ecf5b3f`). Current history stores base-independent response as float32 and diffuse palette-albedo response as binary16; the 320x200, 32-slot preflight is 38,917,056 bytes (37.11 MiB). The full 931-record indexed stream remains byte-identical (section 12.101); broad-phase final-D3D review, art approval, and sustained performance remain open. |
| L15c — selected presented-frame captures and transient white-flash diagnosis | **Done for selected checkpoints** | Current exact and camera-source D3D target readbacks cover five P3 entry/motion/late-phase checkpoints (§12.94); P3/P4 all-white palette frames are recorded in §§12.83-12.84 (`807bb9c`, `9e33247`). These checks explain selected white captures; they do not sign off non-flash scene art or every palette phase. |
| L15d — exact-path safety and same-run deterministic replay | **Done for the covered fixtures/ranges** | Exact renderer integrity, production callback parity fixtures, and current-run P1-P8 event-trace replay pass (§§12.59, 12.62-12.64; `59fa84e`). Historical full-scene image parity remains open. |
| L15e — full-scene timeline and audio qualification | **In Progress** | Three 16 W/sr paced P3 camera-source runs reached the pinned `0x0D3E` boundary and matched same-host exact-control metadata/audio endpoints, with zero underruns and fallbacks (§12.107); the current 32 W/sr profile has repeated paced two- and four-worker runs, plus a current-binary four-worker repeat through `0x0D3E`, each matching exact-control presentation/audio endpoints with zero underruns and fallbacks (§§12.129, 12.136, 12.148). The current P1/P4 repeated runs reached their pinned scene windows with zero fallbacks and audio underruns; P8 completed the current exact-control range with zero fallbacks and audio underruns. All P4 runs and the P8 runs match exact-control presentation/audio endpoints. One earlier P1 run began one ModPos row earlier than its same-host control while still completing the pinned baseline. The new post-HDR-overlay P1 timing series reached `0x0400` in all runs with no underruns, but one camera-source audio timeline ended 19,524 us before the exact control while the other two matched it (§12.168). A subsequent three-run current-binary paired exact/camera P1 live playback aligned `0x0400` in every run with zero underruns/fallbacks and equal audio terminal ModPos; two runs ended both audio timelines at 25,658,571 us, and one camera timeline was one tracker tick (19,524 us) earlier than exact (§12.170). Endpoint-audible sync remains unverified. P8 presentation ends at `0x2706` versus historical `0x2708`, while audio reaches `0x2709` (§12.139). P2 and P5 completed repeated current-binary full windows with matching exact-control metadata/audio endpoints, zero fallbacks, and zero audio underruns (§12.140); the additional current P2 six-worker repeat is in §12.149. A current-binary paired eight-worker P2 run also matched exact-control presentation metadata and audio terminal through `0x0B3F` (§12.158). Endpoint-audible synchronization and compatible historical-baseline comparisons remain unqualified. Current repeated P1/P4/P8 comparisons are in §12.139. |
| L15f — visual approval across scenes | **In Progress** | Current exact/camera D3D readbacks confirm 3D geometry in P1 at 0x0100, 0x0200, and 0x0300, P2 at 0x0700, 0x073E, 0x0900, 0x0A00, and 0x0B3F, P3 at eight current 32 W/sr checkpoints from 0x0C02 through 0x0D3E plus a fresh current-binary `0x0C02` final D3D readback (§12.157), P4 at 0x0E18, 0x0F10, 0x100E, plus its white 0x1200 flash, P5 at 0x1620, 0x1900, 0x1A00, and 0x1B3F, and P8 at current 0x2102, 0x240C, and 0x2600. A fresh current-binary P3 ModPos replay aligned all 932 presentations and 2,519 reads with zero palette/presentation mismatches or renderer fallbacks. P1/P2/P4/P5/P8 paired images show phase geometry; the same-trace P5 legacy-look pairs reduce MAE 11.8–18.7% against camera-source lighting at four phases (§12.197), and P8 reduces it 32.3–34.0% at `0x240C`/`0x2600` (§12.198); P3's final two transitions and P4's 0x1200 flash are exact-equal (§§12.130–12.135). A visual inspection of the six current phase-review composites confirms visible 3D forms in each supported scene. The new P1 default-profile exact-trace replay pairs reveal `0x0018`, head/ring `0x0100`, pane/logo `0x0200`, and post-flash `0x033E` phases at RGB MAE 0.85, 2.72, 3.52, and 2.86/255, respectively (§12.184); the current default preserves the bronze ring and red/blue panes, but this does not close P1 full-scene art approval. The previous camera-light profile's P1 0x0200 and 0x033E comparisons remain useful for opt-in art review (§§12.166–12.169), as does its 0x0100 head-phase pair (§12.163); P4's all-white sample is the 0x1200 palette flash. The P1 cut-band foreground-order correction is recorded with a current live capture (§12.161), and its forced `0x0200` exact-fallback transition passes the indexed hash check on the current binary (§12.162). Broad phase coverage, full-scene art approval, and historical comparisons remain open (§§12.99-12.107); the six-composite review was recorded in commit 1b4b8bf. |
| L15g — sustained performance qualification | **In Progress** | Same-host profiling and paired runs are recorded in §§12.27–12.39 and §§12.85–12.88, 12.107–12.129, 12.136, 12.148–12.150, and 12.155–12.159. Three current-binary four-worker fixed P3 runs reached `0x0D3E` with exact-control metadata/audio endpoints and zero gaps, fallbacks, or underruns; median presentation/new-renderer p99 was 15.167/15.264 ms and all six samples were below 16.667 ms (§12.148). This qualifies only P3 on the Ryzen 5 3600. The current-binary P2 six-worker fixed repeat matched exact controls but all renderer p99 samples were 19.352–20.887 ms. Three recording-free adaptive eight-worker P2 runs activated the lighting-rate action but measured presentation p99 23.702–26.231 ms; recording-based adaptive captures are not mixed into that timing result (§12.149). The current P2 batch-size sweep did not establish a stable scheduler improvement or qualify any setting at 16.667 ms (§12.150). The per-frame tile-cost diagnostic found no repeatable tile-imbalance cause (§12.155). Reusing the camera-coincident point-light attenuation reduced median P2 material-worker cost from 471.6 to 461.1 ns/shaded-sample in sequential profiled runs, but p95 worker cost and whole-frame p99 did not improve consistently (§12.156). A current uninstrumented paired/scalar P2 comparison reached the endpoint in all six runs, but paired-mode renderer p95/p99 medians were 17.623/25.802 ms versus scalar's 14.558/21.629 ms (§12.159). Same-trace eight-worker unpaced replays now show a repeatable paired advantage over scalar with byte-identical output, while both QPC p99 values remain above target (§12.187); this does not establish a live audio-paced win. Three current-binary P1 four-worker full-playback repeats all matched exact-control presentation/audio endpoints, had zero gaps/fallbacks/underruns, and measured lit-renderer p99 from 16.044 to 16.477 ms (§12.165). After P1 scene-linear overlay composition, three paced four-worker repeats reached `0x0400` with zero fallbacks/underruns and presentation p99 15.937–16.175 ms (§12.168). A further three current-binary paired exact/camera runs measured presentation p99 16.297–16.394 ms and new-renderer p99 16.429–16.521 ms, all below 16.667 ms (§12.170); a separate current-binary P1 live run measured presentation/new-renderer p99 16.874/17.426 ms, above target, so sustained P1 performance is not yet qualified. Other CPU classes, full-scene visual approval, historical comparison, and endpoint-audible synchronization remain open. |

**L15 performance follow-up (2026-12-03):** The three two-worker fixed P3
startup misses listed in the historical measurements predated the §12.123
pre-roll optimization. Three fresh same-host runs now begin at exact entry
`0x0C02`, reach `0x0D3E`, match exact-control presentation metadata and audio
terminal, and stay below the p99 ceiling; details are in §12.127. This closes
that startup/timing gate for two-worker fixed playback on the Ryzen 5 3600,
while one-worker adaptive timing and qualification on other CPUs remain open.

**L15 visual evidence follow-up (2026-12-03):** The selected P4 camera-source
presented frame at `0x0E18` and the P8 exact/camera-source comparison at
`0x2600` are now shareable images in `docs/lighting-shadow-captures/`. They
show the P4 faceted sphere and the P8 ship, ring, and planet in their active
3D geometry phases. These checkpoints address the earlier static-image capture
concern for those samples; they do not constitute full-scene art approval.

**L15f P1 flash visual follow-up (2026-12-03):** The current-binary
palette-hash-selected late flash at `0x033D` is now reviewed using the actual
1280x800 presented D3D targets. Exact and camera-source images are both
near-white; RGB MAE is 2.268, and the maximum channel difference is 8
(§12.181). This verifies that phase for the current palette-derived pane
compositor; broad flash-phase coverage and scene-art approval remain open.

**L15g P1 palette-pane timing follow-up (2026-12-03):** Three same-host
four-worker, scale-1, fixed-quality paced P1 runs on executable
`74a7c8f9c828a3de5605c16292c39272726094b9b884b2fce80071a7a4021636` all
reached `0x0400`, with zero frame-ID gaps, renderer fallbacks, or audio
underruns. Presentation p99 was 15.569, 15.899, and 19.027 ms; lit-renderer
p99 was 15.682, 15.985, and 19.989 ms. One run exceeds the 16.667 ms renderer
ceiling, so this set does not qualify P1 timing or show a stable improvement.
Exact-control audio terminal positions matched in all three runs, but
presentation metadata matched only in the second: the camera run began at
`0x0010` in runs one and three while the exact control began at `0x0011`.
Startup alignment and endpoint-audible synchronization remain open. Raw runs
are retained under `port/build/p1_glass_palette_repeat_20261203_r1/` through
`r3/`.

**L15g P5 cadence follow-up (2026-12-03):** A current-binary four-worker
same-host exact-control/camera-source run reached `0x1B3F`; exact presentation
metadata and audio terminal matched, with zero frame-ID gaps, camera renderer
fallbacks, or audio underruns. Presentation p50/p95/p99 was
14.283/14.451/42.889 ms in exact and 14.280/14.585/42.922 ms in camera-source
playback. The camera-source lit-renderer interval p50/p95/p99 was
14.284/14.420/15.314 ms. Exact and camera each contain 111–112 intervals over
40 ms, localizing the long presentation tail to cadence shared with the exact
route rather than the lighting pass. A separate instrumented stage-profile
run measured 14.558 ms camera lit-renderer p99 and the same 42.892 ms overall
presentation p99. This identifies the source of the observed tail but does
not qualify the full P5 presentation cadence against the 60 Hz budget. Both
runs used the Release Reference executable
`74a7c8f9c828a3de5605c16292c39272726094b9b884b2fce80071a7a4021636`; artifacts
are retained under `port/build/lighting_p5_exact_control_repeat_20261203/`
and `port/build/lighting_p5_stage_profile_20261203/`.

**Release validation and repository cleanup (2026-12-02):** A fresh
`.\port\build.ps1 -Config Release -Test -TestSuite All` completed successfully:
204 tests discovered, 202 passed, zero failed, and two skipped. The skips are
`cpu_renderer.crosscheck` (AVX2-only coverage unavailable on this CPU) and
`pal.repro` (archival P3/P4/P8 OMF inputs are absent). The tracked worktree was
clean before validation; the only ignored tree identified for cleanup was
`port/build/`. It was retained because it contains the current build and
local L15 captures/reports used by open visual and performance
gates. No other temporary files or generated clutter were found. These suite
results validate build and test health, not the still-open L15 visual, audio,
historical-parity, or performance acceptance gates.

The L14 coarse-lighting follow-up passes its synthetic work and image gates, but its three-run live P2 comparison does not establish a frame-time improvement. It remains enabled only by explicit `--enhanced-quality=adaptive`; the scale-1 default preserves full-rate lighting. The enhanced default profile preserves P1's palette treatment and activates camera-source lighting at supported later scene entries.

L0-L14 are implemented for synthetic opt-in enhanced-renderer pilots. L4 transports world positions and area-weighted world normals through the shared P2/P5 VR-world adapter, clips and perspective-interpolates those attributes with camera geometry, and retains opaque depth ordering. L5 adds the opt-in linear-HDR GGX resolve; L6 adds conservative tile-bounded forward-plus candidates for unshadowed ambient, directional, point, and spot lights; L7 adds an opt-in depth-tested visibility buffer for opaque, single-sample, indexed-material triangles; L8 adds cached D32 directional/spot maps and bounded slope bias; L9 adds stable directional cascades and hard/3×3 PCF; L10 adds per-material tangent-space maps and unshadowed rectangle LTC; L11 adds the optional BVH ray-shadow oracle; L12 adds IBL and indirect-only AO; L13 adds opt-in HDR history; L14 adds frame-time and storage-pressure quality control. Forward-plus remains the default. The enhanced default profile preserves P1 palette color and glass, then activates camera-source lighting for P2/P3/P4/P5/P8 with camera-coincident opaque shadow queries disabled. Explicit `camera-source-preview` opts P1 back into the lit preview. P6/P7 remain indexed effects without mesh surfaces. Four short P1/P3/P4/P8 captures and the post-normal full playback checks in §12.26 completed without fallback. P1/P3/P4 reached their pinned playback endpoints; P8 matches the current same-host exact Reference endpoint, while its historical two-row discrepancy remains unresolved. P3 full playback now aligns against exact input across 931 presentations and 2,501 ModPos events with zero mismatch/fallback, and event-aligned live captures confirm its uniform white-palette fade matches exact RGB output; scene-art approval remains open for broader review. Visual review found P4/P8 forms legible and P1 low-key from its dark source textures. Historical full-scene comparison, repeat timing, and endpoint-audible synchronization remain open. The checked-in P2/P5 replay oracle remains on historical palette operations; earlier bounded P2/P5 captures exercise their dedicated profiles; current full live P2/P5 playback exercises the unified camera-source default. The shared frame context carries camera coordinates and exposes guarded meter queries; this does not physically calibrate the authored preview scales. P2 and P5 full-scene live runs had zero audio underruns and renderer fallbacks, but do not qualify endpoint-audible synchronization. Same-run full-scene exact captures now replay deterministically across all P1–P8 selected ranges, but historical-baseline comparison remains open. P2/P5 scene-art approval and multi-CPU p95/p99 qualification also remain open. The exact renderer remains on its original assembly path.

The normal builder reads face indices with bounded, unaligned-safe `memcpy`; archived world objects can place face tables at offsets such as 697838 (two-byte aligned). It uses area-weighted face cross products, falls back to the first valid incident face normal when a vertex sum cancels, and retains a zero sentinel only for vertices used by zero-area faces. The submit adapter accepts that sentinel only when the camera-space triangle is also degenerate and then routes the triangle without lighting attributes. It does not invent a normal for empty geometry.

L4 validation on 2026-11-30:

- `enhanced_renderer_selftest --serial` passes the analytic plane/clipped-plane/sphere normal and depth fixtures, both submission orders for overlapping geometry, the synthetic P2 adapter, and the authored `TORUS.V3D` (346 vertices, 688 faces, 24 zero-area faces) without fallback.
- `renderer_contract_baseline.integrity` passes. The final `filter_capture.ps1` run matches the checked-in P2/P5 exact baseline samples and replays 474 P2 and 222 P5 presentations per renderer mode. All six exact/enhanced/coverage4 runs repeat with byte-identical common frames. P2 enhanced frame 0 prepared 1,013 triangles with zero fallback; the enhanced mode remains distinct from exact output where expected.
- Visual review covered the P2 palette transition and P5 water-motion samples. The P2 enhanced route renders through the palette transition, and P5 water ordering remains intact. `audio.sync` and the full assembly playback tests pass.
- The current Release Unit suite reports 103 passed, one skipped, and zero failures; `cpu_renderer.crosscheck` is skipped by its existing ISA/source gate. The Integration suite completed 88 test cases with zero failures; `pal.repro` remains skipped because archival OMF inputs are absent.

L5 validation on 2026-11-30:

- `vk_enhanced_set_lighting_frame_v1` copies and validates opaque materials, one unshadowed directional light, and fixed resolve controls before geometry submission. `vk_enhanced_submit_p2_lighting_triangle_v1` feeds the P2 world position/normal adapter into that same path. No production scene caller has enabled the frame yet, so P2 timeline output remains on `LegacyPaletteShade`; no enhanced scene default has been promoted.
- The prepared scalar GGX runtime kernel was compared with the double-precision oracle over 2,592 material/orientation/grazing cases. Maximum absolute and scaled error was 4.9068e-7 against a 1e-6 gate. On MSVC x64, normalization and square-root terms use SSE `_mm_rsqrt_ss` plus one Newton step; other targets use the portable square-root path.
- The three-material P1 color chart and the P2 adapter lighting fixture match the double GGX oracle within `2e-5 * max(1, expected)` per channel. ACES-fitted exposure plus sRGB output is within one byte of the reference. The generated chart is `port/build/lighting-l5/linear-hdr-color-chart.bmp` (ignored build output); visual review found distinct red, green, and blue triangles with clean coverage against black.
- Coverage4 and adaptive lighting fixtures pass without renderer fallback. Adaptive refinement remains within its 262,144-sample work budget. Frame setup sizes and preflights the HDR and refinement arrays; the per-sample lighting/evaluation functions allocate no dynamic storage.
- P3 modulo-256 indexed combination and palette arithmetic were not changed. The existing P1/P3/P4/P8 renderer unit paths, exact capture-integrity test, full timeline/audio integration checks, and `audio.sync` passed with the L5 frame opt-in disabled.
- Full Release Unit: 103 passed, one documented skip, zero failed. Release Integration: 88 test cases, zero failures; `pal.repro` skipped because the archived OMF inputs are absent.

The L5 lighting benchmark uses the Release MSVC 18.12.3 binary on an AMD Ryzen 5 3600 (12 logical processors), 64,000 shaded samples, one directional GGX light, five warmups, and 31 timed frames per worker count. The RGBA checksum was `f841fdd57edb0043` at each worker count. These are synthetic renderer timings, not whole-scene or playback FPS:

| Workers | Frame p50 (ms) | Frame p95 (ms) | Material-worker sum p50 (ms) | Resolve p50 (ms) |
|---:|---:|---:|---:|---:|
| 1 | 21.8953 | 22.5328 | 13.4528 | 6.8612 |
| 2 | 18.4566 | 19.4415 | 13.6064 | 3.7679 |
| 4 | 16.9245 | 17.8535 | 13.8368 | 2.0960 |

The four-worker p95 exceeds the proposed 16.67 ms 60 Hz budget. This workload does not qualify full-resolution 60 Hz. Keep the lighting path opt-in pending scene integration and target-class frame-time measurements.

L6 validation on 2026-11-30:

- Release `enhanced_lighting_contract_selftest.exe` passes both the primitive-list and tile-bound count/prefix/scatter contracts, including deterministic light order, conservative sphere/AABB intersection, work overflow, reference overflow, and invalid influence bounds.
- Release `enhanced_renderer_selftest.exe` passes the L5 directional chart and P2 adapter tests plus the L6 three-material-region forward-plus fixture. Point and spot radiance, range attenuation, spot-cone response, and ambient Lambert irradiance match the double-precision GGX/attenuation/cone oracle. The test walks every captured receiver and verifies that each finite-range light with nonzero attenuation is in its tile list.
- The fixture reports 52 light references, 120 count-plus-scatter candidate tests, and at most 3 lights in any tile. Forcing the reference budget to zero selects brute force, exposes all five frame lights, and produces the same byte-exact RGBA output as the binned frame. The capture is `port/build/lighting-l6/forward-plus.bmp` (ignored build output); visual review found three clean receiver regions against black, with the local point and spot contributions confined to their regions.
- Release `enhanced_renderer_bench.exe --lighting` alternates 3 warmup pairs and 15 measured pairs for each workload; the timed call includes setup, screen geometry bins, tile receiver bounds and light lists, raster lighting, resolve, and output checksum. It reports matching binned/brute checksums and matching checksums across one and four workers for each fixed light set. Results are synthetic renderer measurements on the Release MSVC 18.12.3 build and an AMD Ryzen 5 3600 (12 logical processors):

| Local lights (plus one directional) | Workers | Binned p50 / p95 (ms) | Brute-force p50 / p95 (ms) | Median ratio | Average / max lights per tile | Checksum |
|---:|---:|---:|---:|---:|---:|---|
| 8 | 1 | 28.696 / 32.550 | 32.216 / 34.428 | 0.891 | 1.385 / 4 | `aeb5d1a3436caabb` |
| 8 | 4 | 24.845 / 27.201 | 28.563 / 30.943 | 0.870 | 1.385 / 4 | `aeb5d1a3436caabb` |
| 32 | 1 | 42.766 / 45.849 | 57.924 / 65.005 | 0.738 | 3.969 / 9 | `57f7715bbf9641ef` |
| 32 | 4 | 39.647 / 49.001 | 56.195 / 62.091 | 0.706 | 3.969 / 9 | `57f7715bbf9641ef` |
| 64 | 1 | 63.876 / 73.773 | 98.606 / 121.023 | 0.648 | 7.085 / 9 | `c31fdad20ecfa693` |
| 64 | 4 | 62.384 / 72.633 | 91.221 / 137.919 | 0.684 | 7.085 / 9 | `c31fdad20ecfa693` |

The ratios compare binned with brute force on the same synthetic frame and are not a whole-scene speedup claim. The binned path reduced p50 as light count rose, but every p95 still exceeds 16.67 ms. This validates candidate culling and its relative cost on this machine; it does not qualify 60 Hz rendering. AVX2/AVX-512 light evaluation, clustered depth slices, shadows, IBL, and scene adoption remain unimplemented.

- Full Release Unit: 104 passed, one existing `cpu_renderer.crosscheck` skip, zero failed. Full Release Integration: 88 passed, one `pal.repro` skip because the archived OMF inputs are absent, zero failed. This includes `audio.sync`, assembly P2/P4/P5 playback, enhanced P1–P8 playback, exact opt-out, and the enhanced renderer's parallel test. Lighting remains disabled in production timelines, so these checks establish compatibility and playback safety, not scene-wide lighting quality.

The repeated, one-worker desktop capture measured the following presentation-interval ranges across two runs. These include host/present scheduling and are not renderer-only CPU timings or hardware-class qualification:

| Scene/mode | p50 interval (ms) | p95 interval (ms) |
|---|---:|---:|
| P2 exact | 6.942–6.944 | 7.028–7.057 |
| P2 enhanced | 13.725–14.926 | 17.702–20.437 |
| P2 coverage4 | 29.847–30.809 | 36.883–41.401 |
| P5 exact | 6.942 | 7.044–7.057 |
| P5 enhanced | 6.957–6.964 | 11.556–13.081 |
| P5 coverage4 | 11.084–11.222 | 24.391–25.003 |

The L4 captures are in the ignored `port/build/lighting-l4-final-20261130/` directory. Those presentation intervals include host/present scheduling and remain separate from the synthetic renderer timings above. They do not qualify a 60 Hz preset: P2 enhanced and coverage4 exceed the proposed p95 target on this one-worker host. L14 implements frame-budget control; target-class multicore qualification and production-scene promotion remain open for L15. P2 production output remains on the compatibility palette path until a scene owner explicitly opts into the lighting frame.

### 12.4 L7 visibility-buffer crossover (2026-11-30)

The deterministic Release fixture renders an opaque indexed-texture GGX quad with eight directional lights at 320×200. Four, eight, and sixteen full-screen depth layers are submitted far-to-near. Each data point is the median and p95 of 15 alternating forward-plus/visibility pairs after three alternating warmup pairs; the CPU is an AMD Ryzen 5 3600 (12 logical processors), MSVC 18.12.3, with one or four renderer workers. Timings include frame setup, geometry preparation, binning, rasterization/shading, and RGBA resolve; diagnostics are run outside the measured interval.

| Layers | Workers | Forward p50/p95 (ms) | Visibility p50/p95 (ms) | Visibility/forward p50/p95 |
|---:|---:|---:|---:|---:|
| 4 | 1 | 167.285 / 169.008 | 53.211 / 54.088 | 0.318 / 0.320 |
| 4 | 4 | 163.473 / 165.771 | 48.425 / 49.974 | 0.296 / 0.302 |
| 8 | 1 | 338.569 / 458.281 | 58.622 / 83.134 | 0.173 / 0.181 |
| 8 | 4 | 323.531 / 332.185 | 52.446 / 60.585 | 0.162 / 0.182 |
| 16 | 1 | 669.577 / 716.432 | 65.559 / 70.937 | 0.098 / 0.099 |
| 16 | 4 | 190.984 / 198.124 | 19.297 / 24.808 | 0.101 / 0.125 |

The mode reduced shading from 256,000/512,000/1,024,000 forward samples to 64,000 visible samples at 4/8/16 layers. Its full-frame working set is 768,000 bytes at this resolution (the existing 4-byte R32 depth plus an 8-byte identity/barycentric record). Across all six pairs, visibility output had a maximum RGB delta of one sRGB byte versus forward shading, mean absolute channel error 0.00035 byte, and 0.035% non-identical RGB channels. Per-mode RGBA checksums were stable. The checksums differ between modes because visibility stores UNORM16 barycentrics; the measured output delta stayed within the stated one-byte gate.

The renderer exposes the visibility mode as an explicit per-frame choice; forward-plus remains the default. Visibility is eligible only for depth-tested, opaque, single-sample indexed-material triangles at scale 1. Other frames fall back to forward-plus. The self-test also verifies the 8-layer fixture's 134,400 covered fragments versus 16,800 visible fragments, exact output parity for a constant opaque material, full-float interpolation bounds, and order-independent lower-stable-ID selection for equal-depth surfaces in both modes. These measurements establish the synthetic high-overdraw crossover on this CPU only: even the best measured visibility case exceeds 16.67 ms p95, and no production scene or CPU-class quality tier is promoted.

### 12.5 L8 hard-shadow map and receiver-bias validation (2026-11-30)

The enhanced renderer now supports one cached D32F metric-depth map for a directional or spot key light. `VoodkaEnhancedShadowSettingsV1` controls map extent, directional fit padding, and spot near depth; configuration is accepted only between frames. Opaque submitted lighting triangles are the caster set. The builder clips to the light frustum, uses the shared fixed-point top-left triangle coverage rules, and uses perspective-correct metric depth for spot projections. Static maps reuse only when the light, scene/lighting revisions, exact caster positions/IDs/material state, shadow settings, and depth-bias fields match. Dynamic lights rebuild every frame. A failed build invalidates the old map and rejects the enhanced frame rather than sampling stale depth.

The initial oblique capture revealed self-shadowing on roughly half the receiver scan. L8 now consumes the existing constant, slope-scale, and maximum-bias depth fields. For receiver normal **n** and light-space axes **r**, **u**, and **f**, the slope term bounds the depth gradient over half a texel in each direction:

```text
g_r = |(n · r) / (n · f)|
g_u = |(n · u) / (n · f)|
    b   = min(b_max, b_constant + s × (0.5 + r) × (g_r × Δr + g_u × Δu))
```

`r` is the integer PCF radius in texels (0 for hard compare, 1 for 3×3); L8 used `r=0`, so its half-texel footprint is unchanged. `Δr` and `Δu` are world units per texel for directional maps and depth-scaled texel widths for spot maps. A light-tangent receiver uses the configured maximum as the conservative slope bound. Bias stays in metric light-view depth and does not change stored map depth. The deterministic L8 fixture uses a 0.02 m constant, slope scale 1.0, and 0.75 m cap. On the 96,641-point oblique plane scan, zero bias self-shadowed 48,441 samples; the capped slope bias left all 96,641 samples visible. L9 extends the bound over the full PCF footprint to prevent neighbor taps from self-shadowing the same sloped receiver.

The reviewed 320×200 pilot capture shows one hard square shadow on the receiver, without the prior receiver striping. Its measured center is 15 pixels from the caster projection; the light ray and 200 m caster/receiver separation predict 15.7 pixels, under one output pixel of displacement. This validates the fixture bias cap against visible detachment, not every mesh scale or grazing angle. The remaining hard silhouette aliasing is expected until L9 adds PCF.

![Oblique directional hard-shadow pilot after slope-bias correction](lighting-shadow-captures/l8-oblique-directional.png)

Release `enhanced_renderer_selftest.exe --serial` passes directional and spot caster/receiver, thin and grazing, coplanar, map-border, spot near/far, light-motion, caster-motion, cache-hit, and slope-bias scans. The capture is generated with `VOODKA_SHADOW_CAPTURE_PATH`; the existing `VOODKA_LIGHTING_CAPTURE_PATH` remains reserved for other lighting fixtures. Shadow cache statistics report map dimensions, bytes, triangles, writes, cache hit/invalidation reason, and builder wall time.

Full Release validation on 2026-11-30 built both `VOODKA.exe` and `VOODKA_REFERENCE.exe`. Unit passed 104/104 selected tests; `cpu_renderer.crosscheck` skipped its AVX2/source gate. Integration passed 88/88 selected tests; `pal.repro` skipped because the archival OMF inputs are absent. `audio.sync`, assembly and enhanced P1–P8 playback, exact opt-out, D3D11 presenter, and WASAPI checks passed. This establishes no playback regression with the new lighting and shadow APIs unused by production profiles; it does not validate scene-enabled shadow playback.

The Release `enhanced_renderer_bench.exe --shadows` run used MSVC 18.12.3 on an AMD Ryzen 5 3600 (12 logical processors), a fixed four-triangle receiver/caster fixture, one 256×256 map (262,144 bytes), 63,576 depth writes, three warmup pairs, and 15 alternating measured pairs. The table shows the median of three independent process runs; brackets give the minimum and maximum run-level medians. Timed frames include geometry submission, renderer work, and RGBA resolve. Static frames are primed outside their timer and must report cache hits; dynamic frames rebuild. Static and dynamic checksums matched exactly at `7e7ddee6f208a712` in all runs.

| Workers | Static hit frame p50 ms | Static hit p95 ms | Dynamic rebuild frame p50 ms | Dynamic rebuild p95 ms | Map build p50 ms |
|---:|---:|---:|---:|---:|---:|
| 1 | 14.393 [13.553–17.111] | 17.262 [16.612–26.806] | 14.044 [13.951–16.447] | 17.536 [17.164–20.808] | 0.291 [0.287–0.388] |
| 4 | 9.188 [9.138–9.557] | 11.781 [10.781–12.366] | 9.391 [9.349–9.795] | 10.506 [9.898–12.269] | 0.294 [0.288–0.325] |

The isolated build timer is zero on a cache hit and about 0.29–0.39 ms for this small map fixture. Whole-frame timings are noisy and do not show a repeatable static-cache speedup at this workload; the cache's validated result is avoided map construction, not a claimed frame-rate gain. The 4-worker timing does not qualify production 60 Hz because the workload is synthetic and excludes scene-specific geometry and host scheduling.

Limitations at L8: point and rectangle lights cannot cast shadows; casters are opaque and must be submitted to the lighting frame; L8 itself had one hard-comparison map and no temporal reuse, alpha-cutout shadowing, or production scene adapter. L9 adds multiple maps only for directional cascades; spot lights still use one perspective map. The exact/DOS renderer and production scene defaults remain unchanged.

### 12.6 L9 stable directional cascades and PCF (2026-11-30)

`VoodkaEnhancedShadowSettingsV2` is a 48-byte versioned enhanced-only contract. It retains the V1 extent, padding, and spot near-depth fields, and adds directional cascade count (1–4), PCF radius (0 or 1), practical split lambda (0–1), and overlap fraction (0–0.25). `vk_enhanced_configure_lighting_shadows_v2` is valid only between frames. The V1 configuration entry point still maps to one hard-comparison map; existing callers keep their L8 semantics.

For normalized cascade index `p=i/N`, near/far bounds `n/f`, and split lambda `λ`, the split is `s(p)=λ n(f/n)^p + (1−λ)(n+(f−n)p)`. Each cascade retains its interval for receiver selection. At boundaries, a symmetric overlap of `overlap_fraction × min(adjacent_slice_widths)` evaluates both maps and linearly blends visibility. A 0.1 default overlap creates no gap; zero overlap avoids the second visibility evaluation. Spot lights continue to use one perspective map.

The camera projection contract has position and focal values but no orientation basis. To keep the implementation compatible with that ABI, directional cascade XY bounds use a conservative sphere enclosing the perspective-frustum slice: `radius = far_depth × sqrt(1 + tan²(fov_x/2) + tan²(fov_y/2)) + padding`. Its center is projected to light-space right/up, then rounded to the nearest map texel before bounds are formed. This bounds the slice without depending on camera orientation and makes XY fit stable under sub-texel camera motion. The cost is a looser fit than a true oriented frustum slice, particularly at wide FOV; higher cascade counts and map resolution trade memory/build cost for density. Light-space depth bounds include the submitted caster vertices plus configured directional padding. Static-map cache matching includes the snapped fit and receiver interval as well as the L8 light, caster, scene, settings, and bias keys.

Radius zero performs one hard depth comparison. Radius one evaluates the fixed centered 3×3 square; PCF averages binary visible comparisons (out-of-map and invalid-depth taps are lit), never averaged depths. An overlap query can use both maps and therefore costs 18 depth comparisons at radius one. The L9 bias extends the L8 slope bound over the half-texel center footprint plus filter radius: `(0.5+r) × (|n·right/n·forward|×Δx + |n·up/n·forward|×Δy)`, multiplied by slope scale, added to constant bias, and clamped to the configured maximum. Radius zero exactly retains the previous half-texel term. This is conservative over the square filter footprint; it does not model the source emitter or produce physically varying penumbrae.

The L9 deterministic fixtures cover the split equation, sub-texel snapping, one-texel transitions, 3×3 visibility oracle and exact tap counts, hard-compare fallback, overlap endpoints/midpoint, cache invalidation, and byte-identical one/four-worker output. The reviewed oblique 2048², three-cascade capture uses 50,331,648 bytes of map depth and shows a 15.29 px shadow-center offset versus 15.72 px from the geometric prediction (0.43 px difference). The filter-footprint bias removes the earlier receiver striping; the current fixture limits visible shadow detachment to two output pixels. This is a bounded synthetic fixture, not a claim about arbitrary world scales, grazing angles, or scene silhouettes.

![Oblique receiver with three stable directional cascades and deterministic 3×3 PCF](lighting-shadow-captures/l9-oblique-directional-cascades-pcf.png)

The stale first-pass `l9-directional-cascades-pcf.png` capture showed self-shadow striping at the smaller map resolution and is not the accepted result. It was removed; the image above is the post-bias capture used for review.

The Release `enhanced_renderer_bench.exe --shadows` comparison uses MSVC 18.12.3 on an AMD Ryzen 5 3600 (12 logical processors), four fixed opaque triangles, 256² maps, three warmup pairs, and 15 alternating measured pairs per independent process. Three process runs were collected. Timed frames include geometry submission, renderer work, and RGBA resolve; the separate map-build timer excludes cached static hits. The values below are medians of the three run-level medians; brackets show the run-level min–max. Static/dynamic checksums match per profile and all processes: L8 `7e7ddee6f208a712`, L9 `0d46c03bf88bcc82`.

| Profile | Workers | Static hit p50 ms | Static hit p95 ms | Dynamic rebuild p50 ms | Dynamic rebuild p95 ms | Map build p50 ms | Map bytes | PCF taps/frame |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| L8 hard, 1 map | 1 | 14.393 [14.125–14.767] | 17.128 [16.276–19.963] | 14.649 [14.497–15.146] | 16.866 [15.720–17.370] | 0.301 [0.299–0.307] | 262,144 | 24,000 |
| L8 hard, 1 map | 4 | 9.584 [9.401–9.828] | 10.562 [10.228–10.746] | 9.923 [9.649–10.070] | 10.788 [9.987–13.928] | 0.301 [0.297–0.302] | 262,144 | 24,000 |
| L9 3 cascades, 3×3 PCF | 1 | 15.059 [15.020–16.654] | 18.116 [16.105–20.937] | 15.448 [15.330–15.749] | 16.329 [16.186–19.551] | 0.206 [0.203–0.210] | 786,432 | 216,000 |
| L9 3 cascades, 3×3 PCF | 4 | 10.566 [10.554–10.862] | 11.031 [10.943–11.577] | 10.838 [10.812–11.065] | 11.669 [11.470–12.669] | 0.205 [0.204–0.206] | 786,432 | 216,000 |

This fixture measures about 4.6–10.2% higher static-hit p50 and 5.5–9.2% higher dynamic-rebuild p50 for L9, depending on worker count. The isolated build timer is lower in these samples despite three maps; L9 wrote fewer depth samples on this particular fixture, and the difference is too small and host-sensitive to attribute to a general build advantage. L9 stores three times as much map depth and performs nine times the measured PCF comparisons. Cross-process p95 variation is substantial, so these figures are descriptive, not a production speedup claim or a 60 Hz qualification. The 2048² visual fixture's 50.3 MB maps also show why cascade count and resolution require explicit memory budgeting. One CPU, a fixed triangle fixture, and no production scene cannot establish scalability across processor tiers.

The final Release `build.ps1 -Config Release -Test -TestSuite All` rebuilt both `VOODKA.exe` and `VOODKA_REFERENCE.exe` and ran 199 CTest cases: 196 passed, 3 skipped, and 0 failed. The skips were `cpu_renderer.crosscheck` and `cpu_renderer.performance` at their existing CPU/source gate and `pal.repro` because the archival OMF inputs are absent. All 88 Integration-labeled tests passed, including `audio.sync`, exact opt-out, exact and enhanced P1-P8 playback, D3D11 presentation, and WASAPI. This confirms compatibility with the opt-in lighting profile unused by production scenes; it does not validate shadow-enabled full timeline playback.

L9 status: the implementation and listed L9 gates are complete for the synthetic enhanced renderer. Point-light shadowing, soft emitter penumbrae, alpha-cutout casters, reduced-resolution contacts, dynamic quality control, and scene adapters remain unimplemented and are tracked by L11-L15. L13 adds temporal HDR history; L13b reuses validated visibility for eligible point/directional/spot shadow queries, without skipping BRDF evaluation or establishing a frame-time gain. Exact/DOS code remains outside scope. The L5-L10 evaluator, tile lists, visibility mode, and shadow pilot remain opt-in and unpromoted in production scenes.

### 12.7 L10 point/spot profiles, surface maps, and rectangle LTC (2026-11-30)

The enhanced light contract already had analytic point/spot falloff, a smooth finite-range window, spot-cone response, and a positive source-radius floor. L10 adds renderer-level rectangle emission and per-material RGB8 tangent-space normal / R8 height views. The light is one-sided: its emitting normal is `cross(axis_u, axis_v)`. The unoccluded area contribution integrates emitted radiance over the rectangle's subtended solid angle; area-light visibility remains unsupported, and a rectangle light with `casts_shadow != 0` rejects the frame until the BVH visibility work in L11.

The renderer clips tangent, handedness, and UV attributes with the camera-space triangle and stores perspective-over-depth values. Pixel shading reconstructs each attribute with the same reciprocal-depth weights as world position and normal. The caller supplies world-space normals using inverse-transpose transforms and tangents using the object linear transform; the evaluator orthogonalizes the interpolated tangent, reconstructs `B = handedness × cross(N,T)`, and falls back to the geometric normal for a degenerate frame. A normal texel decodes linear RGB from [0,1] to tangent XYZ in [-1,1]. An optional R8 height view contributes central finite-difference slopes per normalized UV. Repeat/clamp and nearest/bilinear are explicit per-axis/per-view settings. Missing maps leave the geometric normal unchanged.

`vk_enhanced_set_lighting_surface_maps_v1` binds at most one descriptor per material stable ID before the first geometry submission. It validates ABI, dimensions, stride-derived byte extent, pixel format, addressing/filter enums, finite strength, and uniqueness. The descriptor vector is one 112-byte `SurfaceMapBinding` per frame material and is included in frame-budget preflight. Pixel storage is caller-owned, read-only during the frame, and not copied; its pointer must remain alive until frame completion. Sampling and area evaluation allocate no per-pixel storage.

Rectangle integration uses the authors' 64×64 GGX LTC matrix/amplitude tables from [`selfshadow/ltc_code`](https://github.com/selfshadow/ltc_code), with the source terms and paper citation retained in [`THIRD_PARTY_LTC_LICENSE.txt`](../port/engine/core/render/THIRD_PARTY_LTC_LICENSE.txt). The [`Real-Time Polygonal-Light Shading with Linearly Transformed Cosines` paper](https://www.jcgt.org/published/0011/01/01/paper-lowres.pdf) is the algorithm reference. The checked-in half-float payload is 49,152 bytes; the first rectangle-light frame setup decodes it to a fixed 98,304-byte table (4,096 texels × 24 bytes) before tile workers start. This uses no heap allocation and avoids a one-time initialization wait in the shading workers. Roughness and `sqrt(1-NoV)` address the table bilinearly.

For each horizon-clipped polygon edge between normalized transformed directions `a` and `b`, the cosine integral accumulates `(a×b)_z × θ/sin(θ)`, where `θ = acos(clamp(a·b,-1,1))`; the sum is divided by `2π`. The high-accuracy scalar reference uses `atan2(sin θ, cos θ)`. The render path replaces `acos(x)` on the positive domain with the named cubic fit `sqrt(1-|x|) × (1.5707288 - 0.2121144|x| + 0.0742610|x|² - 0.0187293|x|³)` and uses symmetry for negative cosine. The measured output gate covers the full diffuse-plus-specular result.

The Release numerical fixture covers 16 points from roughness `{0.1, 0.25, 0.5, 0.8}` and `NoV` `{0.15, 0.4, 0.7, 1.0}`. Each is compared with 192×192 deterministic rectangle-area GGX quadrature. Worst measured LTC fit error is 0.0486233345 absolute radiance and 0.375442124 when divided by `max(0.02, reference)`; the acceptance bounds are 0.05 and 0.38. Across the same grid, the fast edge approximation differs from the `atan2` reference by at most 2.13195309e-5 radiance (gate 2.5e-5). Exact Lambert rectangle integration differs from 256×256 area quadrature by less than 2e-6. Unit fixtures also check back-face emission, finite source-radius behavior, smooth range/cone response, tangent-frame mirroring, invalid map ranges, and a linear height ramp against its analytic slope.

The renderer fixture checks an LTC-lit, normal-mapped triangle against the scalar LTC kernel at a captured pixel, rejects unknown and duplicate material IDs and late map changes, and verifies byte-identical RGBA plus identical HDR samples across repeated four-worker frames. Visual review of the native 320×200 capture found a stable warm, one-sided area-light gradient with no invalid pixels; the fixture image is below. This is a synthetic material/lighting check, not a scene-wide art review.

![Enhanced CPU renderer rectangle light and normal-map fixture](lighting-shadow-captures/l10-area-normal-map.bmp)

The Release `lighting_math_bench.exe` uses MSVC 18.12.3 on an AMD Ryzen 5 3600 (6 cores/12 logical processors). It warms both rectangle kernels with 10,000 calls, then alternates 100,000-call fast/reference batches over nine timed trials. Three independent process runs were collected. Values are medians of the process-level p50 or p95, with run-median ranges in brackets; p95 is the slowest of the nine trials per process. The paired ratio is fast/reference p50 within each process:

| Kernel | p50 ns/call | p95 ns/call | Paired fast/reference p50 ratio |
|---|---:|---:|---:|
| Rectangle GGX/LTC fast edge fit | 416.91 [413.57–508.74] | 468.32 [447.25–639.18] | 0.7021 [0.6623–0.7452] |
| Rectangle GGX/LTC `atan2` reference | 629.46 [589.06–682.72] | 668.75 [623.00–713.70] | — |
| 64×64 RGB8 normal + R8 height map evaluation | 490.52 [473.44–500.72] | 512.32 [507.69–563.85] | — |

The deterministic accumulated LTC checksums differ by 0.00123% across the paired corpus, within the numeric oracle gate. The fast polygon path measured a median 0.7021 ratio against the exact-edge reference on this CPU; it is a kernel-only comparison, not a whole-frame or multicore speedup claim. One LTC call per 320×200 sample would arithmetically correspond to about 26.7 ms of kernel time at the median, before setup, other lights, raster work, or resolve. That extrapolation is not a frame measurement; it is why rectangle LTC remains an explicit quality feature until a full renderer workload and reduced-resolution policy are measured.

Full Release `build.ps1 -Config Release -Test -TestSuite All` built both exact and enhanced targets and ran 200 tests: 197 passed, 3 skipped, and zero failed. `cpu_renderer.crosscheck` and `cpu_renderer.performance` skipped under their existing CPU/source gate; `pal.repro` skipped because the archival OMF inputs are absent. All 88 Integration-labeled checks passed, including `audio.sync`, exact opt-out, exact and enhanced P1–P8 playback, D3D11 presentation, and WASAPI. This verifies compatibility while the L10 features are unused by production timelines; it does not validate lighting-enabled scene playback or certify a frame-rate preset.

L10 status: its point/spot analytic, map-contract, tangent/height, LTC quadrature, renderer integration, deterministic worker, capture, and full-suite acceptance gates pass for the synthetic enhanced renderer. Production scene profiles remain on the existing palette operation, rectangle shadows remain unsupported, and no full-resolution 60 Hz claim is made. L11–L15 remain open; the exact/DOS implementation remains outside this path.

### 12.8 L11 deterministic BVH visibility and bounded ray shadows (2026-11-30)

The enhanced renderer now has an opt-in `VoodkaEnhancedRayShadowSettingsV1` contract (32 bytes). It enables ray shadows independently of the existing directional/spot shadow-map settings, selects an area-light sample ceiling of 4, 8, or 16, and requires an explicit per-tile ray cap. Disabled settings require a zero ray cap. The default enabled cap is 16,384 visibility rays per tile; the contract and counter layout are versioned and validated before frame work begins. Ray shadows do not change the exact renderer or default lighting profile.

The CPU acceleration structure in [`triangle_bvh.h`](../port/engine/core/render/triangle_bvh.h) stores a frame snapshot of world-space double-precision triangle vertices, stable instance/primitive identities, material cull mode, a contiguous primitive-index array, and a binary hierarchy. Deterministic median splits use the largest centroid extent; leaves hold at most four triangles. Ray queries use slab bounds and a ray-space shear triangle test with a half-open emitter interval `[t_min,t_max)`. Traversal uses a fixed 64-entry stack, no per-ray allocations, and early termination at the first blocker. The median tree depth stays below this stack bound for the accepted 32-bit triangle-count limit.

An unchanged identity/cull/vertex snapshot reuses the hierarchy. Stable identity and cull mode with changed vertices refits leaf and parent bounds bottom-up. Changed count or identity order rebuilds the tree. The renderer reserves the staged triangle snapshot, BVH arrays, and per-tile counters through its existing frame-storage budget before raster work; failed reservation rejects enhanced frame setup rather than silently exceeding the cap. Each cache update records wall time and cumulative rebuild/refit/reuse counts. Tile workers own disjoint aligned 64-byte ray-counter records, so ray and sample accounting needs no atomics or inter-worker locks.

Only one light may cast shadows in this enhanced profile, matching the current shadow-map contract. Directional and spot lights continue to use their cached maps; point and rectangle lights may use the BVH when ray shadows are enabled. A point-light receiver uses one visibility segment to the point source. A rectangle receiver integrates the Cook–Torrance contribution over deterministic stratified emitter samples: it starts with four samples and refines to the configured ceiling only when those samples disagree on visibility. The LTC result remains the unoccluded area-light fallback after the tile has consumed its ray allowance. A point-light query beyond the cap also fails open to visible. This bounded fallback can leak light and is counted per saturated tile; it is an explicit low-quality degradation, not a physical visibility result. Area-source radiance remains one-sided.

The current ray origin offset uses the larger of the configured constant depth bias and a named float-representation error bound scaled by world-coordinate magnitude, directed to the side of the geometric normal facing the source. The BVH follows material front/back/none culling. The supported snapshot contains opaque triangles only: alpha-cutout and transmissive visibility, multiple simultaneous shadow-casting lights, instanced BLAS/TLAS, SIMD packet traversal, and topology-preserving dynamic primitive insertion remain out of scope. The hierarchy is rebuilt/refit synchronously before raster shading; asynchronous construction and refit-quality degradation monitoring are not implemented.

`renderer_lighting.bvh` compares the accelerated result with its brute-force oracle over 2,401 deterministic rays, then repeats the corpus after vertex deformation. It also checks winding culling, invalid input/ray rejection, 100 static reuses, and a stable-identity refit that does not rebuild. `enhanced_renderer.unit` adds a four-worker off-camera caster fixture: repeated output and HDR radiance match, the blocker reduces center red radiance from 0.194253 to 0.079782, a moved caster increments refit rather than rebuild, and a 64-ray tile cap is never exceeded and reports saturated tiles. The retained [L11 capture](lighting-shadow-captures/l11-bvh-area-shadow.bmp) shows the small synthetic receiver and its partially occluded area-light response. It is a deterministic fixture rather than a representative production-scene image; the low sample count leaves visible spatial grain. L13 now provides opt-in HDR history, but this fixture still recomputes its current BVH samples.

The Release `triangle_bvh_bench.exe` is a kernel microbenchmark on the same AMD Ryzen 5 3600 (6 cores/12 logical processors), MSVC 18.12.3 host used for the preceding lighting benchmarks. It builds a deterministic 2,048-triangle grid and tests 512 mixed hit/miss rays, with nine trials per process, alternating BVH and brute-force query order, and checksums compared on every trial. Three independent process runs produced checksum `98688` and the following run-level median ranges:

| Measurement | p50 range across processes | p95 range across processes |
|---|---:|---:|
| BVH build | 3.696–4.176 ms | 4.257–6.143 ms |
| Static reuse update | 21.487–22.100 µs | 23.941–25.216 µs |
| Dynamic refit update | 30.664–31.458 µs | 37.462–39.043 µs |
| BVH visibility query | 183.0–253.5 ns/ray | 263.5–331.4 ns/ray |
| Brute-force visibility query | 17.681–20.045 µs/ray | 18.151–23.765 µs/ray |

The paired BVH/brute p50 ratio ranged from 0.0100 to 0.0126. Over the fixed 512-ray corpus, the BVH visited 6,129 nodes and tested 1,855 triangles, while brute force tested 655,744 triangles. Internal BVH capacity was 466,944 bytes; the renderer separately retains a 196,608-byte staged triangle snapshot for this 2,048-triangle case, for 663,552 bytes combined before lighting inputs and tile counters. This synthetic coherent-ray kernel shows a substantial acceleration over a linear scan, but does not measure full-frame lighting, dynamic-scene worst cases, cache pressure at production scene sizes, or real-time frame budgets. It is not a whole-frame speedup claim.

The final Release `build.ps1 -Config Release -Test -TestSuite All` rebuilt exact and enhanced targets and passed all 201 CTest cases in 467.61 seconds. The three existing skips were `cpu_renderer.crosscheck` and `cpu_renderer.performance` under their CPU/source gate, and `pal.repro` because archival OMF inputs are absent. All 88 Integration-labeled checks passed, including exact opt-out, exact and enhanced P1–P8 playback, D3D11 presentation, and WASAPI; the enhanced renderer performance case passed in 139.83 seconds. This confirms classic timeline and audio compatibility while L11 remains opt-in; it does not validate lighting-enabled production playback or establish an L11 frame-time tier.

L11 status: the listed BVH correctness, static reuse, dynamic refit, bounded work accounting, synthetic visual capture, benchmark, exact-path isolation, and full Release suite gates pass. Point/area shadows support opaque triangles and one shadow-casting light per frame; cap saturation intentionally degrades to unshadowed visibility. L13b adds opt-in temporal visibility reuse for supported point/directional/spot queries; rectangle-light reuse remains excluded. Production scene adoption, alpha-cutout visibility, higher-quality penumbrae, and multiclass CPU frame-time qualification remain open under L15. The classic DOS and exact renderer sources remain unchanged.

### 12.9 L12 environment lighting and ambient occlusion (2026-11-30)

The enhanced lighting path now accepts caller-owned diffuse SH9 RGB coefficients, a roughness-indexed RGB32F environment mip chain, per-material R8 occlusion maps, and versioned GTAO settings. The environment map is projected from lat-long input with deterministic solid-angle weighting. Diffuse irradiance uses the existing SH9 evaluation; specular IBL samples the prefiltered GGX chain and applies a split-sum DFG scale/bias. The DFG lookup is a fixed 64×64 table generated from 128 deterministic Hammersley samples per texel. The 64×64 choice is deliberate: a 128×128, 512-sample prototype took about 784 ms to initialize and was rejected. Roughness-to-mip selection is monotonic and clamps to the caller's declared roughness range.

The caller owns all environment and AO texel storage and keeps it alive and immutable while a frame uses the bindings. The renderer validates descriptor versions, dimensions, strides, byte extents, finite roughness metadata, and material identity before accepting the bindings. Environment-table work may be forced outside playback with `vk_enhanced_preload_lighting_environment_tables_v1`; the environment setter also retains a safe lazy-prewarm fallback. A cold first-use prewarm is approximately 46–51 ms on the measured Ryzen 5 3600 host, so applications that enable specular IBL should call preload during setup rather than at scene entry. The table is process-static; no frame allocation or worker-thread initialization is required.

Baked occlusion multiplies diffuse indirect illumination only. It does not change direct light, emissive terms, or specular environment reflections. GTAO is optional and uses a half-resolution nearest-depth surface, deterministic 16/32/64 horizon samples, and a depth/normal-aware full-resolution upsample. In the renderer it is eligible only when the single-sample visibility-buffer pass is active; unsupported or mixed frames retain the configured non-GTAO lighting path. AO work is divided into disjoint output ranges and dispatched independently of the geometry triangle-count threshold. The 4,096-sample dispatch threshold avoids scheduler overhead on small surfaces. A flat plane returns full visibility, and disjoint one/four-worker ranges reproduce exactly.

The Release oracles verify SH irradiance against a deterministic 32,768-direction cosine convolution (maximum absolute RGB error 0.0004416), the DFG table against 32,768-sample integration (maximum coefficient error 0.0231831, required <0.035), monotonic roughness selection, zero-roughness reflection direction, and non-overlapping mip writes. AO fixtures verify no flat-plane self-occlusion, reduced visibility under a raised blocker, exact near-side retention at depth and normal edges, and no AO bleed to the far side of those discontinuities. Renderer fixtures verify direct-only, specular-only, baked-AO, and GTAO output relationships: AO reduces only indirect diffuse, while direct radiance and specular IBL remain unchanged. Repeated four-worker output is deterministic.

The retained [L12 capture](captures/lighting_l12_gtao.bmp) is a 320×200 synthetic receiver/blocker image. It shows the GTAO darkening around the nearby raised geometry; it is a qualitative integration check, not a production-scene art review. The renderer test also prints the sampled HDR values and captures the final RGBA output through `VOODKA_LIGHTING_L12_CAPTURE_PATH`.

`lighting_environment_bench.exe` reports 15-trial p50 and maximum-of-15 timings on the AMD Ryzen 5 3600 (6 cores/12 logical processors), MSVC 18.12.3 Release build. The current recorded process result is:

| Kernel | Workload | p50 ms | max-of-15 ms |
|---|---|---:|---:|
| Environment projection | 128×64 lat-long to SH9 | 0.890 | 1.028 |
| GGX prefilter | Six 128×128 mips, 128 samples/output texel | 18.082 | 22.518 |
| Split-sum DFG cold prewarm | 64×64, 128 samples/texel, once/process | 49.364 | — |
| SH diffuse + specular environment evaluation | 100,000 directions/pixels | 25.529 | 32.422 |
| GTAO, 16 samples | 320×200 full resolution / 160×100 AO | 4.805 | 6.929 |
| GTAO, 32 samples | 320×200 full resolution / 160×100 AO | 8.636 | 9.345 |
| GTAO, 64 samples | 320×200 full resolution / 160×100 AO | 16.740 | 21.032 |

The GTAO working set at 320×200 is 528,000 bytes: 160×100 records at 32 bytes each plus one R8 factor per half-resolution sample. With the same 33-byte representation, the AO-specific storage scales to about 17.1 MB at 1920×1080 and 68.4 MB at 3840×2160; the renderer's existing color/depth/visibility buffers are additional. A four-quad renderer fixture measured 17.127/18.578 ms p50/max for GTAO16 and 15.856/20.018 ms for GTAO32 while timing the raster stage. The inverted p50 ordering and cross-process kernel variation show the host timing noise; these results are not a reliable quality-tier crossover or full-frame budget. The benchmark favors 16 samples as the initial default; higher tiers remain explicit quality choices. None of these kernel measurements meets or establishes the architecture's 60 Hz renderer budget.

The final `rtk pwsh -NoProfile -File .\port\build.ps1 -Config Release -Test -TestSuite All` run rebuilt both exact and enhanced products and completed 203 CTest cases in 455.41 seconds: 200 passed, 3 skipped, and 0 failed. The skips were `cpu_renderer.crosscheck` and `cpu_renderer.performance` under their existing CPU/source gate and `pal.repro` because archival OMF inputs are absent. All 88 Integration-labeled checks passed, including exact opt-out, exact and enhanced P1–P8 playback, D3D11, WASAPI, and audio sync. `renderer_contract_baseline.integrity` and the DOS golden hash passed. This validates isolation and compatibility while L12 stays opt-in; it does not qualify a lighting-enabled production scene, full-timeline lighting, 60 Hz playback, or multiclass CPU performance.

L12 status: the SH/DFG numerical bounds, roughness mapping, indirect-only AO behavior, edge-aware upsample fixtures, deterministic worker partitioning, synthetic capture, benchmark, exact-path integrity, and Release All gates pass. Baked/probe AO remains caller-provided data; automatic bake generation, independently filtered AO/shadow visibility, production scene integration, reduced internal resolution policies beyond the AO half-resolution surface, and target-class frame-time qualification remain open under L13–L15. See §12.10 for L13's current-HDR-history behavior and limits. The classic DOS and exact renderer sources remain unchanged.

### 12.10 L13 temporal HDR history and surface reprojection (2026-11-30)

L13 adds an opt-in CPU temporal history to the enhanced single-sample visibility-buffer resolve. The versioned `vk_enhanced_configure_temporal_lighting_v1`, `vk_enhanced_set_temporal_motion_map_v1`, `vk_enhanced_reset_temporal_lighting_v1`, and `vk_enhanced_get_last_temporal_lighting_stats_v1` interfaces configure history limits, bind a caller-owned motion map, support explicit reset, and publish counters. The core data and algorithms are in [`temporal_lighting.h`](../port/engine/core/render/temporal_lighting.h); the renderer contracts are in [`enhanced_renderer.h`](../port/platform/enhanced_renderer.h). History is eligible only for linear-HDR output, the visibility-buffer path, one sample per logical pixel, `AA_NONE`, render scale 1, and a frame-sized motion map. Missing motion data or an unsupported path invalidates history and resolves the current frame without accumulation. The motion map is immutable and caller-owned through frame completion.

Each current pixel reprojects to the nearest previous pixel center, `p_prev = floor(p_cur + motion_to_previous + 0.5)`. Reuse requires matching nonzero instance, primitive, and geometry revision; finite positive view depth within `max(abs_tolerance, rel_tolerance * depth)`; a normalized world-normal dot above the configured minimum; an in-bounds coordinate; and motion below the configured ceiling. Scene, material, lighting, palette, environment, and caller epochs form a frame key. A changed key resets the whole history; local identity, depth, normal, motion, or disocclusion failures reject only that pixel. History weight is `w = min(max_history_weight, age / (age + 1))`, so the scene-linear HDR result is `L = (1 - w) * L_current + w * L_previous`; age is capped at the configured history length (at most 64). No depth or normal is averaged.

The core `temporal_lighting` module validates settings and dimensions, prepares a read-only frame context once, and writes next history into a ping-pong buffer. Disjoint logical rows run in parallel with row-local statistics and deterministic post-join reduction; there are no atomics or temporal allocations after frame preflight. Frame storage is charged to the renderer's existing 96 MiB limit before geometry submission. `HistoryPixel` is 64 bytes and two histories require 8,192,000 bytes at 320×200, 265,420,800 bytes at 1920×1080, and 1,061,683,200 bytes at 3840×2160. The latter sizes exceed this renderer's current frame-storage ceiling and therefore cannot enable temporal history without a future reduced-resolution or compact-history design.

The deterministic core oracle covers object and camera motion, disocclusion, out-of-bounds reprojection, identity/depth/normal/motion rejection, every frame-key revision, reset, missing history, worker partitioning, and a moving checker. Its fixed checksum is `7398561024382210563`; the checker fixture reports no retained ghost. The renderer fixture additionally verifies static reuse, a 10-pixel camera pan, scene/material/light/environment/caller/palette invalidation, idempotent settings, missing-map fallback, explicit reset, and one/four-worker HDR parity. For its 320×200 receiver, 31,674 of 64,000 samples reproject successfully. The retained [core checker capture](captures/lighting_l13_temporal.bmp) and [renderer integration capture](captures/lighting_l13_temporal_renderer.bmp) are small synthetic diagnostic images, not production-scene visual sign-off.

On the AMD Ryzen 5 3600 (6 cores/12 logical processors), MSVC 18.12.3 Release build, the temporal core benchmark reports a 320×200 p50/max of 2.272/3.370 ms across its repeated-frame workload (35.5 ns/sample), plus a 1.055/1.192 ms history reset. The renderer fixture's latest full-suite measurement reports resolve p50 of 1.424 ms disabled and 3.117 ms enabled, with enabled max 3.640 ms and 8,192,000 bytes of history. This synthetic result shows the current temporal path adds work; it does not demonstrate a frame-time win. Timing and memory figures exclude broader production-scene traffic and are not a 60 Hz qualification.

The renderer still evaluates current BRDF lighting each frame, then accumulates final HDR radiance. L13b additionally stores shadow visibility in a preflighted optional float array and skips eligible point/directional/spot BVH or map queries only when the shared temporal reprojection and surface-validation checks accept history. The static synthetic fixture is byte-identical across its first and cached frames; worker parity, disocclusion rejection, scene/light revision invalidation, and query counts pass. The three-process benchmark measures the lookup path, not whole-frame performance, so it establishes no frame-time gain. Rectangle emitters remain excluded. Production motion-vector generation, shadow-enabled full-timeline playback, scene-art review, and target-class p95/p99 qualification remain open under L15. L14 adds opt-in adaptive quality policy but does not enable it in production profiles. Classic DOS source and the exact renderer remain unchanged.

### 12.10a L13b temporal shadow-visibility query reuse (2026-12-03)

L13b adds reuse of the prior frame's shadow visibility for pixels whose temporal history passes the same reprojection, frame-key, surface identity, depth, normal, and motion checks used by HDR accumulation. Reuse applies to eligible point, directional, and spot shadow queries. Rectangle emitters are excluded. The renderer still evaluates the current BRDF and combines it with current material and light data; only the validated visibility query is skipped. A rejected or unavailable history sample runs the normal shadow query.

The renderer stores visibility in an optional per-pixel float array. Memory preflight charges the array only when temporal history is active and the frame has an eligible shadow-casting light. A frame without eligible shadow lights keeps temporal HDR history without this array; if temporal storage falls back, the visibility array is released with the history. This avoids an unnecessary 256,000-byte allocation in the 320×200 no-shadow temporal fixture.

The deterministic 320×200 point-shadow fixture produces byte-identical RGBA on its first and reuse frames while BVH rays fall from 1,205 to 0; 3,399 samples reuse visibility with both one and four workers. A 60-pixel reprojection into mismatched prior surfaces rejects history and performs 1,169 fresh rays. Scene-revision and light-revision changes each invalidate reuse and perform 1,244 fresh rays. Worker-count output remains identical. These are synthetic query-count and correctness gates, not production-scene visual qualification.

Three independent Release benchmark processes each process 64,000 synthetic history lookups. Their p50 lookup times are 1.943, 1.974, and 1.935 ms (30.2–30.8 ns/sample), with matching checksums and all samples accepted. The benchmark isolates lookup cost and does not establish an end-to-end rendering or frame-time improvement. Release All validation discovered 204 tests: 202 passed, none failed, and two skipped because archival P3/P4/P8 OMF inputs and AVX2 hardware were unavailable. Exact-path integrity passed; no classic DOS or exact-renderer source was changed.


### 12.11 L14 adaptive frame quality and storage-pressure fallback (2026-11-30)

The enhanced renderer now exposes versioned quality-controller configuration and frame statistics through [`enhanced_renderer.h`](../port/platform/enhanced_renderer.h). The controller is opt-in and disabled until configured. It keeps a fixed array of up to 128 frame-time samples, computes p95 only at the configured window boundary, and applies a tier change to the following frame. Overload and recovery thresholds are expressed in parts per million of the target frame time; recovery must be strictly below the overload threshold. The policy has no heap storage, locks, or worker-thread calls. End-frame measurement and observation happen on the renderer owner thread after frame work is joined.

The ordered overload actions are: use hard shadow comparisons and cap area-shadow samples; cap GTAO at 16 samples; route opaque lighting through forward-plus; lower eligible lighting to a coherent 2×2 sample rate; then disable AA and use raster scale 1. The lower-rate action is available through the controller API and explicit `--enhanced-quality=adaptive`; default scale-1 enhanced rendering remains full-rate pending a measured frame-time win. At scale greater than one, the default adaptive profile retains its existing raster-scale action. The current quality level, action mask, effective raster scale, frame time, p95 window time, memory budget, required bytes, mandatory bytes, and fallback reason are observable. Failed storage preflight publishes the rejection reason and required bytes with a zero observed render time. Fallback reasons distinguish mandatory budget exhaustion, optional reductions, and allocation failure. Visibility-buffer statistics retain the caller's requested mode and preserve a quality-forced forward-plus reason so policy actions can be distinguished from unsupported configurations.

Memory-pressure handling retains geometry and caster inputs. The begin-frame preflight first releases cached temporal history, then GTAO scratch, then visibility samples when retained capacities exceed the current budget; it retries the same raster tier after each release. It next disables optional AA and lowers raster scale. The lighting-frame plan selects the highest-quality candidate that fits, in the order temporal history, GTAO, visibility storage, then the optional coarse-lighting cache. The cache uses 48 bytes for each 2×2 internal-pixel group: 768,000 bytes at 320×200 and 3,072,000 bytes at 640×400. If mandatory storage still exceeds budget, enhanced frame startup is rejected and the quality stats expose the storage reason and required bytes; geometry, casters, light lists, and prepared primitives are never silently truncated. The scene adapter must dispatch its exact fallback, which is an L15 integration gate. Frame storage planning and buffer sizing are completed before geometry is submitted or raster jobs launch. Worker/sample shading does not grow buffers or allocate.

The controller owns a bounded fixed-size p95 window; the renderer's memory planner uses a fixed candidate array. The selected `FrameStoragePlan` includes the existing lighting, visibility, GTAO, temporal, depth, and output arrays and is checked against the 96 MiB renderer limit. Vector capacity growth happens only within frame preparation after the candidate has been budgeted, and before geometry/raster work. There is no allocator-instrumented runtime counter in this revision; the no-worker-allocation claim is source-reviewed and exercised through memory-boundary and deterministic fallback tests.

The scripted renderer fixture targets 10 ms with two-frame windows, a 1.1× overload threshold, and a 0.8× recovery threshold. An injected 12 ms overload does not change quality during the first frame; the first transition appears as the next frame's tier. It applies all five configured actions in order, reaches scale 1 with AA disabled, and records five overload transitions. Injected 7 ms recovery returns one tier per completed window, reaches tier 0, and records five recovery transitions. The fixture also checks that visibility-buffer fallback reasons distinguish an unsupported coverage4 request from a quality-forced forward-plus action, and that mandatory-storage rejection publishes the budget, required bytes, and reason without claiming measured render time.

The added coarse-lighting fixture renders a full-rate 320×200 reference and the lowest quality tier at the same resolution. It requires the cache to be active, reuse at least one sample, reduce counted lighting evaluations, and keep the maximum final RGBA byte delta at or below 2. A coarse representative evaluates black and white albedo responses; each accepted pixel keeps its own linear albedo and combines it with the cached base-independent and diffuse responses. Reuse requires the same primitive, relative reciprocal-depth delta ≤1/256, and normal agreement ≥cos(5°). Eligibility is limited to opaque nonmetallic dielectrics with roughness ≥0.6 and excludes normal/height maps, occlusion maps, GTAO, environment lighting, area lights, and shadowed lights. Ineligible or incoherent pixels use the full-rate path.

The storage fixture begins with 43,042,657 required bytes, 34,338,657 mandatory bytes, and a budget one byte below the full requirement. The selected plan uses 34,850,657 bytes and disables the 8,192,000-byte temporal history. The HDR sample remains equal within 1e-6, the visibility buffer remains active, the renderer does not fall back, and the receiver sample remains valid. The separate tile-bin overflow fixture now warms the high-resolution geometry capacity and sets its budget from the measured raster baseline; it still verifies complete exact replay when the bin allocation itself exceeds that budget.

The deterministic `renderer_quality.controller` test covers invalid policies, p95 window boundaries, ordered actions, overload/recovery hysteresis, one-tier transitions, and mandatory/optional memory candidates. `enhanced_renderer.unit` covers renderer action application, the coarse-lighting work and image gates, recovery to tier 0, temporal-memory fallback, mandatory-storage diagnostics, full geometry output, and tile-bin exact fallback. `quality_controller_bench.exe` ran in three independent processes, each with nine trials of 500,000 controller observations and 1,000,000 memory-candidate decisions per trial on the AMD Ryzen 5 3600 / MSVC 18.12.3 Release host. The table reports the median of each process's p50/p95 and the largest per-trial maximum across the three runs:

| Operation | p50 (ns/op) | p95 (ns/op) | Maximum (ns/op) | Checksum |
|---|---:|---:|---:|---:|
| Window observation, including fixed-window p95 work | 5 | 6 | 9 | `15189775538376458700` |
| Memory candidate selection | 7 | 8 | 12 | `4194309000008` |

These are controller-kernel measurements, not renderer frame-time improvements. The full Release `All` build and CTest run completed in 438.52 seconds: 205 tests, 202 passed, 3 skipped, and 0 failed. All 88 Integration-labeled tests passed, including playback/audio synchronization checks and P1–P8 enhanced/reference scene-entry runs. `enhanced_renderer.performance` also passed in 118.95 seconds. The skipped tests are `cpu_renderer.crosscheck` and `cpu_renderer.performance` (AVX2/YMM capability gate) and `pal.repro` (archival OMF inputs absent).

L14 does not enable the controller in the exact or shipped classic profiles, promote a scene, or establish a lighting-enabled full-timeline frame-time budget. The explicit adaptive lighting-rate option is an experiment: synthetic work/image gates pass, but the live P2 measurements in §12.38 do not establish a frame-time improvement. Production capability profiles, exact fallback policy per scene, full-timeline review with lighting, visual sign-off, and target-class p95/p99 qualification remain L15 gates. The classic DOS and exact renderer paths remain unchanged.

### 12.12 L15 P2/P5 full-timeline route baseline (2026-11-30)

The checked-in `p2.timeline.txt` and `p5.timeline.txt` traces were replayed with the [`filter_capture.ps1`](../port/tools/validate/filter_capture.ps1) oracle into the ignored `port/build/lighting-l15-20261130/` directory. Each scene ran twice in exact, enhanced, and coverage4 modes with audio disabled, one worker, indexed output, and compatibility color space. P2 consumed all 720 VBL rows and produced 474 presentations per run; P5 consumed all 2,120 rows and produced 222 presentations per run. Every same-mode repeat matched byte-for-byte over its full recorded sequence. Enhanced palettes matched exact on every frame; the retained exact baseline samples for P2 entry and P5 main entry matched image, palette, and complete frame hash. P5 had 3/222 full-frame equal enhanced frames; P2 indexed images differ as expected under the enhanced raster path.

The full exact `frames.raw` stream is checked against [`exact-timeline-hashes.csv`](../reference/captures/renderer-contract-baseline/metadata/exact-timeline-hashes.csv) on each exact repeat. P2's 474 records (30,700,032 bytes) hash to `fdae70a7ad64eb72e438d4fa59c771e0a9253bb74bf36d100039dc970d5804f0`; P5's 222 records (14,378,496 bytes) hash to `47380c90b5e05abb7797ac04f4bd99a7ab72b502016b0936dcc2f95fc45136d9`. The manifest also pins each input timeline's SHA-256 so a changed replay fixture cannot silently reuse an old output golden. These are complete hashes for the checked-in P2/P5 replay windows, not complete scene playback hashes.

Presentation intervals were recomputed from each run's `frames.csv` QPC timestamps using nearest-rank p50/p95/p99, then the median across the two repeats was reported. Values are microseconds; these intervals include host scheduling and presentation overhead and are not isolated renderer CPU time:

| Scene | Mode | Frames/repeat | p50 | p95 | p99 |
|---|---|---:|---:|---:|---:|
| P2 | Exact | 474 | 6,944 | 7,018 | 7,078 |
| P2 | Enhanced | 474 | 13,281 | 17,161 | 20,921 |
| P2 | Coverage4 | 474 | 31,439 | 39,007 | 48,851 |
| P5 | Exact | 222 | 6,944 | 7,016 | 7,054 |
| P5 | Enhanced | 222 | 6,966 | 11,431 | 16,166 |
| P5 | Coverage4 | 222 | 12,164 | 30,794 | 37,065 |

Against a 16,667 us 60 Hz interval, P2 enhanced and both coverage4 routes exceed p95 and p99 on this one-worker Ryzen 5 3600 host. P5 enhanced is below the interval at its two-run median p95/p99, but that result is not a PBR-lighting measurement and does not qualify other CPUs. The exact route and enhanced geometry route are now reproducible across the complete available P2/P5 traces; the capture does not exercise full-timeline audio synchronization. The Release All run separately passed its audio sync and playback checks.

Exact output for every record in the available P2/P5 replay windows is now pinned by [`exact-timeline-hashes.csv`](../reference/captures/renderer-contract-baseline/metadata/exact-timeline-hashes.csv). The capture harness checks the input trace hash, frame count, byte count, and complete raw-stream SHA-256 on each exact repeat before it reports success. These window hashes supplement the retained full-scene hashes in `capture_runs.csv`; a P1 live-capture attempt and the remaining scene coverage are described in §12.14.

At this baseline checkpoint, these full-timeline runs did not enable
`vk_enhanced_set_lighting_frame_v1`; P2/P5 remained on their historical palette
material operations. §12.18 records the later, bounded P2 profile capture. No
P5 physically based light, environment, or material profile is available for
visual review. No arbitrary light rig was added. P1/P3/P4/P8 continue to use
their documented projected indexed profiles, while P6/P7 retain their indexed
effect passes. L15 remains open for reviewed scene profiles, lighting-enabled
full playback with audio, per-scene visual sign-off, complete P1–P8 exact
playback hash comparison, and p95/p99 qualification on each target CPU class.
Classic DOS and exact output remain unchanged.

### 12.13 L15 conditional P2 lighting-attribute preparation (2026-11-30)

At this checkpoint, the enhanced frame owner exposed `vk_enhanced_lighting_frame_active_v1`. The P2 world adapter sampled it once after enhanced scene-frame startup and enabled P2 world-position and area-normal preparation only when a linear-HDR lighting frame was active. The exact renderer compatibility provider reported inactive. `enhanced_renderer_scene_depth_selftest` checked inactive before lighting setup, active after a valid lighting snapshot, and inactive after frame completion. This avoided building lighting-only attributes for the unlit P2 route at that stage; the later preview activation is recorded in §12.18.

The Release build and `-Test` run completed with zero CTest failures; `cpu_renderer.crosscheck` was skipped by its AVX2/YMM capability gate. The follow-up [`filter_capture.ps1`](../port/tools/validate/filter_capture.ps1) run in the ignored `port/build/lighting-l15-gate-20261130/` directory replayed P2 and P5 twice in exact, enhanced, and coverage4 modes. All six pairs produced identical complete frame streams. Both exact streams matched their pinned frame count, byte count, fixture hash, and output SHA-256. The enhanced and coverage4 P2/P5 stream SHA-256 values also match the pre-change run, so this gate found no indexed-image or palette regression.

The two-run P2 enhanced presentation-interval median changed from 13,067 to 13,844 us at p50 and 16,111 to 17,727 us at p95 between the pre-change and follow-up captures. These intervals include scheduler and presentation overhead, and two repeats do not isolate the attribute-preparation cost. The result is therefore inconclusive for performance; no frame-time improvement is claimed. The validated behavior is the inactive-lighting gate and unchanged output. L15 remains open under the scene-authored lighting, audio playback, visual review, full P1–P8 hash, and target-CPU gates above.

### 12.14 L15 P1 exact playback hash assessment (2026-11-30)

The current Release reference executable was run twice with exact rendering and libxmp audio from `--part 1`, recording `ModPos 0x0010..0x0400`. Each live run produced 1,907 frames (123,512,576 bytes), while the retained P1 source run has 1,900 frames (123,059,200 bytes). The current live stream hashes were `d5df2fe3698be1e930526ee3ecde8d1696324be2534ca3448c2fc355faba25eb` and `bd152a393d8bd87ba6791b9a36893333e0e3ba98f223ca74345480fc501e9685`; the retained historical hash is `1746e61bcb3eb2c1a2342c841a474acc500f2174ee62872f0413a13bbb6a84a4`. The current capture's first recorded ModPos was `0x0011`, while the historical P1 entry sample is `0x0010`.

The second live run's complete per-VBL timeline was replayed with `--timeline-replay-fast`; its 1,907-frame stream reproduced the second live hash exactly. This confirms deterministic output for that fixed input trace. It does not make the live stream comparable to the historical hash: the historical full raw file and P1 VBL/audio replay trace are not retained, and live playback produced a different frame sequence across repeats. The full exact P1 baseline comparison is therefore inconclusive, not passed or classified as a renderer regression. Do not extend that claim to P2–P8; only the checked-in P2/P5 windows currently have replay traces and full-stream goldens. L15 still requires replayable per-scene inputs and comparable exact outputs for the full scene runs.

### 12.15 L15 P2/P5 camera context for view-dependent lighting (2026-11-30)

The shared VR scene adapter now copies `cam_cameraX/Y/Z` into `VoodkaRenderFrameContext.camera_position` for P2 and P5 in their integer source units. Stale camera metadata is cleared for other scene adapters. This context field already existed in the frame ABI, so the change does not alter its size or offsets. The enhanced renderer's `vk_enhanced_get_p2_camera_position_world_m_v1` query succeeds only during an active P2 scene frame, converts using the named `VK_ENHANCED_P2_SOURCE_UNITS_PER_METER` scale, validates the converted float range, and leaves caller output untouched on failure. The exact-mode stub reports unsupported without writing caller memory. This bridges the camera input needed for view-dependent BRDF evaluation; it does not create or enable any scene lighting profile.

The new VR loop self-test verifies P2 and P5 camera globals are copied into frame context. The renderer fixture verifies source coordinates `(-160, 32, 480)` convert to `(-10, 2, 30)` meters and that the query fails without changing output after frame end. Release `build.ps1 -Config Release -Test` passed all 104 tests; `cpu_renderer.crosscheck` was skipped by its AVX2/YMM capability gate. The P2/P5 timeline oracle completed 12 full-window runs (474 P2 frames and 222 P5 frames per run) across exact, enhanced, and coverage4 modes. Every repeat matched all common frames; exact streams matched the pinned baseline, and all 12 mode/run stream hashes match the pre-camera-context capture. This confirms no rendered-output change for these replay windows. The run does not exercise lighting-enabled playback or provide art sign-off. It is a metadata correctness gate, not a performance benchmark; no performance improvement is claimed.

The subsequent Release All run completed 205 CTest entries with 202 passed, 3 skipped, and 0 failed. All 88 Integration-labeled tests passed, including audio sync, live WASAPI cases, exact opt-out, and exact/enhanced P1–P8 scene-entry runs. `enhanced_renderer.performance` passed its existing synthetic workload in 123.88 seconds. `cpu_renderer.crosscheck` and `cpu_renderer.performance` were skipped by their AVX2/YMM capability gate; `pal.repro` was skipped because archival OMF inputs are absent. This confirms playback/audio compatibility after the camera-context change, but the capture and integration tests still do not exercise a lighting-enabled production profile. The synthetic performance test is not a production-scene frame-time qualification.

L15 remains open for scene-authored physically based profiles, lighting-enabled full playback with audio, per-scene visual sign-off, full P1–P8 exact-playback comparisons, and p95/p99 qualification across target CPU classes.

### 12.16 L15 shared P2/P5 camera query (2026-11-30)

The enhanced renderer now exposes `vk_enhanced_get_vr_world_camera_position_world_m_v1` for an active P2 or P5 world-adapter frame. It converts the frame camera position using the shared `VK_ENHANCED_VR_WORLD_SOURCE_UNITS_PER_METER` contract constant, validates the converted float range, and preserves caller output on failure. The existing `vk_enhanced_get_p2_camera_position_world_m_v1` remains P2-only and delegates to the same conversion after checking the scene ID. The exact-mode stub returns unsupported for the new query without modifying output. This extends camera metadata access for the shared world adapter; it does not add lighting inputs or call the query from rendering, so it does not enable or change scene shading.

`enhanced_renderer_scene_depth_selftest` now verifies P5 conversion of `(-160, 32, 480)` to `(-10, 2, 30)` meters, P2-only rejection during P5, and unchanged output when the generic query is called after frame end. The Release Unit run completed 104/104 tests with zero failures; `cpu_renderer.crosscheck` was skipped by its AVX2/YMM capability gate. No new visual capture or performance benchmark was run for this accessor-only change; the prior P2/P5 full-window captures remain evidence for the separate camera-context change, not this P5 query. L15 still requires production lighting profiles, lighting-enabled full playback with audio, per-scene visual sign-off, complete P1–P8 exact-playback comparisons, and target-class p95/p99 qualification.

### 12.17 L15 full P1–P8 exact playback and replay assessment (2026-11-30)

A live exact-mode P1–P8 playback with the audio backend active recorded 17,199 presented frames from ModPos `0x0011` through `0x2708`; its raw indexed-frame-plus-palette stream is 1,113,944,832 bytes with SHA-256 `e3aa50e8b9502d787a45193fd271c1718a7467f5cf41917df6913920aed2de15`. The audio shutdown log reported 10,822,140 device frames and zero underruns. This is a host playback observation, not endpoint-audible synchronization qualification, and the first visible frame at `0x0011` does not provide the missing historical P1 replay input.

A normally paced replay produced the same 17,199 presentation count and ModPos sequence, with a 1,113,944,832-byte raw stream, but its SHA-256 is `a3cf953efa5f8784ccf252cb76ac95421f6e801af3944e2f92ccf45235850465`. Comparing per-frame indexed-image and palette hashes against the live run gives: P1 0/1,906 differing frames; P2 0/3,506; P3 0/920; P4 0/2,583; P5 1/3,427 (palette-only at `0x151A`); P6 0/423; P7 6/1,753 (first at `0x203F`); and P8 2,625/2,681 (first at `0x2100`). The matching ModPos sequence with different image/palette hashes means the replay is not a full deterministic playback oracle. The cause of the P5/P7/P8 differences has not been isolated.

This frame-only replay assessment predates the optional per-read ModPos event tape in §12.24. Its listed hash differences demonstrate that the frame-boundary timeline alone is insufficient for full playback replay. The later event tape combined with the timeline reproduces selected current exact Reference ranges for P1–P8, but it does not explain the earlier cross-run mismatches or compare the new captures against historical full-scene hashes. Keep the historical P1–P8 baseline-parity gate open; do not treat same-run replay as historical parity or a renderer regression. Existing checked-in P2/P5 replay-window goldens remain valid for their bounded inputs.

### 12.18 L15 P2 camera-light preview profile, reproducibility, and host measurements (2026-11-30)

The enhanced renderer accepts the opt-in `--lighting-profile=p2-daylight-preview` option for P2. The profile is selected before P2 world geometry is submitted, reads the guarded camera position in meters each frame, and supplies an SI-unit V1 lighting frame. Texture slots 1–4 receive dielectric metallic-roughness materials (roughness 0.76, IOR 1.5); slot 0 water, slot 5's legacy normal-derived environment lookup, and later slots remain unlit. The current tuned candidate uses cool ambient irradiance (2 W/m²) and a warm dynamic point source at the camera position (4 W/sr, 96 m smooth range, 1 m attenuation radius). Its point shadow flag is off: a depth-tested opaque visible receiver is unobstructed along the segment to a camera-coincident source, so a BVH query would repeat camera visibility work. ACES fitted tone mapping and exposure scale 1 remain. These preview values are art-directed rather than historical scene data. The profile forces linear-light color and RGBA output, is disabled by default, rejects conflicting output/color-space arguments, and does not activate in the assembly-only exact renderer. The camera contract has position but no orientation basis, so this source is omnidirectional. P5 now has its own separately tuned opt-in camera-light profile in §12.20; the other scenes remain unchanged.

The integration is in `port/demo/voodka/reference/p2_lighting_profile.*`, selected by `port/platform/app.cpp`, and activated by `port/platform/enhanced_renderer.cpp`. The camera-light frame builder is tested with two camera positions and verifies that the dynamic point light and view resolve track each position. The P2 capture script validates lighting samples and fallback counters, records four RGBA snapshots plus the indexed presentation stream, and compares output hashes across worker selections. The tuned Release capture used executable SHA-256 `a792d27cb3483d3b4336766a93994a3f7c7cf89e2f381b86fbfb45498219b4fb` and fixture SHA-256 `b1e702b23874cd2de732c5d7828350a64489eed61fbcae509e875c06c8164df9`. Worker selections 1, 4, and automatic (8 effective workers) each rendered 146 presentations with zero fallback frames and zero audio underruns. All three produced identical RGBA hash `ccb4aa22cd98a8f78b785600bd503ba2da48b5757a758f53c95cf1b73485bb1e` and indexed stream hash `7f89e4571f5dd9f643d168430c457a75869a1bcbfaa3a314581b342f2266ab3d`. The PNG review shows the intended warm camera-following response, but broad dark regions remain; P2 art approval is not claimed. Outputs are under `port/build/Release/p2-lighting-profile-tuned-final-20261130/`.

The earlier preview variant used 1600 W/sr, a 0.1 m attenuation radius, and 0.8 W/m² ambient irradiance. Its capture and measurements below are retained for historical comparison only; they do not qualify the tuned candidate above.

On the `AMD Ryzen 5 3600 6-Core Processor` host (6 physical cores, 12 logical processors), that earlier Release capture used executable SHA-256 `ad9fb9b6b285abcbf0f04ba2addc0b2a7117cac06df7fcacbae176afa5643e6d` and fixture SHA-256 `b1e702b23874cd2de732c5d7828350a64489eed61fbcae509e875c06c8164df9`. Worker selections 1, 4, and automatic (8 effective workers) each rendered 146 presentations in the bounded ModPos window `0x0510..0x0525`, with zero fallback frames and zero audio underruns. The diagnostic RGBA hash was `adabac0373bcc2114c9733bbf567fc2989d0696e0ce874de9b687a73b3bfbdd1` and the indexed stream hash was `c38109c0f512f4e71a52a51c8602d0ee71b1511e8b50574539f9dbdfcf8062e5`; both matched across all three worker selections. Visual review confirms the camera-following warm surface response, while broad near-black image regions remain. Capture outputs are under `port/build/Release/p2-profile-camera-capture-final-20261130/`.

The three-repeat benchmark ran 15 processes, each recording 146 presentations from the same bounded trace. Values are medians of the three per-run nearest-rank QPC interval percentiles; ranges show the minimum and maximum per-run result. All runs had zero audio underruns and zero enhanced fallbacks. The renderer stage sums are wall-time component measurements; `material_worker_cpu_ns` is aggregate CPU time across workers and is not frame wall time.

| Worker selection | Effective workers | p50 median (ms) | p95 median (range, ms) | p99 median (range, ms) |
|---|---:|---:|---:|---:|
| 1 | 1 | 24.341 | 28.143 (27.751–30.059) | 33.934 (29.290–35.870) |
| 2 | 2 | 13.951 | 16.151 (15.336–16.398) | 18.284 (16.733–19.054) |
| 4 | 4 | 9.177 | 10.303 (9.841–11.755) | 11.603 (10.789–13.263) |
| 8 | 8 | 6.956 | 7.898 (7.708–8.337) | 9.632 (8.928–10.651) |
| automatic | 8 | 7.176 | 8.122 (7.368–8.582) | 8.847 (7.980–9.215) |

These are bounded unpaced measurements for the earlier preview variant on one host, not full-scene frame-time or endpoint-audio synchronization qualification. Four, eight, and automatic workers stayed below 16.67 ms p99 in all three measured runs; one and two workers did not. This does not establish a product frame-time tier across the demo or other CPUs. Results and raw metrics are under `port/build/Release/p2-profile-camera-benchmark-final-20261130/`; the benchmark executable SHA matches the capture hash above.

The final `filter_capture.ps1 -Repetitions 2 -OutputDirectory port/build/Release/p2-profile-exact-parity-camera-final-20261130` run passed. Both exact P2 runs retained all 474 records and matched the pinned P2 stream; both exact P5 runs retained all 222 records and matched the pinned P5 stream. The enhanced P2/P5 captures remain distinct where their rendering paths differ, as expected. This verifies the new opt-in profile has not changed either historical exact route.

The final `port/build.ps1 -Config Release -Test -TestSuite All` run rebuilt successfully and passed 202 of 205 tests with zero failures. The 104 Unit and 88 Integration tests passed. `cpu_renderer.crosscheck` and `cpu_renderer.performance` were skipped because this host did not meet their AVX2/YMM capability gate; `pal.repro` was skipped because archival OMF inputs are absent. Existing P2/P5 exact replay-window tests passed. §12.19 records full P2 lighting playback; §12.20 records bounded P5 lighting captures, full P5 playback, and an unlit control. These runs do not qualify endpoint-audible synchronization or target-CPU frame-time budgets.

At this report date, L15 remained open for P2/P5 scene-art review, camera-profile visual sign-off, repeated timing sweeps, endpoint-audible synchronization, and exact playback comparison with reproducible inputs. The per-read trace results in §12.24 subsequently establish same-run determinism for every selected P1–P8 range; historical full-scene baseline comparison and supported-CPU p95/p99 qualification remain open. P6/P7 have no 3D surface for this point-light profile; lighting there needs a separate effect-specific design.

### 12.19 L15 full P2 camera-light playback with audio (2026-11-30)

The opt-in camera-point profile was run through the live P2 scene from its
first captured ModPos `0x0402` to the P3 boundary at `0x0B3F`. The reference
application used its normal paced timer and active WASAPI audio. The run did
not use `--timeline-replay`; its recorded frame count and image hashes are
therefore expected to vary with live timing. The exact DOS and shipped exact
renderer paths were not modified.

[`p2_lighting_live_scene.ps1`](../port/tools/validate/p2_lighting_live_scene.ps1)
repeats this route and fails on an incomplete ModPos window, missing camera
profile, empty audio device, audio underrun, renderer fallback, malformed
record, or non-monotone QPC/ModPos/audio timeline. Example invocation:

```powershell
.\port\tools\validate\p2_lighting_live_scene.ps1 `
  -OutputDirectory .\port\build\Release\p2-lighting-live-run-1 `
  -Workers 4
```

Six runs used four selected/effective workers and executable SHA-256
`a792d27cb3483d3b4336766a93994a3f7c7cf89e2f381b86fbfb45498219b4fb` on the
AMD Ryzen 5 3600 host. Each reached `0x0B3F`; the captured route contained
3,521–3,528 presentations, every row had shaded samples, and no frame used
renderer fallback. The per-process route logs reported 3,410–3,418 geometry
presentations, 130–132 compatibility presentations, and zero fallback. Audio
reported 2,224,845–2,228,814 device frames and zero underruns in every run.
Captured QPC, ModPos, and audio-elapsed values were monotone. These checks
show that the tuned P2 profile can traverse the complete scene under live audio
on this host; they do not establish endpoint-audible synchronization.

Presentation intervals were calculated from adjacent `frames.csv` QPC
timestamps with nearest-rank percentiles. Values are milliseconds; each row is
one complete live-scene run:

| Run | Presentations | p50 | p95 | p99 |
|---|---:|---:|---:|---:|
| 1 | 3,525 | 14.283 | 14.396 | 16.309 |
| 2 | 3,523 | 14.283 | 14.397 | 16.265 |
| 3 | 3,523 | 14.283 | 14.401 | 16.277 |
| 4 | 3,528 | 14.283 | 14.391 | 16.410 |
| 5 | 3,521 | 14.283 | 14.397 | 16.237 |
| 6 | 3,522 | 14.284 | 14.390 | 16.386 |
| Median | — | 14.283 | 14.397 | 16.293 |

Both p95 and p99 intervals were below 16.667 ms in all six runs; p99 ranged
from 16.237 to 16.410 ms. Six samples on one CPU are a host observation, not a
supported-CPU-class qualification. Each run includes `capture-summary.json`,
timeline, raw frames, per-frame statistics, and the application log. Outputs
are under the ignored `port/build/Release/p2-lighting-live-tuned-*` directories.

The first four RGBA diagnostic frames come from the P2 entry/fade and are
mostly black; they are not representative art-review frames. The bounded
late-P2 RGBA capture in §12.18 shows the warm camera-following response on
textured surfaces, while large dark areas remain. This is a candidate tune, not
P2 visual approval. P5 has bounded visual evidence and full lighting-enabled
playback in §12.20; P5 art review, endpoint-audible synchronization,
deterministic whole-demo exact comparisons, and multi-CPU p95/p99 qualification
remain open.

For coverage across the live P2 route, the indexed recording was also converted
to PNG at the frames nearest ModPos `0x0500`, `0x0600`, `0x0700`, `0x0800`,
`0x0900`, `0x0A00`, and `0x0B3F`. The saved samples are in the ignored
`port/build/Release/p2-lighting-live-tuned-20261130/visual-samples/` directory.
They show the camera-following warm response across the animated geometry
phases and the P2 transition, with substantial black recesses and layers that
remain on legacy/unlit paths. This extends visual inspection across the P2
timeline but does not close the art-review gate.

### 12.20 L15 P5 camera-light profile and deterministic replay (2026-11-30)

The P5 entry now has its own opt-in `--lighting-profile=p5-camera-light-preview`
in the enhanced reference renderer. It uses the shared VR-world position and
smooth-normal adapter, stable object/primitive identifiers, and the scene
frame ID as the geometry revision for the animated torus. Materials apply to
texture slots 1–3; slot 0's specialized water and slots 4 onward remain
unlit. The camera point light is omnidirectional because the camera contract
has no orientation basis, follows the camera position each frame, and disables
shadow queries for the camera-coincident visibility path. The preview values
are 0.25 W/sr warm point intensity, 0.8 W/m² cool ambient irradiance, 96 m
smooth range, 1 m attenuation radius, roughness 0.76, and IOR 1.5. ACES fitted
tone mapping and exposure scale 1 remain. The profile preserves P5's scheduled
torus, mirror bake, water, ripple, and palette passes. It is disabled by
default; exact renderer and shipped DOS paths are unchanged.

`p2_lighting_profile_capture.ps1 -Scene P5` used the checked-in P5 timeline
fixture (SHA-256
`506151e4b90de3dac3bb28895f70cecea512000b62a19fba3de57e6e1ac0eb9e`) and
Release executable SHA-256
`aee585d596c8b8a476ed6068815604b60f0d21476040a93018c9db381c67b231`. Worker
selections 1, 4, and automatic (8 effective workers) each rendered 222
presentations with zero lighting fallbacks and zero audio underruns. Four
captured CPU RGBA frames had the same SHA-256
`fd5200e7955e80cc11359ade1e2b21ba1cd9186e7fb6dbd8790d1024596e5833`, and the
indexed presentation stream had SHA-256
`a84c146c4ad7f45ea4d81a9226e922d836689a2bea8d1f92f61df6545481d1c4` across
all three selections. The CPU RGBA capture is taken before D3D upload; the
available D3D readback on this host returned a solid-white image even for the
exact renderer and is not used as visual evidence. Inspected CPU frames show
the red wall, blue water/surface, and torus with visible contrast. This is a
bounded visual check, not P5 art approval. Capture outputs are under
`port/build/p5-camera-light-capture-20261130-213130/`.

The P5 bounded replay benchmark used four workers, two repetitions, and 222
presentations per run on an AMD Ryzen 5 3600 (6 physical cores, 12 logical
processors). The median of repetition percentiles was p50 9.783 ms, p95
12.001 ms, and p99 15.351 ms; individual-run p95 values were 11.465 and
12.536 ms, and p99 values were 14.893 and 15.809 ms. Both runs had zero audio
underruns. These short unpaced replay timings cover only the bounded profile
window and do not establish full-scene frame pacing or target-CPU-class
qualification. Results are under
`port/build/p5-camera-light-benchmark-20261130/`.

[`p2_lighting_live_scene.ps1`](../port/tools/validate/p2_lighting_live_scene.ps1)
now supports the complete P5 profile route and a matched unlit enhanced-renderer
control through `-DisableLighting`. The P5 camera-light run used the same
Release executable SHA-256
`aee585d596c8b8a476ed6068815604b60f0d21476040a93018c9db381c67b231`, four workers, normal frame
pacing, WASAPI audio, linear color, RGBA output, bilinear filtering, and the
full ModPos window `0x1400..0x1B3F`. It recorded 3,406 presentations, 7,816
geometry presentations, 4,488 compatibility presentations, zero renderer
fallbacks, 7,758,513 audio device frames, zero underruns, and 8,957 audio
markers. Its frame, QPC, ModPos, and audio timeline checks passed. The run
summary is under
`port/build/Release/p5-camera-light-live-run2-20261130/`.

The matched unlit P5 control also reached `0x1B3F` with 3,406 presentations,
zero renderer fallbacks, and zero audio underruns. Its summary is under
`port/build/Release/p5-enhanced-unlit-live-baseline-20261130/`. Presentation
intervals were p50 14.283 ms, p95 14.410 ms, and p99 42.928 ms with lighting;
the unlit control measured p50 14.282 ms, p95 14.465 ms, and p99 42.926 ms.
Intervals exceeded 16.667 ms on 122/3,405 lit samples and 117/3,405 control
samples. The maximum interval was 66.632 ms lit and 58.916 ms unlit. These
single full-scene runs show comparable p50/p95/p99 on this host and no audio
underruns; they do not prove the light has zero cost or qualify the frame-time
budget. The high p99 tail also occurs with lighting disabled, so its cause
remains an open scene/playback or host-pacing investigation.

P2 was recaptured with the generalized profile and CPU RGBA capture path using
the same Release executable SHA-256
`aee585d596c8b8a476ed6068815604b60f0d21476040a93018c9db381c67b231` and P2
fixture SHA-256
`b1e702b23874cd2de732c5d7828350a64489eed61fbcae509e875c06c8164df9`. Worker
selections 1, 4, and automatic each rendered 146 presentations with no
fallback or audio underrun and identical four-frame CPU RGBA hash
`456a9f340851848a192b23188772be7e4e4a41ebecf6d4e772dbbc3de42723f4` and
indexed-stream hash
`7f89e4571f5dd9f643d168430c457a75869a1bcbfaa3a314581b342f2266ab3d`; its
tuned P2 radiometry is unchanged. Output is under
`port/build/p2-camera-light-capture-20261130-213204/`. Its two-repeat,
four-worker bounded benchmark measured median p50 8.988 ms, p95 10.627 ms,
and p99 12.172 ms. These measurements also are not a full-scene or cross-CPU
qualification.

Final `port/build.ps1 -Config Release -Test` passed all 104 Unit tests; the
AVX2-only `cpu_renderer.crosscheck` skipped at its capability gate. The final
`port/build.ps1 -Config Release -Test -TestSuite All` run passed 202 of 205
tests with zero failures: all 104 Unit and 88 Integration tests passed.
`cpu_renderer.crosscheck` and `cpu_renderer.performance` skipped at the AVX2
capability gate, and `pal.repro` skipped because archival OMF inputs are
absent. The two-repeat `filter_capture.ps1` exact-parity run passed for P2
(474 records) and P5 (222 records); both exact streams matched their pinned
goldens, and repeated enhanced and coverage4 captures were stable. The P2/P5
camera-light captures and these test runs establish an implementation
milestone, not completion of all L15 gates. P2/P5 art review, endpoint-audible
synchronization, deterministic full-run exact comparisons, and p95/p99
qualification on supported CPU classes remain open. P5 full-scene p99 exceeded
16.667 ms with lighting and with the matched unlit control, so that target is
not qualified on this host.

### 12.21 L15 unified camera-source preview profile and short scene captures (2026-12-01)

The enhanced renderer now accepts one `--lighting-profile=camera-source-preview`
selection for all six 3D scenes. P2/P5 dispatch through their existing
scene-tuned world-space adapters. P1/P3/P4/P8 attach camera-space positions,
flat geometric normals facing the camera, and UVs to the existing clipped,
depth-tested raster path. Their preview scale is 1,000 source units per meter;
profile inputs at the time used 4 W/sr point intensity, 2 W/m² ambient
irradiance, a smooth range equal to the camera far plane (262.144 m with the
current depth policy), 1 m source radius, dielectric roughness 0.76, IOR 1.5,
linear HDR, and ACES
fitted output. These are art-directed inputs, since the archive has no metric
calibration or authored radiometry. Point sources are omnidirectional because
the frame contract carries no camera orientation. Opaque camera-source shadow
queries are disabled as redundant with camera visibility. P6/P7 remain indexed
effects without mesh surfaces. The profile does not change the exact renderer.
It was opt-in when the captures in this section were produced; it is now the
default for the enhanced renderer, with `disabled` as an explicit unlit
override. The current two-sided normal policy and world-scale P2/P5 profile
values are recorded in §12.25.

`enhanced_renderer.unit` validates camera-source activation and perspective
lighting for both V1 integer and V2 double camera triangle inputs, checks the
P1/P3/P4/P8 profile builders, and verifies that the shared profile dispatches
P2/P5 through their camera-following world adapters. The complete Release
`build.ps1 -Config Release -Test -TestSuite All` run passed 202 of 205 tests
with zero failures: all 104 Unit and 88 Integration tests passed. The three
skips were `cpu_renderer.crosscheck` and `cpu_renderer.performance` because
the host did not meet their AVX2/YMM gate, and `pal.repro` because archival OMF
inputs are absent. The suite also passed the enhanced P1/P3/P4/P8 scene smokes,
all eight exact assembly scene smokes, and exact opt-out. These confirm the
existing route and regression tests; they are not full camera-light playback.

Four short live captures used the Release `VOODKA_REFERENCE.exe` SHA-256
`3a3c7c7aa61cb90c1f5cff5b7573da1ece3e3a91593760916cc76af9d11efa92`, four
workers, scale 1, depth on, RGBA output, linear color, and a 4-second
auto-close. Each capture included the scene's existing audio playback but did
not record a replayable synchronized input trace. For each scene, an unlit
RGBA control used the same worker, scale, depth, and auto-close settings with
display color space. Both runs had zero renderer fallback. The selected CPU
RGBA diagnostic images were converted and inspected. P4 and P8 forms are
legible under the current values, P3 is high-key, and P1 remains low-key because
its source textures are dark. This is a bounded visual check, not scene-art
approval. The retained per-scene image and CSV artifacts are under
`port/build/camera-source-p{1,3,4,8}-lit-strong/`; the CPU RGBA stream
SHA-256s are P1 `3bf0766a22c8d036247bef94cd6a64ac13212253765033edc448979024fc3c2f`,
P3 `39bb15d15bdb8bf937ad44c7206d5098a6bdd9d9d0277ee50a82bb4d7f07acb6`,
P4 `0d887552d8219a9f5aec033a82fab3ecfb8c8290eef241e64a845920597a1774`,
and P8 `ebb665dbe71dbb2186c9683d08c9ee810a058b61d4bc7a55f536b7f87d105c56`.

The same generic selection also completed short P2 and P5 runtime captures:
P2 recorded 285 presentations through ModPos `0x0538`, and P5 recorded 238
through `0x1625`; both had geometry submissions and zero fallback. This
exercises the unified CLI dispatch into the existing world adapters, not the
full lighting playback gates already recorded in §§12.19–12.20.

| Scene | Lit presentations | Maximum prepared triangles | Maximum fallbacks | Lit p50/p95/p99 interval (ms) | Unlit p50/p95/p99 interval (ms) |
|---|---:|---:|---:|---:|---:|
| P1 | 278 | 587 | 0 | 14.215 / 15.160 / 15.523 | 14.267 / 14.762 / 15.072 |
| P3 | 246 | 1,020 | 0 | 14.281 / 14.387 / 14.501 | 14.284 / 14.397 / 27.146 |
| P4 | 233 | 1,024 | 0 | 14.285 / 14.481 / 28.669 | 14.287 / 14.369 / 70.077 |
| P8 | 245 | 1,020 | 0 | 14.275 / 14.385 / 57.175 | 14.282 / 14.396 / 70.013 |

Intervals are measured between recorded QPC presentation timestamps on one
AMD Ryzen 5 3600 host. These are one-run distributions; P4/P8 p99 and all
maximum intervals contain large scheduler/presentation outliers, and the
control captures show similarly unstable tails. The p50 values are close to
the host's roughly 14.3 ms retrace interval. They do not isolate shader CPU
cost or establish a frame-time improvement. No performance claim is made.

Full live camera-source playback for P1-P5 and the paired P8 exact-control
comparison are recorded in §12.22. Same-run exact event replay across all
selected P1-P8 scene ranges is recorded in §12.24. L15 remains open for P2/P5
art review, per-scene visual approval and any resulting tuning, comparison of
the event captures against historical full-scene baselines, P8 comparison
against a historical baseline captured with compatible audio inputs, repeated
timing runs, endpoint-audible synchronization, and p95/p99 qualification on
supported CPU classes. Neither the short captures nor the full Release suite
satisfy those gates.

### 12.22 L15 full live camera-source playback validation (2026-12-01)

The full-scene live harness is
`port/tools/validate/camera_source_live_scene.ps1`. It accepts P1, P2, P3,
P4, P5, and P8, selects the unified `camera-source-preview` profile, records
the indexed stream and per-presentation statistics, captures the synchronized
audio timeline, and reads back the four terminal CPU RGBA frames. Example:

```powershell
.\port\tools\validate\camera_source_live_scene.ps1 `
  -Scene P5 `
  -OutputDirectory .\port\build\lighting-camera-source-live\P5 `
  -Workers 4
```

For a P8 playback paired with the current exact Reference control, add
`-CompareExactControl`:

```powershell
.\port\tools\validate\camera_source_live_scene.ps1 `
  -Scene P8 `
  -OutputDirectory .\port\build\lighting-camera-source-live\P8 `
  -Workers 4 `
  -CompareExactControl
```

P1-P5 used Release `VOODKA_REFERENCE.exe`
`57f77f588910d9a7003ad81d2d7a71ee02ce258a02f41241b3c42505aa91c2e5`. After
making the camera-space emitter origin explicit, the paired P8 control and
profile used Release executable
`7b4194d2e5e02e95773d421b23e646e04627a54cadf0a7e7eb5cf1a9ae908227`. All
runs used an AMD Ryzen 5 3600 (6 cores, 12 logical processors), four workers,
scale 1, depth on, bilinear filtering, linear color, RGBA output, live-paced
playback, and WASAPI audio. The captures and `capture-summary.json` files are in the ignored
`port/build/lighting-camera-source-live-20261201/` tree.

The validator counts a renderer frame only when the metadata's renderer frame
ID advances. Compatibility presentations can repeat the last enhanced stats;
counting every nonzero row would overstate lit frames and active worker use.
All listed captures had no frame-ID gaps, every new renderer frame reported
shaded samples, all new frames used four workers, and both fallback counters
were zero. Route counters below come from process shutdown logs and include
presentations outside the recorded ModPos window, so they are not required to
sum to the filtered presentation count. QPC intervals cover the live
presentation stream and do not isolate renderer CPU time.

| Scene | Recorded ModPos (pinned range) | Presentations / new lit renderer frames | Process geometry / compatibility routes | Audio device frames / underruns | QPC interval p50 / p95 / p99 (ms) |
|---|---|---:|---:|---:|---:|
| P1 | `0x0011..0x0400` (`0x0010..0x0400`) | 1,906 / 1,452 | 1,452 / 454 | 1,155,861 / 0 | 14.210 / 15.052 / 15.458 |
| P2 | `0x0402..0x0B3F` (`0x0400..0x0B3F`) | 3,524 / 3,392 | 3,412 / 132 | 2,226,168 / 0 | 14.282 / 14.379 / 16.514 |
| P3 | `0x0C02..0x0D3E` (`0x0C00..0x0D3E`) | 943 / 788 | 792 / 155 | 569,331 / 0 | 14.272 / 14.398 / 14.468 |
| P4 | `0x0E02..0x133E` (`0x0E00..0x133E`) | 2,577 / 1,756 | 1,772 / 822 | 1,670,067 / 0 | 14.283 / 14.376 / 14.426 |
| P5 | `0x1402..0x1B3F` (`0x1400..0x1B3F`) | 3,416 / 2,624 | 2,624 / 825 | 2,244,690 / 0 | 14.281 / 14.413 / 42.926 |
| P8 | `0x2102..0x2706` (`0x2100..0x2708`) | 2,710 / 2,631 | 2,646 / 81 | 1,712,844 / 0 | 14.281 / 14.371 / 14.427 |

P1-P5 reached their pinned last presentation ModPos. P1 began one row after
the pinned entry; the other starts shown above were two rows after entry. The
P8 presentation metadata stopped at `0x2706`, two rows short of the pinned
`0x2708` sample, while its audio timeline ended at `0x2709`. To determine
whether the shortfall came from camera lighting or the current Reference
playback path, the validator was extended with `-CompareExactControl` and run
again on the same host using the rebuilt executable. Both current exact and
camera-source runs presented the same ModPos range (`0x2102..0x2706`) and
their audio timelines ended at `0x2709`; the exact control had 1,711,962
device frames and the profile run had 1,712,844, with zero underruns in each.
The profile produced 2,631 new lit renderer frames, four workers, no frame-ID
gaps, and zero fallback. Its p99 presentation interval was 14.427 ms in this
single run. The validator accepts this as matched current-Reference endpoint
behavior and keeps the historical baseline-completion field false. The pinned P8 baseline was recorded with
libxmp audio, whereas current Reference exact mode uses the project-owned MOD
tracker; therefore this control does not explain or close the historical
two-row difference, and exact production parity remains open. It also does
not establish endpoint-audible synchronization.

The P8 mid-scene checkpoint independently reached `0x2400` with 1,322 new
lit renderer frames, four workers, no frame-ID gaps, and zero fallback. Its
terminal CPU RGBA images show the cave, torus, and animated object. The P5
terminal images show the torus and legacy gear overlay. P1, P2, P3, and P4
terminal images were also visually inspected. These are bounded image checks,
not scene-art approvals; the P8 final tail itself is a black end-card with the
VOODKA logo.

The first P1 full run exposed an output integration gap: PBR RGBA intentionally
differs from the indexed legacy frame, while the general enhanced presenter
guard requires indexed equality. `preparePresentFrame` now has a narrow route
for a ready P1/P3/P4/P8 camera-geometry lighting frame: it validates RGBA
storage and input bounds, composites pending legacy sprites, and presents the
PBR image. Water handling remains earlier in the route, and all other enhanced
paths retain the indexed equality guard. The exact renderer is untouched. A
unit fixture supplies a deliberately different indexed frame and verifies the
camera-source path returns the geometry route and readable RGBA output.

The CPU RGBA tail readback hashes identify the reviewed outputs:

| Scene | `frame_cpu_rgba.raw` SHA-256 |
|---|---|
| P1 | `b7c2e5d5be8792ee6a81d2cddaf507914c0b2c104c63f99269333f00b43e9027` |
| P2 | `379cca68e9e6d284d7d4d1299b444744fac40708d550cbb4d29b4f2ff9973c8a` |
| P3 | `d663433153443e6c81e40a7febed0844fb589c6b7f9f922d0824a6895c616ed9` |
| P4 | `8f5016b7c2a46b922897944ba66ac66e2b0c5aebf87a4dd65ad5f6ce25b5b8f8` |
| P5 | `6353e8aa544d36dd5a99480c0528c8865f202c9f996067a8176c9de6902f235c` |
| P8 | `08df81eef79f4300cc23bb07762184c44b114c0ef76e7c435cfb609838820d7e` |

`build.ps1 -Config Release -Test -TestSuite All` rebuilt and passed 202 of
205 tests with zero failures. The 104 Unit and 88 Integration tests passed.
`cpu_renderer.crosscheck` and `cpu_renderer.performance` skipped because this
host did not meet the AVX2/YMM gate; `pal.repro` skipped because archival OMF
inputs are absent. `enhanced_renderer.unit`, all enhanced and exact scene
smokes, exact opt-out, and `enhanced_renderer.performance` passed. The full
suite does not close P8's historical pinned-baseline difference, art review,
endpoint-audible synchronization, repeated timing, or CPU-class qualification
gates. After the explicit camera-origin assignment was added, the Release
build and Unit suite passed all 104 tests, including `enhanced_renderer.unit`;
the camera-source P8 exact-control/profile validation also passed with zero
audio underruns and no renderer fallback.

### 12.23 L15 camera-source profile default selection (2026-12-01)

Per explicit user direction, selecting the enhanced renderer now activates the
unified `camera-source-preview` profile unless another `--lighting-profile`
is supplied. `--lighting-profile=disabled` selects the prior unlit enhanced
behavior. The active profile already places its point emitter at camera origin
for camera-space meshes and at the current camera coordinates for P2/P5 world
geometry. Its ambient term remains fill; P6/P7 remain indexed effects. The
classic startup path, `--renderer=exact`, and shipped `VOODKA.exe` are
unchanged. This is an explicit exception to the architecture's review-before-
promotion preference; the profile remains art-directed and scene visual
approval is still open.

Release build and Unit validation used
`rtk proxy pwsh -NoProfile -File .\port\build.ps1 -Config Release -Test`:
104 tests passed, zero failed, and `cpu_renderer.crosscheck` skipped because
the host did not meet its AVX2/YMM gate. Two six-second P1 live smoke runs
verified the defaults. Without a lighting option, the log selected
`camera-source-preview`, linear color, RGBA output, and produced 317 recorded
presentation rows. With `--lighting-profile=disabled`, no lighting profile
was logged, color remained display RGB, indexed output was selected, and 296
presentation rows were recorded. Both processes exited successfully. These
short captures verify option dispatch and output mode only; row counts are not
performance measurements. Existing visual findings and the remaining L15
quality, synchronization, replay, and CPU-class gates above still apply.

### 12.24 L15 exact full-scene ModPos read capture and replay (2026-12-01)

The Reference executable can optionally record or replay every `getModPos()`
read in addition to the existing per-presentation timeline. This addresses
scenes that query ModPos multiple times inside a frame. The trace is bounded
to 1,000,000 reads, reserves its vector before playback, and performs no file
I/O while scenes read ModPos. The Reference-only options are
`--timeline-modpos-reads <path>` for capture and
`--timeline-replay-modpos-reads <path>` for replay; the latter requires
`--timeline-replay`. `reference_modpos_read_replay.ps1` exercises a full scene
capture followed by unpaced exact replay, checking trace consumption, row
hashes, palettes, and the complete raw frame stream. Captures, traces, and
replay summaries remain under the ignored
`port/build/modpos-event-replay-p1/` through `port/build/modpos-event-replay-p8/`
directories.

Release `VOODKA_REFERENCE.exe` SHA-256
`92afb801893de88332dd5eede6b2f6a9cadfc4557333b5e4c943ca741b115a06` passed
same-run capture/replay checks for all eight selected scene ranges:

| Scene | Presented ModPos | ModPos reads | Presentations | Hash mismatches | Capture/replay raw SHA-256 |
|---|---|---:|---:|---:|---|
| P1 | `0x0011..0x0400` | 5,051 | 1,905 | 0 | `edd3104f75268a547b219f121853eafd0ea657bd069baf860a5d039ab561e80c` |
| P2 | `0x0402..0x0B3F` | 10,479 | 3,513 | 0 | `130e7e01bbcc2323b3de12ac55740efca95511327127c47df70ce9b5e1283636` |
| P3 | `0x0C02..0x0D3F` | 2,492 | 930 | 0 | `d785768334c3947c8dff7bed890fb7229ec3942e497e285010477eadb457e116` |
| P4 | `0x0E02..0x133E` | 5,276 | 2,559 | 0 | `31f42e80f2bb58ae86ff7f629f629ea85a07f564ebeb02a6cc4e919093e42ce0` |
| P5 | `0x1402..0x1B3F` | 7,406 | 3,422 | 0 | `796fad85fe17db5728cfaf00bdddd243e1734d5acc5057ac02e170b1b16d49f5` |
| P6 | `0x1C02..0x1C3D` | 957 | 445 | 0 | `3136ae34ea0be5b2acf8ece5d806ab19239e094cde062f9c0fa149ad55af566e` |
| P7 | `0x1D02..0x203E` | 3,578 | 1,766 | 0 | `03d7ddc9e137a8f18a681142a6d4d2e99dd00a30074663877f34de3bdfe4e8cf` |
| P8 | `0x2102..0x2706` | 5,424 | 2,693 | 0 | `23633332017990058129ebfedf7b84fed9145fc485490157bf1beaefd40ea857` |

All eight runs consumed every recorded event with zero overruns. Every
per-presentation image and palette hash matched, and capture/replay raw-stream
SHA-256 values were identical. P8 still ends two presentation rows before the historical
`0x2708` pin. These are exact same-run reproducibility results, not historical
baseline comparisons, endpoint-audible synchronization, or performance
measurements. The Release Unit suite had 104 passes, zero failures, and one
skip (`cpu_renderer.crosscheck`, host AVX2/YMM gate); the new
`demo.timeline_modpos_read_trace` self-test passed. Same-run exact replay now
covers P1–P8; historical-baseline comparison, audio endpoint qualification,
scene-art review, and target-class performance gates remain open.

### 12.25 L15 camera-source default, two-sided shading, and world-scale tuning (2026-12-01)

The enhanced renderer's default `camera-source-preview` now uses the camera as
the point-light position for P1/P3/P4/P8 camera-space meshes and for P2/P5
world-space meshes. The camera API has no orientation vector, so all six
emitters remain omnidirectional. P6/P7 have no mesh surface for this profile.
The classic renderer, shipped `VOODKA.exe`, and `--renderer=exact` are
unchanged. The `disabled` profile preserves unlit enhanced rendering.

The world-space profile values are deliberately scene-specific. P2 uses a warm
4 W/sr point source; P5 uses 8,388,608 W/sr because its world-space distances
are much larger under the 16-source-units-per-meter conversion. Both use 2 W/m²
cool ambient fill, a 1 m attenuation radius, and a smooth range equal to the
camera far plane (16,384 m for the current VR-world depth policy). The
camera-space P1/P3/P4/P8 profiles use 4 W/sr, 2 W/m² ambient, a 1 m source
radius, and a smooth range equal to their camera far plane (262.144 m with the
current depth policy). Inverse-square attenuation remains active. These values
are art-directed preview settings, not recovered scene radiometry. A P2 trial
with the P5 intensity was visibly overexposed and was rejected; the final P2
image remains restrained. P5's 8,388,608 W/sr candidate changed 24,029 of
64,000 pixels in a matched checkpoint against the 1,048,576 W/sr trial, with
all changed pixels brighter and a mean luma increase of 0.0132. The P5 image
still has broad dark regions and is not approved scene art.

`evaluateLightingRadiance` now face-forwards interpolated normals for
`CULL_NONE` materials when they point away from the view. The corrected normal
feeds normal-map evaluation, AO, BRDF evaluation, and shadow bias. One-sided
materials keep authored orientation. This follows the documented two-sided
material rule and ensures a camera-coincident point source and view use the
same visible hemisphere. `enhanced_renderer_scene_depth_selftest` reverses a
world surface's smooth normal, verifies its captured input is unchanged, and
compares the two-sided lit result with the scalar GGX oracle. The profile tests
also verify that world-space source ranges match the camera far plane.

Release Unit validation rebuilt all targets and ran 105 tests: 104 passed,
zero failed, and `cpu_renderer.crosscheck` skipped on the host's AVX2/YMM
capability gate. The P2 and P5 bounded replay captures each matched across
worker selections 1, 4, and automatic (8 effective workers). Every run had
zero fallback frames and zero audio underruns:

| Scene | Presents per worker choice | RGBA capture SHA-256 | Indexed stream SHA-256 |
|---|---:|---|---|
| P2 | 146 | `7165b0852d8bf3af72757daa35caf9be6cfa4a3c255cc9813ebcf724d1a90272` | `c7ef1e13b99de1f8d85471f18c6a61ba3b5a68649a267ec4443517109cbcb67a` |
| P5 | 222 | `92a994d515c94d1ee50d4f719350691d39958692c86b915a8d96a3cd19c86b7a` | `464891317a68c96583fdc33092eb09dad7b2df7dfa566ec743e6e5cf1ff3f0d3` |

Both scenes used Release executable SHA-256
`cbb06d1a9344bb430259f98c4f3dc846068e7632428c4cf532608b70a9fff7cc`; fixture
SHA-256 values were `b1e702b23874cd2de732c5d7828350a64489eed61fbcae509e875c06c8164df9`
for P2 and `506151e4b90de3dac3bb28895f70cecea512000b62a19fba3de57e6e1ac0eb9e`
for P5. Captures are under
`port/build/p2-camera-light-matrix-20261201/` and
`port/build/p5-camera-light-matrix-20261201/`.

Three-repeat bounded unpaced replay benchmarks used four workers on an
`AMD Ryzen 5 3600 6-Core Processor` (6 physical cores, 12 logical). QPC
intervals, renderer stage sums, and aggregate material-worker CPU times are
reported separately; the last is not frame wall time.

| Scene | Presentations per run | QPC p50/p95/p99 median (ms) | Renderer stage sum p50/p95/p99 median (ms) | Max audio underruns |
|---|---:|---:|---:|---:|
| P2 | 146 | 10.994 / 12.233 / 15.306 | 9.7108 / 11.0544 / 12.3638 | 0 |
| P5 | 222 | 12.756 / 15.741 / 16.598 | 11.3131 / 14.3565 / 15.1295 | 0 |

Full live-paced P2 and P5 profile runs were compared with same-host exact
controls. P2 reached `0x0B3F` in both presentation and audio timelines with
3,397 lit frames, zero frame-ID gaps, zero fallbacks, and zero underruns. The
exact and lit runs had the same terminal ModPos; their device-frame counts
differed by 1,323. P2 full-run presentation p50/p95/p99 were 14.278/14.388/
14.836 ms in this single run. P5 reached `0x1B3F` in both timelines with 2,623
lit frames, zero frame-ID gaps, zero fallbacks, zero underruns, and matching
exact-control terminal ModPos and 2,245,131 audio device frames. P5 full-run
p50/p95/p99 were 14.282/14.759/42.920 ms; the p99 outlier makes repeated
full-scene frame-pacing validation necessary. Neither single-run endpoint
comparison proves endpoint-audible synchronization. Full-run captures are
under `port/build/p2-camera-source-live-final-20261201/` and
`port/build/p5-camera-source-live-final-20261201/`.

The post-normal P1/P3/P4/P8 full-playback checks are recorded in §12.26. P8
matches the same-host exact Reference endpoint but remains two presentations
short of the historical pinned endpoint. L15 remains open for scene-art
approval, repeated full-run timing, additional CPU classes, historical
full-scene baseline comparison, and endpoint-audible synchronization.

### 12.26 L15 post-normal P1/P3/P4/P8 full-playback validation (2026-12-01)

After the `CULL_NONE` normal face-forwarding change in §12.25, the unified
camera-source profile was run again through P1, P3, P4, and P8 with live pacing
and WASAPI audio. These runs used Release executable SHA-256
`cbb06d1a9344bb430259f98c4f3dc846068e7632428c4cf532608b70a9fff7cc`, four
workers, scale 1, depth enabled, bilinear filtering, linear color, and RGBA
output on an AMD Ryzen 5 3600 (6 cores, 12 logical processors). The captures
are under
`port/build/lighting-camera-source-post-normal-20261201/{P1,P3,P4-rerun,P8}/`.

| Scene | Presentation ModPos | Presentations / lit frames | Audio device frames / underruns | QPC p50 / p95 / p99 (ms) | CPU RGBA tail SHA-256 |
|---|---|---:|---:|---:|---|
| P1 | `0x0010..0x0400` | 1,907 / 1,453 | 1,157,184 / 0 | 14.207 / 14.905 / 15.349 | `ae1b95c2eda4ebf66acccc6c188607818bd71cfdb519b2a642b0a75704e981a5` |
| P3 | `0x0C02..0x0D3E` | 943 / 790 | 569,772 / 0 | 14.273 / 14.398 / 14.448 | `95785f06dd2fef7f7288fa4dab55ed013eefd63a68f81552aafb891c96109cb0` |
| P4 | `0x0E02..0x133E` | 2,575 / 1,755 | 1,670,508 / 0 | 14.282 / 14.381 / 15.453 | `8f5016b7c2a46b922897944ba66ac66e2b0c5aebf87a4dd65ad5f6ce25b5b8f8` |
| P8 | `0x2102..0x2706` | 2,707 / 2,628 | 1,711,962 / 0 | 14.281 / 14.370 / 14.415 | `08df81eef79f4300cc23bb07762184c44b114c0ef76e7c435cfb609838820d7e` |

Every renderer frame shaded samples, used four workers, and completed without
frame-ID gaps, zero-shading frames, or renderer fallback. P1, P3, and P4
reached their pinned presentation endpoints, and each audio timeline reached
the corresponding terminal ModPos. The P8 camera-source and same-host exact
control had matching presentation metadata through `0x2706`; both audio
timelines reached `0x2709`, both produced 1,711,962 device frames, and both
reported zero underruns. This is a current-Reference comparison only; the
profile remains two presentation rows short of the historical pinned `0x2708`
endpoint, whose capture used a different audio backend.

The first P4 attempt completed playback but the validator rejected equal
`qpc_us` values at timeline rows 3 and 4. The trace stores QPC at integer
microsecond precision, so distinct high-resolution timestamps can quantize to
the same value. The validator now rejects timestamp regressions, accepts equal
quantized values, excludes unresolved equal-timestamp presentation intervals
from percentile samples, and reports their count. A corrected P4 rerun passed;
its presentation metadata had no below-resolution intervals. The original P4
timeline contained one equal-microsecond pair and no regression, confirming a
validator precision issue rather than a playback clock reversal.

Inspection of the CPU RGBA tail images showed the dark textured P1 scene, the
high-key P3 tunnel, P4's rendered face interleaved with white transition
frames, and the P8 end card. These captures confirm image production and
scene-specific output, not final scene-art approval. Repeated timing sweeps,
cross-CPU qualification, endpoint-audible synchronization, and historical
full-scene baseline comparison remain open.

### 12.27 L15 repeated P5 timing and exact-route attribution (2026-12-01)

To investigate the 42.920 ms P5 full-playback p99 in §12.25, three additional
live camera-source runs used the same Release executable, Ryzen 5 3600, and
four-worker configuration. All three reached presentation and audio ModPos
`0x1B3F`; each reported 2,623 lit renderer frames, four effective workers,
zero renderer fallbacks, zero frame-ID gaps, zero zero-shading frames, and zero
audio underruns.

| Run | Overall presentation p50 / p95 / p99 (ms) | Consecutive new-renderer-frame p99 (ms) | Intervals >=30 ms: compatibility / new renderer |
|---|---:|---:|---:|
| 1 | 14.283 / 14.713 / 42.921 | 15.111 | 111 / 1 |
| 2 | 14.280 / 15.285 / 42.926 | 16.960 | 111 / 2 |
| 3 | 14.282 / 14.845 / 42.925 | 15.355 | 111 / 1 |

The 111 repeated long intervals in each run landed on compatibility
presentations with no new enhanced renderer frame, zero prepared primitives,
and zero raster/resolve work. One or two other long intervals per run include
the first new-renderer event after scene startup and, in run 2, one isolated
new-renderer interval. The consecutive new-renderer-frame p99 excludes the
common compatibility cadence and remained 15.111–16.960 ms. The full-scene
presentation p99 still misses a 16.667 ms target and remains unqualified.

A same-host paired exact-control run reproduced the same pattern. Exact mode
had 3,417 presentations with p50/p95/p99 of 14.281/14.397/42.917 ms and 112
intervals at or above 30 ms. Its camera-source pair had 3,416 presentations,
p50/p95/p99 of 14.284/14.493/42.915 ms, and 112 intervals at or above 30 ms;
111 of these were compatibility presentations. The exact and lit runs matched
their presentation ModPos endpoints at `0x1B3F` and audio timeline endpoint at
`0x1B3F`; each reported zero underruns. Device-frame totals were 2,245,572 for
exact and 2,245,131 for camera-source, so endpoint-audible synchronization is
not inferred. This supports that the repeated 42.9 ms scene-wide tail is not
specific to camera-source shading; the exact renderer remains unchanged.

The three repeat captures and the paired exact-control capture are under
`port/build/p5-camera-source-repeat-post-normal-20261201/`. All used Release
executable SHA-256
`cbb06d1a9344bb430259f98c4f3dc846068e7632428c4cf532608b70a9fff7cc`. The
results separate the lit geometry cadence from the compatibility presentation
tail but do not close repeated target-class timing qualification, frame pacing
for compatibility routes, or scene-art approval.

### 12.28 L15 co-aligned camera-light shading optimization (2026-12-01)

The enhanced renderer's default `camera-source-preview` keeps the dynamic point
source at the current camera position for P2/P5 and at the camera origin for
camera-space P1/P3/P4/P8. For an opaque receiver with the point source exactly
at the camera, the light and view directions are the same. The raster lighting
kernel now detects that exact co-location once while preparing the frame,
normalizes the shared direction once while also obtaining its distance, and
uses the identities `L = V = H`, `N dot L = N dot V`, and `V dot H = 1` in a
specialized prepared GGX evaluation. Other light types and non-coincident
point/spot lights continue through the general BRDF path. This preserves the
camera-source lighting model; it does not change the exact DOS renderer.

The specialization was compared against the scalar GGX oracle over 648
co-aligned material/normal/direction cases. Maximum absolute RGB error was
`4.32599495e-07`, below the existing `1e-6` tolerance. The Release build and
Unit suite completed with 104 passing tests, zero failures, and the expected
`cpu_renderer.crosscheck` skip because this host does not expose AVX2/YMM.

Three full live P2 runs used the camera-source profile, four workers, and an
AMD Ryzen 5 3600 (6 cores, 12 logical processors). All reached presentation
and audio ModPos `0x0B3F`, reported zero fallbacks, renderer-frame gaps,
zero-shading frames, or audio underruns. Per-frame `raster_wall_ns` P99 was:

| Run | Before specialization (ms) | After specialization (ms) |
|---|---:|---:|
| 1 | 20.648 | 19.390 |
| 2 | 20.738 | 19.730 |
| 3 | 20.650 | 19.114 |
| Median | 20.650 | 19.390 |

The median raster-stage P99 reduction is 6.1%. At the repeatedly expensive
P2 timeline positions `0x0704` and `0x0730`, the median per-frame raster P99
fell from 20.818 to 19.533 ms and from 21.055 to 19.659 ms, respectively.
The full presentation P99 did not show a corresponding end-to-end improvement:
the three before runs were 14.836, 19.066, and 15.982 ms; the three after runs
were 16.135, 21.977, and 16.020 ms. Therefore this is recorded as a measured
raster-stage improvement only; P2 full-scene frame pacing remains unqualified
against 16.667 ms.

The before captures are under
`port/build/p2-camera-source-live-final-20261201/` and
`port/build/p2-camera-source-repeat-post-normal-20261201/`. The after captures
are under `port/build/p2-camera-coincident-optimization-20261201/`. The Release
executable SHA-256 changed from
`cbb06d1a9344bb430259f98c4f3dc846068e7632428c4cf532608b70a9fff7cc` to
`159f2bb7564a7248c9d4fdc43ba03ab405a041bbb05b4a8b7e0d499d408e16eb`. Other
CPU classes, more scene content, visual art approval, and endpoint-audible
synchronization remain open.

### 12.29 L15 P2/P5 worker-scaling playback at eight workers (2026-12-01)

The enhanced renderer caps automatic worker selection at eight. To measure
scene-level worker scaling for the unified camera-source profile, full paced
P2 and P5 playback was captured on the AMD Ryzen 5 3600 (6 cores, 12 logical
processors) using Release executable SHA-256
`159f2bb7564a7248c9d4fdc43ba03ab405a041bbb05b4a8b7e0d499d408e16eb`. Every
run reached the pinned presentation and audio ModPos endpoint with zero
renderer fallbacks, renderer-frame gaps, zero-shading frames, or audio
underruns.

| Scene / workers | Repeats | Presentation p50 / p95 / p99 (ms) | Lit frames | Audio endpoint |
|---|---:|---|---:|---|
| P2 / 1 | 1 | 29.506 / 35.084 / 40.886 | 1,592 | `0x0B3F` |
| P2 / 2 | 1 | 16.546 / 19.678 / 24.290 | 2,849 | `0x0B3F` |
| P2 / 4 | 3 | 14.280–14.281 / 14.375–14.396 / 16.020–21.977 (median p99 16.135) | 3,393–3,396 | `0x0B3F` |
| P2 / 8 | 3 | 14.283–14.285 / 14.373–14.377 / 14.699–16.269 (median p99 14.823) | 3,389–3,390 | `0x0B3F` |

On this host, eight workers were the only tested setting with all three P2
presentation p99 values below 16.667 ms. The median P2 presentation p99 was
8.1% lower at eight workers than at four workers. One and two workers did not
meet the 60 Hz interval. These are same-host results for one scene and do not
qualify a lower-core CPU or establish a portable worker recommendation.

Three additional eight-worker P5 full-playback runs reached presentation and
audio endpoint `0x1B3F`, each with 2,623 lit frames and zero renderer fallback
or audio underrun. Their
full presentation p50/p95/p99 were 14.281/14.406/42.920 ms,
14.281/14.416/42.936 ms, and 14.282/14.407/42.919 ms. When intervals are
measured only between newly rendered lit geometry frames, p99 was 14.428,
14.447, and 14.416 ms. Each run had 112 intervals at or above 30 ms; 111 of
those intervals had no new renderer frame and no prepared primitives. This
matches the compatibility-route attribution in §12.27. The P5 full-playback
p99 still fails a 16.667 ms scene-wide target; the renderer geometry cadence
alone does not explain that repeated tail.

P2 worker captures are under
`port/build/p2-camera-worker-sweep-20261201/`; P5 captures are under
`port/build/p5-camera-worker-sweep-20261201/`. P2/P5 output hashes vary across
live runs because their playback timelines are not fixed input traces. The
results establish host-specific live pacing and audio timeline completion,
not cross-worker image identity, endpoint-audible synchronization, or
cross-CPU performance qualification.

### 12.30 Release All regression and integration run (2026-12-01)

After the camera-coincident GGX specialization, the full Release build and
`-TestSuite All` completed on the current checkout using Visual Studio 2026.
CTest ran 206 tests with zero failures: 203 passed and three were skipped.
`enhanced_renderer.unit`, parallel and geometry-quality tests; lighting
contract/math/advanced-math/environment/AO/temporal/BVH tests; exact baseline
integrity; P2/P5 exact and enhanced scene integration; enhanced P1/P3/P4/P6/P7/P8;
all eight exact Reference scene routes; live WASAPI stress/long-run checks; and
the 115.36-second enhanced-renderer performance test passed.

The three skips were explicitly environmental. `cpu_renderer.crosscheck` ran
the scalar oracle but skipped SIMD checks because enabled Windows YMM state and
AVX2 were unavailable. `cpu_renderer.performance` skipped for the same AVX2/YMM
capability. `pal.repro` skipped because archived P3/P4/P8 OMF object inputs are
not present in this checkout. The CTest log is
`port/build/Release/Testing/Temporary/LastTest.log`; the resulting
`VOODKA_REFERENCE.exe` SHA-256 remains
`159f2bb7564a7248c9d4fdc43ba03ab405a041bbb05b4a8b7e0d499d408e16eb`.

This establishes current-host build and regression coverage, including the
exact/classic scene routes and audio integration. It does not substitute for
the still-open lower-core and cross-CPU timing qualification, AVX2 execution,
scene-art approval, or endpoint-audible synchronization gates.

### 12.31 L15 camera-source default, adaptive quality, and full Release validation (2026-12-01)

The enhanced Reference host now defaults to both the unified
`camera-source-preview` lighting profile and adaptive frame quality. The
camera point source is at camera origin for P1/P3/P4/P8 and follows the current
world camera coordinates for P2/P5. Ambient irradiance remains fill; the
camera API has no orientation basis, so these sources are omnidirectional.
`--lighting-profile=disabled` selects unlit enhanced rendering, and
`--enhanced-quality=fixed` disables adaptive scale changes. The assembly-only
`VOODKA.exe` and `--renderer=exact` are unchanged.

Adaptive quality targets 60 Hz with fixed 16-frame P95 windows. One window
above 110% of the target lowers the following frame to raster scale 1 and
disables the configured AA mode. Recovery requires eight windows below a
scale-adjusted threshold. The controller applies only a single coarse runtime
action; it does not offer intermediate scale tiers or guarantee that all
presentation intervals meet the target. At scale 1 the host reports
`adaptive-no-lower-tier` and does not configure the controller.

A short P1 launch without either a lighting-profile or quality option logged
`profile=camera-source-preview` and `quality=adaptive`, completed successfully,
and recorded output. This verifies app defaults and dispatch. The P2 full-live
checks used the same Release executable on an AMD Ryzen 5 3600 (6 cores, 12
logical processors) at eight workers. Three adaptive scale-2 runs each
degraded after the first 16-frame window, whose P95 was 30.078–32.747 ms. All
three reached presentation and audio ModPos `0x0B3F`, with 3,402–3,409 lit
frames, zero renderer fallbacks, zero renderer-frame gaps, zero zero-shading
frames, and zero audio underruns. Their presentation p50/p95/p99 were:

| Adaptive run | P50 (ms) | P95 (ms) | P99 (ms) | Quality transition |
|---|---:|---:|---:|---|
| 1 | 14.283 | 14.377 | 21.100 | One degrade at frame 16; window P95 32.747 ms |
| 2 | 14.283 | 14.381 | 21.238 | One degrade at frame 16; window P95 30.078 ms |
| 3 | 14.282 | 14.377 | 21.152 | One degrade at frame 16; window P95 30.680 ms |

One matched fixed-quality scale-2 run on the same executable also reached
`0x0B3F`, with zero fallback, frame gaps, zero-shading frames, or audio
underruns. It made no quality transitions and measured p50/p95/p99 of
24.965/32.250/36.781 ms. The three prior fixed scale-2 runs on the preceding
build measured p99 36.494–37.052 ms. These measurements show a lower observed
P2 tail after adaptive scale reduction on this host; only one fixed run used
the new CLI, and live playback variability plus the single CPU class prevent
a general performance claim. The adaptive p99 remains above 16.667 ms.

The P2 diagnostic captures are under
`port/build/p2-camera-adaptive-scale-20261201/run-02-fixed-policy/`,
`run-03/`, `run-05/`, and `run-06-fixed/`. Captures show the P2 scene rendering
and changing over playback; they are not art approval or historical image
parity. The short default smoke capture is under
`port/build/camera-source-default-smoke-20261201/`. The Release executable
SHA-256 for the adaptive and fixed live checks is
`538d37d771b179147f7277c1714b8c29599dc512b0a1da6705e895224a391e74`.

After these changes, `port/build.ps1 -Config Release -Test` ran 105 Unit tests:
104 passed, one AVX2/YMM-gated test skipped, and zero failed. The subsequent full
Release `-TestSuite All` run passed 206 tests: 203 passed, three skipped, zero
failed. All 88 Integration-labeled checks passed, including exact/reference
P1–P8 routes, P2/P5 enhanced playback, live WASAPI stress and long-run cases,
and the 115.86-second enhanced-renderer performance test. Skips were
`cpu_renderer.crosscheck` and `cpu_renderer.performance` because AVX2 with
enabled Windows YMM state was unavailable, and `pal.repro` because archival
P3/P4/P8 OMF inputs are absent. This validates current-host integration and
preservation of the exact route; it does not close visual approval,
historical full-scene image comparison, endpoint-audible synchronization,
AVX2 SIMD execution, or p95/p99 qualification on other CPU classes.

### 12.32 L15 matched P2 lighting cost and co-aligned GGX optimization (2026-12-01)

Changing enhanced mode to default to `camera-source-preview` made the old
`p2_lighting_live_scene.ps1 -DisableLighting` path invalid: it omitted a
lighting option and therefore inherited the new camera-light default. The
validator now passes `--lighting-profile=disabled` explicitly and fails if
the app log reports a camera-point profile. A full P2 unlit scale-1 run on the
AMD Ryzen 5 3600, eight workers, and Release executable SHA-256
`538d37d771b179147f7277c1714b8c29599dc512b0a1da6705e895224a391e74` reached
presentation/audio ModPos `0x0B3F` with no renderer fallback or audio
underrun. Presentation p50/p95/p99 were 14.283/14.369/14.417 ms.

A matched camera-source scale-1 run on the same executable also reached
`0x0B3F` with no fallback or underrun and measured 14.283/14.380/20.902 ms.
Its 39 presentation intervals at or above 16.667 ms all advanced the lighting
renderer frame; the 133 retained compatibility presentations were all below
that threshold. The hot P2 span repeatedly draws 38 triangles and shades
63,982 samples per frame, with approximately 19 ms of raster wall time. This
isolates direct-light shading on that segment as the p99 pressure; the P2
presentation p99 still depends on live run variability.

The co-aligned GGX kernel has `L = V = H`, so it also has equal `N dot L` and
`N dot V` terms, equal Smith roots, equal dielectric transmission factors, and
Schlick Fresnel at a half-vector cosine of 1. The prepared scalar kernel now
reuses the equal root/transmission and returns the mixed F0 directly in that
case. The general BRDF path is unchanged. The Release lighting selftests
passed, including all six `renderer_lighting.*` test groups. A new
`lighting_math_bench` case compares general and co-aligned prepared GGX using
the same P2-style dielectric inputs. Four post-change processes measured
co-aligned p50 of 40.15–41.01 ns and p95 of 41.48–46.40 ns; general prepared
p50 was 56.05–57.38 ns. The earlier baseline process measured
45.26 ns co-aligned and 54.32 ns general p50. General and co-aligned
checksums matched at `752412.100893322029`. These kernel timings are local
measurements, not a renderer-level speedup claim.

Three full P2 camera-source scale-1 runs after the simplification used Release
executable SHA-256
`5bdfdfe32303134a1c06d317c4f2a3fff4a5f5d64a79a35e2e022505a36f12a0` and
eight workers. All reached presentation/audio ModPos `0x0B3F`, with zero
fallbacks and audio underruns. Presentation p50/p95/p99 were:

| Run | P50 (ms) | P95 (ms) | P99 (ms) | Raster wall P99 (ms) |
|---|---:|---:|---:|---:|
| 1 | 14.284 | 14.376 | 20.670 | 18.521 |
| 2 | 14.283 | 14.383 | 20.824 | 18.585 |
| 3 | 14.284 | 14.374 | 20.750 | 18.541 |

The single pre-change camera-source run measured presentation p99 20.902 ms
and raster wall p99 18.754 ms. The post-change runs show a small reduction in
the recorded raster tail, but one baseline run is not enough to claim a
repeatable end-to-end gain. All post-change p99 values remain above 16.667 ms;
this optimization does not close the target frame-time gate or qualify other
CPU classes. The fixed, adaptive, and unlit captures remain under
`port/build/p2-camera-source-optimized-20261201/`,
`port/build/p2-camera-source-lit-scale1-control-20261201/`, and
`port/build/p2-camera-source-disabled-control-20261201/`.

### 12.33 L15 map-consumer-gated attribute interpolation (2026-12-01)

`evaluateLightingRadiance` previously perspective-interpolated tangent,
mapping U/V, and tangent handedness for every shaded sample, including the
default camera-source profile where no normal, height, or occlusion maps are
bound. It now reads the material's validated map bindings before interpolation:
tangents and handedness are interpolated only for normal/height maps; U/V are
interpolated only when a surface map or a bound occlusion-map frame consumes
them. Position and normal interpolation, BRDF inputs, mapped-surface evaluation,
AO evaluation, and map-bound validation are unchanged. Camera UV values remain
finite-checked when the camera triangle is converted at submission.

The focused Release build passed. `enhanced_renderer.unit`,
`enhanced_renderer.parallel`, and `enhanced_renderer.geometry_quality` passed
after the change. The subsequent full Release `-TestSuite All` run passed 206
tests: 203 passed and three skipped, with no failures. All exact/reference
P1-P8 routes, enhanced P1-P8 routes, live audio checks, and the 124.30-second
enhanced-renderer performance test passed. The AVX2/YMM checks were skipped by
the host capability gate; `pal.repro` was skipped because archived P3/P4/P8
OMF inputs are absent.

Three matched live P2 camera-source baseline runs and three optimized runs used
scale 1, eight workers, WASAPI playback, and an AMD Ryzen 5 3600. The baseline
Release executable SHA-256 was
`5bdfdfe32303134a1c06d317c4f2a3fff4a5f5d64a79a35e2e022505a36f12a0`; the
optimized executable SHA-256 was
`b8a4b21c46429775146973e7acabc4ca1c53663da4033580a2289a28da50c83e`. Every
run reached presentation/audio ModPos `0x0B3F`, with zero renderer fallbacks,
zero frame-ID gaps, zero zero-shading frames, and zero audio underruns. The
table gives medians of the three per-run percentile values; aggregate
material-worker time is summed worker time, not frame wall time.

| State | Presentation p50/p95/p99 (ms) | Raster wall p99 (ms) | Aggregate material-worker p50/p95/p99 (ms) |
|---|---:|---:|---:|
| Baseline | 14.282 / 14.388 / 20.723 | 19.059 | 27.775 / 38.331 / 44.007 |
| Map-consumer fast path | 14.283 / 14.374 / 20.721 | 18.687 | 27.181 / 36.339 / 40.078 |

Aggregate material-worker p95/p99 decreased 5.2%/8.9% across these runs, and
raster wall p99 decreased 2.0%. The whole-presentation p99 was effectively
unchanged and remains above the 60 Hz target; this is a measured per-stage CPU
reduction, not a whole-frame performance qualification. The six live captures
are under `port/build/p2-unneeded-attribute-baseline-r1b-20261201/`,
`port/build/p2-unneeded-attribute-baseline-r2-20261201/`, and
`port/build/p2-unneeded-attribute-baseline-r3-20261201/`, plus
`p2-unneeded-attribute-optimized-r1-20261201/`,
`port/build/p2-unneeded-attribute-optimized-r2-20261201/`, and
`port/build/p2-unneeded-attribute-optimized-r3-20261201/`. Live-paced capture
hashes vary between runs, so they are not byte-parity evidence. L15 remains
open for scene-art and historical-image review, endpoint-audible
synchronization, and target-class timing qualification.

### 12.34 L15 deterministic camera-source capture across scenes (2026-12-01)

The P2/P5 replay harness now accepts `-LightingProfile camera-source-preview`
in addition to each scene-specific preview profile. It verifies the selected
profile in the application log, then compares the CPU RGBA capture and indexed
frame-stream hashes across the requested worker selections. This makes the
unified camera-origin light reproducible on both supported world adapters.
The check was run with 1 worker, 4 workers, and automatic selection (8 workers
on this AMD Ryzen 5 3600 host), using the checked-in fixed timeline fixtures.

| Scene | Presentations | RGBA SHA-256 | Indexed stream SHA-256 | Fallbacks / underruns |
|---|---:|---|---|---:|
| P2 | 146 | `7165b0852d8bf3af72757daa35caf9be6cfa4a3c255cc9813ebcf724d1a90272` | `c7ef1e13b99de1f8d85471f18c6a61ba3b5a68649a267ec4443517109cbcb67a` | 0 / 0 |
| P5 | 222 | `92a994d515c94d1ee50d4f719350691d39958692c86b915a8d96a3cd19c86b7a` | `464891317a68c96583fdc33092eb09dad2abec53570e6231a8ccd6654966b45d` | 0 / 0 |

Every worker selection produced the listed matching hashes. Both captures used
Release executable SHA-256
`b8a4b21c46429775146973e7acabc4ca1c53663da4033580a2289a28da50c83e` and
rendered diagnostic CPU RGBA at 320x200 before D3D upload. The P2 timeline
fixture SHA-256 is
`b1e702b23874cd2de732c5d7828350a64489eed61fbcae509e875c06c8164df9`; the P5
fixture SHA-256 is
`506151e4b90de3dac3bb28895f70cecea512000b62a19fba3de57e6e1ac0eb9e`.
Sampled P2/P5 CPU-rendered images were inspected and decode as visible scene
captures. These hashes establish deterministic output across worker counts;
they do not establish art approval, historical DOS-image parity, full-scene
visual acceptance, endpoint-audible synchronization, or frame-time
qualification. Those L15 gates remain open.

The retained outputs are under
`port/build/p2-camera-source-deterministic-20261201/` and
`port/build/p5-camera-source-deterministic-20261201/`.

### 12.35 L15 current-build full-scene playback and timing attribution (2026-12-01)

The live camera-source capture was run through the full configured scene
window for P1, P2, P3, P4, P5, and P8 at scale 1 with four workers, fixed
quality, audio enabled, and the same Release executable on an AMD Ryzen 5
3600. The executable SHA-256 was
`b8a4b21c46429775146973e7acabc4ca1c53663da4033580a2289a28da50c83e`. Each run
reported zero renderer fallbacks and zero audio underruns. P1-P5 reached their
pinned presentation endpoints; P8 matched a same-host exact Reference control
through presentation ModPos `0x2706` with both audio timelines reaching
`0x2709`.

| Scene | Presentations | Presentation interval p50 / p95 / p99 (ms) | Endpoint evidence |
|---|---:|---:|---|
| P1 | 1,904 | 14.121 / 15.353 / 15.920 | Pinned endpoint `0x0400` |
| P2 | 3,533 | 14.281 / 14.420 / 19.720 | Pinned endpoint `0x0B3F` |
| P3 | 953 | 14.268 / 14.411 / 14.533 | Pinned endpoint `0x0D3E` |
| P4 | 2,581 | 14.283 / 14.401 / 14.849 | Pinned endpoint `0x133E` |
| P5 | 3,419 | 14.282 / 14.504 / 42.910 | Pinned endpoint `0x1B3F` |
| P8 | 2,706 | 14.283 / 14.372 / 14.422 | Same-host exact control; historical endpoint remains two rows later |

The live-capture summary now partitions QPC presentation intervals by whether
the corresponding row advances the renderer-frame ID. For P2, the 3,399
new-renderer intervals measured p50/p95/p99 of 14.281/14.420/22.334 ms; the
133 intervals with no new renderer statistics measured 14.269/14.423/14.468
ms. For P5, the 2,624 new-renderer intervals measured 14.284/14.401/15.019
ms, while the 794 intervals with no new renderer statistics measured
14.251/42.901/42.975 ms. The P2 subset p99 can exceed the whole-scene p99
because each population uses its own nearest-rank percentile. This run
attributes P5's long tail to intervals without a new renderer frame; it does
not establish why those host/presentation intervals are long. P2 still has
over-target intervals in the new renderer and remains the primary shading
frame-time target. The six-scene table reflects one run per scene; P2 and P5
each have one additional run recorded below. These are single-CPU-class
measurements, not a real-time qualification.

A second P2 run with the same executable, scale, worker count, and audio
settings measured overall p50/p95/p99 of 14.280/14.406/20.614 ms; new-renderer
interval p99 was 21.805 ms and no-new-statistics interval p99 was 14.471 ms.
A second P5 run measured overall p50/p95/p99 of 14.281/14.853/42.931 ms;
new-renderer interval p99 was 15.523 ms and no-new-statistics interval
p95/p99 was 42.928/42.978 ms. The P5 tail attribution repeated on both
current-build runs. It is not evidence that the point-light shader meets
frame-time targets for other CPUs or scenes.

Across the two P2 four-worker runs, per-frame raster wall p99 was 15.797 and
18.747 ms, resolve wall p99 was 2.637 and 2.598 ms, and aggregate
material-worker CPU p99 was 39.800 and 39.316 ms. Aggregate worker time sums
the workers and is not frame wall time. These measurements keep the P2
raster/shading path as the next optimization target; they show no whole-frame
timing improvement.

The current CPU RGBA tail images were inspected for all six scenes. The P1
logo and silhouette, P2 temple/water structure, P3 tunnel/eye, P4 face, P5
torus and basin, and P8 title are visible in the selected samples. P1 remains
low-key, P3 contains a high-key white segment, and P5 has a strong yellow
specular streak; these are review observations, not art approval. P8's current
title frame ends at `0x2706`, while the compact exact baseline exit preview is
at `0x2708`, so those two endpoint images are not a matched visual comparison.
The current CPU RGBA images and sidecars are under
`port/build/camera-source-current-b8-20261201/` and
`port/build/camera-source-partitioned-b8-20261201/`.

The compact exact baseline retains named previews and their selected raw
records, but not the complete historical raw frame streams. A recorded full
stream hash alone cannot establish frame-by-frame historical parity. Per-scene
visual sign-off, the P8 historical comparison with compatible audio inputs,
full P1-P8 historical exact comparisons, endpoint-audible synchronization,
repeated current-build timing sweeps, and CPU-class qualification remain open.

### 12.36 L15 fused point/spot direction and attenuation (2026-12-01)

The enhanced point/spot pixel path now calls
`evaluatePointSpotLightSample` once with the light-to-surface vector, source
radius, and range. The routine validates its inputs, computes the vector length
once, returns the normalized incoming direction and distance, and reuses the
reciprocal for inverse-square attenuation when the receiver is outside the
source radius. It preserves the scalar attenuation law
`1 / max(distance, sourceRadius)^2` and the existing smooth range window. The
three-component division fallback handles vectors too small to represent a
finite reciprocal. The exact/classic renderer remains on its original path.

`renderer_lighting.math` compares the fused result against the existing scalar
normalization and attenuation references over 208 distance/radius/range
combinations, including radius clamping and range cutoff, and checks degenerate
and non-finite inputs. The full Release All run completed with 203 of 206 tests
passed, zero failures, and three capability/input skips. `enhanced_renderer`
unit, parallel, geometry-quality, and performance tests passed; the performance
test ran for 179.13 seconds. All 88 Integration-labeled checks passed,
including P1–P8 exact/reference routes, enhanced P1–P8 routes, and live audio
integration. `cpu_renderer.crosscheck` and `cpu_renderer.performance` skipped
because AVX2 with enabled YMM state was unavailable; `pal.repro` skipped
because archived P3/P4/P8 OMF inputs are absent. The full Release build
completed successfully.

The paired `lighting_math_bench.exe` test uses nine alternating trials of
500,000 local-light samples per path per process. Three independent Release
processes on the AMD Ryzen 5 3600 measured:

| Run | Fused p50 / p95 (ns) | Prior two-call p50 / p95 (ns) | Paired p50 ratio |
|---|---:|---:|---:|
| 1 | 18.23 / 18.79 | 19.67 / 20.68 | 0.9268 |
| 2 | 18.32 / 19.03 | 19.81 / 20.94 | 0.9243 |
| 3 | 18.41 / 20.85 | 19.77 / 21.86 | 0.9315 |

The reported p95 is the nearest-rank percentile from nine trials, so it equals
the slowest trial. Median kernel p50 fell 6.8–7.6%; p95 fell 4.6–9.1%. Both
paths produced the same accumulated checksum to the printed precision. These
are subsystem measurements, not a whole-frame speed claim.

The deterministic `p2_lighting_profile_capture.ps1` replay rendered 146 P2
presentations at 320×200 with the camera-source profile using 1, 4, and 8
workers. Every run had zero renderer fallback frames, and all worker counts
produced the same CPU RGBA hash
`7165b0852d8bf3af72757daa35caf9be6cfa4a3c255cc9813ebcf724d1a90272` and
indexed-stream hash
`c7ef1e13b99de1f8d85471f18c6a61ba3b5a68649a267ec4443517109cbcb67a`, matching
the previous bounded replay recorded in §12.34. The selected P2 images were
visually inspected. Replay outputs are under
`port/build/Release/p2-fused-replay-20261201/`.

The matching deterministic P5 replay rendered 222 presentations using the same
worker selections. All three runs had zero renderer fallbacks and produced
identical CPU RGBA hash
`92a994d515c94d1ee50d4f719350691d39958692c86b915a8d96a3cd19c86b7a` and
indexed-stream hash
`464891317a68c96583fdc33092eb09dad2abec53570e6231a8ccd6654966b45d`, matching
§12.34. The selected P5 images were visually inspected. Replay outputs are
under `port/build/Release/p5-fused-replay-20261201/`.

Three full live P2 runs used Release executable SHA-256
`e6931769441f0c9d7b56be5eba419c0ad496bc346d6fa554d3713555c94ec4fd`, scale 1,
fixed quality, eight workers, and audio. Every run reached presentation and
audio ModPos `0x0B3F` with zero renderer fallbacks, frame-ID gaps, zero-shading
frames, or audio underruns.

| P2 run | Lit frames | Scene p50 / p95 / p99 (ms) | New renderer intervals p50 / p95 / p99 (ms) |
|---|---:|---|---|
| 1 | 3,390 | 14.283 / 14.408 / 16.061 | 14.284 / 14.409 / 21.452 |
| 2 | 3,392 | 14.283 / 14.394 / 20.332 | 14.284 / 14.394 / 20.434 |
| 3 | 3,388 | 14.283 / 14.385 / 20.204 | 14.283 / 14.385 / 20.355 |

The two repeat runs had scene-wide p99 above 20 ms, and each lit-frame subset
had p99 above 20 ms. The first run's overall p99 fell below 16.667 ms, but its
new-renderer subset did not. The fused microkernel result therefore does not
establish a P2 frame-time improvement; the hot P2 raster segment remains above
the 60 Hz target in two of these three live runs. Captures are under
`port/build/Release/p2-fused-pointspot-20261201/` and the `repeat2` and
`repeat3` sibling directories.

Three full live P5 runs used the same executable, scale, fixed quality, eight
workers, and audio. All reached presentation and audio ModPos `0x1B3F` with
zero renderer fallbacks, frame-ID gaps, zero-shading frames, or audio
underruns.

| P5 run | Lit frames | Scene p50 / p95 / p99 (ms) | New renderer intervals p50 / p95 / p99 (ms) |
|---|---:|---|---|
| 1 | 2,624 | 14.279 / 14.439 / 42.928 | 14.283 / 14.395 / 14.492 |
| 2 | 2,623 | 14.282 / 14.421 / 42.919 | 14.285 / 14.384 / 14.475 |
| 3 | 2,623 | 14.282 / 14.448 / 42.928 | 14.285 / 14.399 / 14.493 |

The P5 scene-wide tail remains on compatibility-presentation intervals, as in
§12.29; newly rendered lit-frame p99 stayed at 14.475–14.493 ms. These runs do
not establish a whole-scene performance gain. Captures are under
`port/build/Release/p5-fused-pointspot-20261201/` and the `repeat2` and
`repeat3` sibling directories.

Current-build full live coverage also included P1, P3, P4, and P8 at scale 1,
fixed quality, and four workers. Every run had lit frames, zero renderer
fallbacks, zero frame-ID gaps, zero zero-shading frames, and zero audio
underruns. P1, P3, and P4 reached their pinned presentation and audio endpoints.
P8's metadata stopped at `0x2706`, two rows short of the historical pinned
`0x2708`; the current exact control also stopped at `0x2706`, so the run was
accepted as a same-host exact-control match. Both P8 audio timelines reached
`0x2709` with zero underruns.

| Scene | Lit frames | Presentation endpoint | Presentation p50 / p95 / p99 (ms) | Audio endpoint |
|---|---:|---|---|---|
| P1 | 1,453 | `0x0400` | 14.165 / 15.317 / 15.964 | `0x0400` |
| P3 | 790 | `0x0D3E` | 14.273 / 14.384 / 14.476 | `0x0D3E` |
| P4 | 1,756 | `0x133E` | 14.281 / 14.381 / 14.464 | `0x133E` |
| P8 | 2,631 | `0x2706` (exact control) | 14.281 / 14.384 / 14.526 | `0x2709` |

The P1 timeline trace reported one startup ModPos decrease from `0x0004` to
`0x0002` while QPC time and audio elapsed time advanced monotonically from 0 to
260 ms. The same transition appeared in the P1 exact control, so it is not
introduced by the lighting path; its startup cause remains outside this
increment. Selected CPU RGBA frames were inspected for P1, P3, P4, and P8. They
show the expected low-key P1 source, high-key P3 tunnel, P4 processor face, and
P8 title. This is image/path validation, not art approval. Outputs are under
`port/build/Release/p1-fused-pointspot-control-20261201/`,
`p3-fused-pointspot-20261201/`, `p4-fused-pointspot-20261201/`, and
`p8-fused-pointspot-20261201/`.

A single-worker P2 live run used the same executable with camera-source lighting,
adaptive quality, starting scale 2, and audio enabled. Its first 16-frame
window measured 138.316 ms P95 and changed the following frame to scale 1.
Playback reached presentation and audio ModPos `0x0B3F` with 1,537 lit frames,
zero renderer fallback presentations, zero frame-ID gaps, zero-shading frames,
or audio underruns.

| P2 adaptive one-worker run | P50 / P95 / P99 (ms) | Count |
|---|---:|---:|
| All presentation intervals | 29.132 / 38.466 / 50.161 | 1,778 |
| New-renderer intervals | 29.661 / 39.210 / 51.460 | 1,536 |

The scale transition is confirmed, but the one-worker run remains far above the
16.667 ms target after degrading to scale 1; this adaptive action does not make
P2 real-time on one worker. The capture is under
`port/build/Release/p2-fused-adaptive-w1-20261201/` and used executable SHA-256
`e6931769441f0c9d7b56be5eba419c0ad496bc346d6fa554d3713555c94ec4fd`.

Separating the 1,763 frame rows at or after renderer frame 17 isolates work
after the scale transition. Raster wall p50/p95/p99 was 19.929/27.850/33.426
ms; aggregate material-worker p50/p95/p99 was 19.029/27.679/33.805 ms. The
post-transition QPC presentation intervals had p95/p99 of 37.829/44.249 ms.
Thus, scale 1 alone leaves the one-worker scene above budget; a lower lighting
rate or resolution remains a candidate for the next measured quality tier.

The benchmark and replay validate this hot-path increment on one CPU class.
Cross-CPU frame-time qualification, paired old/new full-live timing, repeated
P1/P3/P4/P8 timing sweeps, per-scene art approval, historical full-scene
comparisons, and endpoint-audible synchronization remain open L15 gates.

### 12.37 L15 guarded squared-length point/spot path (2026-12-01)

`evaluatePointSpotLightSample` now computes the squared vector magnitude once.
It uses `sqrt(squaredMagnitude)` when the sum of squares is finite and at least
the smallest normal `double`; zero, subnormal, and overflowed sums use the
robust three-component `hypot` path. Input validation, normalized incoming
direction, inverse-square attenuation, source-radius clamp, and smooth range
window are unchanged. This keeps small and extreme vectors on the robust
path while avoiding `hypot`'s scaled calculation for ordinary scene vectors.

`renderer_lighting.math` now also checks a 3D vector whose squared magnitude is
subnormal. It compares direction, distance, and attenuation against the
existing `hypot` plus scalar attenuation oracle at a relative tolerance of
`2e-14`; existing zero, denormal-component, maximum-magnitude, non-finite, and
208 distance/radius/range cases remain covered. The Release build completed.
The final source passed `renderer_lighting.math`; the full Release All run
completed with 203 of 206 tests passed, zero failures, and three skips. The
full-suite run preceded the final subnormal guard/test addition; the focused
math test was rerun on that final source. `enhanced_renderer.performance`
passed in 116.73 seconds. AVX2/YMM-gated CPU renderer checks skipped because
enabled Windows YMM state was unavailable; `pal.repro` skipped because
archival P3/P4/P8 OMF inputs are absent.

Three independent `lighting_math_bench.exe` processes each used nine
alternating trials of 500,000 local-light samples per path. Results on the AMD
Ryzen 5 3600 were:

| Run | Fused p50 / p95 (ns) | Two-call reference p50 / p95 (ns) | Paired p50 ratio |
|---|---:|---:|---:|
| 1 | 14.15 / 14.56 | 19.55 / 20.70 | 0.7239 |
| 2 | 14.02 / 15.05 | 19.36 / 20.08 | 0.7241 |
| 3 | 14.21 / 14.46 | 19.71 / 20.02 | 0.7213 |

Every process produced the same accumulated checksum for both paths to the
printed precision. The p95 is the slowest of nine trials (nearest rank), so
these are kernel measurements, not a whole-renderer claim.

The final Release executable SHA-256 was
`7a0991452edd29f5d44c4605c024b68b2bbb5302a3e3f709f11a85be9a00c6e8`. Fixed
P2 and P5 camera-source replays each matched the hashes recorded in §12.34
across 1, 4, and 8 workers, with zero fallback frames and audio underruns:

| Scene | Presentations | CPU RGBA SHA-256 | Indexed stream SHA-256 |
|---|---:|---|---|
| P2 | 146 | `7165b0852d8bf3af72757daa35caf9be6cfa4a3c255cc9813ebcf724d1a90272` | `c7ef1e13b99de1f8d85471f18c6a61ba3b5a68649a267ec4443517109cbcb67a` |
| P5 | 222 | `92a994d515c94d1ee50d4f719350691d39958692c86b915a8d96a3cd19c86b7a` | `464891317a68c96583fdc33092eb09dad2abec53570e6231a8ccd6654966b45d` |

The selected P2 and P5 replay images were visually inspected; both show the
expected scene geometry and lighting. This is path and image validation, not
per-scene art approval. Replay output is under
`port/build/Release/p2-fast-length-final-deterministic-20261201/` and
`port/build/Release/p5-fast-length-final-deterministic-20261201/`.

Three full P2 live runs used this light profile at scale 1, fixed quality,
eight workers, and audio. Each reached presentation and audio ModPos `0x0B3F`
with zero renderer fallbacks, frame-ID gaps, zero-shading frames, or audio
underruns. These three runs used executable SHA-256
`41c81ddef5cde85cfdc9ef1b1ec161efe8b752467a63828e09401eec2d4a9662`, before
the final subnormal-boundary guard. Their ordinary P2 vectors use the same
finite, normal squared-length fast path as the final source; the final binary's
P2/P5 deterministic replays above separately verify output stability.

| Run | Presentation p50 / p95 / p99 (ms) | New-renderer p50 / p95 / p99 (ms) |
|---|---|---|
| 1 | 14.283 / 14.397 / 20.418 | 14.284 / 14.397 / 20.510 |
| 2 | 14.283 / 14.399 / 20.183 | 14.283 / 14.399 / 20.321 |
| 3 | 14.283 / 14.387 / 20.243 | 14.284 / 14.387 / 20.338 |

These scene p99 values overlap prior P2 runs and remain above the 16.667 ms
target; the kernel reduction did not establish a whole-scene performance gain.
Live captures are under `port/build/Release/p2-fast-length-r1-20261201/`,
`p2-fast-length-r2-20261201/`, and `p2-fast-length-r3-20261201/`. Cross-CPU
qualification, scene-art approval, historical full-scene comparison, and
endpoint-audible synchronization remain open L15 gates.

### 12.38 L14 coarse lighting-rate experiment and camera-source validation (2026-12-01)

The enhanced renderer now has an optional 2×2 coarse lighting cache for coherent, rough dielectric pixels. Geometry, visibility, depth, and final output remain full resolution. A representative pixel evaluates the lighting response with black and white linear albedo; the other eligible pixels in that 2×2 group retain their own texture albedo and combine it with the cached base-independent and diffuse responses. Reuse requires the same prepared primitive, relative reciprocal-depth delta ≤1/256, and normalized normal dot ≥cos(5°). Eligibility requires an opaque nonmetallic dielectric material with roughness ≥0.6, no normal or height map, no baked AO map, no GTAO or environment lighting, and no area or shadow-casting light. Any failed eligibility or coherence check evaluates that pixel through the original full-rate lighting path.

Each cache entry is 48 bytes and is included in frame-storage preflight. It is allocated as `ceil(internal_width / 2) * ceil(internal_height / 2)` entries: 768,000 bytes at 320×200 and 3,072,000 bytes at 640×400. If the optional cache does not fit, the memory planner disables the lighting-rate action with the observable `LIGHTING_RATE_STORAGE` fallback reason. The frame generation tag prevents reuse across frames, and tile boundaries are checked to align with the 2×2 groups. Renderer diagnostic statistics expose whether the action was active plus lighting-evaluation and reused-sample counts. Reference capture metadata now records those counters per renderer frame; `p2_lighting_live_scene.ps1` deduplicates repeated presentation rows by renderer frame ID and can require actual sample reuse.

The `enhanced_renderer.unit` fixture compares the 320×200 full-rate reference against the final adaptive tier at the same resolution. It requires a positive reuse count, fewer lighting evaluations than the full-rate frame, and a maximum final RGBA byte difference ≤2. The latest full Release CTest run completed in 449.59 seconds with 203 tests passed, zero failed, and three skipped: `cpu_renderer.crosscheck` and `cpu_renderer.performance` (AVX2/YMM state unavailable) and `pal.repro` (archival OMF inputs absent). `audio.assembly_demo_pause` passed in 27.38 seconds and `enhanced_renderer.performance` passed in 124.21 seconds. After rebuilding the final presenter fast-path guard, `engine.d3d11_presenter_live` and `render.enhanced_p2_scene` both passed in a focused 4.09-second run.

The application defaults to camera-source-legacy-p1-preview: P1 preserves its palette appearance, and the unified camera-source profile resumes at P2 and later 3D scenes. A final scale-1 P2 live run omitted both the lighting-profile and quality flags and verified that the renderer selected a camera-point light. It reached presentation ModPos `0x0B3F` with 1,714 presentations, zero renderer fallback frames, and zero audio underruns. Presentation p50/p95/p99 was 31.498/38.793/45.856 ms on an AMD Ryzen 5 3600 with one worker. This validates camera-source selection and paced playback on this host; it is not a 60 Hz qualification or art approval. The default retains full-rate lighting at scale 1. Explicit `--enhanced-quality=adaptive` enables the lower-rate experiment; the exact and shipped classic paths are unchanged.

Three matched live P2 fixed-mode runs and three explicit adaptive-mode runs used scale 1, one worker, the camera-source profile, audio enabled, and the same scene window through ModPos `0x0B3F`. All six validated captures had zero renderer fallbacks and audio underruns. The adaptive runs each logged the lighting-rate action (`actions=0x00000010`) at frame 16. The median presentation intervals were:

| Quality mode | p50 (ms) | p95 (ms) | p99 (ms) |
|---|---:|---:|---:|
| Fixed full-rate | 32.916 | 39.801 | 51.140 |
| Explicit adaptive | 33.151 | 39.082 | 51.418 |

All six fixed/adaptive A/B captures used Release executable SHA-256 `0e4d1e627b50cad42e364f400197c50a7e945e96b79a30f42200cef0cb91a08c`. The final launch-policy build uses SHA-256 `92c541e1f5fc2e6b7f030287ae06622f14c43878a673c092581d7b731b003ca9`; that change gates the lower-rate action only when the quality flag is explicitly set. The measured fixed and explicit-adaptive modes are unchanged, and the final executable's default camera-source path was validated separately above.

The fixed and adaptive p50 and p99 medians differ by less than 1%; p95 is 1.8% lower in the adaptive set. Run-to-run spread was substantially larger, and no consistent frame-time reduction is established. All p99 values exceed the 16.667 ms 60 Hz target. The experiment demonstrates fewer lighting evaluations and bounded image error in the synthetic fixture, but not a real-scene performance win. Consequently the action remains opt-in and is not reported as an optimization. Captures and JSON summaries are under `port/build/lighting-l15-20261201-camera-source-rate-{fixed-03,fixed-05,fixed-06,adaptive-02,adaptive-03,adaptive-04}/` and `port/build/lighting-l15-20261201-camera-source-default-final/`.

New per-frame counter capture confirms real P2 cache reuse at one, four, and eight workers. The fixed and adaptive one-worker runs plus the adaptive four/eight-worker runs all used the same Release executable SHA-256 `a0580615a8c7c4e2f7f74f3a066fda2d0af3ea9e055d5f03c13a9fbfb3067f83`, scale 1, camera-source lighting, live audio, and the same P2 endpoint. Results are single diagnostic runs, not a paired timing qualification:

| Workers | Quality | Renderer frames | Active rate frames | Lighting evaluations | Reused samples | Presentation p50/p95/p99 (ms) |
|---:|---|---:|---:|---:|---:|---:|
| 1 | Fixed | 1,423 | 0 | 95,752,631 | 0 | 32.833 / 39.649 / 42.485 |
| 1 | Adaptive | 1,473 | 1,464 | 85,508,452 | 36,592,177 | 31.842 / 37.965 / 43.591 |
| 4 | Adaptive | 3,394 | 1,024 | 218,504,484 | 26,900,135 | 14.280 / 14.470 / 16.972 |
| 8 | Adaptive | 3,389 | 480 | 221,908,091 | 15,364,993 | 14.282 / 14.461 / 15.409 |

Every completed capture reached ModPos `0x0B3F` with zero renderer fallbacks and audio underruns. Adaptive tier activation occurred at frame 16 with one worker and at frame 1,392 with four and eight workers. The counters prove actual reuse and report total lighting work, but the live `--record` path enables per-tile renderer profiling; its timing includes that diagnostic overhead. The fixed/adaptive one-worker pair differs in presentation count, so those diagnostic timings are not a paired comparison.

`p2_lighting_live_scene.ps1 -TimingOnly` now runs the same paced, audio-enabled P2 scene window without `--record`. The reference presenter keeps the ModPos exit check active for this mode, then exits on the first presentation beyond the requested window. It writes the timeline and JSON summary, leaving renderer statistics and per-tile timing disabled; the exact renderer path is unchanged. The timing percentiles use monotonic QPC intervals for presentations whose timeline ModPos lies in the P2 window. Three fixed and three adaptive runs used the same Release executable (`d8c807fb804c152c0b04b8c9db8434106ff18d2637c899a6814dcb33895e3969`), scale 1, eight workers, and AMD Ryzen 5 3600. All reached the P2 endpoint, observed the adaptive action in every adaptive run, and reported zero renderer fallback presentations and audio underruns.

| Quality mode | Median p50 (ms) | Median p95 (ms) | Median p99 (ms) | Per-run p99 range (ms) |
|---|---:|---:|---:|---:|
| Fixed full-rate | 14.286 | 14.288 | 21.001 | 14.370–21.427 |
| Explicit adaptive | 14.286 | 14.289 | 21.629 | 21.353–22.256 |

At eight workers, p50 is unchanged, p95 differs by 0.001 ms, and adaptive p99 is about 3.0% higher. Both p99 medians exceed the 16.667 ms target, and the run-to-run tail spread is material. This recording-free comparison provides no evidence of a frame-time win; the lighting-rate action remains an explicit quality option, not a default optimization. It covers one CPU model and one worker count only. After the final presenter fast-path rebuild, a separate adaptive eight-worker sanity run again reached `0x0B3F`, observed the lighting-rate action, and reported zero renderer fallback presentations and audio underruns; its p50/p95/p99 was 14.286/14.289/21.718 ms. This single run is not part of the paired comparison. Repeated recording-free four-worker measurements, other CPU classes, historical full-scene comparisons, scene-art approval, and endpoint-audible synchronization remain open L15 gates. Captures and summaries are under `port/build/lighting-l15-20261201-rate-timing-p2-{fixed-w8-01,fixed-w8-02,fixed-w8-03,adaptive-w8,adaptive-w8-02,adaptive-w8-03}/` and `port/build/lighting-l15-20261201-rate-timing-p2-postguard-w8/`.

`p2_lighting_live_scene.ps1` supports the default camera-source profile, fixed/adaptive quality selection, assertions for action activation and actual cache reuse, per-renderer-frame evaluation counters, live endpoint validation across a scene-clock transition, and a `-TimingOnly` mode that measures without recording/profiling overhead. The cache counter capture establishes reuse but not a wall-time reduction; repeated timing at four and eight workers establishes no reliable improvement. Remaining gates are timing qualification on other target CPU classes, scene visual review and approval, historical baseline comparisons, and endpoint-audible synchronization.

### 12.39 L15 repeated four-worker recording-free P2 timing (2026-12-01)

Three fixed and three adaptive P2 runs alternated mode order to reduce drift bias. All used `p2_lighting_live_scene.ps1 -TimingOnly`, scale 1, four workers, the camera-source profile, live audio, and Release executable SHA-256 `7c990a029a832ae37b658844aa50c5e11f7017112391f16552c5308da60478be` on an AMD Ryzen 5 3600. Every run reached presentation ModPos `0x0B3F`, reported zero renderer fallback presentations and audio underruns, and the adaptive runs all observed the lighting-rate action. Timing uses monotonic QPC presentation intervals in the P2 timeline window; frame recording and per-tile renderer profiling were disabled.

| Run | Quality | Presentation p50 / p95 / p99 (ms) |
|---:|---|---:|
| 1 | Fixed | 14.285 / 15.869 / 23.246 |
| 1 | Adaptive | 14.286 / 14.372 / 21.657 |
| 2 | Fixed | 14.286 / 14.289 / 22.051 |
| 2 | Adaptive | 14.286 / 16.669 / 22.512 |
| 3 | Fixed | 14.286 / 15.505 / 22.565 |
| 3 | Adaptive | 14.285 / 15.573 / 23.632 |

| Quality | Median p50 / p95 / p99 (ms) | p99 run range (ms) |
|---|---:|---:|
| Fixed | 14.286 / 15.505 / 22.565 | 22.051–23.246 |
| Adaptive | 14.286 / 15.573 / 22.512 | 21.657–23.632 |

At four workers, p50 medians are equal, adaptive p95 is 0.068 ms higher, and adaptive p99 is 0.053 ms lower. The p99 ranges overlap substantially, and all p99 medians exceed the 16.667 ms target. These runs show no reliable performance improvement from the lighting-rate action. This is one CPU model and one worker count; cross-CPU qualification, additional scene timing, art approval, historical full-scene comparison, and endpoint-audible synchronization remain open L15 gates. Captures are under `port/build/lighting-l15-20261201-rate-timing-p2-{fixed-w4-01,fixed-w4-02,fixed-w4-03,adaptive-w4-01,adaptive-w4-02,adaptive-w4-03}/`.

### 12.40 L15 paired P3 visual review (historical binary, 2026-12-01)

This initial review used executable SHA-256
`7c990a029a832ae37b658844aa50c5e11f7017112391f16552c5308da60478be` and
predates the current P3 sampler correction. Its visual conclusion is historical;
the corrected build's review is recorded in §12.43.

`camera_source_live_scene.ps1 -Scene P3 -CompareExactControl` ran the current exact Reference path and the default camera-source profile on the same AMD Ryzen 5 3600, Release executable SHA-256 `7c990a029a832ae37b658844aa50c5e11f7017112391f16552c5308da60478be`, four workers, scale 1, and live audio. Both presentation streams covered `0x0C02..0x0D3E`; the validator reported matching metadata endpoints and matching audio terminal ModPos `0x0D3E`. The camera-source run produced 790 lit frames, no frame-ID gaps, zero renderer fallbacks, and zero audio underruns. Its presentation p50/p95/p99 was 14.269/14.416/14.507 ms for this single run.

The selected exact tail retains the red/orange textured foreground object against the tunnel; the matched camera-source tail renders that foreground much paler, with less visible texture contrast, while the tunnel remains legible. The exact tail also contains a separate palette-flash frame. This is a material visual difference, not an endpoint or renderer-fallback failure. The camera source intentionally changes radiance, but this capture does not establish that the authored preview exposure is approved. Keep P3 art review and per-scene visual approval open; do not treat same-host endpoint matching as historical image parity. Current images, timelines, metadata, and exact-control frames are under `port/build/visual-investigation-p3-exact-pair-20261201/`.

### 12.41 L15 P3 coordinate and background diagnosis (superseded, 2026-12-01)

The original diagnosis in this section misread the exact P3 sampler and is
superseded by §12.43. It incorrectly described the exact texel address as
`U * 256 + V` and therefore proposed transposing enhanced U/V. The captures and
test results from that attempt remain historical artifacts, but they do not
validate the current P3 mapping or the current lit appearance. The exact
assembly renderer and shipped `VOODKA.exe` were not changed.

### 12.42 L15 P1/P4/P8 geometry checkpoints and live control (binary 30b9, 2026-12-01)

These P1/P4/P8 runs used Release executable SHA-256
`30b974ae6eb78ccf88d35cb86be7c15080823e439d946af896a364d7ad899851` for P1,
P4, and P8 validation. P4 exact live capture and
per-read replay matched all 2,559 presentations and 5,276 ModPos reads with
identical raw-frame hashes. Camera-source replay aligned all 2,559 P4
presentations with zero mismatches and zero renderer fallbacks. P8 exact live
capture and replay matched all 2,693 presentations and 5,424 ModPos reads;
camera-source replay aligned all 2,693 presentations with zero mismatches and
zero renderer fallbacks.

The paired active checkpoints show the geometry that terminal captures had
missed. P4 at `0x0E18` renders the large faceted sphere; 148 of 148 replay
presentations aligned at VBL/ModPos and the renderer reported zero fallbacks.
P8 at `0x2600` renders the ship and planet; 2,185 of 2,185 prefix
presentations aligned, the requested ModPos had a renderer frame, and the
renderer reported zero fallbacks. The P4 terminal target `0x133E` illustrates
why requested presentation position and rendered geometry position must be
reported separately: the target presentation was present, but no new geometry
frame was submitted there. The last enhanced geometry frame was at `0x1200`,
whose exact-control image is a white transition. The sample validator now
records both the requested target and the last ModPos with an advancing
geometry frame.

P1 full live camera-source playback reached its pinned `0x0400` endpoint.
Exact-control metadata and audio terminal ModPos matched; both paths had zero
audio underruns. The enhanced run produced 1,452 lit frames with no frame-ID
gaps or renderer fallbacks. Presentation p50/p95/p99 was 14.182/15.160/15.807
ms in this single four-worker scale-1 run. Each path recorded one startup
ModPos decrease to `0x0002` (from `0x0005` enhanced and `0x0004` exact); QPC
and audio elapsed times stayed monotone in both. The terminal RGBA capture
shows the low-key head and logo, consistent with the current P1 source-texture
review; this is not art approval.

Full live camera-source playback with same-host exact controls then ran at
scale 1 and four workers. P4 reached its pinned `0x133E` endpoint with 1,759
lit frames, zero frame-ID gaps, zero fallbacks, and zero audio underruns; its
exact-control metadata and audio terminal ModPos matched. Presentation
p50/p95/p99 was 14.281/14.437/15.611 ms for this single run. P8 matched the
current exact control through presentation `0x2706` (two rows short of the
historical pinned `0x2708`); both audio timelines reached `0x2709` with zero
underruns. P8 produced 2,632 lit frames with no frame-ID gaps or fallbacks;
its presentation p50/p95/p99 was 14.280/14.417/14.519 ms. These are one-host
measurements, not timing improvements or target-class qualification. Full
scene-art approval, P8 historical comparison with compatible audio inputs,
and endpoint-audible synchronization remain open.

Current exact baselines and full paired live runs are under
`port/build/lighting-l15-20261201-p4-post-p3-fix/`,
`port/build/lighting-l15-20261201-p8-post-p3-fix/`,
`port/build/lighting-l15-20261201-p4-live-exact-control-postfix/`, and
`port/build/lighting-l15-20261201-p8-live-exact-control-postfix/`. The P1 live
control is under `port/build/lighting-l15-20261201-p1-live-exact-control-postfix/`.
P4 active-geometry and P8 ship/planet samples are under
`port/build/lighting-l15-20261201-p4-active-0E18-post-fix/` and
`port/build/lighting-l15-20261201-p8-active-2600-post-fix/`.

### 12.43 L15 P3 sampler correction and current-build lit review (2026-12-01)

The exact P3 face mapper swaps the packed 8.8 U/V words before forming its
row-major byte address, so the resulting texel index is `V * 256 + U`. The
enhanced sampler therefore consumes the original U/V lanes without
transposition. The material profile sends `attr1` to `map`, `attr0` to `lgmap`,
nearest-samples both raw indices, and adds them modulo 256 before palette
lookup. The earlier transpose hypothesis in §12.41 was incorrect. The exact
assembly sampler and shipped `VOODKA.exe` remain unchanged.

Implementation and fixture update: commit `627202a`
(`fix(renderer): correct P3 enhanced texture addressing`).

The adapter contract test now asserts the non-transposed UV selectors and uses
an asymmetric texel fixture; the depth/material fixture uses the same source
addressing. Current Release executable SHA-256 is
`d40e6645df74269b4b777ce260be780759d973fe6e49e605965108a98cca8090`. Exact P3
capture/replay matched all 931 presentations and 2,498 ModPos reads with zero
mismatches and identical raw-frame SHA-256
`a4b3579a54c839b90a5c17303e803bf97b4de817e720c8a0cf35b53873a82601`.

The full live camera-source P3 run reached the pinned `0x0D3E` endpoint on an
AMD Ryzen 5 3600 with four workers at scale 1. Its presentation metadata and
audio terminal ModPos matched the same-host exact control; both audio timelines
reached `0x0D3E`, with zero underruns. The enhanced run produced 792 lit frames,
no frame-ID gaps, and zero renderer fallback presentations. Its presentation
p50/p95/p99 was 14.270/14.423/14.523 ms in this one run. These figures are
single-host measurements, not a performance improvement or cross-CPU claim.

At active geometry checkpoint `0x0D10`, the corrected projected/unlit and
camera/unlit samples each aligned all 531 presentations with zero mismatches
or fallbacks; their images visually align with the exact reference. The
camera-source-lit sample also aligned all 531 presentations with no fallback,
but its image has a materially different highlight and apparent ring-overlap
pattern. Turning enhanced depth off changed 1,241 of 64,000 output pixels at
this checkpoint (mean absolute channel difference 1.08/1.45/1.06) and did not
remove that appearance, so depth selection alone does not explain it. Keep
P3's lit visual approval open; this is not a renderer fallback or timeline
failure, and no historical DOS image parity is claimed.

The normal-input audit at the time of this review found that P3's
`camera_transform_request` passed `n_vert_a` only to derive
`camera_uv0_double`; the camera triangle V2 payload had positions and UVs, not
shading normals. The legacy `n_rot_a` allocation is only two 16-bit words per
vertex, so it is not a validated three-component normal stream and must not be
reinterpreted as one. The follow-up in §12.44 adds a versioned camera-normal
output and triangle contract based on the authored source normals. Its
interpolation contract and tests are implemented, while visual approval
remains open.

The reproducible exact baseline, corrected projected/unlit sample, corrected
camera/unlit sample, corrected camera/lit sample, depth-off diagnostic, and
full live exact-control run are under
`port/build/lighting-l15-20261201-p3-uv-fix/`,
`port/build/lighting-l15-20261201-p3-uv-fix-projected-unlit/`,
`port/build/lighting-l15-20261201-p3-uv-fix-camera-legacy-unlit/`,
`port/build/lighting-l15-20261201-p3-uv-fix-camera-lit/`,
`port/build/lighting-l15-20261201-p3-depth-off-test/`, and
`port/build/lighting-l15-20261201-p3-uv-fix-live-exact-control/`.

Release validation used `port/build.ps1 -Config Release -Test -TestSuite All`
with Visual Studio 2026. The build succeeded and CTest ran 206 tests: 203
passed, zero failed, and three skipped. `cpu_renderer.crosscheck` and
`cpu_renderer.performance` skipped because AVX2/YMM state is unavailable on
this host; `pal.repro` skipped because the archival P3/P4/P8 OMF inputs are
absent. `render.enhanced_p3_scene`, `enhanced_renderer.unit`, and the related
lighting contract/math tests passed. This run validates the code and exact
fallback contracts; it does not close P3 lit visual approval or establish
cross-CPU performance.

### 12.44 L15 P3 smooth-normal input and current-build capture (2026-12-01)

P3 now requests the V2 scene transform with both legacy normal-derived UVs and
a tightly packed camera-space XYZ normal output. The helper applies the same
object-then-camera rotation used for positions; the existing inverse-object
normal-to-`lgmap` UV convention is unchanged. The V3 camera triangle adds three
double normal components per vertex. The lighting path perspective-correctly
interpolates and normalizes them, falls back to the geometric face normal for
invalid or zero-length inputs, and keeps valid normals in the face hemisphere.
P3 submits this version only in its floating camera-space path. P1/P4/P8 retain
the existing V2 flat-geometric-normal input, and P2/P5 are unchanged.

Release validation used Visual Studio 2026 on 2026-12-01. The Release build
succeeded and the complete CTest `All` suite passed 203 of 206 tests with zero
failures; `cpu_renderer.crosscheck`, `cpu_renderer.performance`, and
`pal.repro` were skipped under their documented AVX2 and archival-input gates.
The suite includes `enhanced_renderer.unit`, renderer contract/layout tests,
and P3 enhanced plus exact-reference scene smokes. The test run does not
establish a performance improvement. The captured Reference executable SHA-256
is `437cf8f445980ff4d10236ccf9fa1eca7f6379c34d6b668f2e2c151362dd0270`.

An event-trace camera-source replay used the exact P3 timeline and a valid
1,693-event ModPos-read prefix through `0x0D10`. It exited successfully,
recorded 531 presentations, consumed all 1,693 events with no overrun, and
reported 553 geometry routes, zero compatibility routes, and zero fallback
routes. The enhanced indexed/palette stream hash is
`a2b58d35df9fa73ee3cb663198b169a21486a823213defd2620c5e86571c5c7c`; this is
a repeatable camera-light capture, not a match to the exact indexed image.
Review images and raw output are under the ignored
`port/build/lighting-l15-20261201-p3-smoothnormals-verified-v3/` directory;
its `flat-baseline.png` preserves the superseded flat-normal comparison frame.

The reviewed enhanced sample preserves the recognizable tunnel ring and eye
form. Against the preceding flat-normal sample, 16,218 of 64,000 pixels
changed, with RGB mean absolute differences 7.42/7.49/6.58. Against the exact
frame at the same ModPos, 29,172 pixels differ (RGB mean absolute differences
27.75/31.39/27.70). Smooth normals change the highlight and overlap appearance
but do not establish parity or art approval. Full live and event-trace evidence,
including an unresolved palette-timing mismatch, is recorded in §12.45. Scene
art sign-off remains open. Exact DOS and shipped VOODKA rendering are unchanged.

### 12.45 L15 P3 full playback, event alignment, and palette-transition defect (2026-12-01)

The smooth-normal Release build completed a paced P3 playback through ModPos
`0x0D3E` with same-host exact control. The enhanced run recorded 940
presentations, 787 lit geometry frames, 153 compatibility presentations, zero
frame-ID gaps, zero renderer fallbacks, and zero audio underruns. Exact-control
metadata and audio endpoints matched. Presentation interval p50/p95/p99 was
14.266/14.437/14.556 ms on one AMD Ryzen 5 3600 run; this is a single paced
desktop observation, not a repeatable performance qualification or a renderer-
only timing measurement. The executable SHA-256 was
`437cf8f445980ff4d10236ccf9fa1eca7f6379c34d6b668f2e2c151362dd0270`.

A same-capture ModPos-read replay then aligned the exact and enhanced P3 runs
across the full selected range: 931 presentations, 2,501 read events, zero
sequence mismatches, and zero renderer fallback frames. The exact raw capture
and exact replay hashes matched (`4ed12d5fd617227f364ebc4065870978b74a603727cada26f23aef194162a882`).
The aligned enhanced replay produced 773 lit frames and four matched terminal
image pairs. A separate unlit prefix replay through `0x0D3E` aligned 925
presentations without sequence mismatch; it intentionally stopped before the
last eight trace reads and is therefore prefix evidence, not a complete trace
replay.

Visual inspection found an unresolved palette-timing defect at the P3 fade.
At the aligned `0x0D3B`/`0x0D3E` tail, exact indexed output resolves the current
palette to white, while enhanced unlit/camera-source output still shows colored
geometry. In this scene, `show` ends the enhanced frame before the subsequent
`GetModPos` path applies `pal_flash_current`; presentation therefore observes a
palette newer than the palette used to resolve the retained enhanced geometry.
The camera-source presentation route refreshes uncovered background pixels
from the current palette but does not re-resolve geometry colors. This is a
general late-palette-change contract gap in retained enhanced frames; the
observed P3 transition is its concrete reproducer. The likely code path is
identified in `enhanced_renderer.cpp` frame-palette snapshot and camera-source
presentation logic, but a generalized resolve/fallback policy and regression
fixture have not yet been implemented. Do not treat the camera-source image or
P3 art review as approved until the exact palette transition is represented
correctly and the aligned visual comparison is repeated.

The validation scripts previously called PowerShell's `Get-FileHash`, which is
not available in this host's PowerShell environment. The shared
`Get-Sha256Hex` helper now hashes files through a streaming .NET SHA-256 API;
its executable result matched the independently recorded digest above. The
full live capture and full event replay both completed after the helper change.
The raw capture, paired images, and JSON summaries are retained under the
ignored `port/build/lighting-l15-20261201-p3-*-r1/` directories as review
evidence; they are generated artifacts and are not source deliverables.

### 12.46 L15 late-palette fallback and current validation (2026-12-01)

The Release `All` suite was rebuilt after the deferred palette fallback and
regression fixture changes. All 206 registered tests completed with zero
failures: 203 passed and three were skipped. `cpu_renderer.crosscheck` and
`cpu_renderer.performance` skipped because AVX2/YMM state is unavailable on
this host; `pal.repro` skipped because the archival P3/P4/P8 OMF inputs are
absent. Enhanced P1-P8 and reference assembly P1-P8 scene smokes passed,
`enhanced_renderer.unit` passed, and `enhanced_renderer.performance` passed.
The benchmark is subsystem evidence, not a whole-demo FPS result.

The camera-source presentation path now retains the frame's indexed starting
surface and its submitted command list until presentation. It performs no
duplicate exact raster work for each submitted command. When a palette change
is detected, a uniform palette is resolved by writing index zero across the
indexed surface; all 256 entries map to the same RGB value, so this is
pixel-equivalent to any exact indexed image under that palette. For a
nonuniform change, queued commands are replayed once into the preallocated
indexed snapshot through each scene's exact callback, then pending sprite work
is applied. The worker context is copied into renderer-owned storage before
the caller's frame lifetime ends. The unit fixture verifies the uniform
mapping, deferred nonuniform replay, one-call behavior, and guard integrity.
The first callback experiment exposed a calling-convention defect: the P1/P3/P4/P8
assembly adapters read arguments from stack slots even though the renderer calls
them using the Windows x64 register ABI. The adapters now read worker/triangle/
material from RCX/RDX/R8, retain stack alignment, and preserve nonvolatile
registers clobbered by their rasterizer kernels. The live P8 run below validates
this correction; full nonuniform palette equivalence remains unproven.

Fresh paced P3/P4/P8 live runs used four workers on an AMD Ryzen 5 3600 and
same-host exact controls:

| Scene | Enhanced presentations | Lit frames | Compatibility | Fallbacks / frame gaps | Audio underruns (enhanced / exact) | p50/p95/p99 presentation interval |
|---|---:|---:|---:|---:|---:|---:|
| P3 | 944 | 789 | 234 | 0 / 0 | 0 / 0 | 14.272 / 14.449 / 14.554 ms |
| P4 | 2,585 | 1,765 | 823 | 0 / 0 | 0 / 0 | 14.278 / 14.412 / 14.575 ms |
| P8 | 2,709 | 2,629 | 153 | 0 / 0 | 0 / 0 | 14.279 / 14.416 / 14.513 ms |

P3/P4 reached their pinned metadata and audio endpoints. P8 reached ModPos
`0x2706` in both enhanced and current exact control, with both audio timelines
at `0x2709`; its historical `0x2708` endpoint remains a two-tick baseline
difference. These are individual paced desktop observations, not repeatable
frame-time or hardware qualification.

Raw indexed captures pair each presentation's pixels and palette. The
event-aligned P3 trace contains 78 uniform-palette presentations, P4 contains
five, and P8 contains nine enhanced versus eight exact-control samples because
the live runs sampled the transition at different presentation intervals.
Every entry in each selected palette has the same RGB value. Enhanced and exact
captures therefore resolve these full surfaces to the same color even where
their indexed byte values differ. P3's enhanced uniform-palette frames contain
only index zero; P4 and P8 contain other index values that map to that same
RGB. The four CPU RGBA diagnostic frames are not used to establish this
alignment because their metadata does not identify ModPos or palette epoch.
Captures and summaries are retained in the ignored
`port/build/lighting-l15-20261202-p3-context-replay-r1/`,
`port/build/lighting-l15-20261202-p4-context-replay-r1/`, and
`port/build/lighting-l15-20261202-p8-context-replay-r1/` directories.

This closes the reproduced uniform-white palette transition for P3/P4/P8; it
does not approve scene art or prove all-palette equivalence. Continue testing
nonuniform late-palette changes against aligned exact output, then perform
scene-art review and repeated timing sweeps across target CPU classes. The exact
shipped `VOODKA.exe`, original DOS sources, and reference release remain
unchanged.

### 12.47 L15 scene-specific palette replay callback ABI correction (2026-12-02)

The fallback now routes nonuniform late-palette reconstruction through the
immutable command's scene-specific exact callback. Its first P3 live attempt
crashed because the four assembly adapters used the wrong argument ABI. After
correcting the Windows x64 register arguments and preserving P8's R14/R15
nonvolatile state, Release build and the complete Release All suite passed:
206 tests, 203 passed and three skipped (`cpu_renderer.crosscheck` and
`cpu_renderer.performance` require AVX2/YMM support unavailable on this host;
`pal.repro` requires absent archival OMF inputs). The enhanced renderer
performance test passed in 126.29 seconds. These results validate this build,
not an improvement against a prior performance baseline.

P3, P4, and P8 full live runs completed without renderer fallbacks, audio
underruns, or frame-ID gaps. The final paired P8 run used four workers on an
AMD Ryzen 5 3600 and matched same-host exact control: both presentation streams
covered `0x2102..0x2706`, and both audio timelines reached `0x2709`. P8's
presentation metadata endpoint is two ticks earlier than the historical pinned
`0x2708`, matching the current exact control. P8 recorded 2,709 presentations,
2,631 enhanced frame events, 2,577 geometry-route frames, 151 compatibility
route frames, 2,631 lit frames, and zero fallback presentations. Its new
renderer interval p50/p95/p99 was 14.280/14.451/14.926 ms in this single run.
The capture and summary are retained in the ignored
`port/build/lighting-l15-20261202-p8-callback-abi-fixed-r2/` directory.

The P1 paired rerun reached `0x0011..0x0400` in both enhanced and exact control,
matched the audio terminal at `0x0400`, and had zero fallback presentations or
audio underruns. It recorded 1,907 presentations, 1,453 lit frames, and 454
compatibility-route presentations; its overall presentation interval p50/p95/p99
was 14.122/15.382/15.896 ms in this single run. Its timeline contained one
ModPos decrease, matching the exact control's one decrease: both transition
from `0x0005` to `0x0002` at startup (enhanced frames 32–33; exact frames
58–59). This shared startup rewind is not evidence of endpoint-audible sync,
which remains unqualified. Its capture and summary are retained in the ignored
`port/build/lighting-l15-20261202-p1-callback-abi-fixed-r2/` directory. The
current P1/P3/P4/P8 captures establish successful paired playback, not pixel
parity for arbitrary nonuniform palette transitions. Keep that parity gate,
scene-art review, and repeatable timing sweeps open. The exact shipped
`VOODKA.exe`, original DOS sources, and release archive remain unchanged.

### 12.48 L15 nonuniform fallback full-surface regression (2026-12-02)

The nonuniform late-palette renderer fixture now requires the P1 scene-specific
exact callback to run exactly once, verifies its command order, and compares
the complete 320x200 indexed target against the expected exact fallback surface
(the preserved `0x7f` background plus the callback's known write). Guard bytes
must remain intact. This covers the renderer-owned worker snapshot, palette
fallback target, row stride, callback dispatch, and untouched pixels in one
deterministic unit case. Release rebuilt successfully and
`enhanced_renderer.unit` passed in 16.41 seconds on the rebuilt binary. The
replay helper is named `replaySceneExactFallbackCommands` to describe the
scene-specific exact path it dispatches.

A same-build P3 exact event capture and replay reproduced all 929 indexed
presentations byte-for-byte, consuming all 2,500 ModPos reads with no overrun.
Its aligned camera-source replay matched all 929 VBL/ModPos presentation rows,
consumed the same 2,500 reads, rendered 773 lit frames, and reported zero
renderer fallback frames. A bounded replay through ModPos `0x0D21` aligned all
651 presentation rows and produced four paired exact/enhanced RGBA samples. The
new P3 image is a lit 3D renderer result and is intentionally not pixel-equal
to the archival indexed output. These whole-scene replays do not force a
nonuniform palette change between frame setup and presentation; the new unit
fixture validates that specific fallback branch. Exact callback parity for
all four production assembly adapters under forced nonuniform transitions,
broader transition coverage, scene-art approval, and target-class timing remain
open. The full event capture and aligned sample are retained in the ignored
`port/build/lighting-l15-20261202-p3-event-replay-nonuniform-r1/` and
`port/build/lighting-l15-20261202-p3-nonuniform-sample-D21-r1/` directories.

### 12.49 L15 P4 active-frame visual checkpoint (2026-12-02)

The P4 same-build exact event capture and replay reproduced all 2,563 indexed
presentations byte-for-byte, consuming 5,302 ModPos reads without overrun. The
aligned camera-source replay matched all 2,563 VBL/ModPos rows, rendered 1,741
lit frames, and reported zero renderer fallback frames. A bounded sample through
ModPos `0x0F00` aligned all 428 presentation rows and ended on an active P4
geometry frame. The paired output shows the 3D processor scene and its
surrounding environment in both exact and enhanced paths; the enhanced frame
uses the camera-source light. This provides a representative active-scene
visual checkpoint separate from the pure-white outro tail. It is not scene-art
approval or a performance comparison. Captures are retained under the ignored
`port/build/lighting-l15-20261202-p4-event-replay-visual-r1/` and
`port/build/lighting-l15-20261202-p4-active-sample-0F00-r1/` directories.

### 12.50 L15 P8 active-frame visual checkpoint (2026-12-02)

The P8 same-build exact event capture and replay reproduced all 2,694 indexed
presentations byte-for-byte, consuming all 5,426 ModPos reads with no overrun.
Its aligned camera-source replay matched all 2,694 VBL/ModPos rows, rendered
2,616 lit frames, and reported zero renderer fallback frames. A bounded replay
through ModPos `0x2400` aligned all 1,311 presentation rows and ended on active
P8 geometry. The paired image shows the lamp/ring mesh and environment in the
enhanced renderer, separate from the text/effect outro tail. This is a visual
checkpoint, not scene-art approval, historical playback parity, or a timing
qualification. Evidence is retained in the ignored
`port/build/lighting-l15-20261202-p8-event-replay-visual-r1/` and
`port/build/lighting-l15-20261202-p8-active-sample-2400-r1/` directories.

### 12.51 L15 P1 active-frame visual checkpoint (2026-12-02)

The P1 same-build exact event capture and replay reproduced all 1,907 indexed
presentations byte-for-byte, consuming all 5,058 ModPos reads without overrun.
Its aligned camera-source replay matched all 1,907 VBL/ModPos rows, rendered
1,453 lit frames, and reported zero renderer fallback frames. A bounded replay
through ModPos `0x0200` aligned all 779 presentation rows and ended on active
P1 geometry. The paired image shows the eye/glass mesh and authored logo in the
enhanced output, with the camera-source light producing visible highlights.
This checkpoint is visual evidence, not art approval or historical exact
parity. Captures are retained in the ignored
`port/build/lighting-l15-20261202-p1-event-replay-visual-r1/` and
`port/build/lighting-l15-20261202-p1-active-sample-0200-r1/` directories.

### 12.52 L15 Release All verification on current head (2026-12-02)

On commit `153fbfa`, `.\port\build.ps1 -Config Release -Test -TestSuite All`
rebuilt successfully and completed all 206 registered tests: 203 passed, three
skipped, zero failed. `enhanced_renderer.unit`, including the full-surface
nonuniform fallback regression, passed in 15.49 seconds. The
`enhanced_renderer.performance` test passed in 121.59 seconds; that test's
duration is not a frame-time or whole-demo performance result. The skipped
tests were `cpu_renderer.crosscheck` and `cpu_renderer.performance` because
AVX2/YMM validation was unavailable on this host, plus `pal.repro` because the
archival P3/P4/P8 OMF inputs are absent. This validates the current Release All
suite but does not close the production assembly forced-palette, art-review,
historical playback, endpoint-audible, or cross-CPU timing gates.

### 12.53 Repository cleanup and post-cleanup Release All verification (2026-12-01)

Removed 19 unreferenced intermediate capture/build directories from the ignored
`port/build/` tree (about 3.03 GiB) and `port/tools/validate/__pycache__/`.
These were superseded P3 normal/unlit samples and intermediate palette/callback
experiments; all capture directories named as evidence in this document and the
current `port/build/Release/` build were retained. No tracked source or archival
files were removed.

On source commit `11b3103`, `rtk proxy powershell -NoProfile -File
.\port\build.ps1 -Config Release -Test -TestSuite All` rebuilt successfully
and passed all 206 registered tests: 203 passed, three skipped, zero failed.
All 88 Integration-labeled checks passed. The two skipped CPU renderer tests
remain gated because AVX2/YMM validation is unavailable on this host;
`pal.repro` remains skipped because the archival P3/P4/P8 OMF inputs are absent.
`enhanced_renderer.unit` passed in 15.71 seconds and
`enhanced_renderer.performance` passed in 126.95 seconds; these are test
durations, not measured frame times. This confirms cleanup did not affect the
build or test closure. It does not provide new scene-art approval, target-CPU
performance qualification, or endpoint-audible synchronization evidence.

### 12.54 L15 production exact-callback ABI coverage (2026-12-01)

The P1/P3/P4/P8 palette-replay adapters now live in the small shared Demo
assembly module `port/demo/voodka/scenes/shared_vr/exact_scene_callbacks.asm`.
The callbacks retain their existing `vk_p*_draw_triangle` entrypoints and
worker-owned scratch behavior. P3 and P8 gained link-visible aliases at their
existing raster-kernel entry labels; no triangle, material, or pixel algorithm
changed.
The exact DOS source and shipped classic renderer remain untouched.

`renderer.scene_exact_callback_abi` compiles this production NASM module into a
focused test executable and stubs only the raster-kernel boundary. It verifies
that P1/P3/P8 pass intact, non-overlapping triangle and material copies inside
the worker scratch, and that P4 passes the expected legacy draw record, texture,
target, and color offset from worker scratch. All four calls dispatch once and
preserve the immutable input records. This is adapter/ABI evidence; because the
test stubs the raster kernels, it does not prove forced-nonuniform palette
pixel parity or replace scene captures and art review.

On commit `de45e1e`, `rtk proxy powershell -NoProfile -File
.\port\build.ps1 -Config Release -Test -TestSuite All` rebuilt `VOODKA.exe`
and `VOODKA_REFERENCE.exe` and passed all 207 registered tests: 204 passed,
three skipped, zero failed. The new ABI check passed, all 88
Integration-labeled checks passed, and the enhanced renderer performance test
completed in 116.66 seconds (test duration, not frame-time evidence). The skips
were the two AVX2/YMM-gated CPU renderer tests and `pal.repro` with absent
archival P3/P4/P8 OMF inputs. L15 remains open for forced-palette production
pixel parity, scene-art approval, historical playback comparison,
endpoint-audible synchronization, and target-CPU timing qualification.

Finalization revalidation on the same source commit `de45e1e` rebuilt the
Release targets and again passed all 207 tests: 204 passed, three skipped,
zero failed. All 88 Integration-labeled checks passed; the enhanced renderer
performance test took 118.51 seconds. The skips remain the two AVX2/YMM-gated
CPU renderer tests and `pal.repro` with absent archival P3/P4/P8 OMF inputs.
This verifies the current cleanup and source state without qualifying visual
approval, cross-CPU frame time, or endpoint-audible synchronization.

### 12.55 L15 enhanced renderer fallback integration through production adapters (2026-12-01)

The enhanced-renderer self-test now links the same production NASM callback
module used by the Demo library. Its former C++ scene callback substitutes have
been removed. P1 dispatch terminates at the `vk_tm_face` raster-kernel stub;
P3, P4, and P8 terminate at stubs matching their production raster-kernel
signatures. The existing nonuniform late-palette full-surface fixture now
exercises the renderer's queued immutable command, palette transition, scene
callback selection, worker-scratch record copy, and kernel dispatch through the
real P1 adapter. Scene adapter tests likewise traverse the production adapters
for P1/P3/P4/P8.

The kernel stubs only record dispatch/order and write a deterministic test
pixel. They do not invoke the production raster kernels, so this closes the
renderer-to-adapter path and supplements the separate adapter ABI test, but it
does not establish forced-nonuniform production pixel parity, visual quality,
or frame-time improvement. The test target links the shared NASM module; the
shipped executable and exact DOS source are unchanged.

On the working tree based on commit `1dac87c`, Release All rebuilt the product
and test targets and passed all 207 registered tests: 204 passed, three skipped,
zero failed. All 88 Integration-labeled checks passed, including assembly exact
playback, enhanced P1–P8 scenes, reference P1–P8 scenes, audio pause/close,
WASAPI stability, and the exact-renderer opt-out. The enhanced renderer
performance test took 118.35 seconds; this is test duration, not a frame-time
measurement. The skips were `cpu_renderer.crosscheck` and
`cpu_renderer.performance` without AVX2/YMM validation on this host, and
`pal.repro` without archival P3/P4/P8 OMF inputs. L15 remains open for forced
nonuniform production pixel parity, scene-art review, historical playback
comparison, endpoint-audible synchronization, and target-class timing.

### 12.56 L15 P1/P4 exact callback production-raster output parity (2026-12-01)

Added `renderer.scene_exact_callback_raster`, a focused Release unit test that
links the production shared callback module with the real Engine P1 indexed
texture rasterizer and the real P4 textured-triangle rasterizer. For each
scene, it renders the same triangle/material once by calling the exact raster
kernel directly and once through the production scene callback. The complete
guarded target buffers match byte-for-byte, both paths modify the image, input
records remain unchanged, and both outer guard regions remain intact. P3/P8
kernel entrypoints are inert stubs in this target because those kernels remain
inside larger scene assembly objects; their callback ABI and renderer dispatch
are covered separately by §§12.54–12.55.

This verifies P1/P4 adapter-to-production-kernel output parity for a deterministic
single-triangle fixture. It does not force a renderer-time nonuniform palette
transition through the real rasterizers, qualify scene art, cover P3/P8 raster
output, or provide performance evidence; those remain open.

Release All on the working tree based on commit `0b5fb03` rebuilt all product
and validation targets and passed all 208 registered tests: 205 passed, three
skipped, zero failed. All 88 Integration-labeled checks passed. The new
`renderer.scene_exact_callback_raster` test passed in 0.06 seconds; the
enhanced-renderer performance test took 132.58 seconds, which is test duration
only. The skips remain the two AVX2/YMM-gated CPU renderer tests and `pal.repro`
without archival P3/P4/P8 OMF inputs. The shipped executable and exact DOS
source remain unchanged.

### 12.57 L15 all-scene exact callback raster output parity (2026-12-01)

The P3 dual-texture face kernel and P8 indexed texture face kernel are now
shared assembly includes used by both their production scene assembly and the
isolated callback raster test. Their production call sites retain the same
worker/triangle/material register contract and raster code. P3's slope helper
remains with its face kernel; P8 continues to use the P8-owned worker scratch
record prepared by its callback.

`renderer.scene_exact_callback_raster` now compares P1, P3, P4, and P8
production scene callback output with direct calls into each production raster
kernel. It compares each complete indexed target including guard regions,
requires visible pixel writes, and verifies submitted records remain immutable
at the callback boundary. The P3 direct path uses a private triangle copy
because that legacy kernel mutates its raster input; the P8 direct-call helper
sets up the same frame and worker scratch layout consumed by the kernel. These
are deterministic single-triangle parity fixtures. They do not force a
renderer-time nonuniform palette transition through the real kernels, validate
scene art, or provide performance evidence; those L15 gates remain open. The
archival DOS source and shipped classic renderer are unchanged.

Release All on the working tree based on commit `d688971` rebuilt the exact,
Reference, enhanced, and test targets and passed all 208 registered tests: 205
passed, three skipped, zero failed. All 88 Integration-labeled checks passed,
including P3/P8 exact and enhanced scene playback. The four-kernel parity test
passed in 0.09 seconds; `enhanced_renderer.performance` took 123.41 seconds,
which is test duration only. The skips remain the two AVX2/YMM-gated CPU renderer
tests and `pal.repro` without archival P3/P4/P8 OMF inputs.

After the full run, the unused P3 local face-label alias was removed and the
test wrapper dimensions were tied to the renderer ABI constants. Rebuilding
`VOODKA_REFERENCE` and the kernel test succeeded; the callback ABI, four-kernel
parity test, and enhanced/reference P3/P8 scene tests all passed again (6/6).

### 12.58 Repository cleanup and final Release All validation (2026-12-01)

The final cleanup removed two ignored generated directories that are not cited
by the active documentation: `port/build/p2-unneeded-attribute-optimized-r1-20261201/`
and `port/build/camera-source-default-smoke/` (about 274 MiB combined), plus
the generated `port/tools/validate/__pycache__/`. All ignored capture,
benchmark, and report directories referenced as evidence in the active docs
were retained, along with the current `port/build/Release/` build tree. No
tracked archival or source files were removed.

After the final source and documentation changes, `rtk proxy powershell
-NoProfile -File .\port\build.ps1 -Config Release -Test -TestSuite All`
rebuilt successfully and ran all 208 registered tests: 205 passed, three
skipped, zero failed. All 88 Integration-labeled checks passed. The new
`renderer.scene_exact_callback_raster` test passed in 0.08 seconds; the
enhanced-renderer performance test took 134.94 seconds, which is test duration
only and not a frame-time result. Skips were `cpu_renderer.crosscheck` and
`cpu_renderer.performance` without AVX2/YMM validation on this host, plus
`pal.repro` without archival P3/P4/P8 OMF inputs. This run validates the build
and test closure; open L15 visual, historical playback, endpoint-audible, and
target-class timing gates remain open.

### 12.59 L15 renderer-time nonuniform palette replay through production kernels (2026-12-02)

The enhanced-renderer serial self-test now forces a nonuniform DAC palette
change after camera-source-lit frames for P1, P3, P4, and P8. Each scene
submits two overlapping commands, reaches presentation without an enhanced
fallback, then triggers the deferred indexed exact replay. The real production
scene adapters execute the real P1/P3/P4/P8 raster kernels; alternate kernel
symbols and a P8 scratch adapter let the existing self-test observation stubs
dispatch to those kernels only for this fixture.

For each scene, the test renders the same ordered commands directly through
the production exact callbacks into an independent guarded 320x200 target. It
requires exactly two replay dispatches, visible exact writes, zero fallback
and nonzero shaded samples from the camera-lit frame, the compatibility
presentation result for the palette transition, byte equality of the complete
logical indexed surface, and intact target/padding guards. The final targeted
`enhanced_renderer.unit` rerun passed with these dispatch-count assertions
enabled (15.69 seconds). The immediately preceding Release All run passed all
208 tests: 205 passed, three skipped, zero failed; all 88 Integration-labeled
checks passed. Its enhanced-renderer performance test took 138.65 seconds,
which is test duration only, not a frame-time result.

This closes the deterministic two-command renderer-time production-kernel
parity fixture for the four projected scene routes. It does not cover every
material/pass combination in a full scene, approve the camera-source art,
establish historical playback parity, prove endpoint-audible synchronization,
or qualify target-class timing. No rendering performance improvement is
claimed. The exact DOS source and shipped classic renderer are unchanged.

### 12.60 Repository cleanup and final Release All validation (2026-12-02)

Removed eight uncited, top-level diagnostic/contact-sheet files from the
ignored `port/build/` tree (2,419,478 bytes total) and the generated
`port/tools/validate/__pycache__/` bytecode cache. The dated capture, benchmark,
and report directories remain because the active documentation cites them as
validation evidence; the current `port/build/Release/` build also remains for
the documented build/run/test workflow. No tracked archival, source, or test
fixture files were removed. The `port/build/` tree therefore remains large;
its cited evidence is intentionally retained rather than orphaned from its
record.

After the renderer test change and cleanup, `.\port\build.ps1 -Config Release -Test -TestSuite All`
rebuilt successfully and passed all 208 tests:
205 passed, three skipped, zero failed. All 88 Integration-labeled checks
passed. The skips were the AVX2/YMM-gated CPU renderer crosscheck and
performance tests, plus `pal.repro` without the archival P3/P4/P8 OMF inputs.
`enhanced_renderer.unit`, scene exact callback ABI/raster parity, renderer
lighting math/environment/AO/temporal/BVH contracts, enhanced scene playback,
exact opt-out, and integration playback checks passed. The
`enhanced_renderer.performance` test took 122.80 seconds; this is test runtime,
not a frame-time or performance result. No new scene-art approval, target-CPU
timing, historical playback, or endpoint-audible synchronization gate is
claimed complete.

### 12.61 L15 current-build P2/P5 full-scene event replay and active samples (2026-12-02)

Using the Release `VOODKA_REFERENCE.exe` with SHA-256
`1da38a983fd639c405d1cce3f79802dc6f3028578a1490a84cf44a377c5544f3`, the
exact capture and event replay matched byte-for-byte before camera-source
rendering. The enhanced camera-source replay used the same timeline and
per-read ModPos tape and aligned every presentation row with the exact capture:

| Scene | Exact/replay presentations | ModPos reads consumed | Lit renderer frames | Presentation mismatches | Renderer fallbacks | Exact raw SHA-256 |
|---|---:|---:|---:|---:|---:|---|
| P2 | 3,517 / 3,517 | 10,488 / 10,488 | 3,388 | 0 | 0 | `6476d2797520ea6c050b10bd1945fed52cf69029914bcf0ca8d2820e52ec1cd7` |
| P5 | 3,421 / 3,421 | 7,400 / 7,400 | 2,629 | 0 | 0 | `a992e10a321a582ca2d658ad64a9b575d8540c3e499bfc7932f1e81a7060d876` |

Both runs reported zero event-trace overruns and identical exact capture/replay
raw hashes. The camera-source output hashes were
`2908b4bb60958afcdc9c8810f59053fff8c6bf551fce091c4a93d855f63bc25c` (P2) and
`f641a27ad3de5f983ac8149eb880aea8b7f7695594f4c8438a062a05a5bbac0f` (P5).
Active-geometry prefix replays also aligned through P2 `0x0900` (2,206
presentations, 2,077 lit frames) and P5 `0x1A00` (2,548 presentations, 1,756
lit frames), with zero presentation mismatches, ModPos overruns, or renderer
fallbacks. The sample prefixes intentionally consume only the trace up to the
requested active checkpoint. Their paired exact/enhanced images confirm the
P2 environment geometry and P5 torus render as 3D camera-source output; the
different radiance is expected and is not exact-pixel parity.

Full-run captures and active checkpoints are retained under
`port/build/lighting-l15-20261202-p2-event-replay-current-r1/`,
`port/build/lighting-l15-20261202-p5-event-replay-current-r1/`,
`port/build/lighting-l15-20261202-p2-active-0900-current-r1/`, and
`port/build/lighting-l15-20261202-p5-active-1A00-current-r1/`. These are
same-host event-replay and visual-checkpoint results. The captures do not
exercise endpoint-audible timing, compare against historical full-scene
baselines, establish target-class frame-time, or grant scene-art approval.

### 12.62 L15 palette-resolved P1-P5/P8 replay review and validator cleanup (2026-12-02)

The current Release `VOODKA_REFERENCE.exe` (`1da38a983fd639c405d1cce3f79802dc6f3028578a1490a84cf44a377c5544f3`) was replayed using each exact capture's timeline and per-read ModPos tape. The validator now compares captured DAC palettes for every aligned presentation and converts the enhanced indexed surface with its captured palette for the review image. Pre-presentation enhanced CPU RGBA samples remain available as separately labeled diagnostics; they are not treated as final presented output.

| Scene | Aligned presentations | ModPos reads | Lit frames | Uniform-palette pairs resolved to exact RGB | Palette mismatches | Renderer fallbacks | Exact capture SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---|
| P1 | 1,907 | 5,055 | 1,453 | 0 / 0 | 0 | 0 | `cc78778ddf9745d9a0eaa85b99ce3856181c1e8cef2b620806015d2101041851` |
| P2 | 3,517 | 10,485 | 3,388 | 11 / 11 | 0 | 0 | `59986f0b49e8f4bd717566d7da2594d3870fbfd5473eda1d037ebab0327b5266` |
| P3 | 930 | 2,495 | 772 | 79 / 79 | 0 | 0 | `a6af7009da105516da55636820e4041f7d8478ef56250c9332836c4b94277a60` |
| P4 | 2,568 | 5,306 | 1,748 | 5 / 5 | 0 | 0 | `7cd6b0fe309d8771a097a2f3495d5c82ca6af682bf54b6bd9ab015dc5a925569` |
| P5 | 3,421 | 7,403 | 2,629 | 15 / 15 | 0 | 0 | `30410ce0ccd8835214f6da2ad2be3374caa1ce60f1b63f5fbdfe60e19a716eb3` |
| P8 | 2,696 | 5,432 | 2,618 | 8 / 8 | 0 | 0 | `d100702bcb22d0f84245a0c63c4c9615997bfb05882f7925cce4f46f708335eb` |

All six runs had zero presentation-sequence mismatches, replay overruns, palette byte/hash mismatches, and renderer fallbacks. P3's frame at ModPos `0x0D3E` is indeed uniformly white in the captured indexed output after its DAC palette is applied, matching the exact control. The earlier colorful RGBA diagnostic represented pre-presentation lighting and therefore did not describe the visible frame. A separate P3 active checkpoint at `0x0C37` shows lit tunnel geometry; this resolves the apparent disagreement between the diagnostic and the presented capture but does not constitute art approval. The P4 current run also completed successfully; its first palette-validator attempt had failed before camera-source replay because the exact event trace was incomplete, and was replaced by the successful 5,306-read run recorded here.

The exact and camera-source presentation images, palette-resolved pairs, and per-scene summaries are retained in the corresponding ignored `port/build/lighting-l15-20261202-p*-palette-validated-current-*` directories. This is same-host presentation/timeline evidence, not historical full-scene parity, endpoint-audible synchronization, scene-art approval, or target-class performance qualification. Forced nonuniform full-scene palette-transition coverage remains open; the production-kernel two-command fixture in §12.59 covers that separate deterministic case. No performance gain is claimed.

### 12.63 Repository finalization and current Release All validation (2026-12-02)

Removed the uncited failed P4 retry directory `port/build/lighting-l15-20261202-p4-palette-validated-current-r1/` (254,869,749 bytes) after the replacement P4 run passed, plus the generated `port/tools/validate/__pycache__/` (24,837 bytes). The successful P1/P2/P3/P4/P5/P8 replay directories and the active Release build were retained as referenced evidence and required build output. No tracked source, archival, test, or runtime input files were removed.

After the validator and documentation changes, `rtk proxy powershell -NoProfile -File .\port\build.ps1 -Config Release -Test -TestSuite All` configured and rebuilt Release successfully. CTest passed all 208 registered tests: 205 passed, three skipped, zero failed. All 88 Integration-labeled checks passed. The skips were `cpu_renderer.crosscheck` and `cpu_renderer.performance` because AVX2/YMM validation is unavailable on this host, and `pal.repro` because archival P3/P4/P8 OMF inputs are absent. `enhanced_renderer.performance` took 122.53 seconds of test runtime; that is not a frame-time or performance result. A PowerShell parser check and `git diff --check` also passed. No scene-art, historical full-scene parity, endpoint-audible synchronization, or target-class performance gate is closed by this run.

### 12.64 L15 camera-source depth-test integration invariant (2026-12-02)

The palette-resolved P1/P2/P3/P4/P5/P8 captures also record enhanced depth
statistics. On each newly rendered camera-source frame, the captured
`depth_status` is active and both prepared and effective depth-tested primitive
counts are nonzero. The P5 run contains 792 compatibility/effect presentations
outside the enhanced mesh batch; its 2,629 new renderer frames all use depth.

| Scene | Camera-source presentations | New renderer frames | Depth-tested frames | Frames missing active depth |
|---|---:|---:|---:|---:|
| P1 | 1,907 | 1,453 | 1,453 | 0 |
| P2 | 3,517 | 3,388 | 3,388 | 0 |
| P3 | 930 | 772 | 772 | 0 |
| P4 | 2,568 | 1,748 | 1,748 | 0 |
| P5 | 3,421 | 2,629 | 2,629 | 0 |
| P8 | 2,696 | 2,618 | 2,618 | 0 |

`reference_modpos_read_replay.ps1` now rejects a camera-source capture if any
new renderer frame lacks `VK_ENHANCED_DEPTH_STATUS_ACTIVE` or has zero prepared
or effective depth-tested primitives. The updated validator passed its complete
P3 exact/event/camera-source replay: 930 aligned presentations, 2,492 ModPos
reads consumed, 772 lit and depth-tested renderer frames, zero palette or
sequence mismatches, and zero fallback. The other five current capture CSVs
were checked against the same invariant and also have zero violations. This
confirms existing depth integration; it does not add HZB occlusion, world-space
camera-mesh caster identity, shadow quality, or a frame-time improvement.

For visual review, presentation 375 at ModPos `0x0C37` was converted from the
captured indexed surfaces and their DAC palettes. The active P3 tunnel is
visible in both exact and camera-source images. Their palettes match, while
14,420 of 64,000 indices differ (22.53%); after the project's DAC-to-RGB
conversion, mean absolute per-channel error is 9.698/255 and the 95th-percentile
absolute channel error is 57/255. This is a one-frame comparison, not a visual
approval threshold. The images are retained at
`port/build/lighting-l15-20261202-p3-depth-assert-r1/camera-source/paired-images/active-0C37/`.

The exact-path visual and depth contract is unchanged. Earlier statements in
§2.1, §8.3, and the risk table that implied P1/P3/P4/P8 camera meshes lacked
opaque depth are superseded by this current evidence and
[`DEPTH_ORDERING_ARCHITECTURE.md`](DEPTH_ORDERING_ARCHITECTURE.md). General
shadow-map/BVH integration still requires authoritative world-space positions
and stable caster identity; camera-space depth alone does not provide either.

### 12.65 Repository cleanup and final Release All validation (2026-12-02)

An initial targeted cleanup removed six unreferenced, superseded P2 full-scene
retry folders from ignored build output: `p2-lighting-full-scene-live-20261130/`,
`p2-lighting-full-scene-script-20261130/`, and its `r3` through `r6` retries.
Together they held 1,394,267,551 bytes of raw run outputs. The final cleanup
used the guarded `-Clean` option to clear prior output before a fresh build;
after validation, a target-checked removal deleted the regenerated ignored
`port/build/` tree, including executables, captures, reports, temporary run
data, and CMake intermediates. Recreate these outputs with the documented
build and validation commands. No tracked source, archive, fixture, or runtime
input was removed.

The L15 summary now distinguishes the earlier full paced P3 run (787 lit
frames) from the later exact/event/camera-source replay (930 aligned
presentations, 2,492 ModPos reads, and 772 lit depth-tested frames). These are
different validation runs and should not be combined into one frame count.

After cleanup, `rtk proxy pwsh -NoLogo -NoProfile -File .\port\build.ps1
-Config Release -Clean -Test -TestSuite All` completed a fresh Release build and
the full local matrix: 203 registered tests, 201 passed, two skipped, zero
failed. All 88 Integration-labeled checks passed. `cpu_renderer.crosscheck`
skipped because AVX2/YMM is unavailable on this host; `pal.repro` skipped
because archival P3/P4/P8 OMF inputs are absent. The build emitted existing
MSVC secure-CRT and aligned-structure warnings. Generated outputs were removed
again after validation. `git diff --check` passed. Scene-art approval,
historical full-scene parity, endpoint-audible synchronization, and target
class timing remain open.

### 12.66 L15 forced nonuniform full-scene palette transition probe (2026-12-02)

The Reference-only `--diag-nonuniform-palette-modpos=0xNNNN` option and
`reference_modpos_read_replay.ps1 -NonuniformPaletteTransitionModPos` force a
nonuniform DAC palette at a selected presentation and require the
camera-source path to enter the exact-compatibility fallback. The option is
compiled only into the Reference executable; the shipped exact renderer has
no such diagnostic path. A just-in-time indexed snapshot was tested to retain
the latest scene background, then reverted because the enhanced pass had
already rewritten the indexed target by presentation and the production
kernel unit parity fixture failed. The current renderer retains its
frame-start snapshot and passes that fixture; the live-scene background gap
therefore remains unresolved.

The initial bounded P1 run at `0x0200` and full-scene P3 run at `0x0C37` both
reached compatibility route 2 and replayed their eligible commands (543/543
for P1; 317/317 triangles for P3), but neither produced an indexed frame equal
to its paired exact capture. P1 camera/exact FNV-1a index hashes were
`37fd5823f39af14a` / `dba3442f1daacb4d`; P3 hashes were
`f0d799255bf3a16d` / `1da4b3838925cd7c`. The P3 route's source index hash
before replay was `5be50be1076860a1`. This is a confirmed parity failure,
not a completed acceptance gate. The P1 probe also failed with the legacy
transform selected, so scene transform alone does not explain the mismatch.

A later P1 repeat (`lighting-l15-20261202-p1-nonuniform-current-r4`) replayed
the exact capture deterministically: 1,906 presentations, 5,058 ModPos reads,
zero replay overruns, and zero exact capture/replay image or palette mismatches.
At the forced transition, fallback again replayed all 543 eligible commands,
but its camera-source index hash (`bfcc4bd2bdccdeb8`) still differed from the
paired exact hash (`dba3442f1daacb4d`). A Reference-only diagnostic fingerprinted
the one unique fallback texture view and found no texture bytes changed between
submission and replay. The indexed snapshot changed from
`c68bf664efa3e525` before the frame's draw commands to
`786cc9b41f5e18ff` after fallback replay. This rules out mutable texture
contents as the cause for this run; it does not identify which replay inputs
or omitted scene operations cause the remaining index mismatch. The diagnostic
was temporary and has been removed from the working tree.

At the time of those initial probes, the just-in-time-snapshot visual samples
retained the expected scene backgrounds; P1 showed a material color discrepancy
and P3 had remaining geometry/detail differences. Route and eligible-command
telemetry proved fallback selection and replay coverage, not equivalent
callback inputs or outputs. The later P1 span result resolves only the selected
`0x0200` index-hash checkpoint; broad P1 indexed parity and P3 remain open
(§12.67). The harness deliberately returns failure on any hash mismatch.
Evidence is
retained in the ignored
`port/build/lighting-l15-20261202-p1-nonuniform-fullscene-r1/` and
`port/build/lighting-l15-20261202-p3-nonuniform-fullscene-r3/` directories;
earlier P3 attempts are retained as debugging history. Do not mark the forced
nonuniform full-scene parity gate complete until these comparisons pass or a
documented compatibility contract establishes a narrower valid comparison.

At this investigation checkpoint, the production exact-kernel fixture passed
with frame-start snapshot behavior, but the P3 full-scene hash mismatch was
outside that fixture's coverage. The later P3 transition result is documented
in §12.69; broader P3 indexed parity remains open.

### 12.67 P1 direct indexed-band replay for forced palette transition (2026-12-02)

Source tracing found that P1 `copy()` writes two INDEX8 bands directly into
the backbuffer after the enhanced frame-start snapshot. Those writes were not
represented by queued triangle or sprite commands, so the exact compatibility
replay omitted them. The P1 source now submits a bounded, ordered V1 batch of
linear INDEX8 spans after retaining its original classic writes: per row, the
left band applies modulo-256 `ADD_OFFSET`, then a two-pixel border `SET`; the
right band uses the same ordering with its own offset and color. The enhanced
renderer copies validated commands into fixed storage and applies them after
exact geometry replay; exact builds accept the capture-only call as a no-op.
The batch has at most 800 records and performs no per-frame allocation. Unit
coverage verifies ordered overlap, modulo wrapping, bounds, and no mutation on
invalid input.

The clean Release executable
`9ec294dabf05e06217596047928fdf6b060cb4d098c1996b9766ecc53d9cdc67` passed the
full P1 exact/camera-source event replay at the forced transition `0x0200`:
1,906 aligned presentations, 5,052 ModPos reads, zero replay overruns, zero
presentation-sequence or palette mismatches, and an exact indexed-image hash
match at the forced transition checkpoint. All 1,452 lit frames were
depth-tested; the renderer reported zero fallback frames. The whole exact
capture replay was repeatable (capture/replay SHA-256
`aae5850cef9936812e18b46324e10acc4c7949e7a565cb5378f16fd7e8a6cc84`). This
validates the targeted P1 transition and exact replay behavior; it does not
establish whole-scene P1 indexed parity, P3 transition parity, scene-art
approval, or a performance improvement. The reproducible command was:

```powershell
.\port\tools\validate\reference_modpos_read_replay.ps1 -Scene P1 -OutputDirectory .\port\build\lighting-l15-20261202-p1-span-fallback-r2 -CameraSourceReplay -NonuniformPaletteTransitionModPos 0x0200 -Workers 4 -TimeoutSeconds 600
```

The Release All run on the same source revision completed all 203 registered
tests: 201 passed, zero failed, and two skipped. `cpu_renderer.crosscheck`
skipped because AVX2/YMM was unavailable; `pal.repro` skipped because archival
P3/P4/P8 OMF inputs are absent. All 88 Integration-labeled checks passed.
`git diff --check` passed after the documentation updates and generated-output
cleanup. Build products and temporary captures remain reproducible and are
removed after recording this evidence.

### 12.68 P3 complete-surface fallback prototype review (2026-12-02)

The next P3 investigation tested two hypotheses for the `0x0C37` forced
nonuniform transition: that a copied full INDEX8 surface could restore the
background, and that running the exact P3 face kernel into the rolling legacy
ring during camera submission could reconstruct the missing scene history.
The prototype added a bounded full-surface copy ABI and a P3-only shadow draw.
It was not retained because the parity acceptance criterion still failed.

The Release event replay remained deterministic: 930 presentations, 2,504
ModPos reads consumed, zero overruns, and capture/replay bytes matched. At the
forced transition the exact and camera-source indexed hashes were
`18130036e42be9de` and `a2d629d7090eb869`; the fallback preparation did not
change either source hash. The attempted ring seeding therefore did not
reconstruct P3's exact indexed output. The 203-test Release All suite passed
201 tests with zero failures and skipped `cpu_renderer.crosscheck` (AVX2/YMM
unavailable) and `pal.repro` (archival P3/P4/P8 OMF inputs absent). These tests
show the prototype was build- and unit-compatible; they do not pass the P3
visual parity gate. The prototype was discarded after this review, leaving the
last committed renderer implementation in place at that point. The bounded
follow-up implementation and its passing forced-transition result are recorded
in §12.69; broad P3 scene parity remains open.

After discarding the prototype, the tracked source was rebuilt from the
remaining tree and Release All was rerun: 203 registered tests, 201 passed,
zero failed, with the same two documented skips. This confirms cleanup left the
committed renderer source buildable and passing its available suite.

Four unreferenced ignored experiment directories for this investigation were
removed after their results were recorded. The active `port/build/Release`
tree and ignored evidence directories cited by earlier sections were retained;
no archival assets, runtime inputs, or reference captures were deleted.

### 12.69 P3 screen-roll ownership and forced-transition parity (2026-12-02)

The P3 follow-up retained a bounded compatibility path after identifying the
screen-roll ring as the missing state. `show` now saves the P3 rolling INDEX8
target, directs enhanced indexed resolve to the frame-context backbuffer, and
executes the original P3 face kernel into the rolling ring after enhanced
triangle submission. At frame end it restores the prior ring target. The
compatibility fallback recognizes the validated P3 `SCREEN_ROLL` profile and
uses the incoming exact indexed surface as the fallback base instead of
replaying triangle callbacks over an incomplete snapshot. Other scene profiles
keep the existing frame-start snapshot and exact-command replay behavior. The
P3 state and flags use reserved stack locals; the saved `r14` normal-table
pointer remains live across faces. The archival DOS source and shipped exact
renderer are unchanged.

The final Release executable (SHA-256
`dc53d8f06c0cd8ce7a6b578a55a539202ce25fe21d9e183af4ebc095b91f5307`) passed
the P3 forced nonuniform transition replay at ModPos `0x0C37`: all 929 exact
and camera-source presentations aligned, all 2,503 ModPos reads were consumed
with zero overruns, palette bytes and presentation sequences matched, and the
forced transition's INDEX8 hash matched. All 773 active renderer frames were
depth-tested, with zero renderer fallbacks. Exact event replay also matched its
929-presentation live capture byte-for-byte (SHA-256
`f74a17bb56d0d5b55a84dc40737f02e980a0a0bac533e27026d900b8107a0b22`). The
checkpoints and paired output are retained under
`port/build/lighting-l15-20261202-p3-screen-roll-transition-final-r1/`.

A separate camera-source sample through `0x0C38` aligned 381 presentations to
the exact capture with no presentation mismatch or renderer fallback. The last
active geometry sample is ModPos `0x0C37` (presentation 380, renderer frame
436). Its 320x200 enhanced output shows the 3D copper gear over the tunnel
background; the reviewed image is
`port/build/lighting-l15-20261202-p3-screen-roll-active-final-r1/paired-images/enhanced/enhanced_00380_modpos_0C37.png`.
This is a representative active sample, not full-scene art approval.

The paired live P3 run on the AMD Ryzen 5 3600 used four workers, fixed quality,
scale 1, and live audio. Exact and camera-source runs reached the pinned
`0x0C3E` endpoint with matching metadata and audio terminal ModPos. The
camera-source playback recorded 945 presentations, 792 lit frames, zero frame
ID gaps, zero renderer fallbacks, and zero audio underruns; presentation
interval p50/p95/p99 was 14.264/14.450/14.560 ms. This single run is a
repeatable result for that host and harness, not a before/after performance
claim or a target-class qualification. Full-scene art review and broader
P3 indexed parity outside the forced transition remain open.

After the final source correction, Release All rebuilt successfully and passed
201 of 203 registered tests with zero failures. The two skips were
`cpu_renderer.crosscheck` (AVX2/YMM unavailable) and `pal.repro` (archival
P3/P4/P8 OMF inputs absent); all 88 Integration-labeled checks passed,
including enhanced and exact P3 scene playback. The build emitted the existing
aligned-structure warning. No performance gain is claimed.

The validator regenerated `port/tools/validate/__pycache__/`; that cache was
removed after validation. The Release build and the evidence directories cited
above remain ignored local artifacts so the build is usable and the reported
captures are reviewable.

### 12.70 P3 multi-point nonuniform palette validation (2026-12-02)

After the screen-roll fix, forced nonuniform palette replay passed at three
presented P3 points: entry `0x0C02` (929 aligned presentations, 2,494 ModPos
reads), the earlier transition `0x0C37` (929 presentations, 2,503 reads), and
the later animated-palette phase `0x0D20` (932 presentations, 2,501 reads).
At every checkpoint the exact/camera-source presentation sequences and palette
bytes matched, the selected INDEX8 transition hash matched, all active renderer
frames were depth-tested, and there were zero replay overruns or renderer
fallbacks. Each exact event replay reproduced its own live exact capture
byte-for-byte. The three capture/replay SHA-256 values were respectively
`29cd85ee2178da02ac1d6741a96a6d1c5f111a16f74caec188c8bd89a8173173`,
`f74a17bb56d0d5b55a84dc40737f02e980a0a0bac533e27026d900b8107a0b22`, and
`f4523c874588d384af1ee7469a2c5a2909ea5e5b1c4398ffa7efbee1a972ca8b`. Evidence
is retained under the ignored `port/build/lighting-l15-20261202-p3-screen-roll-transition-{entry-C02,final,D20}-r1/`
directories.

The requested `0x0B40` entry was not presented by the live capture; playback's
first aligned presentation is `0x0C02`. The validator rejected the unreachable
checkpoint, and the entry test was rerun at `0x0C02`. This was a harness-window
selection issue, not a renderer failure.

A separate sample through `0x0D10` aligned 531 camera-source presentations to
the exact capture with zero sequence mismatch or fallback. At presentation 530,
the indexed output PNG generated from the camera-source capture was byte-for-byte
equal to its exact counterpart (SHA-256
`f2cd42a73d9f3424efb3fa3be02ca9793b4ca2e8b1d8c0abde080478535b5f89`). The
sample script's `frame_cpu_rgba.raw` image is an intermediate renderer
diagnostic, not the presented capture; it is not used as final P3 visual
acceptance. The paired live run's D3D swapchain readback was decoded at the
logged 1280x800 output size; its fourth captured presentation (VBL 40, ModPos
`0x0C02`) visibly shows the 3D gear and tunnel rather than a static 2D frame.
That reviewed output is
`port/build/lighting-l15-20261202-p3-screen-roll-final-r1/gpu-presented-images/frame_03.png`.
It is a real presented-frame sample, not full-scene art sign-off. P3 scene-art
approval and broader palette coverage beyond these three checkpoints remain
open. Selected forced-transition coverage for P1/P2/P4/P5/P8 is recorded in
§§12.71–12.72.
P3 palette checkpoints pass at `0x0C02`, `0x0C37`, and `0x0D20`. Follow-up
cross-scene probes also pass the selected P1 (`0x0200`), P4 (`0x0E02`), and P8
(`0x2102`) forced-transition checkpoints; their evidence and comparison rules
are recorded in §§12.71–12.72. P2 and P5 checkpoint results are included there;
broader within-scene palette coverage and scene-art approval remain open.

### 12.71 P1/P3/P4/P8 forced-palette checkpoints and output validation (2026-12-02)

The forced nonuniform transition validator evaluates the selected renderer
route. Route 2 (compatibility) requires exact/camera INDEX8 transition hash
equality. Route 3 (fallback) requires an exact D3D transition-frame match.
Route 1 (enhanced geometry) captures the actual transition D3D frame, but does
not compare it to exact output because the enhanced lighting result is expected
to differ. The transition capture is written separately to
`frame_gpu_modpos.raw`; this avoids confusing a scene-filtered
presentation index with the diagnostic's first four global frames. Route 1
requires both exact and camera-source transition readbacks to be present and
correctly sized. The validator adds `--diag` automatically when needed.

The earlier P4 route-1 comparison in this section used a scene-relative frame
index against the global four-frame readback and is superseded. The corrected
P4 result is recorded in §12.72. P8 remains a route-2 checkpoint: 2,696
presentations aligned, all 5,428 ModPos reads were consumed, and the transition
INDEX8 hashes matched. No replay overrun, palette mismatch, or renderer
fallback was reported. Evidence is retained under
`port/build/lighting-l15-20261202-p8-screen-roll-transition-entry-2102-r1/`.
A separate active sample through `0x2600` aligned 2,187 presentations with no
mismatch or fallback; its enhanced CPU diagnostic shows active metallic
ring/planet geometry, but is not a swapchain capture. Evidence is retained
under `port/build/lighting-l15-20261202-p8-active-2600-screen-roll-r1/`.

### 12.72 P2/P4/P5 target-frame palette transition validation (2026-12-02)

The Reference diagnostic now saves one D3D readback for a requested ModPos,
either through `--diag-readback-modpos=0xNNNN` or when a forced nonuniform
palette change triggers that presentation. This opt-in path
adds no work to ordinary or shipped exact frames. The validator uses that
targeted readback for route 1 capture validation and route 3 parity instead of
assuming its scene-relative presentation index matches the global four-frame
diagnostic sequence.

Release Reference executable SHA-256
`546ec16a40d445e552bca3585ab3c9f96bc70222b129aeec48e4030ad858e8fa` passed
these checkpoints:

| Scene / ModPos | Route | Aligned presentations | ModPos reads | Lit and depth-tested frames | Transition check |
|---|---:|---:|---:|---:|---|
| P2 / `0x0402` | 1 | 3,518 | 10,483 | 3,387 | Target D3D frame captured; enhanced geometry is not expected to equal exact RGB; source INDEX8 hashes differ. |
| P4 / `0x0E02` | 1 | 2,559 | 5,280 | 1,738 | Target D3D frame captured; enhanced geometry is not expected to equal exact RGB; source INDEX8 hashes differ. |
| P5 / `0x1402` | 2 | 3,425 | 7,410 | 2,628 | Exact/camera INDEX8 transition hashes match. |

All three runs had zero presentation-sequence or palette mismatches, replay
overruns, and renderer fallback frames. P2's target readback visibly contains
the active cave/world geometry. P5's captured indexed transition resolves to
its 3D torus/world scene. These are selected entry checkpoints, not full-scene
art approval or broad palette-phase coverage. P2/P4 route 1 results establish
that the transition was applied on the active geometry route and preserve a
reviewable target frame; they do not establish exact RGB parity. Evidence is
retained under:

- `port/build/lighting-l15-20261202-p2-screen-roll-transition-entry-0402-final-r1/`
- `port/build/lighting-l15-20261202-p4-screen-roll-transition-entry-E02-target-readback-r1/`
- `port/build/lighting-l15-20261202-p5-screen-roll-transition-entry-1402-r1/`

After the transition readback was generalized to `frame_gpu_modpos.raw`, the
current Reference executable (`71ac96816acce3836112f7182126985593270623a21b5c2dd799650067cb0ff2`)
repeated P2 `0x0402`: 3,518 presentations and all 10,480 ModPos reads aligned,
with zero sequence/palette mismatches, overruns, or renderer fallback. Route 1
captured the selected D3D frame; as expected for enhanced geometry, its exact
RGB match field is null and the source INDEX8 hashes differ. This confirms the
generalized target-frame capture on the P2 forced-transition route without
claiming exact RGB parity. Evidence is under
`port/build/lighting-l15-20261202-p2-screen-roll-transition-entry-0402-final-r2/`.

Separate active-geometry samples captured the selected D3D frame at P2
`0x0900` (3,515 aligned presentations, 10,482 ModPos reads, 3,386 lit and
depth-tested frames) and P5 `0x1A00` (3,423 aligned presentations, 7,406 reads,
2,629 lit and depth-tested frames). Both used geometry route 1, had zero
sequence/palette mismatches, overruns, or renderer fallback frames, and their
1280x800 readbacks were visually reviewed against exact output. The camera
source frames retain the scene's large blue P2 object and P5 torus/world
geometry while changing its lighting; these are representative checkpoints,
not a claim that every scene phase has been reviewed. The transition was
intentionally forced at each sample ModPos, so these captures are visual
diagnostics rather than ordinary-palette screenshots. Evidence, including the
decoded presented images, is retained under:

- `port/build/lighting-l15-20261202-p2-active-world-0900-r1/`
- `port/build/lighting-l15-20261202-p5-active-world-1A00-r1/`

P1/P2/P3/P4/P5/P8 now have selected forced-transition checkpoints. Broader
palette-phase coverage, full-scene visual approval, historical playback
parity, endpoint-audible synchronization, and cross-CPU performance
qualification remain open L15 work. No performance gain is claimed.

### 12.73 P3 normal-palette presented-frame review (2026-12-02)

The new `--diag-readback-modpos=0xNNNN` Reference option captures an actual
presented D3D frame at a selected ModPos without changing the DAC palette. The
Release Reference executable SHA-256 was
`71ac96816acce3836112f7182126985593270623a21b5c2dd799650067cb0ff2`.

P3 exact and camera-source event replays aligned all 930 presentations and
consumed all 2,494 ModPos reads with zero sequence mismatch, palette mismatch,
read overrun, or renderer fallback. All 774 lit renderer frames were
depth-tested. The exact capture replay matched byte-for-byte. At normal
palette ModPos `0x0C37`, the 1280x800 camera-source D3D readback
(`8fbe2b773a31a8434706c95b150363a3ccddeb105bbbd5f35d73c0a1611c216e`)
visibly presents the copper gear over the tunnel; the paired exact D3D frame
shows the tunnel-eye composition. This confirms P3 is presenting active 3D
camera-source geometry at this checkpoint, while also making the material
composition difference reviewable. It does not establish exact visual parity
or resolve the user's P3 art concern. Full-scene art review remains open.

The exact and camera-source target readbacks, raw streams, aligned summaries,
and decoded images are retained under
`port/build/lighting-l15-20261202-p3-active-presented-0C37-r3/`. No performance
gain is claimed.

### 12.74 P3 rolling-history composition gate (2026-12-02)

P3's enhanced camera-space path renders the current mesh with depth-tested
lighting, then keeps the exact scene's indexed rolling history as the
background outside the current camera-geometry coverage. This is visible in
the normal-palette ModPos `0x0C37` readback from §12.73: the camera-lit gear is
composited over the retained tunnel-eye image. The run proves active geometry
and deterministic presentation; the composition has not received visual
approval.

The legacy effect is a 32-screen ring. `copy` chooses a ring slot for each row,
copies only nonzero indexed pixels into the tunnel background, and `roll`
rotates the slot pointers after each mesh frame. The ring stores palette
indices, so a later DAC update recolors old history as well as the current
background. A future shaded-history path must preserve the row selection,
transparent-index behavior, and live palette transitions. Replacing the ring
with one current camera mesh drops the motion trail; caching only resolved
RGBA would freeze historical colors across later palette changes. Either
approach would change the scene semantics and does not meet the P3 integration
gate.

Still required for P3: define and implement a bounded per-slot representation
that retains enough material and surface data to apply the active lighting
when each historical row is composed, or complete an explicit visual review
of the current hybrid composition. Validation must cover the entry, stable
motion, and white-flash palette phases; prove repeatable row-to-slot selection
and transparent-pixel behavior; retain exact/classic output; and show no
timeline or audio regression. The gate remains open, and no performance claim
is made.

### 12.75 Release All validation after repository cleanup (2026-12-02)

After the documentation and generated-cache cleanup, the documented Release
All build completed and CTest reported 203 tests total: 200 passed and two
capability/input checks skipped. `cpu_renderer.crosscheck` skipped its AVX2-only
checks because AVX2 is unavailable on this host; `pal.repro` skipped because
the archival P3/P4/P8 OMF inputs are absent. Both enhanced and Reference P3
scene integration tests passed. These checks cover build and runtime
regression behavior; they do not close P3's rolling-history composition or
visual-approval gate. No benchmark or new visual-quality claim was produced by
this cleanup pass.

### 12.76 Palette-recolorable dielectric GGX response primitive (2026-12-02)

`lighting_math` now exposes the exact dielectric decomposition
`f(baseColor) = baseIndependent + diffusePerUnitAlbedo * baseColor` for
prepared GGX materials with metallic exactly zero. The response helper shares
the existing scalar GGX core and includes the camera/light co-aligned
specialization. Metallic materials are rejected because their Fresnel term
depends nonlinearly on base color. This gives a cached palettized surface a
way to apply the current palette without rerunning the BRDF, while preserving
the dielectric GGX result.

The scalar Release self-test checked 4,320 general and co-aligned combinations
across six roughness values, three IOR values, three normals, four light/view
directions, and four RGB albedos. Recomposition matched the existing prepared
GGX kernels within `1e-12`, including all RGB channels of both response terms.
Metallic input is also verified to fail with zeroed outputs. The full Unit
suite passed 107 tests, with the documented AVX2-only
`cpu_renderer.crosscheck` skipped.

Fused general and co-aligned overloads now return both the normal BRDF result
and its dielectric response decomposition from one core evaluation. In the
Release kernel benchmark (200,000 calls, nine trials), the co-aligned baseline
measured p50/p95 44.46/53.63 ns and the fused path measured 48.06/57.22 ns;
both produced aggregate checksum `752412.100893322029`. This run showed an
8.1% p50 cost and a higher p95 for the fused calculation. The results are
host- and run-specific; these isolated kernel timings do not predict frame
time.

The renderer does not yet capture or consume these response terms, so scene
output and frame timing are unchanged. The next P3 integration step is to
accumulate dielectric response components per resolved pixel, retain them in a
bounded history aligned with the existing ring rotation, and composite them
using the exact per-row ring selection and current palette. P3's composition
and visual-approval gates remain open.

### 12.77 Repository finalization and Release All validation (2026-12-02)

The finalization review found no tracked build output, temporary capture, or
obsolete source artifact safe to remove. The ignored `port/build/` tree was
preserved because it contains the current build and retained visual evidence;
the generated `port/tools/validate/__pycache__/` directory was removed. The
archival original, read-only source mirror, and release payload were left
untouched. No renderer behavior changed in this validation pass.

`.\port\build.ps1 -Config Release -Test -TestSuite All` completed its Release
build and all 203 test cases: 201 passed and two were skipped.
`cpu_renderer.crosscheck` skipped because AVX2 is unavailable; `pal.repro`
skipped because archival P3/P4/P8 OMF inputs are absent. Enhanced and
Reference scene integration checks passed
for P1 through P8, alongside the exact path, audio, timeline, D3D11 and
WASAPI checks. The build reports MSVC warning C4324 for the intentionally
aligned internal `RayTileStats` structure; it did not fail the build or tests.
This verifies the current code and tests, but does not close P3's outstanding
composition and human visual-approval gates.

### 12.78 P3 screen-roll history primitive and integration gate (2026-12-02)

Added `ScreenRollLightingHistory` as an isolated engine-core component. Its
byte-budgeted arrays retain per-pixel lighting response per logical ring slot;
row metadata preserves source spans, destination x, selected slot, and
transparent palette index zero. Slot rotation changes logical-to-physical
mapping without copying history. Generation checks prevent stale responses,
and the dielectric response recomposes against the current linear palette.
The deterministic Release self-test passes its storage boundary, row/span and
slot validation, transparency, rotation, stale-generation, and live-palette
cases.

An attempted callback integration was removed before this primitive was
committed. The access violations then observed were traced to a stale
`VOODKA_REFERENCE.exe`: the `-Area Validation` build did not refresh that
binary, which still contained discarded callback code. A fresh Release
`-Area All` build rebuilt the Reference executable and map; the focused
`render.enhanced_p3_scene` and `render.reference_assembly_p3_scene` tests then
passed 2/2. The earlier `tablica` fault mapping belongs to that stale binary
and is not evidence of a current source defect. A fresh complete Release All
run passed 202/204 tests; the two skips were the AVX2-only renderer crosscheck
on a host without AVX2 and archival palette reproduction without P3/P4/P8 OMF
inputs. The complete result is recorded in §12.79.

At the end of this earlier validation step, the history component remained a
tested primitive only. Section 12.80 records the subsequent scene integration
and its updated evidence and open gates.

### 12.79 Repository finalization and fresh Release All validation (2026-12-02)

The finalization audit found no tracked build output, scratch capture, backup,
or obsolete source file safe to remove. The ignored `port/build/` tree remains
because it contains retained captures, reports, and the active validation
build. The full test run regenerated `port/tools/validate/__pycache__/`; that
disposable Python cache was removed after validation. Historical migration
records and captures remain because the docs identify them as provenance or
open visual-review evidence. No renderer source or archival reference files
were changed.

`.\port\build.ps1 -Config Release -Test -TestSuite All` completed the Release
build and all 204 registered tests: 202 passed and two were skipped.
`cpu_renderer.crosscheck` skipped AVX2-only coverage on this host, and
`pal.repro` skipped because archival P3/P4/P8 OMF inputs are absent. Enhanced
and Reference scene checks passed for P1 through P8, including both P3 tests;
exact opt-out, timeline, audio/WASAPI, desktop, and D3D11 checks also passed.
The two skips are environmental coverage limits, not test failures. This was a
documentation and generated-cache cleanup only, so no renderer benchmark or
new visual-quality claim is made. P3 history integration and the visual,
historical-baseline, endpoint-audio, and target-class performance gates remain
open.

### 12.80 P3 camera-source screen-roll lighting history integration (2026-12-02)

The Reference renderer now captures the per-pixel dielectric GGX response while
P3 camera-source geometry is rasterized. P3's `copy` routine records each
destination row's indexed source segment, source pixel, destination x/length,
and logical `scr_tab` slot. The existing transparent-zero behavior is retained.
After the frame's lighting resolve, P3's `roll` rotates the ring mapping and
commits current responses by lighting generation. The next frame recomposes
retained background pixels through the current linear palette while preserving
current depth-tested geometry. This keeps the original indexed row source and
ring order; it does not cache resolved RGBA.

The history is limited to 320x200, RGBA8, single-sample, scale-1 tiled
Reference output. The original implementation stored a float32 RGB response
per history sample. The current implementation stores base-independent RGB in
float32 and palette-dependent diffuse RGB in binary16; the exact vector payload
and metadata preflight for 32 slots is 38,917,056 bytes (37.11 MiB). If output
settings or the configured frame memory budget cannot support it, history is
disabled while camera-source lighting continues. The exact product receives
no-op callbacks and remains on the original indexed composition path.

The first live run found an ABI lifetime bug: the row callback clobbered the
caller-saved `R11` register holding P3's sinus-table pointer. Reloading that
pointer after the callback removed the crash. The full renderer unit test then
identified a separate policy error: history budget failure had been reported
as failure of the whole camera-source profile, forcing exact fallback. Making
history allocation a degradable feature fixed that failure; the isolated
`enhanced_renderer.unit` test passed afterward.

Fresh Release `-Area All` build, focused ABI/history/P3 checks (5/5), and a
full paced live P3 run passed. The P3 run used the AMD Ryzen 5 3600, four
workers, scale 1, fixed quality, live audio, and reached ModPos `0x0D3E` in
947 presentations. It recorded 794 lit frames, zero zero-shading frames, zero
renderer fallback, zero frame-ID gaps, matching same-host exact-control
metadata and audio endpoints, and zero audio underruns. Presentation
p50/p95/p99 was 14.249/14.732/18.193 ms; the new-renderer intervals measured
14.253/14.839/19.037 ms. These are one-run host timings; p99 is above the
16.667 ms target and no performance improvement is claimed. Captured tail
frames show a moving, depth-tested tunnel eye; P3 art review and phase-by-phase
history visual sign-off remain open.

The full Release test run after this integration is recorded in §12.81.
Remaining L15 gates
include visual approval at entry, motion, and palette/flash phases; suitable
historical full-scene comparisons; endpoint-audible synchronization; and
repeated p95/p99 measurements on target CPU classes. This integration does not
close L15 or the overall lighting/shadow architecture.

### 12.81 Repository finalization and post-integration validation (2026-12-02)

The finalization review found no tracked build output, temporary capture, or
obsolete source artifact safe to remove. The ignored `port/build/` tree was
preserved because it contains the fresh Release build and P3 capture evidence.
The test-generated `port/tools/validate/__pycache__/` directory was removed.
The original archival tree, read-only mirror, shipped release payload, and
historical captures remain unchanged.

The fresh `-Area All` Release build completed successfully. Full CTest reported
202 passed, zero failed, and two skipped out of 204. The skips were
`cpu_renderer.crosscheck` because AVX2 is unavailable and `pal.repro` because
archival P3/P4/P8 OMF inputs are absent. Enhanced and Reference scene tests for
P1–P8, exact opt-out, timeline, audio/WASAPI, desktop, D3D11, ABI, and renderer
unit checks passed. The build retains the existing MSVC C4324 alignment
warning for `RayTileStats`; no new build warning was introduced by this work.

The P3 camera-source integration passed its focused history primitive, ABI,
production-entry, and both P3 startup checks (5/5), plus the full live capture
in §12.80. `git diff --check` passed. No source artifact was deleted, no
archival file was changed, and no performance improvement is claimed from the
single live P3 timing sample. L15 remains in progress pending the visual,
historical-baseline, endpoint-audio, and target-CPU acceptance gates described
above.

### 12.82 Repository cleanup and final Release All validation (2026-12-02)

The finalization audit found no tracked build output, scratch capture, backup,
or obsolete source file that was safe to remove. The ignored `port/build/`
tree remains because it contains the active Release build and P3 capture and
readback evidence used by the open review gates. The validation run generated
`port/tools/validate/__pycache__/`; that disposable cache was removed after the
run. The original source tree, protected read-only mirror, shipped release,
historical records, and reference captures were left unchanged.

`.\port\build.ps1 -Config Release -Test -TestSuite All` configured with
Visual Studio 2026 and the repository-vendored NASM, completed the Release
build, and ran all 204 registered CTest cases: 202 passed, zero failed, and two
skipped. `cpu_renderer.crosscheck` skipped its AVX2-only checks because AVX2
was unavailable; `pal.repro` skipped because archival P3/P4/P8 OMF inputs are
absent. Renderer lighting/history, Reference and enhanced scene checks, exact
opt-out, timeline, audio/WASAPI, desktop, and D3D11 integration tests passed.
`git diff --check` passed after the documentation update. This cleanup pass
does not claim a performance change or close the open L15 visual, historical
baseline, endpoint-audio, or target-CPU gates.

### 12.83 Historical P3 presented-frame review before indexed-base correction (2026-12-02)

The following 1280x800 D3D target readbacks were captured before the
authoritative indexed-base correction in §12.90. Each run paired a
camera-source replay with a same-build exact-route live capture and replayed
the captured per-read ModPos event trace. All runs used four workers and the
same then-current executable SHA-256
`555c5db5a379ae0f01e4ab3e184e8e92e6366970f44bcfba372e72e037b9e33d`.

| ModPos | Readback SHA-256 (camera-source D3D target) | Aligned presentations / ModPos reads | Lit, depth-tested frames | Visual checkpoint |
| --- | --- | ---: | ---: | --- |
| `0x0C02` | `71030e36835798ace6db8ca4e9c08816263ac1db73a5b8ef4a71c443e690e495` | 930 / 2,501 | 772 / 772 | Entry: the copper gear is visible in front of the retained tunnel background. |
| `0x0C37` | `873242bf2c5542bca6f566d2a2986af1ec2d59ee4cb6f2d13e74c9b029c01b84` | 931 / 2,501 | 773 / 773 | Motion: the gear has rotated and remains depth-tested over the scrolling tunnel. |
| `0x0D20` | `93bd6dbe9e807f452f913aeffbb02a893b68b35ac39d66e55fe59fd32cf2efe9` | 930 / 2,498 | 772 / 772 | First frame at this ModPos: animated gear and tunnel before the subsequent white-palette flash. |

At every checkpoint the exact/camera presentation sequence and palette bytes
aligned with zero mismatch, the event replay had zero overrun, all 79 uniform
palette pairs resolved to the same RGB image, and the renderer reported zero
fallbacks. Those earlier images showed an apparent gear overlay because the
camera-source route sampled the current mesh instead of the completed P3
indexed screen-roll composition. The authoritative-base fix in §12.90 corrected
that defect. The earlier hashes and images remain a record of the diagnosis,
not evidence of the current output.

Full captures, traces, and summaries remain under the corresponding ignored
`port/build/lighting_l15_p3_history_readback_*_r1/` directories.

The pre-correction output prompted the P3 composition investigation. Current
selected-checkpoint images and metrics are recorded in §12.92. Historical
full-scene image parity, broader phase/art approval, endpoint-audible
synchronization, and repeated target-CPU p95/p99 validation remain open.

### 12.84 P3/P4 natural white-palette flash readback and exact parity (2026-12-02)

The ModPos-only target readback arms on the first presentation at a ModPos. In
P3, the first `0x0D20` presentation precedes a later all-white DAC update at
that same ModPos, so it is not the flash frame. The P4 capture has white DAC
presentations at `0x1200`. A new Reference-only diagnostic option,
`--diag-readback-white-palette-modpos=0xNNNN`, waits until the selected ModPos
is active and every RGB6 palette component equals 63, then captures the actual
D3D target after drawing. The replay validator applies the trigger to both the
exact control and camera-source replay. It requires both D3D readbacks to be
solid white and byte-identical; this prevents an arbitrary first-frame capture
from being mislabeled as the flash.

Reproduce the P3 check with:

```powershell
.\port\build.ps1 -Config Release
rtk proxy pwsh -NoLogo -NoProfile -File .\port\tools\validate\reference_modpos_read_replay.ps1 `
  -Scene P3 `
  -OutputDirectory .\port\build\lighting_l15_p3_white_flash_0D20_runN `
  -CameraSourceReplay `
  -PresentedWhitePaletteReadbackModPos 0x0D20 `
  -Workers 4
```

For P4, use `-Scene P4`, `-PresentedWhitePaletteReadbackModPos 0x1200`, and a
new output directory such as
`port\build\lighting_l15_p4_white_flash_1200_runN`.

The Release build succeeded with Visual Studio 2026 and vendored NASM. Both
scene captures and event replays aligned every presentation, consumed every
captured ModPos read, and had zero sequence, palette-byte, or replay-overrun
mismatches. Every lit renderer frame was depth-tested, with zero renderer
fallbacks. Exact and camera-source D3D readbacks were byte-identical at both
white-palette checkpoints, and every RGB output pixel was white.

| Scene / ModPos | Aligned presentations / ModPos reads | All-white DAC frames | Lit, depth-tested frames | Camera-source readback SHA-256 |
| --- | ---: | ---: | ---: | --- |
| P3 / `0x0D20` | 933 / 2,525 | 79 | 775 / 775 | `f55a98174df0972266a64aec6e512816f4933b8c235e02e4ad75516ad0c5df55` |
| P4 / `0x1200` | 2,564 / 5,301 | 5 | 1,743 / 1,743 | `f55a98174df0972266a64aec6e512816f4933b8c235e02e4ad75516ad0c5df55` |

Both runs used Release Reference executable SHA-256
`6b89207f99ce861c517c272bf520266a669f9e263ef2880f7a62b98ee7bcd419`.

The selected pure-white P3 and P4 frames are transient authored palette
flashes reproduced by the exact control, not frozen renderers or camera-light
fallbacks. The four inspected 1280x800 D3D readbacks are checked in:

| Scene | Exact route | Camera-source route |
| --- | --- | --- |
| P3 `0x0D20` | [exact](lighting-shadow-captures/p3-0d20-natural-white-flash-exact.png) | [camera-source](lighting-shadow-captures/p3-0d20-natural-white-flash-camera-source.png) |
| P4 `0x1200` | [exact](lighting-shadow-captures/p4-1200-natural-white-flash-exact.png) | [camera-source](lighting-shadow-captures/p4-1200-natural-white-flash-camera-source.png) |

The new white-palette diagnostic passed the full P3 and P4 capture/replay
checks. Focused post-change CTest passed `enhanced_renderer.unit`,
`renderer_lighting.screen_roll_history`, and the P3/P4 Reference scene checks
(4/4). These checkpoints explain the selected pure-white P3/P4 frames but do
not approve either scene's non-flash lighting, cover every flash phase, or
establish historical image parity. P3/P4 art review, endpoint-audible
synchronization, and target-CPU timing remain open. The reported P3/P4 white
frames must be tied to their ModPos before being classified; the selected
`0x0D20` and `0x1200` captures are confirmed natural palette flashes.

After this diagnostic change, the Release All run completed all 204 registered
CTest cases with zero failures. `cpu_renderer.crosscheck` reported its AVX2-only
coverage unavailable on this host, and `pal.repro` reported the missing archival
P3/P4/P8 OMF inputs. These coverage skips do not close the open L15 gates above.

### 12.85 Small-stage tile claim granularity and worker-count determinism (2026-12-02)

The enhanced tile executor now claims one tile at a time for small stages
(`kSmallStageClaimBatch = 1`); large stages retain their existing eight-tile
claim. This change targets the P2 hot frame at ModPos `0x073E`, where uneven
tile work left a long parallel tail. It is committed as `af2e862`
(`perf(renderer): claim small tile workloads singly`). The change affects only
enhanced tile scheduling; the exact renderer remains on its original path.

Three unprofiled, live-paced P2 runs before and after the change used the same
Release Reference executable within each group, 8 workers, scale 1, the
camera-source profile, enabled audio, and the same Ryzen 5 3600 (6 physical / 12
logical processors). Each run reached `0x0B3F`, reported zero renderer fallback
presentations, and zero audio underruns. Median-of-three presentation interval
percentiles were:

| Small-stage claim | p50 | p95 | p99 | Run p99 range |
| --- | ---: | ---: | ---: | ---: |
| 4 tiles (before) | 14.286 ms | 14.490 ms | 25.479 ms | 21.884–26.063 ms |
| 1 tile (after) | 14.286 ms | 14.288 ms | 18.027 ms | 16.136–22.111 ms |

The median p99 decreased in this sample, but the after range still crosses the
16.667 ms target and overlaps the before range. It does not demonstrate
consistent 60 Hz presentation or transfer to other processors. The separate
renderer-stage profile measured 3,401 before and 3,394 after unique frames:

| Claim size | Stage p50 | Stage p95 | Stage p99 | Frames above 16.667 ms |
| --- | ---: | ---: | ---: | ---: |
| 4 tiles | 7.326 ms | 9.784 ms | 17.548 ms | 37 |
| 1 tile | 7.609 ms | 9.951 ms | 14.499 ms | 29 |

Stage p99 and over-budget frame count improved in the sample; stage p50 and p95
rose slightly. Stage timings exclude portions of the full presentation/audio
path, so they are not whole-frame FPS measurements. Raw run summaries and stage
metrics are retained under the ignored
`port/build/lighting_l16_p2_*_20261202*` directories for this open performance
gate.

After the scheduling change, the deterministic camera-source replay harness
captured P2 at 146 presentations and P5 at 222 presentations for worker
selections 1, 4, and auto (8 effective workers). Each scene produced identical
CPU RGBA and indexed-stream SHA-256 values across all three selections, with
zero fallback frames and audio underruns. P2 matched the earlier recorded
hashes (`7165b085…90272` RGBA and `c7ef1e13…cb67a` indexed); P5's common output
hashes were `92a994d5…86b7a` and `46489131…6b45d`, respectively. Both used the
same Release Reference executable SHA-256
`838472a80703572455cd1ae15a6d6550180d969a0713db8ad8b631e20c5b4204`.

`.\port\build.ps1 -Config Release -Test -TestSuite All` configured and built
with Visual Studio 2026 and vendored NASM, then completed all 204 registered
CTest cases: 202 passed, zero failed, and two skipped. The skips were the
AVX2-only `cpu_renderer.crosscheck` path unavailable on this host and
`pal.repro`, whose archival P3/P4/P8 OMF inputs are absent. Enhanced and
Reference scene, renderer lighting, audio/WASAPI, desktop, D3D11, and exact
opt-out checks passed. This validates the scheduler change against the
registered test matrix; scene-art approval, historical full-scene parity,
endpoint-audible synchronization, and representative-CPU performance
qualification remain open.

### 12.86 Repository cleanup and finalization review (2026-12-02)

The cleanup audit found no tracked build products, backups, temporary capture
files, or obsolete implementation files safe to remove. The one in-progress
renderer change was preserved and separately committed as `af2e862`; the
archival working source, byte-identical read-only mirror, shipped 1996 release,
reference captures, and test fixtures were not modified. The repository's
existing ignore rules cover build, test, IDE, Python cache, and temporary
outputs.

Cleanup removed the empty temporary directory
`port/build/lighting_l16_p2_determinism_batch1_20261202/` and the generated
`port/tools/validate/__pycache__/`. The active `port/build/Release/` tree and
the cited P2/P5 timing and replay evidence remain because they are current
validation inputs and document the outstanding performance gate. No unrelated
or historical capture was deleted. The full Release All result is recorded in
§12.85. `git diff --check` passed, and the final Git worktree was clean after
the documentation commit; no branch was pushed.

### 12.87 Corrected live tile-claim sweep and batch-invariance captures (2026-12-02)

The Reference executable now accepts `--enhanced-tile-batch=1|2|4|8` for
controlled scheduler measurements. `p2_lighting_live_scene.ps1` and
`p2_lighting_profile_capture.ps1` expose this as `-TileClaimBatch` and record
the selection in their summaries. The app applies the override after
`vk_enhanced_configure()` starts the tile pool: `TileExecutor::start()` resets
benchmark overrides, so an earlier pre-configuration request was not a valid
measurement. The corrected live runs below required the post-configuration
selection line in the saved app log; outputs from the earlier invalid sweep
were discarded. This control is Reference-only and does not change the shipped
product interface.

The corrected Release comparison used one executable
(`3d6253ee98dc93dbfdb6d013f60063cd78476fa599c3bd67bf83c8f7234eaaca`), an AMD
Ryzen 5 3600 (6 physical / 12 logical processors), eight workers, scale 1,
camera-source lighting, live audio, and full P2 playback through `0x0B3F`.
Three interleaved runs were captured per explicit batch size. Each reported
zero renderer fallback presentations and zero audio underruns. Median-of-three
presentation interval percentiles and p99 run ranges were:

| Batch | p50 | p95 | p99 | p99 run range |
| --- | ---: | ---: | ---: | ---: |
| 1 | 14.286 ms | 14.289 ms | 22.095 ms | 22.008–22.252 ms |
| 2 | 14.286 ms | 14.292 ms | 20.171 ms | 20.075–25.988 ms |
| 4 | 14.286 ms | 14.302 ms | 23.331 ms | 21.318–24.529 ms |
| 8 | 14.286 ms | 14.290 ms | 21.427 ms | 20.084–22.788 ms |

Batch 2 produced the lowest median p99, but one of its three runs had a larger
tail. Batch 1 had the narrowest p99 range, and batch 8 did not improve p99
consistently against it. Since stable frame times take priority, the default
remains one tile per claim for stages below 2,048 tasks and eight for larger
stages. This is a one-host policy choice, not a 60 Hz claim: all four batch
medians exceed the 16.667 ms budget. The standalone synthetic tile sweep also
had a different winner by tile size, so those results are not used to override
the full-scene P2 measurements.

With the automatic policy on the same final executable, one additional full
P2 run reached `0x0B3F`, with 3,517 presentations, zero fallback
presentations, and zero audio underruns. Its p50/p95/p99 were
14.286/14.341/27.824 ms. This single run confirms the default path and audio
completion; its p99 remains above the target and is not included in the
three-run batch table.

The corrected palette-resolved P2 and P5 capture/replay harnesses then
compared explicit batches 1 and 8 across workers 1, 4, and auto (8 effective).
All six P2 rows and all six P5 rows had zero fallbacks and audio underruns.
For each scene, CPU RGBA and indexed-stream hashes were identical across both
batch values and all worker counts:

| Scene | Presentations | CPU RGBA SHA-256 | Indexed stream SHA-256 |
| --- | ---: | --- | --- |
| P2 | 146 | `7165b0852d8bf3af72757daa35caf9be6cfa4a3c255cc9813ebcf724d1a90272` | `c7ef1e13b99de1f8d85471f18c6a61ba3b5a68649a267ec4443517109cbcb67a` |
| P5 | 222 | `92a994d515c94d1ee50d4f719350691d39958692c86b915a8d96a3cd19c86b7a` | `464891317a68c96583fdc33092eb09dad2abec53570e6231a8ccd6654966b45d` |

The exact output equality shows that scheduler batch selection does not change
these captured renderer outputs. The Release All suite passed all 204 cases:
202 passed, zero failed, with the AVX2-only `cpu_renderer.crosscheck` and the
OMF-dependent `pal.repro` skipped for the documented host/input reasons.
These results validate the benchmark control and covered output paths; broad
scene-art approval, historical full-scene parity, endpoint-audible
synchronization, and cross-CPU sustained performance remain open.

### 12.88 P2 live renderer-stage profile (2026-12-02)

`p2_lighting_live_scene.ps1 -ProfileStages` now asks the Reference executable to
write stage metrics during the same full, paced P2 playback used for its normal
timeline and audio checks. The summary records the metrics row count and SHA-256
so that an analyzed profile can be tied to the captured run. Two verified runs
on the Ryzen 5 3600 with eight workers used the automatic tile policy and
reached `0x0B3F`, each with zero renderer fallbacks and audio underruns. The
latest run recorded 3,531 profile rows (metrics SHA-256
`c317e547baafaed297320eb7dee8b10ea6ea7e6693f628ef983f01ad117ccd53`) and
captured presentation intervals of 14.286/14.289/15.810 ms at p50/p95/p99; the
earlier run's p99 was 19.642 ms. This variation is why one passing p99 sample
does not qualify sustained performance.

Across the profile rows with a renderer frame, the measured setup, raster,
resolve, and post-filter wall-time p99 values in the latest profile were 2.426,
20.889, 2.110, and 0 ms. The p99 of their per-row sum was 22.384 ms. Raster is
the largest measured stage in these profiles and merits targeted profiling
before changing scheduler policy. Stage timers and captured presentation
intervals are separate measurements, so their percentile values must not be
added or treated as the same frame population. Material worker time is
aggregate CPU time across workers: its latest p99 was 54.516 ms and is not a
wall-time estimate. The latest presentation p99 is below 16.667 ms, but its
variation against the earlier run and the still-high stage timing prevent a
sustained performance claim. Repeatable raster substage and CPU-class
comparisons are still required under L15g.

### 12.89 Repository cleanup and final Release All validation (2026-12-02)

The finalization review found no tracked build products, backups, temporary
capture files, or obsolete implementation files safe to remove. The generated
Python bytecode cache under `port/tools/validate/__pycache__/` was removed after
validation. The current `port/build/Release/` build and ignored lighting
captures, benchmarks, and reports referenced by open review gates were
retained, consistent with the evidence-preservation note in `docs/README.md`.
No source, archival working tree, read-only mirror, shipped release, fixture,
or reference capture was changed or removed.

After the documentation update and cache cleanup,
`.\port\build.ps1 -Config Release -Test -TestSuite All` configured and rebuilt
with Visual Studio 2026 and the vendored NASM, then completed all 204 CTest
cases: 202 passed, two skipped, and zero failed. The skipped tests were
`cpu_renderer.crosscheck` because the host does not expose its AVX2/YMM
validation gate and `pal.repro` because the archival P3/P4/P8 OMF inputs are
absent. All 88 Integration-labeled checks passed. The test run regenerated the
ignored Python bytecode cache; it was removed again after the run, and
`git diff --check` passed. This validates the current build and test closure,
not the open visual sign-off, historical full-scene parity, endpoint-audible
synchronization, or representative-CPU performance gates.

### 12.90 P3 authoritative indexed-base lighting composition (2026-12-02)

P3's completed indexed frame, after its scene-owned two-map modulo-256 sample,
rolling copy, palette application, and legacy overlays, is the authoritative
base image. The P3 mesh UV sample is valid for geometry and depth, but it does
not reproduce the completed screen-roll composition on its own. Resolving the
PBR result directly from that mesh texture replaced the tunnel eye with an
orange gear-like surface even when the light intensity was reduced to zero.
That earlier attempt is superseded and is not accepted.

The Reference renderer now keeps P3's specular-only HDR response separate from
the indexed palette base. During presentation, it reads each current P3 base
index from the completed indexed framebuffer, decodes that palette entry to
linear RGB, adds the per-pixel camera-light radiance, and performs the selected
linear-clamp/sRGB resolve once. For adaptive AA and raster scales above one,
the contribution is averaged over the same selected refinement or raster
samples. Uncovered and historical screen-roll pixels continue to use the
indexed base and palette-recomposable response history. The indexed render
target keeps the two-map base index, so lighting cannot feed back into the
next P3 roll.

Validation used a fresh Release build and exact P3 event-trace capture. At
ModPos `0x0C37`, the exact-aligned camera-source sample consumed 1,186 of 2,504
ModPos events through the target, with no sequence mismatch, trace overrun, or
renderer fallback. The full exact/camera-source replay matched all 931
presentations, all 2,504 ModPos reads, and palette hashes, with zero replay
overruns; it produced 773 lit and depth-tested frames and zero renderer
fallbacks. Pixel comparison of the selected 320x200 exact and enhanced images
at the shared 4 W/sr camera-light setting found a 0.0686/255 mean
maximum-channel delta, 3,895 changed pixels, and zero pixels above 16/255.
Visual inspection shows the tunnel eye and palette composition retained. A
zero-intensity diagnostic matched the exact selected image pixel-for-pixel.
The selected artifacts and machine-readable reports are under
`port/build/lighting_l55_p3_matched_profile_benchmark/`,
`port/build/lighting_l56_p3_lit_bench_sample/`, and
`port/build/lighting_l57_p3_disabled_bench_sample/`.

Additional sequential samples from the pre-composition executable covered P3
entry and late motion. Its first active entry sample at `0x0C1E` showed mean
maximum-channel deltas of 16.1–16.9/255 across four frames, with 22,273–22,590
pixels above 16/255. A lower 0.5 W/sr experiment reduced that delta only
slightly and was discarded; the shared 4 W/sr profile remains. These entry
deltas are superseded by the current post-composition target readback in
§12.92. The earlier late-motion sample at `0x0D0F–0x0D10` measured
0.110–0.117/255 with no pixels above 16/255. The full exact/camera-source
capture also matched four white-palette frames at `0x0D3B–0x0D3E` pixel-for-
pixel; the smaller sample harness can emit a stale black tail at this endpoint
and was not used for that comparison.

The Release Unit suite passed 107/107 tests; `cpu_renderer.crosscheck` was
skipped by the host AVX2/YMM feature gate. A matched, unpaced 360-frame P3
sample on the Ryzen 5 3600 (four workers, 320x200, scale 1, no AA) measured the
camera-source and disabled profiles from the same exact capture. Raster wall
time p50/p95 was 2.231/2.828 ms lit versus 1.068/1.541 ms disabled; resolve
wall time was 0.861/1.019 ms versus 0.450/0.662 ms. Summed material-worker CPU
time was 8.664/11.298 ms versus 3.903/5.492 ms. These are one-run subsystem
measurements, not paced playback or whole-frame FPS qualification. Current
presented-target comparisons at `0x0C02`, `0x0C1E`, `0x0C37`, and `0x0D20` are
recorded in §12.92. Broader phase-by-phase review, endpoint-audible
synchronization, historical comparison, and target-CPU p95/p99 gates remain
open. L15 and the overall lighting/shadow architecture remain in progress.

### 12.91 P3 post-composition paced playback repeats (2026-12-02)

After the indexed-base composition fix, three sequential Release runs paired
the camera-source P3 renderer with a same-host exact Reference control using
the live audio device. All used the same executable SHA-256
`2134dccf9ddcc240a74b37441a9416e2775958d2b13b15f27ec0d0a0c8f3aa55`, an AMD
Ryzen 5 3600, four workers, scale 1, fixed quality, and the camera-source
lighting profile. Each reached ModPos `0x0D3E`; its first/last recorded ModPos
and audio terminal matched the exact control. All runs had zero renderer
fallbacks, frame-ID gaps, timeline ModPos decreases, and audio underruns. They
recorded 801, 794, and 795 lit frames respectively.

| Run | Camera presentation p50/p95/p99 (ms) | Camera new-renderer interval p50/p95/p99 (ms) | Exact-control presentation p50/p95/p99 (ms) |
|---|---:|---:|---:|
| `lighting_l58_p3_postcomposition_live` | 14.065 / 14.987 / 24.414 | 14.089 / 15.312 / 25.055 | 14.274 / 14.502 / 14.756 |
| `lighting_l59_p3_postcomposition_live_repeat2` | 14.247 / 14.674 / 15.050 | 14.252 / 14.715 / 15.058 | 14.278 / 14.444 / 14.577 |
| `lighting_l60_p3_postcomposition_live_repeat3` | 14.236 / 14.766 / 15.600 | 14.243 / 14.797 / 15.605 | 14.279 / 14.412 / 14.493 |

The three-run median camera presentation p50/p95/p99 was 14.236/14.766/15.600
ms; median new-renderer interval p99 was 15.605 ms. Two runs stayed below the
16.667 ms p99 target, while the first had a 24.414 ms presentation p99 and a
25.055 ms new-renderer p99. Its over-budget intervals also show elevated raster
and resolve times plus occasional long `Present` calls, so this run does not
isolate a single renderer bottleneck. This sample supports a same-host P3
playback result, not a 60 Hz guarantee: there is one CPU class, a material
run-to-run tail outlier, and no endpoint-audible loopback verification.

The captures, exact controls, frame metadata, timelines, and summaries are
under `port/build/lighting_l58_p3_postcomposition_live/`,
`port/build/lighting_l59_p3_postcomposition_live_repeat2/`, and
`port/build/lighting_l60_p3_postcomposition_live_repeat3/`. P3 L15e has current
same-host endpoint/audio-timeline evidence; endpoint-audible qualification,
entry art review, historical image comparison, and representative-CPU
performance qualification remain open.

### 12.92 P3 pre-ring-target presented checkpoints (historical, 2026-12-02)

**Superseded:** These images were captured before the P3 rolling-ring target
correction in §12.94. Their low image deltas did not validate the enhanced P3
geometry in the rolling screen. The current images at these paths are the
post-fix checkpoints in §12.94; do not treat the historical deltas below as
current P3 acceptance evidence.

The earlier checked-in P3 comparison images predated the authoritative indexed-
base composition correction. I repeated exact live capture plus exact ModPos-
trace replay with camera-source rendering and a targeted 1280x800 D3D readback
at each selected checkpoint. All four runs used Release Reference executable
SHA-256 `2134dccf9ddcc240a74b37441a9416e2775958d2b13b15f27ec0d0a0c8f3aa55`,
four workers, and the same-host exact/camera comparison. Exact replay matched
all recorded frame bytes; all targeted runs had zero presentation-sequence,
palette, or ModPos-trace mismatches, replay overruns, and renderer fallbacks.
Every camera-source renderer frame was lit and depth-tested.

The image error is the absolute RGB difference at each pixel, reduced to that
pixel's maximum channel difference, then averaged across the 1280x800 image.
`Pixels >16` counts pixels whose maximum-channel difference exceeds 16/255.

| ModPos | Presentations / ModPos reads | Lit, depth-tested frames | Mean max-channel error | Maximum error | Pixels >16 |
|---|---:|---:|---:|---:|---:|
| `0x0C02` | 930 / 2,501 | 772 / 772 | 0.1383/255 | 5/255 | 0 |
| `0x0C1E` | 931 / 2,498 | 773 / 773 | 0.1238/255 | 8/255 | 0 |
| `0x0C37` | 930 / 2,501 | 772 / 772 | 0.0789/255 | 5/255 | 0 |
| `0x0D20` | 929 / 2,518 | 773 / 773 | 0.1393/255 | 4/255 | 0 |

At the time, the P3 images in `docs/lighting-shadow-captures/` were replaced
with the exact and camera-source D3D readbacks. Those files were subsequently
superseded by the post-fix images in §12.94. Historical camera-source PNG
SHA-256 values from the pre-fix revision, in table order, are
`57ad214a21dbe0a9ed4b26894b615326772cedac831cfa33078d1096566ede5b`,
`512efa4f2443556d1351f050ae516b68c2c8e68bf620e8873cd1d1c6e218b643`,
`4167767a3a2796715d981c844d8a2c86b7cf689f84bc79384ac8b414819d7400`, and
`57b579a331299aa41db57a08144b0997198a098431ef2933f362634a904a0189`. Full
raw capture, replay, timeline, and D3D readback artifacts remain under the
ignored `port/build/lighting_l61_p3_postcomposition_0c37_capture/`,
`lighting_l62_p3_postcomposition_0c02_capture/`,
`lighting_l63_p3_postcomposition_0d20_capture/`, and
`lighting_l64_p3_postcomposition_0c1e_capture/` directories.

That pre-fix record appeared to correct the former gear-like entry artifact.
The ring-target issue was found later; use §12.94 for the current P3
checkpoints. Full animation/palette review, historical full-scene parity,
endpoint-audible synchronization, and other-CPU performance remain open.

### 12.93 P3 initial late-phase black output capture (2026-12-02)

A targeted paired replay at `0x0D2E` was captured with the current Reference
build after adding a diagnostic dump of the enhanced CPU RGBA input passed to
the D3D11 presenter. The run covered the `0x0B40..0x0D40` P3 sequence: 931
exact and camera-source presentations, 2,495 ModPos reads, 773 lit and
depth-tested renderer frames, zero sequence/palette/trace mismatches, zero
replay overruns, and zero renderer fallbacks. Exact event replay reproduced
the indexed capture byte-for-byte.

The camera-source D3D target readback at `0x0D2E` is black; the paired exact
target shows the tunnel. The captured CPU RGBA image at the same target is also
black before D3D presentation. A later source-frame audit showed that the
camera replay's indexed framebuffer was blank at the selected presentation;
this evidence localized the missing content to P3 rendering before D3D, but did
not identify the incorrect target pointer. Section 12.94 records the fix.

Artifacts are preserved under the ignored
`port/build/lighting_l66_p3_postcomposition_0d2e_stage_capture/` directory.
`camera-source/frame_cpu_rgba_modpos.raw` contains the target-matched pre-present
RGBA image, and `camera-source/frame_gpu_modpos.raw` contains the post-presenter
readback. The run used Reference executable SHA-256
`a4c0a41f6cd968cb356b7f01819a58d06387c6190d1c9abccb09c596d81cdeb5`; the exact
capture and replay hashes both equal
`99b889ace32616e762ea48fdd25a82f649d909324d478bb43e592d5eb937b4b3`. The
diagnostic code is Reference-only and does not change the shipped exact
renderer.

The rolling-ring target lifecycle defect is addressed by the correction in §12.94,
but a later current-build replay still produced a black camera-source readback
at `0x0D2E`. The earlier evidence was insufficient to conclude that palette
conversion and the D3D presenter were uninvolved in all black-output cases.

### 12.94 P3 rolling-ring target correction and current visual checkpoints (2026-12-02)

When camera-source scene setup succeeds, P3 redirects `RF_CURRENT_TARGET` to
`RF_BACKBUFFER` for the enhanced pass. The exact shadow-face path had saved the
outer target in `rbp-0x40` and then incorrectly used that saved pointer for
each exact shadow-face draw. The correction reconstructs the current
`scr_tab[0]` ring-head address from its arena offset and `Code32_addr` before
each exact shadow-face raster. At frame exit it restores the outer target for
both enhanced and exact-fallback paths. The exact-only route still follows its
original raster path.

Release Reference built successfully. The Unit suite passed 107/107 tests;
`cpu_renderer.crosscheck` skipped on the host AVX2/YMM feature gate. Five
targeted exact/camera event replays covered identical VBL and ModPos sequences
with zero sequence or palette mismatches, zero trace replay overruns, and zero
renderer fallbacks. Each replay reproduced its exact indexed capture byte for
byte. Camera-source replay depth-tested 772-774 frames per run. The post-fix
Reference executable SHA-256 was
`e57f7adad156f0eb711d680b1f7c2717e8923481be21df90a790d227c95c36e7`.

The presented-image metric is the per-pixel maximum absolute RGB channel
difference averaged over 1280x800; `Pixels >16` counts pixels whose maximum
channel delta exceeds 16/255. These values describe enhanced-vs-exact visual
difference, not an acceptance threshold.

The table below preserves earlier post-correction readbacks. They are
historical diagnostics, not the current visual state; the latest `0x0D2E`
camera-source readback is black as recorded below.

| ModPos | Presentations / ModPos reads | Lit, depth-tested frames | Mean max-channel error | Maximum error | Pixels >16 | Earlier presented target images |
|---|---:|---:|---:|---:|---:|---|
| `0x0C02` | 930 / 2,495 | 772 / 772 | 39.5337/255 | 255/255 | 309,440 | [exact](lighting-shadow-captures/p3-0c02-exact-presented.png) / [camera-source](lighting-shadow-captures/p3-0c02-camera-source-presented.png) |
| `0x0C1E` | 930 / 2,513 | 772 / 772 | 8.7615/255 | 255/255 | 68,000 | [exact](lighting-shadow-captures/p3-0c1e-exact-presented.png) / [camera-source](lighting-shadow-captures/p3-0c1e-camera-source-presented.png) |
| `0x0C37` | 930 / 2,495 | 772 / 772 | 27.5526/255 | 255/255 | 221,920 | [exact](lighting-shadow-captures/p3-0c37-exact-presented.png) / [camera-source](lighting-shadow-captures/p3-0c37-camera-source-presented.png) |
| `0x0D20` | 931 / 2,516 | 773 / 773 | 13.0175/255 | 255/255 | 102,704 | [exact](lighting-shadow-captures/p3-0d20-exact-presented.png) / [camera-source](lighting-shadow-captures/p3-0d20-camera-source-presented.png) |
| `0x0D2E` | 932 / 2,501 | 774 / 774 | 11.4718/255 | 255/255 | 96,352 | [exact](lighting-shadow-captures/p3-0d2e-exact-presented.png) / [camera-source](lighting-shadow-captures/p3-0d2e-camera-source-presented.png) |

The prior five readbacks reported nonblack output after the target correction,
but that result was not stable. A new Release event-trace run using executable
SHA-256 `ffb6f6f143b3707f7657b0f6792a18061a892884a2c0b18df0935fd4b79a3c83`
replayed 930 presentations and 2,495 ModPos reads with zero trace overrun,
sequence mismatch, palette mismatch, or renderer fallback. Its `0x0D2E`
camera-source CPU RGBA and D3D target readbacks are entirely black
(SHA-256 `b00063d6eadf9747639a6251864c6cbe9cafa38c4939c1eac0c074a715e265de`),
even though the nearby renderer rows report 18,359 shaded samples and active
depth-tested geometry. An unlit sample replay at the same final geometry
checkpoint remains visible; the camera-light sample is black. Thus geometry
submission and ring restoration do not explain this remaining failure. Isolate
the zero-radiance or composition path before refreshing checkpoint images or
claiming P3 acceptance. P3 visual approval, full phase review, historical
parity, endpoint-audible sync, and representative-CPU performance remain open.

One P3 `0x0C37` comparison of the existing presentation-stage timing measured
2.3243/6.8023/6.8396 ms p50/p95/p99 before the fix and 2.8108/6.8034/6.8254 ms
after it, each from one 930-frame run at four workers on the same host. The p50
rose while p95/p99 were nearly unchanged; these single runs do not establish a
performance gain or a whole-frame regression result.

Current camera-source PNG SHA-256 values in table order are
`0719f020d89c96595f70a9d0f105beeb277a990cfb697b5a3109361212b695ac`,
`1fa4d6714da0134b765b24d4f889f038c1b3198402b1997eecd1aa4429bd990b`,
`2b16b8c767c17d0ff940a9b81b80276d382af077ff6b06404d617cfa7da2261c`,
`8fddbdcc35b2dd5cace981bc4ed2cf85f7ce3510801f9685a6f1eba0383d6be4`, and
`6b1fcad7c3ac51c41cfa7bfefdc815793663a7d185ecd66dd03ef156f4e3d1f8`.
Earlier raw captures, event traces, logs, metrics, and D3D readbacks remain
under the ignored `port/build/lighting_l68_p3_fixed_ring_target_0d2e/` through
`lighting_l72_p3_fixed_ring_target_0d20/` directories. The current black-frame
diagnostic is retained under
`port/build/lighting_l85_p3_ring_fallback_0d2e/`; it supersedes the earlier
claim that the issue was fixed.

### 12.95 Repository cleanup and Release All verification (2026-12-02)

Removed the ignored Python bytecode cache under
`port/tools/validate/__pycache__/`. The ignored `port/build/` tree was retained
because it contains the raw P3 captures, traces, and D3D readbacks referenced
above; those are active visual-review evidence, not disposable build clutter.
No tracked source, asset, or historical evidence was removed.

Ran `port/build.ps1 -Config Release -Test -TestSuite All`. The Release build
succeeded and CTest reported 202 tests passed with zero failures; two checks
were skipped. `cpu_renderer.crosscheck` skipped because this host does not
satisfy its AVX2/YMM gate; `pal.repro` skipped because the archival P3/P4/P8
OMF inputs are absent. All eight enhanced scene render tests, including P3,
and all eight exact assembly scene render tests passed.
This verifies the current tree on this host; it does not close the outstanding
P3 visual approval, endpoint-audible synchronization, or representative-CPU
performance gates recorded above.

### 12.96 P3 screen-roll response storage and current image gate (2026-12-02)

This section records the earlier float-only, specular-only P3 history state.
It is retained to explain the intermediate regression and is superseded as
current implementation/evidence by §12.106. At this stage the history stored
base-independent float radiance only, rejected palette-diffuse responses, and
used the compact 26,627,456-byte (about 25.4 MiB) 32-slot layout. The history
remains optional and the exact renderer provider remains a no-op.

At 320x200 with 32 slots, the preflighted vector payload requirement is
26,627,456 bytes (about 25.4 MiB), versus 59,139,456 bytes (about 56.4 MiB)
for the prior full-response history layout, a 55.0% reduction. This is a
layout calculation for vector payload, not a process-RSS or frame-time claim.
The history self-test checks the bound, HDR preservation above 1.0, palette
independence of specular-only response, diffuse rejection, row mapping,
transparency, rotation, and generation validity.

The final float-backed Release build replayed P3 from `0x0B40` through `0x0D40`
with 931 presentations and 2,492 ModPos reads. Exact event replay matched the
captured bytes, and exact/camera-source presentations had zero sequence and
palette mismatches. Camera-source rendering depth-tested 773 frames with zero
fallbacks. At the selected `0x0C37` presented-target readback, however, the
mean per-pixel maximum-channel difference from exact was 26.0776/255, the
maximum was 255/255, and 223,296 pixels exceeded 16/255. The camera-source
frame still contains the large gear-like region absent from the paired exact
frame. Thus compact storage and deterministic playback pass, but P3 scene
composition is still visibly wrong; this change does not close L15 visual
approval. The capture and readback remain in the ignored
`port/build/lighting_l78_p3_float_history_0c37/` directory.

After correcting a test that reused the cleared output of an expected-negative
history lookup, the Release All suite reported 202 passed, zero failed, and
the documented `cpu_renderer.crosscheck` AVX2/YMM skip and `pal.repro` missing
OMF-input skip. This validates the current host build, not P3 art quality,
whole-scene performance, or historical playback parity.

This `0x0C37` discrepancy is historical and was not reproduced in the later
current-build replay. The camera-source and exact captures in §12.99 both show
the same gear-like structure; their selected D3D readback differs by a mean
maximum-channel error of 0.115906/255, with a maximum of 4/255 and no pixels
above 16/255. Use §12.99 for the current selected-checkpoint comparison.

### 12.97 P3 uniform-palette transition frame preservation (2026-12-02)

The remaining black `0x0D2E` output came from the camera-source palette-change
fallback. When a uniform palette invalidated an enhanced frame, the fallback
filled its indexed snapshot with index zero. If the palette returned to
nonuniform before another geometry frame, index zero resolved to black. The
fallback now snapshots the authoritative current indexed framebuffer for both
uniform and nonuniform palette transitions and restores it without changing
its contents.

The Release regression test renders a camera-source frame, records its indexed
pixels, changes to a uniform palette, then returns to a nonuniform palette
without redrawing. It verifies byte-for-byte indexed preservation and that the
presented RGBA pixel resolves from the retained index. The Release Unit suite
passed 107/107 tests. The full Release `All` suite discovered 204 tests: 202
passed, zero failed, and `cpu_renderer.crosscheck` was skipped by the host
AVX2/YMM feature gate while `pal.repro` was skipped because the archival OMF
inputs are absent.

A fresh P3 exact live capture and exact event replay covered `0x0B40..0x0D40`:
931 presentations, 2,498 ModPos reads, zero replay overruns, and identical raw
capture/replay SHA-256
`bbf27ae864a65480b72f85fe35fdeede0b616532d0fb34bfa9abe2d873b61c1f`. The
camera-source event replay aligned all 931 presentations with the exact
sequence and palette. At selected ModPos `0x0D2E`, the CPU RGBA and 1280×800
D3D target captures show the tunnel and ring geometry. Exact and camera-source
D3D readbacks are byte-identical with SHA-256
`f55410fb6e95ade52f4220498f84cde7fac1df85d283668413e2d9f2f3460cfa`; all
1,024,000 RGB pixels contain nonzero color in at least one channel. The
Reference executable SHA-256 was
`ef5771a537eac7183cc5511d27bfeb3effd2798b294b3d4d4c0aefc428c006fc`.
Artifacts are retained under the ignored
`port/build/lighting_l86_p3_uniform_palette_restore_0d2e/` directory.
The final cleanup removed the regenerated ignored
`port/tools/validate/__pycache__/`. A `git clean -ndX` audit then listed only
`port/build/`; it was retained because it holds the P3 readbacks, raw captures,
event traces, and test reports used as current review evidence.

This closes the reproduced palette-transition black-frame defect and validates
the selected `0x0D2E` capture. The first replay in this section did not force the
transition through the timeline; §12.98 records that follow-up. P3 scene art
across all phases, historical full-scene parity, endpoint-audible
synchronization, and performance on representative CPU classes remain open.

### 12.98 P3 forced nonuniform palette transition presented-frame validation (2026-12-02)

The P3 event-replay harness now checks a selected D3D target readback for the
compatibility fallback route when the requested readback ModPos matches the
injected transition ModPos. Previously route 2 validated indexed-frame parity
but left `forced_nonuniform_palette_transition_presented_frame_captured` false
even when the replay had also captured the selected D3D frame. The harness now
compares the exact and camera-source RGBA readbacks and fails if that readback
is missing or differs.

A forced P3 transition at ModPos `0x0D2E` used renderer route 2 at presentation
index 766. The exact and camera-source indexed hashes matched, and the selected
presented D3D frame was captured and matched byte-for-byte. The 1280×800
readback SHA-256 is
`e1c6a226d697e90e923794a52380b524bb80cc36e9fdb59dd14309e2206a208c`; every
captured pixel has at least one nonzero RGB channel. The capture showed the
tunnel and ring geometry rather than a black image.

The exact capture and event replay covered 930 presentations and 2,495 ModPos
reads, with identical raw-frame SHA-256
`f436383e0492e054f2ac7f155334717b658f6a78b7fb12e02325105a36ff0730`, no
replay overruns, and no sequence or palette mismatches. Camera-source replay
aligned all presentations, depth-tested 772 lighting frames, and recorded zero
renderer fallbacks. The Reference executable SHA-256 was
`ef5771a537eac7183cc5511d27bfeb3effd2798b294b3d4d4c0aefc428c006fc`. Results
are retained under the ignored
`port/build/lighting_l88_p3_forced_transition_readback_validation/` directory.

This validates the targeted forced transition and its presented output. It
does not validate all P3 palette phases, provide historical full-scene parity,
approve scene art, establish endpoint-audible synchronization, or qualify
performance on representative CPU classes.

### 12.99 P3 selected-phase visual comparison, earlier profile (2026-12-02)

This comparison predates the P3 diffuse-history fix and 16 W/sr profile in
§12.106. Its deltas and image are historical and must not be used to describe
the current camera-source profile.

Fresh Release exact/camera-source event replays selected D3D target images at
`0x0C02`, `0x0C1E`, `0x0C37`, `0x0C3D`, `0x0D10`, and `0x0D20`, using the same executable
(`ef5771a537eac7183cc5511d27bfeb3effd2798b294b3d4d4c0aefc428c006fc`) and
four workers. Each replay reproduced its own exact capture byte-for-byte,
aligned every presentation and DAC palette, reached 772–773 expected
depth-tested camera-source frames, and recorded zero renderer fallbacks. The
P3 `0x0D2E` readback was also rechecked in normal and forced-transition replays
(§§12.97–12.98).

The comparison uses the per-pixel maximum absolute RGB-channel delta across
the 1280×800 presented D3D targets. The current selected geometry checkpoints
are:

| ModPos | Mean maximum-channel error | Maximum error | Pixels >16/255 | D3D output |
|---|---:|---:|---:|---|
| `0x0C02` | 0.153844/255 | 4/255 | 0 | Visible tunnel/gear geometry in both routes |
| `0x0C1E` | 0.047688/255 | 7/255 | 0 | Visible tunnel geometry in both routes |
| `0x0C37` | 0.115906/255 | 4/255 | 0 | Gear-like structure is present in both routes; earlier claim that it was absent from exact is superseded |
| `0x0C3D` | 0.109125/255 | 4/255 | 0 | Final frame of the initial geometry phase; ring and gear structure remain visible in both routes |
| `0x0D10` | 0.142328/255 | 4/255 | 0 | Later gear/ring motion is visible in both routes |
| `0x0D20` | 0.088828/255 | 3/255 | 0 | Visible late-motion geometry in both routes |
| `0x0D2E` | 0/255 | 0/255 | 0 | Exact and camera-source readbacks are byte-identical after palette fallback |

The two added phase readbacks are shown below with the exact reference image on
the left and camera-source output on the right.

![P3 exact and camera-source readbacks at 0x0C3D and 0x0D10](lighting-shadow-captures/p3-0c3d-0d10-exact-vs-camera-source-2026-12-02.png)

A separate natural white-palette readback at `0x0D3E` was captured during a
931-presentation P3 replay. Both exact and camera-source D3D outputs were solid
white and byte-identical (SHA-256
`f55a98174df0972266a64aec6e512816f4933b8c235e02e4ad75516ad0c5df55`). The
exact raw capture and event replay matched byte-for-byte over 2,495 ModPos
reads; sequence and palette mismatches, overruns, and renderer fallbacks were
all zero. All raw captures and presented targets are retained under the
ignored `port/build/lighting_l89_p3_composition_0c37/` through
`lighting_l93_p3_late_phase_white_palette/` directories.

These measurements supersede prior P3 checkpoint deltas when they conflict.
They establish close image agreement at the selected positions and explain the
`0x0D3E` white flash; they do not represent every frame or approve the entire
P3 sequence. Broad-phase art approval, historical full-scene parity,
endpoint-audible synchronization, and target-class performance qualification
remain open.

### 12.100 Current P2/P4/P5/P8 presented-frame visual checkpoints (2026-12-02)

Current exact playback captures were replayed with the current Release executable
(`ef5771a537eac7183cc5511d27bfeb3effd2798b294b3d4d4c0aefc428c006fc`), four
workers, and the camera-source preview profile. The selected 1280x800 presented
D3D targets were captured directly at matching ModPos values; the exact and
camera-source targets were compared using the mean over pixels of each pixel's
maximum absolute RGB-channel delta.

| Scene / ModPos | Aligned presentations | ModPos reads | Lit frames | Mean max-channel error | Maximum | Pixels >16/255 | Visual/readback finding |
|---|---:|---:|---:|---:|---:|---:|---|
| P2 / 0x073E | 3,517 | 10,483 | 3,386 | 0/255 | 0/255 | 0 | Exact and camera-source D3D targets are byte-identical. The camera route shaded 63,982 samples over 38 effective primitives. |
| P2 / 0x0900 | 3,519 | 10,484 | 3,389 | 40.713891/255 | 251/255 | 754,768 | The current camera-source target clearly shows the cave and blue centerpiece in 3D; the profile changes the surface lighting. |
| P2 / 0x0B3F | 3,518 | 10,483 | 3,387 | 39.819297/255 | 241/255 | 710,672 | The final active scene row shows the 3D cave, ring, and centerpiece in both routes; the camera-source profile changes the presented lighting. |
| P4 / 0x0E18 | 2,559 | 5,276 | 1,738 | 20.673875/255 | 244/255 | 520,224 | The camera-source target clearly shows the faceted sphere in the P4 scene. |
| P5 / 0x1620 | 3,421 | 7,403 | 2,629 | 13.716938/255 | 254/255 | 273,920 | Both routes show the 3D village/water scene with matching structure. The earlier 0x1600 target is verified solid white and is unsuitable for judging scene geometry. |
| P5 / 0x1A00 | 3,425 | 7,413 | 2,628 | 25.963922/255 | 252/255 | 512,576 | The mirror phase shows the reflective ring and surrounding 3D village geometry in both routes. |
| P5 / 0x1B3F | 3,431 | 7,430 | 2,629 | 22.414313/255 | 255/255 | 312,000 | The final active scene row shows the 3D tunnel/ring and central form in both routes. The camera-source profile changes the presented lighting. |
| P8 / 0x2600 | 2,701 | 5,438 | 2,622 | 25.495438/255 | 234/255 | 577,392 | Both routes show the 3D ship, ring, and planet; camera-source shading is visibly different from exact output. |

![Current P2 and P5 exact/camera-source checkpoints](lighting-shadow-captures/p2-0900-p5-1a00-mirror-review-2026-12-02.png)

![P2 final active exact and camera-source D3D readbacks](lighting-shadow-captures/p2-exit-0b3f-exact-vs-camera-source-2026-12-02.png)

![P5 final active exact and camera-source D3D readbacks](lighting-shadow-captures/p5-exit-1b3f-exact-vs-camera-source-2026-12-02.png)

![P4 presented camera-source frame at 0x0E18 showing the faceted sphere](lighting-shadow-captures/p4-0e18-camera-source-presented.png)

![P8 exact and camera-source presented frames at 0x2600 showing the 3D ship, ring, and planet](lighting-shadow-captures/p8-2600-exact-vs-camera-source.png)

The paired full-run indexed captures show camera-source pixel changes in P1,
P2, P4, P5, and P8 while preserving the scene DAC palette. P3's indexed stream
is byte-identical across all 931 records. The table counts records with any
different INDEX8 pixel and reports the mean changed-pixel count among those
records; it is not a final D3D RGB metric.

| Scene | Changed indexed records / total | Mean changed pixels in changed records | Palette-different records |
|---|---:|---:|---:|
| P1 | 1,906 / 1,906 | 57,036 | 0 |
| P2 | 3,411 / 3,519 | 46,536 | 0 |
| P3 | 0 / 931 | 0 | 0 |
| P4 | 2,559 / 2,559 | 30,823 | 0 |
| P5 | 2,628 / 3,425 | 34,847 | 0 |
| P8 | 2,667 / 2,701 | 40,112 | 0 |

P2, P4, P5, and P8 had zero presentation-sequence or palette mismatches, replay
overruns, and renderer fallback frames. P5's 18 uniform-palette presentation
pairs resolve to matching RGB output. Raw inputs, D3D readbacks, comparison
images, and summaries are retained in the ignored `port/build/lighting_l94`
through `port/build/lighting_l103` directories. These selected captures confirm
visible 3D content in P2/P4/P5/P8. Scene-wide art approval and historical image
parity remain open. The selected active and exit samples for P2/P5 and P5's
mirror sample do not constitute comprehensive phase review; broader
P2/P3/P4/P5 phase review, all-scene human review, endpoint-audible
synchronization, and target-class performance qualification remain open.

### 12.101 P3 sampled-phase visual review (2026-12-02)

I reviewed the current-build exact and camera-source presented frames at
`0x0C02`, `0x0C1E`, `0x0C37`, and `0x0D20`, plus the forced palette-transition
frame at `0x0D2E`. The ring, tunnel, and moving 3D geometry are present in both
routes at all four geometry checkpoints; the earlier gear-like `0x0C37`
composition is visible in both. The forced `0x0D2E` outputs match exactly.
This sampled review found no missing geometry or black output in these phases.
The measured channel deltas are in §12.99.

For full-sequence indexed-path coverage, I compared the exact and camera-source
`frames.raw` captures from the same 931-presentation P3 replay. Each contains
931 complete 64,768-byte records (64,000 INDEX8 pixels and the 768-byte DAC
palette); the complete files are byte-identical with SHA-256
`f4254b0d3f0c01dc8eb40f9357255cf19c1e1a41a1c7c4b68c5d40a6f6cef3f0`. This
proves indexed pixels and palette equality for every captured presentation.
It does not prove that every final D3D RGB frame matches; those readbacks were
compared at the five selected phases above and in §12.99.

![P3 selected exact and camera-source phases](lighting-shadow-captures/p3-selected-phase-review-2026-12-02.png)

This section reviews five selected presentations. Section 12.105 adds two
intermediate/final geometry checkpoints. The combined samples do not approve the
full P3 sequence, establish historical-image parity, or qualify timeline,
audio, or performance behavior. Broader phase review and scene-art approval
remain open under L15.

### 12.102 P1 current presented-frame visual checkpoint (2026-12-02)

The current Release executable (ef5771a537eac7183cc5511d27bfeb3effd2798b294b3d4d4c0aefc428c006fc) was captured and event-replayed for P1 from 0x0000 through 0x0400, using four workers and the camera-source profile. All 1,906 presentations aligned with exact playback, all 5,058 ModPos reads were reproduced, and sequence/palette mismatches, replay overruns, and renderer fallbacks were zero. There were 1,452 lit, depth-tested renderer frames.

At 0x0200, the exact and camera-source D3D outputs both show the ring and central object in the 3D composition. The camera-source route changes the surface lighting and color appearance. Across the 1280x800 presented targets, the mean per-pixel maximum-channel delta is 14.935/255, the maximum is 254/255, and 325,136 pixels exceed 16/255. These values describe a selected visual difference; they do not establish perceptual approval or historical-image parity.

![P1 exact and camera-source presented frames at 0x0200](lighting-shadow-captures/p1-0200-exact-vs-camera-source-2026-12-02.png)

The raw capture, readbacks, timeline, and replay summary are retained under the ignored port/build/lighting_l99_p1_current_0200/ directory. This single checkpoint does not replace full P1 art review or endpoint-audible synchronization qualification.

### 12.103 P5 final active presentation review (2026-12-02)

The current Release executable (`ef5771a537eac7183cc5511d27bfeb3effd2798b294b3d4d4c0aefc428c006fc`) was captured with the exact Reference route and replayed from the same timeline and per-read ModPos trace with `camera-source-preview`, four workers, and a presented-frame readback at the final active P5 row `0x1B3F`. The event replay aligned all 3,431 presentations and reproduced all 7,430 ModPos reads. Presentation sequence and palette mismatches, replay overruns, and renderer fallbacks were zero; 2,629 camera-source frames were lit and depth-tested.

Reproduce the synchronized capture and D3D readback with:

```powershell
.\port\tools\validate\reference_modpos_read_replay.ps1 `
  -Scene P5 `
  -OutputDirectory port\build\lighting_l102_p5_exit_1b3f `
  -CameraSourceReplay `
  -PresentedReadbackModPos 0x1B3F
```

At `0x1B3F`, the exact and camera-source 1280x800 D3D targets both show the tunnel/ring structure and central 3D form. The camera-source lighting visibly brightens the central surface. The per-pixel maximum absolute RGB-channel delta has a mean of 22.414313/255, a maximum of 255/255, and 312,000 pixels above 16/255. The paired readback SHA-256 values are `5f2a11f421dcb3b784e3213b54b88866a6b9ef43c822a487ffe7e078f7509601` (exact) and `e72e7499801d3ca8cc0a5129e1d05acc42b2736c10297103eb507cfd4f3614a4` (camera-source).

![P5 final active presentation exact and camera-source readbacks](lighting-shadow-captures/p5-exit-1b3f-exact-vs-camera-source-2026-12-02.png)

The raw capture, readbacks, timeline, and replay summary are retained under the ignored `port/build/lighting_l102_p5_exit_1b3f/` directory. This selected final active row closes the missing P5 exit checkpoint; it does not sign off the full P5 sequence, historical image parity, endpoint-audible synchronization, or target-class performance.

### 12.104 P2 final active presentation review (2026-12-02)

The current Release executable (`ef5771a537eac7183cc5511d27bfeb3effd2798b294b3d4d4c0aefc428c006fc`) was captured with the exact Reference route and replayed from the same timeline and per-read ModPos trace with `camera-source-preview`, four workers, and a presented-frame readback at P2's final active row `0x0B3F`. Event replay aligned all 3,518 presentations and reproduced all 10,483 ModPos reads. Presentation sequence and palette mismatches, replay overruns, and renderer fallbacks were zero; 3,387 camera-source frames were lit and depth-tested.

Reproduce the synchronized capture and D3D readback with:

```powershell
.\port\tools\validate\reference_modpos_read_replay.ps1 `
  -Scene P2 `
  -OutputDirectory port\build\lighting_l103_p2_exit_0b3f `
  -CameraSourceReplay `
  -PresentedReadbackModPos 0x0B3F
```

At `0x0B3F`, the exact and camera-source 1280x800 D3D targets both show the 3D cave, ring, and centerpiece. Camera-source lighting visibly changes the scene illumination. The per-pixel maximum absolute RGB-channel delta has a mean of 39.819297/255, a maximum of 241/255, and 710,672 pixels above 16/255. The paired readback SHA-256 values are `977ef3171bcabbb64ed56bcbe1eaa52c006de316331ec238a4ec284047b10ab7` (exact) and `ba2e994c25694cd414c2c29b5a7f99453e3f5f320f93144f7236e647bf7e92ee` (camera-source).

![P2 final active presentation exact and camera-source readbacks](lighting-shadow-captures/p2-exit-0b3f-exact-vs-camera-source-2026-12-02.png)

The raw capture, readbacks, timeline, and replay summary are retained under the ignored `port/build/lighting_l103_p2_exit_0b3f/` directory. This selected exit row closes the missing P2 exit checkpoint; it does not sign off the full P2 sequence, historical image parity, endpoint-audible synchronization, or target-class performance.

### 12.105 P3 extended phase review, earlier profile (2026-12-02)

This review also predates the diffuse-history fix and updated P3 intensity in
§12.106. Its small-delta measurements and conclusion that camera-source
diffuse was not visible are superseded by the current readbacks below.

Two additional exact/camera-source event replays selected D3D target readbacks at `0x0C3D` and `0x0D10`. The `0x0C3D` run aligned 932 presentations and 2,513 ModPos reads; the `0x0D10` run aligned 930 presentations and 2,516 reads. Each exact replay reproduced its full raw capture byte-for-byte, and each camera-source replay had zero presentation-sequence or palette mismatches, replay overruns, or renderer fallback frames. The runs recorded 774 and 772 lit, depth-tested frames, respectively.

Both added checkpoints showed the expected P3 3D gear/tunnel composition. Their recorded sub-0.15/255 means were captured with the earlier specular-only profile and are historical. Section 12.106 supersedes these deltas and documents the current additive camera-source diffuse response: the authored indexed map plus `lgmap` palette result remains the base layer, while the enhanced BRDF contributes a separate direct-light term. These earlier samples do not describe the current diffuse profile.

![P3 exact and camera-source D3D readbacks at 0x0C3D and 0x0D10](lighting-shadow-captures/p3-0c3d-0d10-exact-vs-camera-source-2026-12-02.png)

Reproduce the two selected readbacks with:

```powershell
.\port\tools\validate\reference_modpos_read_replay.ps1 `
  -Scene P3 `
  -OutputDirectory port\build\lighting_l104_p3_phase_0c3d `
  -CameraSourceReplay `
  -PresentedReadbackModPos 0x0C3D

.\port\tools\validate\reference_modpos_read_replay.ps1 `
  -Scene P3 `
  -OutputDirectory port\build\lighting_l105_p3_phase_0d10 `
  -CameraSourceReplay `
  -PresentedReadbackModPos 0x0D10
```


### 12.106 P3 camera-source diffuse screen-roll history (2026-12-02)

The earlier history commit path rejected diffuse response, so pixels copied into
the P3 rolling screen ring lost camera-source diffuse lighting after subsequent
rolls. The history now retains base-independent RGB radiance as float32 and
palette-dependent diffuse RGB as positive IEEE binary16. Binary16 conversion
uses round-to-nearest-even; inputs must be finite, nonnegative, and no greater
than 65,504. Recomposition still uses the current linear palette. The P3
enhanced material keeps the authored indexed map plus `lgmap` result as its
base layer and adds the camera-source direct BRDF term; exact/classic
composition is unchanged. At the time of this seven-checkpoint review, P3 used
the named `kP3CameraGeometryLightIntensityWattsPerSteradianV1` profile value
(16 W/sr) to make the localized direct response visible while retaining scene
detail. The selected profile is now 32 W/sr; the matched intensity sweep and
current-build replay are documented in §12.128.

At 320x200 with 32 history slots, the checked storage requirement is
38,917,056 bytes (37.11 MiB), including current responses, float32 and binary16
history, validity bits, rows, and slot metadata. This is a bounded preflight
calculation; it is not process RSS or a frame-time measurement. The self-test
covers diffuse persistence, binary16 precision and range, palette recomposition,
generation rejection, and the 37.11 MiB bound. The feature remains optional
under the configured memory budget.

Seven exact-live-capture / camera-source event replays used the same Release
executable (`baaf28e68825a263376ceb763ee92a9c63957e53e4f47fe92e725846e9c1be4f`),
four workers, and 1280x800 presented D3D readbacks. Each exact replay matched its
capture bytes; each profile replay had zero sequence, palette, or replay
overrun mismatches, 772–774 lit depth-tested frames, and zero fallback frames.
The per-pixel maximum absolute RGB-channel deltas were:

| ModPos | Mean maximum-channel delta | Maximum delta | Pixels >16/255 |
|---|---:|---:|---:|
| `0x0C02` | 2.7893125/255 | 21/255 | 22,064 |
| `0x0C1E` | 1.0613594/255 | 30/255 | 29,952 |
| `0x0C37` | 1.7931406/255 | 22/255 | 14,912 |
| `0x0C3D` | 1.6111875/255 | 22/255 | 7,024 |
| `0x0D10` | 2.7763750/255 | 22/255 | 16,048 |
| `0x0D20` | 1.4193438/255 | 28/255 | 24,928 |
| `0x0D2E` forced palette transition | 0/255 | 0/255 | 0 |

These are direct output differences, not a perceptual approval score. The
localized 21–30/255 maxima and nonzero population above 16/255 are recorded
explicitly; review confirms the selected 3D ring, tunnel, and gear remain
visible, but full-scene art approval remains open. The forced `0x0D2E`
transition retained both the indexed hash and presented D3D equality.

![P3 exact and camera-source final D3D readbacks at seven selected ModPos values](lighting-shadow-captures/P3-camera-light-16W-review.png)

Replay summaries, raw captures, and readbacks remain in the ignored
`port/build/lighting_l115_p3_diffuse16_0d10/` through
`port/build/lighting_l121_p3_diffuse16_0d2e/` directories. This work has no
performance claim: representative-CPU frame-time measurements, broad P3 phase
review, historical image parity, and endpoint-audible synchronization remain
open. The focused history, enhanced renderer, and P3 D3D checks passed 3/3.
The fresh Release All build succeeded and its 204-test CTest run reported 202
passed, zero failed, and two skipped: `cpu_renderer.crosscheck` because AVX2
was unavailable and `pal.repro` because archival P3/P4/P8 OMF inputs are
absent. The skips remain environmental coverage limits; no code or test was
marked complete based on them.

### 12.107 P3 current-profile paced playback and full event-trace endpoint (2026-12-02)

Three paired, audio-enabled P3 runs used the Release executable with SHA-256
`baaf28e68825a263376ceb763ee92a9c63957e53e4f47fe92e725846e9c1be4f`, the
16 W/sr P3 profile, fixed quality, scale 1, and four workers on an AMD Ryzen 5
3600. Each run reached the pinned `0x0D3E` endpoint, matched its same-host exact
control's metadata and audio terminal ModPos, and recorded zero audio
underruns, renderer fallbacks, and enhanced frame-ID gaps.

| Run | Presentations | Lit frames | Presentation p50 / p95 / p99 | New-renderer p99 |
|---|---:|---:|---:|---:|
| `lighting_l122_p3_diffuse16_full_live` | 945 | 790 | 14.260 / 14.510 / 14.969 ms | 15.047 ms |
| `lighting_l123_p3_diffuse16_repeat2` | 947 | 792 | 14.261 / 14.546 / 14.901 ms | 15.031 ms |
| `lighting_l124_p3_diffuse16_repeat3` | 944 | 790 | 14.259 / 14.548 / 15.000 ms | 15.110 ms |

Median run p50/p95/p99 was 14.260/14.546/14.969 ms; median new-renderer p99
was 15.047 ms. These three measurements are below the 16.667 ms target on
this single CPU and configuration. They do not establish a performance gain
from the profile change or qualification on other CPUs.

A full exact live-capture / camera-source event replay then covered 929 aligned
presentations and 2,497 ModPos reads. Exact event replay reproduced the indexed
capture byte-for-byte; the camera-source run had zero presentation sequence,
palette, replay-overrun, and fallback mismatches, and depth-tested all 773 lit
frames. The exact and camera-source final D3D readbacks at `0x0D3E` were
byte-identical (SHA-256
`a34e697639bc74753d57d3e614a7654013f5a64b0464985e555c8cdf2d42d12f`), and the
full indexed capture hashes were also identical. The selected end frame and
the seven earlier phase readbacks preserve visible 3D geometry. The full range
is not a human art approval or historical full-scene image comparison.

The paced runs, exact controls, replay summaries, and direct readback are
retained in ignored `port/build/lighting_l122_p3_diffuse16_full_live/` through
`port/build/lighting_l125_p3_diffuse16_white_endpoint/`. This closes the
current-profile P3 paced-playback and selected endpoint evidence for this
host; L15 remains open for all-scene visual approval, historical comparison,
endpoint-audible qualification, and representative-CPU performance.

### 12.108 P3 worker scaling and adaptive-quality limits (2026-12-02)

Additional single-run comparisons used the same Release executable, P3
16 W/sr profile, AMD Ryzen 5 3600, scale 1, live audio, and exact-control
comparison. Worker count was the changed setting. These runs are descriptive;
each was run once and the one/two/eight-worker samples do not establish
repeatable scaling.

| Workers / quality | First / last presented ModPos | Endpoint and exact metadata | Presentation p50 / p95 / p99 | New-renderer p99 | Audio underruns / fallbacks |
|---|---|---|---|---:|---|
| 1 / fixed | `0x0C05` / `0x0D3E` | Audio endpoint matched; exact metadata did not | 15.113 / 21.041 / 23.284 ms | 24.039 ms | 0 / 0 |
| 1 / adaptive | `0x0C05` / `0x0D3E` | Audio endpoint matched; exact metadata did not | 12.966 / 15.965 / 17.842 ms | 18.345 ms | 0 / 0 |
| 2 / fixed | `0x0C03` / `0x0D3E` | Audio endpoint matched; exact metadata did not | 14.246 / 14.483 / 14.845 ms | 14.993 ms | 0 / 0 |
| 4 / fixed | `0x0C02` / `0x0D3E` | Complete; exact metadata and audio endpoints matched in all three repeats | 14.260 / 14.546 / 14.969 ms median | 15.047 ms median | 0 / 0 |
| 8 / fixed | `0x0C02` / `0x0D3E` | Complete; exact metadata and audio endpoints matched | 14.253 / 14.719 / 17.153 ms | 17.664 ms | 0 / 0 |

At one worker, adaptive quality degraded after frame 16, activating the lower
lighting-rate action for 145 presentations in the captured run, then recovered
at frame 176. It reduced measured p95 from 21.041 to 15.965 ms and p99 from
23.284 to 17.842 ms versus the single fixed-quality sample. It did not recover
the three missing entry rows or meet p99 target. The scale-2 one-worker run
started at `0x0C0C` and measured 42.543 ms p99; scale 2 is SSAA upsampling, not
a reduced-resolution fallback, so this is not a valid low-performance tier.

The current profile is therefore validated for full P3 entry, audio endpoint,
and sub-16.667 ms p99 in three four-worker runs on this host. One/two-worker
startup coverage, stronger adaptive relief, useful below-native-resolution
fallback, and eight-worker tail stability remain open implementation and
validation work. No scaling speedup or cross-CPU qualification is claimed.
Run outputs and exact controls are retained in ignored
`port/build/lighting_l126_p3_diffuse16_workers1/` through
`port/build/lighting_l130_p3_diffuse16_workers2/` directories.

### 12.109 P3 screen-roll history prewarm and low-worker follow-up (2026-12-02)

The enhanced Reference host now preallocates optional P3 screen-roll history
before timeline playback when the selected start route can reach P3. A start
in P1 or P2 retains the allocation until P3; entering P3 consumes the prepared
storage, and leaving P3 releases it. Routes explicitly starting after P3 skip
the allocation. The prewarm uses the existing 320x200, 32-slot, 37.11 MiB
budgeted history, and allocation failure still disables only this optional
history feature. The exact/shipped route is unchanged.

The Release one-worker fixed run improved its first presented ModPos from
`0x0C05` to `0x0C04`, but still omitted the two exact-control entry rows at
`0x0C02..0x0C03`. Its p50/p95/p99 was 15.113/18.173/21.983 ms, with matching
audio terminal, zero underruns, and zero renderer fallback; exact presentation
metadata did not match. The one-worker adaptive prewarm run also remained
incomplete and had a noisy p99 of 25.261 ms. A subsequent experiment that
forced the adaptive lighting-rate action from startup still began at `0x0C04`
and measured p99 27.556 ms; that experiment was removed because it did not
meet the entry or timing gate. It is not part of the current executable.

A four-worker fixed follow-up completed `0x0C02..0x0D3E`, matched exact-control
metadata and audio endpoints, and recorded zero underruns/fallbacks. Its
single-run p50/p95/p99 was 14.259/14.475/14.745 ms. This agrees with the prior
three-run four-worker qualification but does not expand it to other CPUs.
The prewarm changes the allocation timing; it does not resolve one-worker
startup, prove low-worker adaptive relief, or close the L15 visual, historical,
audible-sync, or target-CPU gates. Current test and cleanup results are in
§12.110. Captures and run summaries remain under the dated ignored
`port/build/lighting_l131_p3_prewarm_*` directories.

### 12.110 Repository cleanup and final Release All validation (2026-12-02)

The cleanup inventory found no tracked build output, obsolete source, backup,
or temporary capture safe to delete. The ignored `port/build/` tree was kept
because it contains active P3 playback, readback, and benchmark evidence for
open review gates. The full test run regenerated the disposable
`port/tools/validate/__pycache__/` directory; it was removed after testing.
The archival source tree, protected read-only mirror, shipped release payload,
and historical captures were left untouched.

`port/build.ps1 -Config Release -Test -TestSuite All` completed successfully
with Visual Studio 2026 and the repository-vendored NASM. All 204 registered
tests completed: 202 passed, zero failed, and two skipped. The skips were
`cpu_renderer.crosscheck` because AVX2 was unavailable and `pal.repro` because
archival P3/P4/P8 OMF inputs are absent. Enhanced and Reference P1-P8 scene
checks, lighting and screen-roll history tests, exact opt-out, timeline, audio,
WASAPI, desktop, D3D11, ABI, and quality-controller tests passed. The build
reported the existing C4244 water enum conversion warning and C4324 alignment
padding warning for `RayTileStats`; neither is new to this cleanup. The focused
P1-P3 integration set also passed 7/7. No performance gain is inferred from
the cleanup or single-run P3 follow-up. L15 remains in progress as listed
above.

### 12.111 P3 automatic worker policy repeatability (2026-12-02)

The live P3 validator now accepts `-Workers 0` to exercise the renderer's
automatic worker policy and confirms that every captured renderer frame keeps
one nonzero effective worker count. Three paired, paced runs used the same
Release executable (`e55620ee…9e6ffcc`), AMD Ryzen 5 3600 (6 physical / 12
logical processors), P3 16 W/sr camera-source profile, scale 1, fixed quality,
and live audio. Automatic selection chose eight workers in each run.

| Run | First / last ModPos | Exact metadata / audio endpoint | Presentation p50 / p95 / p99 | Renderer p50 / p95 / p99 | Fallbacks / underruns |
|---|---|---|---|---|---|
| `l135` | `0x0C02` / `0x0D3E` | Match / match | 14.263 / 14.615 / 15.155 ms | 14.266 / 14.703 / 15.174 ms | 0 / 0 |
| `l136` | `0x0C02` / `0x0D3E` | Match / match | 14.253 / 14.693 / 15.162 ms | 14.257 / 14.748 / 15.231 ms | 0 / 0 |
| `l137` | `0x0C02` / `0x0D3E` | Match / match | 14.263 / 14.582 / 15.010 ms | 14.268 / 14.619 / 15.108 ms | 0 / 0 |

The across-run medians are 14.263/14.615/15.155 ms for presentation and
14.266/14.703/15.174 ms for renderer intervals. Each run had zero frame-ID
gaps, zero fallback frames, zero audio underruns, and matched exact-control
metadata and terminal audio ModPos. All three p99 values are below the
16.667 ms 60 Hz target. This confirms repeatable P3 playback with the current
automatic policy on this one host; it does not establish cross-CPU or
all-scene timing. The earlier single manually selected eight-worker run in
§12.108 measured a higher p99 and is superseded for the current prewarmed
binary by these three repeats. Run captures and summaries remain under the
ignored `port/build/lighting_l135_p3_prewarm_auto_workers/` through
`port/build/lighting_l137_p3_prewarm_auto_workers/` directories. The current
phase image remains a low-resolution preview, not full-scene art approval.

### 12.112 P3 adaptive lighting response evaluation reduction (2026-12-02)

For eligible adaptive P3 samples with screen-roll history active, the coarse
lighting cache previously evaluated `evaluateLightingRadiance` twice on each
cache miss using black and white textures, then subtracted the two results to
recover the palette-independent and diffuse-per-albedo terms. The P3 history
path already requests those factorized terms from the dielectric BRDF. It now
evaluates the actual texture albedo once and stores the returned factors for
neighbor reuse. Other adaptive scenes without a palette-response output keep
the black/white derivation. No per-frame storage or new allocation was added.

The Release build succeeded. The focused set
(`enhanced_renderer.unit`, `renderer_quality.controller`,
`render.enhanced_p3_scene`, and `render.reference_assembly_p3_scene`) passed
4/4, and the subsequent full `Release` `All` suite completed with 202 passed,
zero failed, and two environment-dependent skips (`cpu_renderer.crosscheck`
without AVX2 and `pal.repro` without the archival OMF inputs). The existing
synthetic quality fixture still enforces a maximum final RGBA delta of two
bytes. Three paced
one-worker adaptive P3 runs used Release executable
`022daf8d3150987c96df6a7725305f7093ef18bac1fc1406435b63d36f187be4` on the
Ryzen 5 3600 with live audio and exact control:

| Run | First / last ModPos | Presentation p50 / p95 / p99 | Renderer p50 / p95 / p99 | Quality transitions | Fallbacks / underruns |
|---|---|---|---|---:|---|
| `l141` | `0x0C04` / `0x0D3E` | 13.740 / 16.020 / 19.379 ms | 14.326 / 16.366 / 19.433 ms | 4 | 0 / 0 |
| `l142` | `0x0C04` / `0x0D3E` | 13.315 / 15.606 / 16.093 ms | 14.281 / 15.667 / 16.297 ms | 2 | 0 / 0 |
| `l143` | `0x0C04` / `0x0D3E` | 12.987 / 15.753 / 17.409 ms | 14.229 / 15.820 / 17.666 ms | 2 | 0 / 0 |

All three runs reached the audio endpoint `0x0D3E`, matched its audio terminal,
and had no renderer fallback, frame-ID gap, or audio underrun. They did not
match exact presentation metadata because the first two geometry rows were
missed. Across runs, median presentation p99 was 17.409 ms and median
renderer p99 was 17.666 ms; both exceed the 16.667 ms target. The latest p99
range also shows this adaptive mode is not consistently within budget.

Frame metadata deduplicated by renderer frame shows an earlier adaptive
prewarm run averaged 21,501 lighting evaluations per active lighting-rate
frame. The three optimized runs averaged 13,822, 13,836, and 14,175 per active
frame, a 35.6% median reduction. The coarse path reused roughly 9,250 samples
per active frame, comparable to the prior run's 8,673. This is a measured
reduction in BRDF evaluation work, not a demonstrated frame-time win. The
screen-roll palette response and live adaptive path ran without fallback, but
the combined history/adaptive byte-delta gate has no dedicated synthetic
fixture yet. These results do not qualify adaptive one-worker P3. Captures,
metadata, and exact controls remain under the ignored
`port/build/lighting_l141_p3_coarse_response_workers1_adaptive/` through
`port/build/lighting_l143_p3_coarse_response_workers1_adaptive/` directories.

### 12.113 P3 two-worker startup repeatability after history prewarm (2026-12-02)

Three paired Release fixed-quality P3 runs used the prewarmed history,
two workers, scale 1, live audio, and exact controls on the Ryzen 5 3600. Each
completed at `0x0D3E`, matched the audio terminal, and reported zero renderer
fallbacks and audio underruns. Every camera-source run began at `0x0C03`, while
the exact control began at `0x0C02`; exact presentation metadata therefore
did not match. The start-row miss is repeatable in this direct P3 startup mode.

| Run | First / last ModPos | Presentation p50 / p95 / p99 | Renderer p50 / p95 / p99 |
|---|---|---|---|
| `l138` | `0x0C03` / `0x0D3E` | 14.251 / 14.489 / 14.949 ms | 14.256 / 14.497 / 15.123 ms |
| `l139` | `0x0C03` / `0x0D3E` | 14.248 / 14.577 / 14.994 ms | 14.252 / 14.584 / 15.121 ms |
| `l140` | `0x0C03` / `0x0D3E` | 14.233 / 14.623 / 15.077 ms | 14.245 / 14.696 / 15.126 ms |

The median presentation p99 was 14.994 ms and renderer p99 was 15.123 ms, so
steady-state p99 passed while startup metadata did not. This does not satisfy
the complete P3-entry gate. The one-row gap remains an implementation issue;
the 16.667 ms steady-state target alone is insufficient. Run outputs remain
under the ignored `port/build/lighting_l138_p3_prewarm_workers2_fixed/` through
`port/build/lighting_l140_p3_prewarm_workers2_fixed/` directories.

### 12.114 Bounded tone-map lookup for camera-source resolve (2026-12-02)

The enhanced camera-source resolve previously evaluated the selected tone-map
formula for every output channel and pixel. It now uses a fixed 65,536-entry,
two-range table of tone-mapped Q16 values. Half the entries cover exposed
radiance from 0 to 1 to preserve precision in dark values; the other half cover
1 to 64. Values above 64 continue through the scalar formula. The table is
keyed by tone-map mode, independent of exposure, allocated as a fixed 128 KiB
renderer member, and prepared before P3 playback for the P3 linear-clamp mode.
Other selected camera-source profiles prepare ACES when the profile is set.
There is no per-frame allocation, and final output still uses the shared
`PaletteQuantizer` conversion.

The test-only comparison samples the table interval boundaries and midpoints
across the entire exposed-radiance range for linear-clamp, Reinhard, and ACES.
For all three tone maps the maximum final sRGB difference against the scalar
reference stays within one byte. Release All passed 202 tests with zero
failures and the two documented skips (`cpu_renderer.crosscheck` without AVX2
and `pal.repro` without archival OMF inputs). The enhanced and Reference P3
scene tests passed. The Release executable SHA was
`3a5c3ff47f97ba83b5e3535c5ae8577e5507624cc11c4a4e746476606166cd1d`.

Three paired, paced one-worker adaptive P3 runs used live audio and exact
controls on the Ryzen 5 3600. Each reached audio terminal `0x0D3E`, had zero
frame-ID gaps, renderer fallbacks, or audio underruns, and produced a visible
3D P3 capture. Each began presentation at `0x0C04`, while exact control began
at `0x0C02`; exact presentation metadata did not match.

| Run | Presentation p50 / p95 / p99 | Renderer p50 / p95 / p99 | Exact metadata / audio endpoint |
|---|---|---|---|
| `l144` | 13.345 / 15.978 / 19.977 ms | 14.122 / 16.451 / 20.805 ms | Miss / match |
| `l145` | 13.665 / 15.186 / 15.473 ms | 14.233 / 15.229 / 15.545 ms | Miss / match |
| `l146` | 13.534 / 15.209 / 15.591 ms | 14.210 / 15.283 / 15.656 ms | Miss / match |

Across-run median presentation p50/p95/p99 was 13.534/15.209/15.591 ms; median
renderer p50/p95/p99 was 14.210/15.283/15.656 ms. The previous three-run
adaptive set measured median presentation 13.315/15.753/17.409 ms and renderer
14.281/15.820/17.666 ms. Resolve-stage median p50/p95/p99 changed from
2.925/3.301/3.705 ms to 2.967/3.199/3.329 ms. This indicates a smaller tail
for this workload but no p50 improvement. One new run still exceeded the
16.667 ms target, and all missed the startup entry row, so the result does not
qualify one-worker P3 or establish a consistent frame-time gain. The exact
captures and frame metrics remain under the ignored
`port/build/lighting_l144_tonemap_lut_workers1_adaptive/` through
`port/build/lighting_l146_tonemap_lut_workers1_adaptive/` directories.

### 12.115 P3 white-palette transition readback and diagnostic alignment (2026-12-03)

A fresh Release exact-capture, deterministic event replay, and camera-source
replay used one worker and the production timeline/ModPos read trace. Exact
capture replay reproduced all 931 indexed presentations byte-for-byte; the
camera-source replay aligned all 931 presentations and consumed all 2,498
ModPos reads with zero overruns. Presentation sequence and palette byte/hash
mismatches were zero. All 79 uniform-palette pairs resolved to the same RGB
output. All 773 lit renderer frames were depth-tested, with zero fallback
frames.

At the requested white-palette checkpoint `0x0D3B`, the exact and camera-source
1280x800 D3D readbacks were both solid white and byte-identical. The camera
readback SHA-256 is
`f55a98174df0972266a64aec6e512816f4933b8c235e02e4ad75516ad0c5df55`. This
resolves the apparent black tail image in the earlier `l146` visual check: the
`frame_cpu_rgba.raw` tail is sampled before the final presentation fallback
and does not represent the displayed output at that transition. Use paired
D3D readbacks or indexed frames resolved with their captured palette for this
visual gate.

The executable SHA-256 was
`1e049902dd805fc89cd97422b78dd87649d88c01977f490839ad1234960c1438`; the
exact capture and event replay raw SHA-256 was
`2d3b0e90390c7c9afa6ab5d7f70e97d4b814c480c30d6f725e92554cccbb7530`. The
reproducible command was:

```powershell
.\port\tools\validate\reference_modpos_read_replay.ps1 -Scene P3 -OutputDirectory .\port\build\lighting_p3_white_flash_recheck_20261203 -CameraSourceReplay -PresentedWhitePaletteReadbackModPos 0x0D3B -Workers 1 -TimeoutSeconds 600
```

This verifies the selected white-palette endpoint on this build and host. It
does not close the one-worker paced-start entry gap, full-phase P3 art review,
historical comparison, endpoint-audible synchronization, or broader CPU
performance gates. The raw captures, D3D readbacks, and paired images remain in
the ignored `port/build/lighting_p3_white_flash_recheck_20261203/` directory.

### 12.116 Rejected 4x4 adaptive lighting reuse grouping (2026-12-03)

A Release experiment widened the adaptive coarse lighting cache from 2x2 to
4x4 pixels while keeping the existing same-material, relative-depth, and
normal-agreement reuse checks. The complete Release Unit suite passed 107/107
tests with the two-byte synthetic RGBA error bound still satisfied; the
AVX2-gated CPU renderer check was skipped. Three paired one-worker paced P3
runs used exact controls on the same Ryzen 5 3600 and the same executable
(SHA-256 `82ad05d61674203bc65ed40e608be079b528c658112361eef8f530d2d756b790`):

| Group | Run | First / last ModPos | Presentation p50 / p95 / p99 | New-renderer p50 / p95 / p99 |
|---|---|---|---|---|
| 4x4 | `r1` | `0x0C04` / `0x0D3E` | 13.769 / 15.323 / 17.407 ms | 14.220 / 15.458 / 18.272 ms |
| 4x4 | `r2` | `0x0C04` / `0x0D3E` | 13.732 / 15.229 / 15.733 ms | 14.233 / 15.305 / 15.824 ms |
| 4x4 | `r3` | `0x0C04` / `0x0D3E` | 13.834 / 15.082 / 15.952 ms | 14.220 / 15.149 / 16.124 ms |
| 2x2 baseline | `r1` | `0x0C04` / `0x0D3E` | 13.526 / 15.559 / 17.157 ms | 14.152 / 15.785 / 17.819 ms |
| 2x2 baseline | `r2` | `0x0C04` / `0x0D3E` | 13.742 / 15.414 / 17.306 ms | 14.244 / 15.591 / 17.382 ms |
| 2x2 baseline | `r3` | `0x0C04` / `0x0D3E` | 13.657 / 15.170 / 17.040 ms | 14.179 / 15.229 / 17.760 ms |

Median presentation p99 moved from 17.157 ms at 2x2 to 15.952 ms at 4x4;
median new-renderer p99 moved from 17.760 to 16.124 ms. However, the ranges
overlap, and one 4x4 run measured 17.407 ms presentation p99 and 18.272 ms
renderer p99. All six runs missed exact entry `0x0C02`. Deduplicated frame
metadata showed median lighting evaluations per active frame increased from
12,491 to 12,813 (+2.6%) while median reused samples fell from 9,151 to 8,304
(-9.3%). The lower median tail was not supported by lower lighting work or
consistent timing, so the 4x4 experiment was rejected and the source constant
was restored to 2x2. The group4 binary and live outputs remain as evidence
under `port/build/lighting_p3_currentbuild_group4_workers1_adaptive_r1_20261203/`
through `r3`.

The current 2x2 Release source was rebuilt after the experiment was reverted.
The final Release All validation is recorded in §12.117. No P3 startup,
one-worker performance, cross-CPU, or scene-art gate is closed here.

### 12.117 Final Release All validation after reverting the 4x4 experiment (2026-12-03)

The current source was rebuilt with the adaptive lighting reuse group restored
to 2x2, then validated with
`.\port\build.ps1 -Config Release -Test -TestSuite All`. CTest reached
204/204 tests and wrote a completed `LastTest.log` with zero test failures.
The `pal.repro` test reported its documented skip because archival P3/P4/P8
OMF inputs are absent from this checkout; its wrapper exits successfully.
`cpu_renderer.crosscheck` also completed its scalar/oracle checks while its
AVX2 SIMD checks were unavailable on this CPU. Thus the full suite completed,
but archival palette reproduction and AVX2 execution remain unvalidated.

The P3 evidence and rejection disposition remain those in §12.116. In
particular, the 4x4 grouping did not pass the consistent timing or exact-entry
gates and is not included in the current implementation. This Release All run
does not close the one-worker P3 entry/performance gaps, cross-CPU qualification,
historical visual comparisons, or remaining scene review gates.

### 12.118 Rejected two-way adaptive lighting cache (2026-12-03)

A short-lived experiment gave each 2x2 coarse lighting cell two cached surface
responses with a round-robin replacement cursor. The hypothesis was that
neighboring triangles overwrote one another in the original one-entry cache.
Release Unit passed 107/107 tests, with the AVX2-specific renderer check
skipped. Three paired, paced one-worker P3 adaptive runs used executable
SHA-256 `720f7289ea52b684323a69d7771c5b7520a06d3c298e3a3ff3210842cf7e94fc`
on the Ryzen 5 3600:

| Run | First / last ModPos | Presentation p99 | New-renderer p99 |
|---|---|---:|---:|
| `r1` | `0x0C04` / `0x0D3E` | 21.922 ms | 23.414 ms |
| `r2` | `0x0C04` / `0x0D3E` | 22.799 ms | 23.063 ms |
| `r3` | `0x0C04` / `0x0D3E` | 15.210 ms | 15.281 ms |

The median presentation and renderer p99 were 21.922 and 23.063 ms, compared
with 17.157 and 17.760 ms for the prior one-entry set. Cache-reuse counters
rose, but lighting evaluations did not show a reliable reduction, and the
first two runs had markedly worse tails. All runs missed entry `0x0C02`. The
two-way cache was reverted; no cache-set code or additional storage remains.
Raw captures and summaries remain under
`port/build/lighting_p3_twoway_workers1_adaptive_r1_20261203/` through `r3`.

### 12.119 Reuse interpolated adaptive surface on cache misses (2026-12-03)

When lower-lighting-rate quality is active, each candidate first interpolates
the perspective-correct position and oriented normal to validate a cached
response. On a cache miss the BRDF path previously repeated that interpolation
and two-sided normal orientation. The renderer now passes the already computed
surface into the lighting evaluator on this narrowly eligible path. Surface
maps, occlusion, GTAO, environment lighting, shadowing, and mapped coordinates
continue through their existing paths and are ineligible for this reuse. The
coarse response, cache key, 2x2 footprint, BRDF, and full-rate path are
unchanged. The Release executable used for the live runs had SHA-256
`f61beff5cae7b843680e8305de7c22cee0aaae71db9ecd1fe4eb2780001152b9`.

Three paired, paced, audio-enabled P3 runs used one worker, adaptive quality,
scale 1, and the same Ryzen 5 3600. Each reached audio terminal `0x0D3E`, with
zero audio underruns, enhanced frame-ID gaps, or renderer fallbacks. Exact
control began at `0x0C02`; the enhanced presentations began at `0x0C04`,
`0x0C05`, and `0x0C04`, so exact-entry metadata did not match.

| Run | Presentation p99 | New-renderer p99 | Material-shading worker p95 / p99 |
|---|---:|---:|---:|
| `r1` | 15.234 ms | 15.344 ms | 8.456 / 8.923 ms |
| `r2` | 16.633 ms | 17.053 ms | 8.428 / 9.025 ms |
| `r3` | 17.329 ms | 17.436 ms | 8.552 / 8.744 ms |

The median presentation and new-renderer p99 were 16.633 and 17.053 ms versus
17.157 and 17.760 ms in the previous 2x2 three-run set. The median material
shading p95/p99 were 8.456/8.923 ms versus 8.605/10.444 ms. The run ranges
overlap; one new run exceeded the 16.667 ms presentation target, and all three
missed exact entry. These results justify retaining this mathematically
equivalent elimination of repeated interpolation as an implementation
increment, but they do not establish a repeatable frame-time qualification or
close L15g. The L14 geometry-quality fixture still enforces a maximum two-byte
RGBA difference and fewer lighting evaluations at its lowest tier. Release
Unit passed 107/107 tests; `cpu_renderer.crosscheck` skipped AVX2 checks because
the test reported AVX2 unavailable.

A final Release All rebuild on this source completed 204/204 tests with zero
failures and two environment skips: `cpu_renderer.crosscheck` reported AVX2
unavailable, and `pal.repro` lacked archival OMF inputs. The rebuilt Reference
executable SHA-256 was
`bd69e0c4b0ecc083a2b14777df1f472ac1830aa21c47d08eb0b16d800a9aafb5`.

For visual evidence, the one-worker P3 exact-capture/event replay aligned all
930 presentations and 2,498 ModPos reads with zero sequence, palette, or replay
overrun mismatches and zero camera-source fallbacks. The selected final
presented white-palette D3D readbacks matched byte-for-byte. That replay uses
fixed quality, so it does not exercise the adaptive cache-miss optimization;
the L14 synthetic geometry-quality test exercises the lower-lighting-rate
path. Human visual review and adaptive-quality direct-readback comparisons
remain open. Captures and replay outputs remain under
`port/build/lighting_p3_surface_reuse_workers1_adaptive_r1_20261203/` through
`r3` and `port/build/lighting_p3_surface_reuse_replay_20261203/`.

### 12.120 Repository cleanup and final validation (2026-12-03)

The finalization audit found no tracked or untracked scratch files. The ignored
cleanup preview reported only `port/build/`; it contains the current Release
build and captures, replay outputs, and benchmark reports cited by this record,
so it was retained. The ignored preservation archive under `.git/` was also
left intact. No source, archive, asset, fixture, reference material, or build
evidence was deleted, and the exact DOS-compatible renderer remains unchanged.

A fresh `.\port\build.ps1 -Config Release -Test -TestSuite All` completed
successfully: all 204 registered tests were reached, 202 passed, zero failed,
and two were skipped for documented host/input limitations. The AVX2-specific
portion of `cpu_renderer.crosscheck` was unavailable on this CPU; `pal.repro`
requires absent archival P3/P4/P8 OMF inputs. All 88 Integration-labeled checks
passed, including enhanced and Reference assembly rendering for P1-P8. The
result does not close the documented one-worker P3 entry and timing gates,
scene-art review, historical image comparison, cross-CPU qualification, or
endpoint-audible synchronization. `git diff --check` passed after the docs
update.

### 12.121 P3 startup-entry gap localization (2026-12-03)

The three one-worker adaptive runs in section 12.119 were rechecked against
their per-run A/V timeline traces. The first sampled `0x0C02` row precedes the first
recorded camera presentation by 213,283 us (`r1`), 254,844 us (`r2`), and
212,826 us (`r3`). The first camera presentation was `0x0C04`, `0x0C05`, and
`0x0C04`; each paired exact control's first recorded presentation was
`0x0C02`. These are independently launched processes, so their absolute QPC
values are not compared across runs. The per-run delay is measured within the
camera process from its timeline sample to its first presentation row.

This localizes the recorded entry miss before the first camera presentation,
not to the steady-state cache-miss shading measured in section 12.119. The data
does not identify whether scene setup, the first presentation setup, or another
one-time operation accounts for the delay. Fixed-quality event replay still
reaches `0x0C02`, but does not exercise paced startup. Section 12.122 attributes
the delay to P3 pre-roll; section 12.123 records the paced startup fix and its
remaining performance limits.

### 12.122 P3 startup stage attribution (2026-12-03)

Opt-in profile stages were added around P3 initialization, asset loading, the
texture brightness adjustment, geometry preparation, and first-present setup.
They are inactive unless renderer profiling is enabled. The existing
`camera_source_live_scene.ps1 -ProfileStages` option enables profiling and
requires the resulting `metrics.csv` so an incomplete diagnostic run is not
mistaken for a measured run.

A current-build one-worker diagnostic in
`port/build/lighting_p3_startup_stages_20261203/` measured asset loading at 300 ns,
texture adjustment at 30,700 ns, geometry preparation at 448,627,600 ns,
total scene initialization at 449,990,600 ns, and first-present setup at
109,600 ns. These are single-run wall-clock observations, not benchmark
qualification. Geometry preparation includes the 32 `prepare_twist` pre-roll
iterations and their VBL waits; the 32-frame renderer counter at the first
camera capture is consistent with that loop. The current trace therefore
localizes almost all measured initialization time to pre-roll, but does not yet
separate exact rolling-ring work from enhanced work performed for frames that
are never displayed.

That paced diagnostic did not satisfy the exact-control entry check: the first
camera row was `0x0C04` while the exact control began at `0x0C02`. The captured
profile is useful for attribution only and is not a startup-parity pass.

That candidate was implemented and validated in section 12.123. The diagnostic
instrumentation alone did not close the startup or parity gate.

### 12.123 Skip discarded enhanced camera work during P3 pre-roll (2026-12-03)

`prepare_twist` still performs all 32 source iterations: each rotates and sorts
the original geometry, rasterizes faces into the exact rolling-ring head,
rolls the indexed history, and waits for VBL. A P3 state flag now bypasses only
the enhanced camera vertex transform and enhanced-frame setup during those
unpresented iterations. Material selectors and shared face/table setup remain
available to the exact rasterizer. The flag is enabled after geometry
preparation and before the main loop, so normal enhanced rendering continues
there. The exact product uses the same scene code and retains the original
indexed output.

For the same 2,498-event P3 trace, the pre-change and post-change exact replay
each produced 930 presentations and identical `frames.raw` SHA-256
`67a55d52a22e40ac7388027a404b63ba5bb7547e48ff3c95a850122c63d2629a`. The
post-change replay consumed the complete trace with zero overruns. A fresh
current-build exact/camera event replay also aligned all 932 presentations with
zero sequence or palette mismatches, recorded 774 lit depth-tested frames, and
captured the presented camera-source frame at entry `0x0C02`. Visual review of
that 1280×800 presented readback confirms the tunnel, ring, and gear are visible;
the matched exact entry readback retains the original indexed image.

Three one-worker adaptive paced runs with audio enabled all began at `0x0C02`,
reached `0x0D3E`, matched exact-control presentation metadata and audio terminal
ModPos, and recorded zero audio underruns and renderer fallbacks. P3
initialization measured 9.016, 11.848, and 7.979 ms; geometry preparation
measured 7.218, 9.428, and 6.681 ms. The previous instrumented single-run
baseline measured 449.991 ms initialization and 448.628 ms geometry
preparation. This is a large same-host startup reduction, with a single-run
before baseline. It is not a general performance claim.

Presentation p99 was 16.750, 24.222, and 15.629 ms; new-renderer p99 was
16.889, 24.543, and 15.670 ms. The presentation-p99 median is 16.750 ms,
slightly above the 16.667 ms target, with a large outlier. The startup entry
gate is resolved for this Ryzen 5 3600 / one-worker setup; sustained timing,
representative CPU coverage, full P3 art review, historical image comparison,
and endpoint-audible synchronization remain open.

The change passed `port/build.ps1 -Config Release -Test -TestSuite All`: 204
tests reached, 202 passed, zero failed, and two host/input skips; all 88
Integration checks passed, including exact and enhanced P3 rendering. Detailed
run artifacts remain under the ignored `port/build/lighting_p3_preroll_*_20261203/`
directories.

### 12.124 P2 six-worker adaptive repeat (2026-12-03)

A second profiled, paced P2 run used the current Release executable
(`9835ccce1a585f67bfc781085bfe8dbb7d56fdc23eeb9eb2bf492fb40b4a378f`), six
workers, adaptive quality, scale 1, and a live audio-enabled exact control on
the Ryzen 5 3600. It completed the pinned `0x0402..0x0B3F` interval. Exact
control presentation metadata and audio terminal position matched; there were
zero audio underruns, renderer fallbacks, enhanced-frame ID gaps, or zero-
shading frames. Presentation p50/p95/p99 was 14.283/14.374/14.606 ms; the
new-renderer interval p99 was 14.745 ms. The run made six adaptive quality
transitions.

This repeat is consistent with the first six-worker run (presentation p99
14.950 ms; new-renderer p99 15.162 ms), but the measurements are only two
runs, one CPU, one scene, and one quality configuration. Previous eight-worker
P2 runs ranged from 15.092 to 16.174 ms presentation p99, with new-renderer
p99 ranging from 15.824 to 21.896 ms. The run sets are too small and have
not been alternated under a controlled protocol, so they do not justify a
worker-policy change or a general performance claim. Preserve the captures and
profiles under the ignored `port/build/lighting_p2_current_6w_adaptive_profile_*_20261203/`
directories. P2 performance qualification and broader worker-policy review
remain open.

### 12.125 Balanced P2 worker-count crossover (2026-12-03)

To check the six-worker signal, four paced P2 runs used the same Release
executable SHA-256 `9835ccce1a585f67bfc781085bfe8dbb7d56fdc23eeb9eb2bf492fb40b4a378f`,
adaptive quality, scale 1, stage profiling, and paired exact controls on the
Ryzen 5 3600. The order was six, eight, eight, then six workers. Every run
completed `0x0402..0x0B3F`, matched exact-control presentation metadata and
audio terminal position, and recorded zero audio underruns and renderer
fallbacks.

| Run | Workers | Presentation p99 | New-renderer p99 |
|---|---:|---:|---:|
| `lighting_p2_balanced_workers6_adaptive_r3_20261203` | 6 | 15.417 ms | 15.562 ms |
| `lighting_p2_balanced_workers8_adaptive_r3_20261203` | 8 | 14.684 ms | 14.707 ms |
| `lighting_p2_balanced_workers8_adaptive_r4_20261203` | 8 | 14.775 ms | 15.470 ms |
| `lighting_p2_balanced_workers6_adaptive_r4_20261203` | 6 | 18.309 ms | 21.928 ms |

Both eight-worker runs in this block were below the 16.667 ms p99 target;
one of the two six-worker runs exceeded it. Earlier eight-worker profiles had
new-renderer p99 tails above 21 ms, while the two initial six-worker profiles
were below 15 ms. The spread across these runs does not isolate a repeatable
worker-count effect or qualify sustained performance. No worker policy was
changed. Additional alternating runs and qualification across other scenes and
CPU classes remain required. Captures and profiles are preserved
under the matching ignored `port/build/lighting_p2_balanced_workers*_adaptive_r*_20261203/`
directories.

### 12.126 Repository cleanup and final Release All validation (2026-12-03)

The repository cleanup removed the generated
`port/tools/validate/__pycache__/` bytecode cache. The full validation run
regenerated it, so it was removed again after testing. The inventory found no
tracked or untracked scratch files and no other safe deletion candidates.
The ignored `port/build/` tree was retained because it contains the current
Release build and capture, replay, and benchmark evidence cited by the open
L15 visual, historical-parity, synchronization, and performance gates. The
archival original, read-only source mirror, shipped release, and scene assets
were left untouched.

The current source rebuilt successfully with
`port/build.ps1 -Config Release -Test -TestSuite All`. CTest registered 204
tests: 202 passed, two were skipped, and none failed. All 88 Integration
checks passed. `cpu_renderer.crosscheck` completed its scalar/oracle checks
and skipped AVX2-only checks because AVX2 is unavailable on this host;
`pal.repro` skipped because archival P3/P4/P8 OMF inputs are absent. This
cleanup changed no renderer source, so no new visual comparison or performance
claim is made. Scene art review, historical playback parity, endpoint-audible
synchronization, and cross-CPU performance qualification remain open. The
exact DOS-compatible renderer remains unchanged.

### 12.127 P3 two-worker fixed startup after pre-roll optimization (2026-12-03)

Three sequential paced P3 camera-source runs used two workers, fixed quality,
scale 1, live audio, and a same-host exact control on the AMD Ryzen 5 3600.
They used the current Release executable with SHA-256
`9835ccce1a585f67bfc781085bfe8dbb7d56fdc23eeb9eb2bf492fb40b4a378f`.
All three began at the exact control's first presented ModPos `0x0C02`, reached
`0x0D3E`, and matched exact-control presentation metadata and audio terminal.
Each recorded zero enhanced frame-ID gaps, renderer fallbacks, and audio
underruns.

Reproduce each run with a fresh output directory by changing the run suffix:

```powershell
.\port\tools\validate\camera_source_live_scene.ps1 `
  -Scene P3 `
  -OutputDirectory port\build\lighting_p3_currentbuild_workers2_fixed_r1_20261203 `
  -Workers 2 `
  -Quality fixed `
  -CompareExactControl `
  -TimeoutSeconds 180
```

| Run | Presentations | Lit frames | Presentation p50 / p95 / p99 | New-renderer p50 / p95 / p99 |
|---|---:|---:|---|---|
| `lighting_p3_currentbuild_workers2_fixed_r1_20261203` | 926 | 771 | 14.265 / 14.479 / 14.803 ms | 14.267 / 14.488 / 14.867 ms |
| `lighting_p3_currentbuild_workers2_fixed_r2_20261203` | 927 | 772 | 14.262 / 14.565 / 14.944 ms | 14.263 / 14.617 / 14.979 ms |
| `lighting_p3_currentbuild_workers2_fixed_r3_20261203` | 925 | 772 | 14.266 / 14.560 / 15.076 ms | 14.270 / 14.605 / 15.109 ms |

The median presentation p99 was 14.944 ms and the median new-renderer p99 was
14.979 ms, both below the 16.667 ms ceiling. This closes the previously
observed one-row P3 startup miss for two-worker fixed-quality playback on this
host after §12.123 skipped discarded enhanced camera work during pre-roll.
These three repeats do not qualify adaptive quality, other CPU classes, or
other scenes. All run captures and reports remain under the corresponding
ignored `port/build/lighting_p3_currentbuild_workers2_fixed_r*_20261203/`
directories.

### 12.128 P3 camera-light intensity sweep and selected profile (2026-12-03)

The enhanced P3 camera-light intensity was compared at 16, 32, and 64 W/sr
using final D3D readbacks at ModPos `0x0D10`. All candidates replayed the same
frozen exact timeline and per-read ModPos trace from
`port/build/lighting_p3_current_32wsr_validate_0d10_20261203/capture/`. Each
consumed 2,498 reads and rendered 931 presentations. Their indexed frame and
palette streams all matched the exact capture byte-for-byte (raw SHA-256
`2d3b0e90390c7c9afa6ab5d7f70e97d4b814c480c30d6f725e92554cccbb7530`). The
readbacks are 1280×800 RGBA frames, not pre-presentation CPU diagnostics.

Replay a built candidate against the retained exact trace with:

```powershell
.\port\tools\validate\replay_p3_profile_from_trace.ps1 `
  -Executable port\build\Release\bin\Release\VOODKA_REFERENCE.exe `
  -TraceDirectory port\build\lighting_p3_current_32wsr_validate_0d10_20261203\capture `
  -OutputDirectory port\build\lighting_p3_controlled_candidate `
  -Workers 2 `
  -PresentedReadbackModPos 0x0D10
```

The validator checks read-trace consumption, presentation ModPos/index/palette
metadata, indexed raw-stream equality, fallbacks, and D3D readback dimensions;
it writes a JSON summary and capture artifacts to the new output directory.

| P3 camera light | Mean per-pixel max-channel difference from exact | Maximum difference | Pixels with max-channel difference > 16 | Pixels with any channel >= 254 |
|---:|---:|---:|---:|---:|
| 16 W/sr | 2.77 | 22 | 16,208 | 48,064 |
| 32 W/sr | 4.72 | 37 | 152,256 | 53,904 |
| 64 W/sr | 8.17 | 61 | 225,456 | 70,704 |

Profile replay executable SHA-256 values were `ffd2ad542a95a0f13d1abfe5236eb96657576558b54b9b9c1918e3b378375ac6` (16 W/sr), `beff04664d8641a0dbaf5e3440f62347032a7a5d1f82d969fb603b62a133bd85` (32 W/sr), and `52c9db9311a650a353050e0477be480ed9101d7a62dc61fc04c653d9ee230d50` (64 W/sr). The final post-test 32 W/sr binary `c6e7f81be26216239fa7bb9ec14f0dd21fce5b859c907745659e5e6aa49d72dc` replayed the same trace with 2,498 reads, 931 presentations, zero metadata mismatches, and the same indexed frame/palette stream hash; its summary is in `port/build/lighting_p3_controlled_32wsr_validator_final2_20261203/`. The 32 W/sr profile is selected as the current enhanced P3 setting: it doubles nominal intensity over 16 W/sr and adds 5,840 near-clipped pixels; 64 W/sr adds 16,800 more. This technical tuning decision covers one aligned geometry phase, not full-phase visual quality, historical parity, or human art approval. Exact/classic output and indexed screen-roll state are unchanged.

The 32 W/sr replay also reported 773 lit depth-tested frames, 79/79 uniform-palette RGB results matching exact, and zero fallback/overrun. The final exact and camera-source D3D images are shown below. This replay establishes presentation alignment and current-phase appearance, not art approval or performance qualification.


The Release build completed and all 107 registered unit tests passed. The
`cpu_renderer.crosscheck` test was skipped because AVX2 is unavailable on this
host; no other unit test failed.

![P3 exact control on the left and 32 W/sr camera-source final D3D readback on the right at ModPos 0x0D10](lighting-shadow-captures/P3-camera-light-32W-review.png)

### 12.129 P3 32 W/sr paced playback and performance repeat (2026-12-03)

Three sequential paced P3 runs used the current 32 W/sr camera-source profile,
fixed quality, scale 1, two workers, live audio, and a same-host exact control
on the AMD Ryzen 5 3600. All runs began at `0x0C02`, reached `0x0D3E`, matched
exact-control presentation metadata and audio terminal, and recorded zero
frame-ID gaps, renderer fallbacks, and audio underruns.

An earlier three-run set on Release Reference SHA-256
`beff04664d8641a0dbaf5e3440f62347032a7a5d1f82d969fb603b62a133bd85` had these
results:

| Run | Presentations | Lit frames | Presentation p50 / p95 / p99 | New-renderer p50 / p95 / p99 |
|---|---:|---:|---|---|
| `lighting_p3_current32wsr_workers2_fixed_r1_20261203` | 932 | 777 | 14.264 / 14.509 / 14.932 ms | 14.267 / 14.542 / 14.990 ms |
| `lighting_p3_current32wsr_workers2_fixed_r2_20261203` | 931 | 776 | 14.267 / 14.570 / 14.986 ms | 14.269 / 14.631 / 15.037 ms |
| `lighting_p3_current32wsr_workers2_fixed_r3_20261203` | 930 | 777 | 14.260 / 14.629 / 15.015 ms | 14.262 / 14.687 / 15.023 ms |

A subsequent Release rebuild produced SHA-256
`c6e7f81be26216239fa7bb9ec14f0dd21fce5b859c907745659e5e6aa49d72dc`. Its
three-run repeat produced:

| Run | Presentations | Lit frames | Presentation p50 / p95 / p99 | New-renderer p50 / p95 / p99 |
|---|---:|---:|---|---|
| `lighting_p3_final32wsr_workers2_fixed_r1_20261203` | 936 | 781 | 14.195 / 15.176 / 16.779 ms | 14.226 / 15.222 / 18.124 ms |
| `lighting_p3_final32wsr_workers2_fixed_r2_20261203` | 934 | 779 | 14.221 / 14.969 / 15.246 ms | 14.241 / 15.010 / 15.334 ms |
| `lighting_p3_final32wsr_workers2_fixed_r3_20261203` | 941 | 782 | 14.104 / 16.414 / 20.618 ms | 14.206 / 16.661 / 20.809 ms |

The current-binary median presentation p99 was 16.779 ms and median
new-renderer p99 was 18.124 ms. Two of the three presentation and renderer p99
samples exceeded 16.667 ms. The earlier below-budget set does not establish a
repeatable current-build performance pass; keep the P3 performance gate open.
The current profile is playback/audio-qualified on this host and worker setting,
but other CPU classes, adaptive quality, and other scenes remain unqualified.
Run captures and reports are retained in the corresponding ignored
`port/build/lighting_p3_*workers2_fixed_r*_20261203/` directories.

### 12.130 Current P3 32 W/sr paired phase readbacks (2026-12-03)

Eight final-output D3D readbacks were captured from the current Release
Reference binary (`c6e7f81be26216239fa7bb9ec14f0dd21fce5b859c907745659e5e6aa49d72dc`).
Each exact and camera-source run replayed the same frozen P3 timeline and
per-read ModPos trace. Every replay consumed all 2,498 ModPos reads and 931
presentations, reported zero presentation-metadata mismatches and zero
fallback frames, and produced the same indexed frame/palette stream hash
`2d3b0e90390c7c9afa6ab5d7f70e97d4b814c480c30d6f725e92554cccbb7530`.
Presented targets are 1280x800 RGBA8. These controls remove timeline drift as
an explanation for the visual differences.

| ModPos | Mean per-pixel maximum RGB delta | Maximum RGB delta | Pixels >16/255 | Exact and camera D3D readback SHA-256 equal |
|---|---:|---:|---:|---|
| `0x0C02` | 3.680281/255 | 32/255 | 123,024 | No |
| `0x0C1E` | 1.770812/255 | 51/255 | 52,736 | No |
| `0x0C37` | 3.048344/255 | 38/255 | 76,112 | No |
| `0x0C3D` | 2.740766/255 | 38/255 | 69,264 | No |
| `0x0D10` | 4.717656/255 | 37/255 | 152,256 | No |
| `0x0D20` | 2.315750/255 | 47/255 | 67,760 | No |
| `0x0D2E` | 0/255 | 0/255 | 0 | Yes |
| `0x0D3E` | 0/255 | 0/255 | 0 | Yes |

The paired contact sheet shows that the torus, gear, and tunnel remain visible
through the sampled animation; the camera-source response is localized over
that geometry. `0x0D2E` is a forced palette transition and `0x0D3E` is a
natural late endpoint; both final D3D targets are byte-identical to exact
output. The captures therefore address the previous concern that the enhanced
P3 view might lose its 3D scene, while not replacing human art review or a
historical full-scene image comparison.

![Paired exact and camera-source P3 32 W/sr D3D readbacks at eight phases](lighting-shadow-captures/P3-camera-light-32W-phase-review-2026-12-03.png)

The frozen-trace validator accepts `-Renderer exact` or `-Renderer enhanced`;
the enhanced default adds the camera-source profile options. Phase captures
and raw targets remain generated evidence under ignored `port/build/` and are
reproducible with the checked-in validator and the frozen trace. The contact
sheet and per-phase measurements are the compact committed review artifact.
The final Release build and complete Unit suite were rerun after these changes:
107 tests passed and the AVX2-specific `cpu_renderer.crosscheck` was skipped
because AVX2 is unavailable on the validation host.

### 12.131 Current P4 paired geometry and white-palette readbacks (2026-12-03)

Three P4 exact/camera-source comparisons used the current Release Reference
binary (`c6e7f81be26216239fa7bb9ec14f0dd21fce5b859c907745659e5e6aa49d72dc`),
four workers, and the production exact-live-capture / per-read ModPos event
replay validator. Every exact capture replay reproduced its indexed raw stream
byte-for-byte. The enhanced run aligned every presentation and palette with
its paired exact source, consumed its complete ModPos read trace, had no
fallback frames, and reported active depth testing on every lit renderer
frame. Final presented targets are 1280x800 RGBA8.

| ModPos | Aligned presentations | ModPos reads | Lit/depth-tested frames | Mean max-channel RGB delta | Maximum RGB delta | Pixels >16/255 | Presented D3D SHA-256 equal |
|---|---:|---:|---:|---:|---:|---:|---|
| `0x0F10` | 2,559 | 5,274 | 1,737 | 27.494703/255 | 252/255 | 607,712 | No |
| `0x100E` | 2,559 | 5,279 | 1,738 | 24.005141/255 | 247/255 | 556,368 | No |
| `0x1200` | 2,560 | 5,275 | 1,738 | 0/255 | 0/255 | 0 | Yes |

The paired geometry targets at `0x0F10` and `0x100E` retain the large textured
scene and show changed camera-source shading. At `0x1200`, both exact and
camera-source targets are verified solid white and share SHA-256
`f55a98174df0972266a64aec6e512816f4933b8c235e02e4ad75516ad0c5df55`. This
confirms that these P4 white frames are authored palette output rather than a
missing 3D render. It does not approve the full P4 animation, the art direction
of its changed lighting, or historical full-scene parity.

![Paired exact and camera-source P4 presented targets at 0x0F10, 0x100E, and 0x1200](lighting-shadow-captures/P4-camera-light-phase-review-2026-12-03.png)

Raw captures, replay summaries, and D3D targets are retained under the ignored
`port/build/lighting_p4_current_phase_{0f10,100e,1200}_20261203/` directories.
The phase pairs use independent exact source runs, so the exact/camera match is
established within each run; their different run-level source hashes are not
cross-run determinism evidence.

### 12.132 Current P8 entry and moving-scene phase readbacks (2026-12-03)

Three current Release Reference runs captured exact P8 presentation streams
and replayed each stream with the camera-source profile at four workers. All used
executable SHA-256
`c6e7f81be26216239fa7bb9ec14f0dd21fce5b859c907745659e5e6aa49d72dc`. The
exact playback event replay reproduced each source's full indexed stream
byte-for-byte. The camera-source replay aligned all presentations and palette
bytes, consumed all per-read ModPos events, had zero fallbacks, and every lit
renderer frame was depth-tested. Each phase has a 1280x800 RGBA8 presented D3D
readback.

| ModPos | Aligned presentations | ModPos reads | Lit/depth-tested frames | Mean max-channel RGB delta | Maximum RGB delta | Pixels >16/255 | Presented D3D SHA-256 equal |
|---|---:|---:|---:|---:|---:|---:|---|
| `0x2102` | 2,696 | 5,430 | 2,618 | 0/255 | 0/255 | 0 | Yes |
| `0x240C` | 2,694 | 5,426 | 2,615 | 22.477812/255 | 254/255 | 541,424 | No |
| `0x2600` | 2,695 | 5,426 | 2,617 | 26.087594/255 | 241/255 | 582,800 | No |

The entry frame at `0x2102` already shows the 3D ring and planet composition;
its exact and enhanced presented outputs happen to be equal at this sample.
At `0x240C` the ring/planet geometry has moved and changed orientation, and
the camera-source response visibly changes its shading. The later `0x2600`
target shows the ring and planet from another camera angle with a strong
camera-source response. All three samples use the same current binary, though
each comes from its own exact live source run. The full P8 visual sign-off and
comparison to a compatible historical baseline remain open.

![Paired exact and camera-source P8 presented targets at 0x2102, 0x240C, and 0x2600](lighting-shadow-captures/P8-camera-light-phase-review-2026-12-03.png)

Replay summaries, input traces, and D3D readbacks are retained in ignored
`port/build/lighting_p8_current_phase_{2102,240c,2600}_20261203/` directories. The
different exact source hashes between the two runs are expected live-capture
variation and are not compared as cross-run determinism evidence.

### 12.133 Current P2 cave and prop phase readbacks (2026-12-03)

Two current Release Reference runs captured P2 exact streams and replayed them
with the camera-source profile at four workers. Both used executable SHA-256
`c6e7f81be26216239fa7bb9ec14f0dd21fce5b859c907745659e5e6aa49d72dc`. Exact
event replay reproduced each source's full indexed stream byte-for-byte; the
camera-source replay aligned each presentation and palette, consumed every
per-read ModPos event, had zero fallback frames, and depth-tested all lit
frames. Each measured phase is a final 1280x800 RGBA8 D3D target.

| ModPos | Aligned presentations | ModPos reads | Lit/depth-tested frames | Mean max-channel RGB delta | Maximum RGB delta | Pixels >16/255 | Presented D3D SHA-256 equal |
|---|---:|---:|---:|---:|---:|---:|---|
| `0x0700` | 3,518 | 10,486 | 3,387 | 29.503234/255 | 241/255 | 683,440 | No |
| `0x0A00` | 3,516 | 10,477 | 3,385 | 41.828594/255 | 248/255 | 764,416 | No |

The paired targets show the cave wall view at `0x0700` and a later close-up
prop and walkway phase at `0x0A00`, with camera-source changes against each
run's exact control. The `0x0700` view has fewer clear depth cues than the
other checkpoints and should not be used by itself to judge the scene's 3D
composition. These samples extend phase coverage; they do not complete P2
visual approval or historical image comparison.

![Paired exact and camera-source P2 presented targets at 0x0700 and 0x0A00](lighting-shadow-captures/P2-camera-light-phase-review-2026-12-03.png)

Exact inputs, event replay summaries, and presented targets are retained under
ignored `port/build/lighting_p2_current_phase_{0700,0a00}_20261203/`. The
separate runs have different live-capture hashes; the exact/camera relationship
is validated within each run and does not imply deterministic equality across
independent live captures.

### 12.134 Current P5 mirror-approach phase readback (2026-12-03)

The current Release Reference binary (`c6e7f81be26216239fa7bb9ec14f0dd21fce5b859c907745659e5e6aa49d72dc`)
captured a full exact P5 source run and replayed it with the camera-source
profile at four workers. Exact event replay reproduced the indexed source
stream byte-for-byte; the camera-source replay aligned all presentations and
palette bytes, consumed the complete ModPos read trace, had no fallback frames,
and depth-tested every lit renderer frame. The final D3D target is 1280x800
RGBA8.

| ModPos | Aligned presentations | ModPos reads | Lit/depth-tested frames | Mean max-channel RGB delta | Maximum RGB delta | Pixels >16/255 | Presented D3D SHA-256 equal |
|---|---:|---:|---:|---:|---:|---:|---|
| `0x1900` | 3,423 | 7,407 | 2,628 | 17.162547/255 | 245/255 | 328,144 | No |

The exact and camera-source targets show the torus, cave geometry, and red
textured surface from different lighting results. This intermediate phase
extends the prior village/water, mirror, and exit samples at `0x1620`, `0x1A00`,
and `0x1B3F`. It does not complete visual approval of the entire P5 sequence.

![Paired exact and camera-source P5 presented target at 0x1900](lighting-shadow-captures/P5-camera-light-phase-review-2026-12-03.png)

The source input, replay summary, and D3D targets are retained in ignored
`port/build/lighting_p5_current_phase_1900_20261203/`. The exact/camera result
is paired within that run and does not establish equality between separate
live captures.

### 12.135 Current P1 ring-view phase readbacks (2026-12-03)

Two current Release Reference runs captured P1 exact streams and replayed them
with the camera-source profile at four workers, using executable SHA-256
`c6e7f81be26216239fa7bb9ec14f0dd21fce5b859c907745659e5e6aa49d72dc`. Exact
event replay reproduced each source's full indexed stream byte-for-byte; the
camera-source replay aligned presentation and palette data, consumed the
complete ModPos read trace, had no fallback frames, and depth-tested all lit
renderer frames. Presented targets are 1280x800 RGBA8.

| ModPos | Aligned presentations | ModPos reads | Lit/depth-tested frames | Mean max-channel RGB delta | Maximum RGB delta | Pixels >16/255 | Presented D3D SHA-256 equal |
|---|---:|---:|---:|---:|---:|---:|---|
| `0x0200` | 1,907 | 5,055 | 1,453 | 14.707953/255 | 251/255 | 314,736 | No |
| `0x0300` | 1,906 | 5,055 | 1,452 | 11.405000/255 | 255/255 | 233,712 | No |

Both pairs visibly retain the 3D ring/torus behind the authored `NUKE CODE`
and `SZUDI MUSIC` overlays. The view and light response change between
`0x0200` and `0x0300`; these checkpoints confirm the camera-source renderer
does not replace this scene with a static 2D frame. Full P1 art approval and
historical image comparison remain open.

![Paired exact and camera-source P1 ring views at 0x0200 and 0x0300](lighting-shadow-captures/P1-camera-light-phase-review-2026-12-03.png)

Raw source, event replay summaries, and D3D readbacks are retained in ignored
`port/build/lighting_p1_current_phase_{0200,0300}_20261203/`. The live exact
source hashes differ between runs, so these captures do not claim independent
live-run determinism.

### 12.136 Current P3 32 W/sr four-worker paced timing repeat (2026-12-03)

Three sequential full live P3 runs used the final Release Reference binary
(`c6e7f81be26216239fa7bb9ec14f0dd21fce5b859c907745659e5e6aa49d72dc`),
32 W/sr camera-source lighting, fixed quality, scale 1, four workers, and
audio-enabled pacing on an AMD Ryzen 5 3600. Each run began at `0x0C02`, ended
at the pinned `0x0D3E` endpoint, matched the exact-control presentation and
audio endpoints, produced 926 presentations and 771 lit frames, and reported
zero frame-ID gaps, fallbacks, and audio underruns.

| Run | Presentation p50 / p95 / p99 | New-renderer p50 / p95 / p99 |
|---|---|---|
| `lighting_p3_current32wsr_workers4_fixed_r1_20261203` | 14.274 / 14.489 / 14.958 ms | 14.275 / 14.508 / 14.963 ms |
| `lighting_p3_current32wsr_workers4_fixed_r2_20261203` | 14.272 / 14.470 / 14.958 ms | 14.275 / 14.487 / 14.985 ms |
| `lighting_p3_current32wsr_workers4_fixed_r3_20261203` | 14.269 / 14.539 / 15.177 ms | 14.272 / 14.576 / 15.230 ms |

Across these runs, median presentation p50/p95/p99 was 14.272/14.489/14.958 ms
and median new-renderer p50/p95/p99 was 14.275/14.508/14.985 ms. All six p99
samples were below 16.667 ms. The same binary's preceding three-run two-worker
series had median presentation/new-renderer p99 of 16.779/18.124 ms, with two
of three samples in each series over 16.667 ms (§12.129). Four workers are
therefore selected for the P3 fixed 32 W/sr profile on this host and scene;
this evidence does not establish a system-wide or cross-CPU improvement.
Other scenes, adaptive mode, and representative lower-performance CPU classes
remain unqualified. The full reports are retained in the corresponding
ignored `port/build/lighting_p3_current32wsr_workers4_fixed_r*_20261203/`
directories.

### 12.137 Final repository cleanup and validation refresh (2026-12-03)

Final cleanup inventory found 213 generated run directories with no active-doc
references and removed them from the ignored build tree (about 36.6 GB). The
generated `port/tools/validate/__pycache__/` bytecode cache was also removed.
The current Release build and existing documentation-referenced capture,
replay, and benchmark evidence were retained. Older reports may contain paths
to generated outputs that were already absent before this cleanup; the README
now records that generated-evidence retention boundary. The build script's
`-Clean` option would delete the retained outputs together with the products,
so it was not used. The archival source, read-only mirror, shipped release,
reference captures, and assets were left unchanged.

`rtk pwsh -NoProfile -File .\port\build.ps1 -Config Release -Test -TestSuite All`
completed successfully with Visual Studio 2026 and the vendored NASM. CTest
registered 204 checks: 202 passed, two skipped, and none failed. All 88
integration checks passed. `cpu_renderer.crosscheck` skipped AVX2-only checks
because AVX2 is unavailable on this host; `pal.repro` skipped because
archival P3/P4/P8 OMF inputs are absent. These skips remain explicit coverage
limits. L13b's enhanced-renderer shadow-query reuse and synthetic evidence are
recorded in §12.10a; the cleanup itself makes no whole-frame performance claim.
The selected-scene visual review is recorded in §12.138, while full-scene art
approval, historical playback parity, endpoint-audible synchronization, and
cross-CPU performance qualification remain open. The exact DOS-compatible
renderer remains unchanged.

A final maintenance pass removed one unreferenced generated PNG from the build
root and removed the validation-regenerated Python bytecode cache. The Release
All build/test was rerun on 2026-12-03: 202 of 204 tests passed, with only the
AVX2 capability check and missing archival OMF input check skipped. All 88
integration checks passed. The cleanup changed no source or renderer output;
documented captures and benchmark evidence remain retained.

### 12.138 L15 selected-scene visual review (2026-12-03)

I inspected the [P1](lighting-shadow-captures/P1-camera-light-phase-review-2026-12-03.png),
[P2](lighting-shadow-captures/P2-camera-light-phase-review-2026-12-03.png),
[P3](lighting-shadow-captures/P3-camera-light-32W-phase-review-2026-12-03.png),
[P4](lighting-shadow-captures/P4-camera-light-phase-review-2026-12-03.png),
[P5](lighting-shadow-captures/P5-camera-light-phase-review-2026-12-03.png), and
[P8](lighting-shadow-captures/P8-camera-light-phase-review-2026-12-03.png)
exact/camera-source phase-review composites. The selected frames show active
3D geometry in all six supported scenes; the P3 sequence retains its ring,
tunnel, and moving bar forms across the sampled phases, and P8 shows the ship,
ring, and planet at multiple viewpoints. P4's all-white `0x1200` image is the
intentional palette flash. The camera-source profile visibly shifts P1's
red/blue highlights toward yellow/gold and makes P8's metallic ring darker and
bluer than the exact image; these are reviewable lighting differences rather
than evidence of a static or white-frame regression. This is a selected-image
technical review only. Full-timeline art approval, broad palette/phase
coverage, and historical full-scene comparison remain open.

### 12.139 L15 P1/P4/P8 repeated camera-source playback timing (2026-12-03)

The Release `VOODKA_REFERENCE.exe` (`3300274b3b0b41c573a2d38cf2f46e1da218df44f0f8a9ca15ebe68d49c06250`) was exercised with live paced audio, fixed quality, full pinned scene windows, and same-host exact controls by `camera_source_live_scene.ps1`. The current CPU is an AMD Ryzen 5 3600 (6 physical cores, 12 logical processors). All captures reported zero renderer fallbacks and zero audio underruns.

| Scene/worker selection | Runs | Presentation p99, median/max | New-renderer p99, median/max | Endpoint and exact-control result |
|---|---:|---:|---:|---|
| P1, 4 workers | 3 | 15.566/15.658 ms | 15.702/15.732 ms | All reached pinned `0x0400`; audio endpoint matched. Two exact controls matched the first presentation ModPos. The third began at `0x0010` versus control `0x0011`, within the pinned baseline's allowed startup window. |
| P4, 4 workers | 3 | 16.526/16.882 ms | 16.678/17.049 ms | All matched exact-control presentation and audio endpoints through `0x133E`; renderer p99 median is 11 µs over the 16.667 ms target. |
| P4, 6 workers | 3 | 14.764/15.346 ms | 14.703/15.346 ms | All matched exact-control presentation and audio endpoints through `0x133E`; every p99 sample is below 16.667 ms. |
| P4, 8 fixed workers | 3 | 15.452/15.920 ms | 15.672/16.094 ms | All matched exact-control presentation and audio endpoints through `0x133E`; every p99 sample is below 16.667 ms. |
| P4, automatic workers (`0` requested, `8` effective) | 3 | 14.773/18.228 ms | 14.733/18.436 ms | All matched exact-control presentation and audio endpoints through `0x133E`; one of three runs exceeded the p99 ceiling. |
| P8, 4 workers | 3 | 14.603/15.705 ms | 14.610/15.712 ms | All matched current exact-control metadata/audio through presentation `0x2706` and audio `0x2709`; presentation remains two rows short of historical `0x2708`. |

For P4, six fixed workers gave the lowest repeated p99 median in this sweep, but this does not justify a global worker-policy change: only this host and scene were tested. The explicit eight-worker runs stayed under budget, while one automatic run did not. P4's separately instrumented `-ProfileStages` capture produced an 18.772 ms renderer p99 and is diagnostic only; its raster wall-time median/p99 was 8.543/12.292 ms and resolve median/p99 was 2.043/2.666 ms. Instrumented timing is not mixed into the uninstrumented qualification rows. Raw run summaries, frame records, timelines, and four tail images per run are retained under `port/build/lighting_l15_crossscene_perf_20261203/`. Other CPU classes and adaptive quality remain unqualified; current-binary P2/P5 repeats are recorded in §12.140, while P3 still lacks a repeated timing sweep on this binary. Endpoint-audible synchronization and historical P8 parity remain open.


### 12.140 L15 P2/P5 repeated current-binary timing and endpoint validation (2026-12-03)

The Release VOODKA_REFERENCE.exe with SHA-256 3300274b3b0b41c573a2d38cf2f46e1da218df44f0f8a9ca15ebe68d49c06250 was exercised on an AMD Ryzen 5 3600 (6 physical cores, 12 logical processors). Each uninstrumented run used live paced audio, fixed quality at scale 1, same-host exact control, and the full pinned scene window. All runs began within the harness's accepted start window and reached the pinned terminal ModPos. Exact-control presentation metadata and audio terminal positions matched in every run; frame-ID gaps, renderer fallbacks, and audio underruns were zero.

| Scene and workers | Runs | Presentation p99 median / maximum | New-renderer p99 median / maximum | Endpoint and quality result |
|---|---:|---:|---:|---|
| P2, fixed 4 | 3 | 23.735 / 23.768 ms | 23.788 / 23.979 ms | All reached 0x0B3F; exact presentation/audio endpoints matched. All renderer p99 samples exceeded 16.667 ms. |
| P2, fixed 8 | 3 | 19.390 / 21.566 ms | 20.228 / 21.605 ms | All reached 0x0B3F; exact presentation/audio endpoints matched. All renderer p99 samples exceeded 16.667 ms. The median renderer p99 improved relative to the four-worker series, but the result does not qualify the target. |
| P5, fixed 4 | 3 | 42.924 / 42.931 ms | 16.037 / 21.460 ms | All reached 0x1B3F; exact presentation/audio endpoints matched. Most presentation-tail intervals were compatibility presentations; new-renderer p99 varied, with one run above 16.667 ms. |

P2's eight-worker run reduced the three-run median renderer p99 from 23.788 ms at four workers to 20.228 ms, but all six fixed-quality samples remained above the 16.667 ms goal. This is a same-host, same-binary comparison only and does not establish a worker policy for other CPUs. P5's overall presentation p99 stays near 42.9 ms because 792–798 of its presentations per run have no new-renderer timing record; evaluate those compatibility intervals separately from lit-renderer work. The P5 new-renderer p99 median was 16.037 ms, but its maximum was 21.460 ms, so sustained qualification remains open.

Selected captured terminal CPU RGBA frames from P2 and P5 runs were reviewed. They show changing three-dimensional geometry; the P2 animated prop and P5 torus move between samples. The inspected samples contain no pure-white frame and show geometry changing across captures; this is not full-scene art approval. Raw summaries, timelines, metadata, frames, and tail images are retained under port/build/lighting_l15_p2_repeat_20261203/, port/build/lighting_l15_p2_p5_repeat_20261203/, and port/build/lighting_l15_p2_workers8_fixed_20261203/. The separately instrumented P2 profile is diagnostic only and is excluded from the timing table. Other CPU classes, remaining scene/quality timing qualification, current-binary P3 repeats, full-scene art approval, historical parity, and endpoint-audible synchronization remain open.

### 12.141 Current-binary P2 worker and adaptive lighting-rate comparison (2026-12-03)

The rebuilt Release Reference executable with SHA-256
`bdbcde7c47a8bf81ca311332d3c0a664ef60a12df840f724a057cf3c4c338599` was
measured on an AMD Ryzen 5 3600 (6 physical cores, 12 logical processors).
Each series has three sequential uninstrumented full P2 runs at fixed scale 1,
with live audio and a same-host exact-renderer control. All six-worker fixed,
eight-worker fixed, and eight-worker adaptive runs reached `0x0B3F`; exact
presentation metadata and audio terminal positions matched in every run.
Frame-ID gaps, renderer fallbacks, and audio underruns were zero.

| Quality and workers | Renderer p99, median / maximum | Presentation p99, median / maximum | Samples under 16.667 ms renderer target |
|---|---:|---:|---:|
| Fixed, 6 workers | 19.182 / 23.536 ms | 18.449 / 22.085 ms | 1 of 3 |
| Fixed, 8 workers | 19.803 / 21.924 ms | 18.323 / 21.379 ms | 1 of 3 |
| Adaptive, 8 workers | 16.431 / 17.822 ms | 15.238 / 15.918 ms | 2 of 3 |

The adaptive controller applied its lower-lighting-rate action in 496, 368,
and 639 renderer frames in the three runs, reusing 15,186,720, 11,471,744, and
18,249,364 lighting samples respectively. The same-binary median renderer p99
was 17.0% lower than fixed eight-worker mode, but the adaptive maximum remained
above 16.667 ms. The controller returned to full-rate lighting after recovery
windows and re-entered the reduced-rate tier at later heavy segments; each run
recorded 4–8 quality transitions. This run-to-run and within-scene variability
does not justify promoting adaptive mode as a sustained frame-time guarantee
or changing the fixed default. Six workers slightly lowered the median versus
fixed eight-worker mode but had a higher maximum, so it was less consistent.

A separate instrumented fixed eight-worker capture reports a raster-wall p99
of 22.201 ms; its slowest raster frame took 30.013 ms while processing the
recurring 38-primitive segment and 63,982 lighting evaluations. Instrumented
timings are diagnostic and are not compared to the uninstrumented table. The
profile identifies per-sample raster lighting as the next optimization target.
Selected tail images from the adaptive runs were reviewed; they retain the
moving three-dimensional P2 geometry and show no blank or pure-white frame.
This is sample review only, not full-scene art approval.

Raw exact controls, frame records, summaries, timelines, and tail images are
retained under `port/build/lighting_l15_p2_workers6_20261203/`,
`port/build/lighting_l15_p2_workers8_fixed_postcleanup_20261203/`, and
`port/build/lighting_l15_p2_workers8_adaptive_20261203/`. The instrumented
profile and adaptive lighting-rate counters are under
`port/build/lighting_l15_p2_hotpath_profile_20261203/` and
`port/build/lighting_l15_p2_adaptive_lighting_rate_20261203/`.

The adaptive tier now has current-binary full-scene evidence and improves the
median on this host, but its worst renderer p99 still misses the target. SIMD
or batch shading, stable behavior through repeated heavy segments, full-scene
visual approval, historical playback parity, endpoint-audible synchronization,
and target-class CPU qualification remain open.

### 12.142 Rejected P2 reciprocal-depth reuse experiment (2026-12-03)

The P2 raster profile identified per-sample lighting as the current hot path
(§12.141). I tested passing the reciprocal depth already produced by
perspective-UV recovery or the paired-UV kernel into lighting and coarse-surface
interpolation, avoiding a second `1/q` in the lighting evaluator. Texture UV
calculations were left unchanged to isolate this experiment. The candidate
Reference executable SHA-256 was
`43cfd4fe21289147b357bdebe29b64bbbce3ceaeeea5f472be31ed250a95c071`.

The candidate Release build succeeded and six focused enhanced-renderer,
lighting-math, temporal-lighting, P2 scene, and exact-opt-out tests passed.
After reverting the candidate and rebuilding current source, the same six tests
passed again. Three matched live P2 runs used the existing
`camera_source_live_scene.ps1 -CompareExactControl` harness on the Ryzen 5
3600, with eight workers, scale 1, fixed quality, live audio, and exact control:

| Run | New-renderer p99 | Presentation p99 | Endpoint and runtime checks |
|---|---:|---:|---|
| 1 | 15.084 ms | 14.944 ms | Exact metadata/audio endpoints matched; zero gaps, fallbacks, and underruns |
| 2 | 22.633 ms | 21.334 ms | Exact metadata/audio endpoints matched; zero gaps, fallbacks, and underruns |
| 3 | 22.303 ms | 20.964 ms | Exact metadata/audio endpoints matched; zero gaps, fallbacks, and underruns |

The candidate's median new-renderer p99 was 22.303 ms, compared with 19.803 ms
for the prior same-host fixed-eight-worker baseline in §12.141.
The range was wide and the median did not improve, so the change was reverted.
The selected capture shows the expected P2 three-dimensional scene without a
blank or pure-white frame; this sample is not art approval. Live capture hashes
vary with playback timing and are not used as deterministic image-parity proof.
Raw capture records and the inspected image remain under
`port/build/lighting_l15_p2_inverseq_after_matched_r1_20261203/` through
`r3`. The next performance step must batch or vectorize shading work and prove
a same-method scene-level gain before it is retained; no SIMD implementation
is claimed by this experiment.

### 12.143 Two-lane SSE2 co-aligned GGX math kernel (2026-12-03)

I added `evaluateCookTorranceGgxPreparedCoAlignedPair` as a two-pixel SIMD math
primitive. It uses SSE2 double-precision lanes, matches the scalar path's
single-precision reciprocal-square-root estimate and Newton refinement for
normalization, and falls back to the scalar implementation for invalid inputs
or on non-x64 builds. The exact/shipped renderer is not linked to this API.

The focused `renderer_lighting.math` test passed. The added deterministic pair
test compares 73,728 samples spanning three metallic values and six roughness
values; results and normal-light cosine match the scalar oracle within the
existing `1e-6` absolute tolerance, with maximum error `1.42e-14`. A NaN lane is also checked for
the scalar error result. The Release reference build and the complete math
self-test passed.

`lighting_math_bench.exe` ran three independent processes on the AMD Ryzen 5
3600. Each process used nine alternating timed samples, one million sample
evaluations per path, a deterministic 128-pair working set, and checksums.
The median of the three run medians was 34.57 ns/sample for the paired
evaluator and 52.58 ns/sample for two scalar calls. Per-process paired medians
ranged from 30.02 to 35.52 ns/sample; scalar medians ranged from 47.26 to
52.99 ns/sample. The median ratios ranged from 0.6352 to 0.6756. The displayed
`max` columns are the largest of nine trials, not a
statistical p95. This is a kernel microbenchmark only: it excludes raster
gather/scatter, material and light eligibility checks, threading, memory
traffic, and the renderer's other sample work.

**Status:** math component and benchmark are validated; renderer integration,
scene-level timing, deterministic image comparison, and visual review remain
open. Do not claim a frame-time improvement until a material/light-capability
gated adjacent-pixel path demonstrates one against the same-binary scalar
control while preserving exact fallback behavior. The exact DOS and shipped
paths remain unchanged.

### 12.144 Capability-gated paired GGX raster integration (2026-12-03)

The paired SSE2 co-aligned GGX evaluator is now integrated into the enhanced
renderer’s perspective raster loop. It is selected only for opaque metallic-
roughness materials with no normal/height or per-material occlusion map, no
environment, GTAO, temporal shading, shadow, or AA path, and a tile light list
containing only ambient irradiance plus camera-coincident point sources. Other
materials and features keep the existing scalar evaluator. Each eligible pair
uses the rasterizer’s perspective-correct depth and barycentric weights and
the existing Q16 linear albedo samples; uncovered or depth-rejected lanes are
flushed through the scalar path. The source is in the enhanced renderer only;
the exact DOS and shipped targets are not changed.

The P2 camera-source renderer test now uses a sufficiently broad triangle to
exercise adjacent covered samples. It asserts that the paired evaluator ran,
then checks the captured linear-HDR sample against the scalar GGX oracle. The
Release build succeeded and focused `enhanced_renderer.unit` and
`renderer_lighting.math` tests passed (2/2). The enhanced-renderer suite also
reported the P2 paired-path assertion and the existing clipping, filter,
worker-parity, scene-adapter, shadow, AO, and temporal-lighting checks passing.

This establishes a correctness path and fallback boundary, not a measured
renderer speedup. The previous §12.143 measurement covers the math kernel
alone. A same-binary scalar-versus-paired P2 scene benchmark, deterministic
full-frame image comparison, and visual review are still required before
claiming a scene-level gain or marking the optimization complete. The
integration remains **In Progress** pending those gates.

### 12.145 P2 playback smoke after paired GGX integration (2026-12-03)

The rebuilt Release reference executable completed the live P2
`camera-source-preview` playback at scale 1, fixed quality, eight workers, and
audio enabled. It rendered 3,535 presentations, including 3,402 lit geometry
frames, and reached the pinned terminal ModPos `0x0B3F`. The exact control and
enhanced replay used matching first/last ModPos and terminal audio markers.
The enhanced run reported zero fallback presentations, zero frame-id gaps, and
zero audio underruns. Its renderer interval p50/p95/p99 was 14.282/14.430/22.071
ms. This is one paced run, with no same-binary scalar-pair control, so it does
not establish a paired-kernel speedup or a steady-state 60 Hz guarantee.

The captured 320x200 frames show the moving P2 platform, central object, and
foreground geometry with camera-source shading; no white or static-frame
failure was observed. This is a playback smoke review, not a full visual
approval. The capture bundle is under
`port/build/lighting_l15_p2_paired_sse2_review_20261203/` and remains ignored
build evidence. Full-scene paired/scalar timing and full visual review remain
open.

### 12.146 Paired/scalar P2 adapter fixture benchmark (2026-12-03)

I added a same-binary control to `enhanced_renderer.unit`. It renders the same
broad P2 VR-world triangle and camera-coincident light through both the paired
SSE2 path and the forced-scalar oracle. The measured interval starts at
submission and ends after frame completion. Each process collects 11
alternating paired/scalar timing samples; each paired frame averages 11,970
two-pixel batches (23,940 shaded samples). The entire resolved 320x200 RGBA
frame matches byte-for-byte between paths. The test only times the renderer
fixture; it does not estimate full-demo FPS.

Three fresh Release self-test processes on the AMD Ryzen 5 3600 reported:

| Workers | Process | Paired median | Scalar median | Paired/scalar ratio |
|---:|---:|---:|---:|---:|
| 1 | 1 | 8.877 ms | 10.175 ms | 0.8724 |
| 1 | 2 | 13.356 ms | 15.981 ms | 0.8357 |
| 1 | 3 | 8.915 ms | 10.776 ms | 0.8273 |
| 4 | 1 | 6.205 ms | 7.513 ms | 0.8259 |
| 4 | 2 | 9.076 ms | 10.783 ms | 0.8417 |
| 4 | 3 | 6.354 ms | 7.566 ms | 0.8398 |

For one worker, the median of process ratios is 0.8357 and the ratio of the
three-process median times (8.915/10.776 ms) is 0.8273. For four workers, the
corresponding ratios are 0.8398 and 0.8398 (6.354/7.566 ms). Paired medians
were lower in all six process/worker combinations, though absolute frame
times vary with host load. This is positive renderer-fixture evidence for
retaining the gated path, not proof of a production-scene frame-time gain.
Actual full-P2 paired-versus-scalar playback timing and full visual approval
remain open. Do not promote these fixture timings to whole-scene FPS or claim
a guaranteed 60 Hz result.

### 12.147 Full P2 paired/scalar lighting-stage profile (2026-12-03)

The Reference benchmark build now accepts `--lighting-pair-mode=paired|scalar`;
the shipped exact executable does not expose or link this control. The P2 live
validation scripts record the selected mode and reject a run whose app log
selects a different mode. Three profiled paired runs and three profiled scalar
runs used the same Release executable (SHA-256
`bb26243784914b5a038f3994aa9d791ca94e9f4514268726ce309c4f33078cb5`), P2
`camera-source-preview`, fixed quality, scale 1, eight workers, and live audio.
Each run reached ModPos `0x0B3F`; all had zero renderer fallbacks and zero audio
underruns. Each timing profile contained over 3,400 lit frames. Paired and
scalar replays are paced independently, so presentation tails are not treated
as frame-matched samples.

The profile reports summed worker CPU time for material/sampling work. I
normalized that value and raster wall time by each frame's `shaded_samples`,
then calculated nearest-rank percentiles across lit frames:

| Run | Paired worker CPU ns/sample p50/p95 | Scalar worker CPU ns/sample p50/p95 | Paired raster wall ns/sample p50 | Scalar raster wall ns/sample p50 |
|---|---:|---:|---:|---:|
| 4 | 421.5 / 489.2 | 590.6 / 684.7 | 60.5 | 72.6 |
| 5 | 446.7 / 541.7 | 605.0 / 726.5 | 63.9 | 74.4 |
| 6 | 442.2 / 494.9 | 606.2 / 676.3 | 64.0 | 75.6 |

The median of the three run medians is 442.2 versus 605.0 worker ns/sample
(paired/scalar ratio 0.7312, 26.9% lower), and 63.9 versus 74.4 raster wall
ns/sample (ratio 0.8589, 14.1% lower). The paired p50 and p95 worker costs were
lower in every profiled run; lit sample counts had similar distributions.
This verifies the paired path is used by the live P2 profile and reduces its
lighting-heavy worker cost. The profiled presentation p99 varied substantially
between runs and did not show a stable frame-time improvement. This evidence
does not qualify the 16.667 ms frame budget or other CPU classes.

The run summaries and metrics were originally written under
`port/build/lighting_l15_p2_pairmode_{paired,scalar}_profile_r{4,5,6}_20261203/`;
the profile and timing output directories were removed during cleanup (§12.151).
The result table remains the recorded measurement; recreate the runs to inspect
their raw metrics or captures.
The profile-controlled feature remains **In Progress** pending stable whole-
scene p95/p99 validation, broader visual approval, and target-class CPU tests.

### 12.148 Current-binary P3 paired four-worker playback repeat (2026-12-03)

After the Release All build and test at commit `5eaabef`, three full P3 runs
used the same `VOODKA_REFERENCE.exe` (SHA-256
`bb26243784914b5a038f3994aa9d791ca94e9f4514268726ce309c4f33078cb5`). Each
run used `camera-source-preview`, paired GGX mode, fixed quality, scale 1, four
workers, live audio, and the same-host exact-control validator. All started at
`0x0C02`, reached the pinned `0x0D3E` endpoint, matched exact-control
presentation metadata and audio terminal position, and reported zero frame-ID
gaps, renderer fallback presentations, and audio underruns. Each had 775–783
lit frames.

| Run | Presentations | Lit frames | Presentation p50 / p95 / p99 | Lit-renderer p50 / p95 / p99 |
|---|---:|---:|---|---|
| 1 | 938 | 783 | 14.247 / 14.769 / 15.168 ms | 14.250 / 14.808 / 15.264 ms |
| 2 | 931 | 776 | 14.246 / 14.738 / 15.103 ms | 14.257 / 14.787 / 15.126 ms |
| 3 | 930 | 775 | 14.257 / 14.693 / 15.167 ms | 14.265 / 14.740 / 15.280 ms |

All six presentation and lit-renderer p99 samples were below 16.667 ms. This
is a repeatable P3 fixed-quality result for four workers on this Ryzen 5 3600;
it does not qualify other worker counts, scenes, or CPU classes. The four
inspected terminal captures show the lit tunnel ring and moving foreground
object, with no static or all-white output. This is selected-frame technical
evidence, not full P3 art approval or historical image parity. Broader phase
review, endpoint-audible synchronization, other target CPUs, and full-scene
historical comparisons remain L15 gates. The three capture directories were
removed during cleanup (§12.151); the timing table and visual findings remain
recorded, but the raw summaries and frames must be regenerated for reinspection.

### 12.149 Current-binary P2 worker and adaptive follow-up (2026-12-03)

Three paired fixed-quality P2 runs at six workers used the current Release
Reference binary (SHA-256
`bb26243784914b5a038f3994aa9d791ca94e9f4514268726ce309c4f33078cb5`), scale
1, live audio, and `camera_source_live_scene.ps1` exact controls. Each reached
`0x0B3F`; exact-control presentation metadata and audio terminal positions
matched, with zero frame-ID gaps, renderer fallbacks, and audio underruns.

| Run | Presentation p50 / p95 / p99 | Lit-renderer p50 / p95 / p99 |
|---|---|---|
| 1 | 14.284 / 14.378 / 19.248 ms | 14.284 / 14.379 / 19.352 ms |
| 2 | 14.283 / 14.398 / 17.888 ms | 14.283 / 14.398 / 19.930 ms |
| 3 | 14.282 / 14.406 / 20.689 ms | 14.283 / 14.407 / 20.887 ms |

All three lit-renderer p99 samples exceed 16.667 ms. The result does not
justify changing the worker policy: the range overlaps prior four/eight-worker
measurements, and it is one scene on one CPU.

The same binary was then measured at eight workers in the unrecorded,
`TimingOnly` camera-source harness with adaptive quality and live audio. The
lighting-rate action activated in all runs; each reached `0x0B3F` with zero
renderer fallbacks and audio underruns. This timing-only harness validates the
scene/audio endpoint but does not compare an exact-control run.

| Run | Presentation p50 / p95 / p99 | Lighting-rate action |
|---|---|---|
| 1 | 14.286 / 14.289 / 24.162 ms | observed |
| 2 | 14.286 / 17.216 / 26.231 ms | observed |
| 3 | 14.286 / 14.289 / 23.702 ms | observed |

None of these adaptive p99 samples meets 16.667 ms. Earlier adaptive results
from another executable are not evidence for the current binary; this series
does not support promoting adaptive quality as a stable P2 frame-time fix.
Together with the paired/scalar lighting-stage measurements in §12.147, these
results show that reducing per-sample GGX worker cost alone has not yet closed
the P2 full-scene tail. In the retained eight-worker paired/scalar profiles,
raster-wall p99 for the three paired runs was 18.814, 18.240, and 24.661 ms.
The top 1% of raster-wall samples had a median of 63,982 shaded samples and 38
primitives, so the slowest frames were not simply the highest-sample frames.
This does not identify whether scheduling, preemption, or per-tile work skew
causes the tail. The next performance work should collect per-worker/tile
completion timing, then target the measured source while preserving the exact
route and audio schedule.

The fixed six-worker captures, exact controls, and adaptive timing-only
summaries were removed during cleanup (§12.151). The tables above preserve the
measured results; rerun the documented harnesses to inspect raw output.

### 12.150 Current-binary P2 tile-claim batch sweep (2026-12-03)

The paired Release Reference binary (`bb26243784914b5a038f3994aa9d791ca94e9f4514268726ce309c4f33078cb5`)
was run with P2 camera-source lighting, fixed quality, eight workers, live
audio, and the unrecorded `TimingOnly` harness. Each completed the P2 scene
and audio terminal with zero renderer fallbacks and zero audio underruns. The
only scheduler variable was `--enhanced-tile-batch`; `auto` selects a claim of
one task for the 260-tile raster stage.

| Batch | Run 1 p99 | Run 2 p99 | Run 3 p99 | Three-run median |
|---|---:|---:|---:|---:|
| 2 | 19.582 ms | 19.646 ms | 26.150 ms | 19.646 ms |
| 8 | 19.251 ms | 19.377 ms | 15.214 ms | 19.251 ms |
| auto (1 for this stage) | 19.333 ms | 19.410 ms | 30.680 ms | 19.410 ms |

The first three batch-8 runs were lower than the matching batch-2 runs, and
the batch-8 median was 0.159 ms below auto. This is too small to justify a
default change by itself. Subsequent batch-8 and auto runs produced p99 values
of 60.594 and 62.511 ms, with 2,945 and 2,459 presentations respectively;
both still reached the scene/audio terminal. Their extreme tails show
substantial run sensitivity on this host and are retained rather than merged
into the initial three-run table. There is no exact-control or recorded visual
comparison in the timing-only sweep.

Do not promote a batch policy from this evidence. The raster-stage p99 remains
the target, but profiling must distinguish scheduler contention and task
imbalance from host scheduling noise before changing the general executor.
The run summaries were removed during cleanup (§12.151); the measurements above
remain recorded, while raw timing files must be regenerated for reinspection.

### 12.150a Current-binary P2 per-worker dispatch diagnostics (2026-12-03)

To investigate the unresolved raster tail, `--profile-stages` now optionally
records per-worker task counts, elapsed wall time, thread CPU time, and thread
cycle counts for each presentation. These counters are enabled only in the
Reference benchmark build when stage profiling is requested. The exact/shipped
renderer and normal enhanced runs do not collect them. Diagnostics reset at
each frame boundary, including the coordinator's ModPos-window early return.

Two full P2 paired, fixed-quality, eight-worker live-audio profiles completed
the `0x0402..0x0B3F` playback window on the Ryzen 5 3600. Both had zero renderer
fallbacks and zero audio underruns. The baseline executable was
`12cec0c775e35da86a83d44dd78cc562ff5b4c7db1174a484e9766d5b1777848`; the
barrier experiment executable was
`5d92b8f5d0f5bf80052a56d3922d746ba46638783a3a11118c098a260af67066`.

| Profile | Presentations | Presentation p50 / p95 / p99 | Raster-stage p99 |
|---|---:|---:|---:|
| Baseline dispatcher | 3,528 | 14.283 / 14.414 / 15.198 ms | 19.426 ms |
| Ready-barrier experiment | 3,523 | 14.283 / 14.409 / 19.342 ms | 17.425 ms |

The barrier lowered this run's raster-stage p99 but did not correct the
diagnosed task-share imbalance. Among rows at or above each profile's raster
p99 threshold, the caller executed 74.9% of claimed tasks and 74.3% of worker
cycles in the baseline; the barrier run measured 75.6% and 72.8%. Presentation
p99 moved in the opposite direction and the runs were not interleaved or
repeated, so the results do not establish a performance improvement. The
barrier was removed; the benchmark-only counters remain available for further
diagnosis. Do not change the general claim policy from these two samples.

The barrier revision passed the focused `enhanced_renderer.unit` and
`enhanced_renderer.parallel` tests, then was removed after measurement. The
final diagnostic-only source passed Release All: 204 tests discovered, 202
passed, zero failed, and the same two environment skips noted in §12.151.
P2's 16.667 ms presentation p99 target, repeated controlled scheduler
comparison, broad visual review, and target-class qualification remain open.

A follow-up experiment delayed caller participation until every background
worker claimed its first task. The first live P2 process failed to complete
within the harness's three-minute limit, and the focused renderer unit test
timed out at 90 seconds. Correcting a condition-variable notification race in
that experiment did not clear the timeout. The experiment was reverted without
changing the dispatcher; no performance result is attributed to it. Any future
startup-fairness design needs a dedicated bounded concurrency test before a
scene playback attempt.

### 12.150b Nonblocking initial tile reservation trial (2026-12-03)

A second experiment reserved the scheduler's existing claim-batch-sized work
for each participant before the dynamic queue. The reserved tile IDs were
striped by participant to preserve exclusive tile ownership without waiting
for worker startup. A follow-up used one quarter of each participant's fair
share (at least one configured claim batch), with all remaining tasks still
claimed dynamically.

Three paired, fixed-quality, eight-worker P2 live-audio runs reached
`0x0B3F`; each had zero renderer fallbacks and audio underruns. Presentation
p99 was 19.607, 19.347, and 22.296 ms (median 19.607 ms). Raster-stage p99 was
16.810, 22.904, and 19.589 ms; caller task share in those p99 tails was 75.6%,
75.2%, and 72.2%. The single low raster tail did not repeat, while the median
presentation p99 overlapped prior current-binary results and remained above
16.667 ms. The reservation change was reverted. Focused renderer tests passed
while the trial was active; no whole-suite result or performance gain is
attributed to it. Do not retain a reservation policy without a same-binary,
interleaved comparison and deterministic full-frame parity evidence.

### 12.151 Repository cleanup and Release validation (2026-12-03)

The finalization pass removed 40 additional ignored experiment directories
whose literal directory names were not present in active docs (4.41 GiB total),
18 similarly unreferenced build-root PNG/log outputs (1.57 MiB), and the
generated `port/tools/validate/__pycache__/`. This also removed some raw run
directories described by brace-style path patterns in §§12.147–12.150; their
results remain in the tables, but the raw metrics/captures need to be
regenerated for reinspection. The current `port/build/Release/` build and
generated outputs referenced by literal names were retained. Cleanup targets
were restricted to generated/ignored content; no source, fixtures, reference
trees, or tracked assets were removed.

After cleanup, `.\port\build.ps1 -Config Release -Test -TestSuite All` reconfigured
and rebuilt the Release targets, then discovered 204 tests: 202 passed, zero
failed, and two skipped. `cpu_renderer.crosscheck` skipped its AVX2-only check
because AVX2 is unavailable on this host; `pal.repro` skipped because the
archival P3/P4/P8 OMF inputs are absent. Exact and enhanced P1-P8 scene tests,
including P2/P5 integration playback, passed. This is host build/test evidence;
it does not close the open L15 art approval, historical full-scene parity,
endpoint-audible synchronization, other-CPU, or sustained P2 performance
gates. The retained build tree remains ignored and reproducible; the documented
`-Clean` option removes it, including local evidence.

### 12.153 Current-source P3 full playback and exact-control run (2026-12-03)

After restoring the committed dispatcher and rebuilding Release, the current
Reference executable (`d3c44eaa4292994677207166a7d4ecb958c3b6a692f34561bfce11f7ed2bae67`)
completed one four-worker, scale-1, fixed-quality P3 `camera-source-preview`
run with live audio and a same-host exact control. Both runs reached
`0x0D3E`; presentation metadata and audio terminal positions matched. The
camera-source run recorded 927 presentations, 772 lit renderer frames, zero
frame-ID gaps, zero fallback presentations, and zero audio underruns. Its
presentation p50/p95/p99 was 14.253/14.867/15.357 ms; new-renderer p99 was
15.449 ms.

This is one-host, one-run playback evidence for the rebuilt source, not a
repeatability or art-approval result. The four PNGs in the ignored run's
`images/` directory came from the pre-presentation CPU RGBA diagnostic tail;
they are not the final indexed/palette presentation. The raw presented
capture, palette, exact-control capture, and timing summary were removed with
the ignored build tree during finalization (§12.154). The checked-in phase
composites remain available for review. P3 camera-source art approval, broad
phase review, historical image comparison, and endpoint-audible synchronization
remain open.

### 12.154 Repository finalization and Release validation (2026-12-03)

The cleanup inventory found an ignored `port/build/` tree containing 7,803
files and 38,844,187,611 bytes of accumulated build output, captures, and run
reports. The root also contained generated Python bytecode under
`port/tools/validate/__pycache__/`. The full ignored build tree and bytecode
were removed; source, tests, archival/reference trees, and checked-in review
images were preserved.

To validate from the clean state, `.\port\build.ps1 -Config Release -Clean -Test -TestSuite All` configured with the vendored NASM and Visual Studio 2026,
rebuilt Release, and ran all 204 registered tests. Result: 202 passed, zero
failed, and two skipped (`cpu_renderer.crosscheck` because AVX2 is unavailable;
`pal.repro` because archival P3/P4/P8 OMF inputs are absent). Enhanced renderer,
lighting/math/AO/temporal/BVH, timeline/audio, and exact/enhanced/Reference
P1–P8 scene tests passed. The two skips are environment limitations, not
failures.

After validation, the newly generated 98,346,566-byte build tree and generated
Python bytecode were removed again. The repository is ready for a clean
rebuild using `docs/BUILDING.md`; run-specific ignored summaries and captures
must be regenerated for raw inspection. The checked-in lighting review
composites remain available. No performance gain or new visual sign-off is
claimed by this cleanup. L15 remains In Progress: scene art approval,
historical full-scene parity, endpoint-audible synchronization, and
representative target-CPU performance qualification remain open.

### 12.155 P2 per-frame tile raster cost diagnostics (2026-12-03)

The Reference benchmark path now optionally exports one `tile_raster.csv` row
per active renderer frame when `--profile-stages` is enabled. It reuses the
renderer’s existing per-tile elapsed-time and shaded-sample counters. The row
contains the tile grid, count, sum/min/mean/population standard deviation/max
of tile elapsed time, the corresponding shaded-sample moments/max, and the
Pearson correlation between per-tile elapsed time and shaded samples in
thousandths. It is a distribution summary, not a per-tile spatial trace; the
existing `metrics.csv` carries the matching `renderer_frame`. Repeated
presentations of an unchanged renderer frame are emitted only once. Collection
is disabled by default and adds no per-frame storage allocation or scheduling
change. The exact/shipped route does not collect it.

The enhanced-renderer unit fixture verifies frame identity, tile-grid count,
time/sample bounds, and the correlation range. Release Unit passed 106 tests
with one AVX2-only skip; a subsequent Release All run passed 202/204 tests
with the same AVX2 skip and `pal.repro` skipped for missing archival OMF
inputs. Exact, enhanced, and Reference P1–P8 scene tests passed.

Three same-binary P2 profiles used paired camera-source lighting, fixed
quality, eight workers, scale 1, live audio, and `-TimingOnly -ProfileStages`
on the Ryzen 5 3600. All reached `0x0B3F` with zero renderer fallbacks and
audio underruns. Every tile sidecar row aligned to one unique active
`renderer_frame` in `metrics.csv`.

| Run | Presentations | Presentation p50/p95/p99 | Raster-wall p99 | Median tile-time/sample correlation, all frames / raster p99 tail | Median tile max/mean ratio, all frames / raster p99 tail |
|---|---:|---|---:|---|---|
| `r2` | 2,057 | 24.023 / 46.996 / 61.908 ms | 36.490 ms | 0.150 / 0.030 | 52.20 / 112.64 |
| `r3` | 3,544 | 14.286 / 14.287 / 21.016 ms | 17.782 ms | 0.902 / 0.638 | 2.88 / 2.01 |
| `r4` | 3,516 | 14.286 / 14.364 / 24.506 ms | 19.015 ms | 0.902 / 0.443 | 2.90 / 3.21 |

The `r2` run is a clear host-sensitive outlier. In `r3` and `r4`, time/sample
correlation was high over all frames and lower in the raster p99 tails, while
tail max/mean tile timing was lower in one run and slightly higher in the
other. This does not isolate a repeatable tile-imbalance cause. The unprofiled
same-binary P2 presentation p99 controls were 15.771, 19.748, and 20.589 ms
(median 19.748 ms); they also show run spread. Profiled and unprofiled runs
were sequential rather than interleaved, so the difference does not quantify
diagnostic overhead. These timings do not qualify P2 at 16.667 ms and do not
justify changing tile batch or executor policy.

Tile elapsed time may be zero for very short empty-tile visits below the
Windows clock resolution; the nonzero sum/mean, maximum, per-frame workload
correlation, and grid count are the more useful signals. Raw summaries were
local ignored build outputs and were removed after recording the results here.
They can be regenerated with the documented P2 profiling command. No visual
behavior changed.

### 12.156 Reuse camera-point attenuation in paired P2 lighting (2026-12-03)

The paired camera-source path evaluated the camera-coincident point-light
sample once to prepare the light/view direction for GGX, then repeated the same
distance and attenuation evaluation when accumulating that light's radiance.
The paired-path eligibility check guarantees that this first light is a
camera-coincident point light and the lane's view vector is the same input in
both places. The renderer now retains each lane's attenuation from the GGX
setup and reuses it for that light's contribution. Additional eligible point
lights continue through the general evaluator. This removes one redundant
point-light distance/attenuation evaluation per lane without changing light
selection, BRDF inputs, or output arithmetic; it adds only two stack doubles
per active pair and no heap allocation. The exact/shipped route is untouched.

The Release Unit fixture passed 106 tests with one AVX2-only skip. Its P2
paired/scalar full-frame comparison remains byte exact, including the scalar
HDR lighting oracle. Release All then passed 202 of 204 tests with two skips:
the AVX2-only renderer cross-check and archival P3/P4/P8 OMF repro inputs.
Exact, enhanced, and Reference P1–P8 scene tests passed. Three same-binary
full P2 paired, fixed-quality, eight-worker, scale-1 live-audio profiles were
collected before and after the change on the Ryzen 5 3600, using
`camera_source_live_scene.ps1 -Scene P2 -Workers 8 -ProfileStages` with unique
output directories. The before/after executable SHA-256 values were
`62c2c7d59f9576bcc6de7026ca15c86a878a5eab62ba24c6e952bc222cd93ca2` and
`46e2d7ddcd82bdcbb2bdb0bbd01eec73a2208929a68a6ac5850770e365fd47af`. Each run
reached the pinned `0x0B3F` endpoint with zero renderer fallbacks, frame-ID
gaps, or audio underruns. This series did not run a same-session exact-control
comparison.

| Series | Material worker ns/shaded-sample p50 per run | Median of run p50s | p95 median of run p95s | Presentation p99 per run |
|---|---|---:|---:|---|
| Before | 471.6, 475.0, 463.2 | 471.6 | 561.5 | 24.053, 38.617, 22.610 ms |
| After | 461.1, 470.5, 455.3 | 461.1 | 597.7 | 24.615, 26.998, 39.050 ms |

The median per-sample worker cost decreased 2.2%, but the p95 median increased
6.4%; presentation p99 medians were 24.053 ms before and 26.998 ms after, and
raster-stage p99 medians were 23.38 ms and 23.22 ms. Runs were sequential, not
interleaved; host scheduling affected several tails. The measurement supports
retaining the duplicate-work removal, but does not establish a stable whole-
frame improvement or qualify P2 at 16.667 ms. Repeated interleaved timing on
representative CPUs and visual/art review remain outstanding.

### 12.157 Current-binary P3 event replay and final-output readback (2026-12-03)

The current Release Reference executable (`46e2d7ddcd82bdcbb2bdb0bbd01eec73a2208929a68a6ac5850770e365fd47af`)
captured and replayed the full P3 ModPos read trace with four workers. The exact
live capture and exact event replay both consumed 2,519 reads and emitted 932
presentations with identical indexed frame/palette bytes. The paired
camera-source event replay then aligned all 932 presentations and 2,519 reads;
it reported zero presentation-sequence or palette mismatches, zero replay
overruns, 774 lit and depth-tested renderer frames, and zero fallback frames.
The exact and camera-source indexed stream hashes match, while selected final
D3D targets are read separately because the indexed/palette capture does not
represent the enhanced renderer's RGBA D3D presentation target.

At `0x0C02`, same-trace exact and camera-source 1280x800 RGBA8 D3D readbacks
have SHA-256 values `533328cd363a366875ff660c46fd9c5d1a395dca02b367c6da472f404379a383`
and `5879c5923d889ccaf97f2f182bbdb4a9e67a2c04c390aa575f9aa0aa6770ec7e`.
The paired images show the same three-dimensional ring/tunnel geometry; the
camera-source result changes the highlights. Across 1,024,000 pixels, mean
per-pixel maximum-channel delta was 4.791/255, maximum delta 35/255, and
152,608 pixels differed by more than 16/255. The captured camera-source image
is retained at
[0x0C02 current camera-source D3D readback](lighting-shadow-captures/p3-0c02-current-camera-source-2026-12-03.png),
with its [exact control](lighting-shadow-captures/p3-0c02-current-exact-2026-12-03.png).

This verifies current P3 event/palette alignment and one active 3D presentation
after the latest renderer build. It does not replace full-phase final-D3D
readbacks, art approval, historical full-scene parity, or endpoint-audible
synchronization; the indexed stream's equality must not be interpreted as
equality of the final enhanced D3D color output.

### 12.158 Current-binary P2 paired playback exact-control check (2026-12-03)

The current Release Reference executable
(`46e2d7ddcd82bdcbb2bdb0bbd01eec73a2208929a68a6ac5850770e365fd47af`) completed
an uninstrumented, fixed-quality, scale-1, eight-worker P2 camera-source run
with a same-host exact control. Both began at `0x0402` and reached `0x0B3F`;
presentation metadata and audio terminal ModPos matched. The paired run had
3,534 presentations, 3,403 lit frames, zero frame-ID gaps, zero renderer
fallbacks, and zero audio underruns. Its presentation p50/p95/p99 was
14.279/14.498/21.390 ms; new-renderer p99 was 21.454 ms.

This verifies current-binary P2 timeline/audio endpoint parity after the
camera-point attenuation reuse. The run still exceeds the 16.667 ms p99 goal;
one exact-control pass is not a repeated performance qualification, and
endpoint-audible synchronization remains unverified.

### 12.159 Current-binary P2 paired/scalar playback comparison (2026-12-03)

The current Release Reference executable
(`9023efcc27519fc2993ea095c42947a0baad16355e2a41b6cdff4026fc107514`) ran P2
at fixed quality, scale 1, eight workers, and live audio in six uninstrumented
processes. Pair mode was the only changed renderer setting. The sequence
alternated paired/scalar order to reduce monotonic host-load bias. Every run
reached `0x0B3F` with zero renderer fallbacks, frame-ID gaps, or audio
underruns. The run harness validated the pinned timeline/audio terminal; this
series did not run an exact-control capture. Paired/scalar byte parity remains
covered by `enhanced_renderer.unit`.

| Mode / run | New-renderer p50 / p95 / p99 | Presentation p99 |
|---|---|---:|
| Paired 1 | 14.277 / 14.560 / 21.804 ms | 21.499 ms |
| Scalar 1 | 14.279 / 14.493 / 21.629 ms | 21.571 ms |
| Scalar 2 | 14.265 / 15.755 / 23.497 ms | 23.485 ms |
| Paired 2 | 14.261 / 17.623 / 25.802 ms | 25.396 ms |
| Paired 3 | 14.273 / 18.133 / 26.263 ms | 26.144 ms |
| Scalar 3 | 14.272 / 14.558 / 19.725 ms | 18.986 ms |

The three-run median renderer p50 was effectively identical: 14.273 ms paired
and 14.272 ms scalar. Paired p95/p99 medians were higher at 17.623/25.802 ms
versus 14.558/21.629 ms scalar; presentation p99 medians were 25.396 and
21.571 ms. This conflicts with the earlier profiled reduction in
material-worker nanoseconds per shaded sample (§12.147), showing that the
micro/stage saving did not translate into a live frame-tail improvement in
this run series. Runs were sequential and remain sensitive to host scheduling;
they do not establish scalar superiority across CPU classes. Keep the paired
path capability-gated; its production selection policy remains unqualified.
Do not claim a whole-frame paired speedup or a 16.667 ms qualification.

### 12.160 Repository cleanup and clean Release All verification (2026-12-03)

At source revision `e569d54`, the checkout had no tracked or untracked changes,
and `git clean -ndX` found no ignored files before validation. A clean Release
configure/build completed with the vendored NASM and Visual Studio 2026. The
build emitted existing MSVC warnings (`C4996` unsafe CRT calls, `C4005` macro
redefinitions, and alignment/conversion warnings); none failed the build.

`.\port\build.ps1 -Config Release -Test -TestSuite All` discovered 204 tests.
The first full run passed 201, skipped `cpu_renderer.crosscheck` (AVX2
unavailable) and `pal.repro` (archival P3/P4/P8 OMF inputs absent), and had
three timeouts: `demo.timeline_modpos_read_trace`, `toolset.world_archive`,
and `water.shading`. Running those same three checks individually with
`ctest --test-dir port\build\Release -C Release --output-on-failure --rerun-failed`
passed all three. Thus every available test passed across the complete run and
rerun, with the two documented skips. Exact, enhanced, and Reference P1–P8
scene checks, playback and audio integration checks all passed in the full
run. The first-run timeouts did not reproduce in isolation.

The audit found no obsolete tracked sources, build products, backups, or
unreferenced checked-in captures safe to remove. After verification, the
regenerated ignored `port/build/` tree and
`port/tools/validate/__pycache__/` were removed; a final status and ignored-file
preview confirmed a clean working tree with no remaining generated build or
Python cache artifacts. No source or renderer behavior changed. This validates
repository cleanup and the clean build/test workflow, but is not a new visual
approval, performance qualification, or closure of the open L15 synchronization
and parity gates.

### 12.161 L15 P1 camera-light 2D foreground composition (2026-12-03)

Fixed the camera-source present order for P1's deferred indexed cut-band spans.
The enhanced geometry is resolved first; the retained frame-start indexed
snapshot is then copied into reusable, storage-budgeted scratch, the span batch
is applied with the existing scalar indexed-span kernel, and only its covered
pixels are palette-expanded over the lit RGBA image. Queued legacy logo sprites
are still composited afterward. This keeps the exact indexed renderer and its
direct framebuffer loops intact, uses no per-frame allocation after scratch is
created, and leaves other presentation profiles unchanged.

`enhanced_renderer.unit` now asserts the intended order with a synthetic
camera-lit triangle and a foreground `ADD_OFFSET` span: the affected pixel must
match the expanded indexed effect while adjacent geometry remains lit and the
background retains its palette color. The test presents that frame before
starting the next input frame, matching the actual frame lifetime. The Release
Validation build and focused test passed. A rebuilt Release Reference playback
then ran P1 through `0x0400` at fixed quality, scale 1, and four workers with
live audio plus a same-host exact control. Both runs started at `0x0011` and
matched their terminal metadata/audio position; camera-source playback reported
1,452 lit frames, zero renderer fallbacks, zero renderer frame-ID gaps, and
zero audio underruns. Presentation p99 was 16.168 ms and new-renderer p99 was
16.272 ms on an AMD Ryzen 5 3600. These measurements validate this run only and
do not establish a performance improvement or cross-CPU frame-time guarantee.

The selected camera-source frame shows the keyed logo in front of the 3D ring:

![P1 camera-source rendering with its 2D logo over the 3D ring](lighting-shadow-captures/P1-camera-overlay-order-2026-12-03.png)

This verifies the keyed-logo ordering only. It did not validate the red/blue
copied cut-band effect: the earlier test sourced that effect from a later
frame-start snapshot, which could lose the actual indexed image that P1
modifies. Full-scene art approval, historical visual parity, broader CPU
qualification, and endpoint-audible synchronization remain open L15 gates.

### 12.162 Current-binary P1 forced-transition regression after foreground fix (2026-12-03)

The rebuilt Release Reference executable (`8e2daea2a33b6908c2ec6372fe781117591c74847c5f799bf8b77a9311aacd14`) passed the full P1 `reference_modpos_read_replay.ps1` exact-capture and event-replay workflow with a forced nonuniform palette at `0x0200`. Exact capture and replay matched byte-for-byte (`96ed2d97343b1de2950c2131fd336edd3c33f8ead0f8bf0dd4f2c349d1341180`); all 1,907 presentations and 5,055 ModPos reads aligned, with zero replay overruns, palette/sequence mismatches, or camera-source renderer fallbacks. The transition selected the compatibility route and its exact/camera INDEX8 hashes matched. This confirms the P1 foreground-composition change did not regress the bounded forced-transition fallback; it does not establish full-scene historical image parity or visual sign-off.

Reproduce with:

```powershell
.\port\tools\validate\reference_modpos_read_replay.ps1 `
  -Scene P1 `
  -OutputDirectory .\port\build\lighting_l15_p1_overlay_fallback_regression_20261203 `
  -CameraSourceReplay `
  -NonuniformPaletteTransitionModPos 0x0200 `
  -Workers 4 `
  -TimeoutSeconds 600
```

### 12.163 Current-binary P1 head-phase D3D review (2026-12-03)

The current Release Reference executable performed a same-input P1 exact
capture and camera-source event replay through `0x0400`. All 1,907
presentations and 5,058 ModPos reads aligned, the exact capture replayed
byte-for-byte, and sequence/palette mismatches, replay overruns, and renderer
fallbacks were zero. Targeted final D3D readbacks at `0x0100` show the
texture-mapped head and its surrounding scene geometry in both routes. The
camera-source response changes the surface highlights while preserving the
composed 3D view. Across 1,024,000 pixels, mean maximum-channel RGB delta is
0.050140/255; 255,472 pixels differ by more than 16/255. This is evidence of a
material lighting change, not an art-quality judgment.

The exact and camera-source readback PNGs are checked in for direct review:

| Exact P1 at `0x0100` | Camera-source P1 at `0x0100` |
|---|---|
| ![Exact P1 head phase at 0x0100](lighting-shadow-captures/P1-head-phase-0100-exact-2026-12-03.png) | ![Camera-source P1 head phase at 0x0100](lighting-shadow-captures/P1-head-phase-0100-camera-source-2026-12-03.png) |

The exact/camera D3D readback SHA-256 values are
`a88fbe41409dbd9964f43589b6ceb7ab69fab99324e5736f18a12d40896e0951` and
`d51d747272828ede8fd930e6db5cfac7dd5aaddb42a19dee7f1ef3d4f4eee5a9`. The
reproducible capture and aligned replay are under the ignored
`port/build/lighting_l15_p1_head_phase_0100_20261203/` directory. This adds an
entry/motion-phase checkpoint to P1 review; it does not close broad phase
coverage, full-scene art approval, historical comparison, or endpoint-audible
synchronization.

### 12.164 Current versus archived P1 exact snapshots (2026-12-03)

The current exact P1 capture/replay was compared with the two archived single
frames that share ModPos `0x0300` and `0x0400`. Their palettes match, but the
indexed image bytes differ at 23,600 and 38,354 pixels, respectively. The
current capture reaches those rows at presentation/VBL `1226/1384` and
`1906/1837`; the archived samples are `1227/1365` and `1899/1813`. The
archived P1 capture has no retained per-read ModPos event trace, so equality of
ModPos alone does not align its time-dependent scene state. These counts are
therefore inconclusive for historical parity and do not establish an exact
renderer regression. Historical full-scene P1 comparison stays open until a
replayable matching VBL/audio input is available.

### 12.165 Current-binary P1 repeated live timing after overlay correction (2026-12-03)

Three sequential Release P1 runs used the same `VOODKA_REFERENCE.exe`
(`8e2daea2a33b6908c2ec6372fe781117591c74847c5f799bf8b77a9311aacd14`),
paired lighting mode, fixed quality at scale 1, four workers, live audio, and a
same-host exact control on an AMD Ryzen 5 3600. Every run reached `0x0400`,
matched exact-control presentation and audio endpoints, had zero frame-ID gaps,
renderer fallbacks, and audio underruns, and selected no quality transitions.

| Run | Presentations / lit frames | Presentation p50 / p95 / p99 | Lit-renderer p50 / p95 / p99 |
|---|---:|---:|---:|
| 1 | 1,907 / 1,453 | 14.161 / 15.254 / 16.158 ms | 14.307 / 15.388 / 16.477 ms |
| 2 | 1,906 / 1,452 | 14.097 / 15.451 / 15.998 ms | 14.343 / 15.564 / 16.076 ms |
| 3 | 1,906 / 1,452 | 14.121 / 15.414 / 15.967 ms | 14.322 / 15.539 / 16.044 ms |
| Median / maximum | — | p99 15.998 / 16.158 ms | p99 16.076 / 16.477 ms |

All six presentation and lit-renderer p99 samples were below 16.667 ms. This
passes the measured P1 four-worker profile on this single CPU; it does not
qualify other worker counts, CPU classes, scene art, or endpoint-audible
synchronization. Per-run capture summaries and timelines are under
`port/build/lighting_l15_p1_overlay_timing_20261203/run{1,2,3}/`.



### 12.166 Current-binary P1 ring/logo final D3D composition (2026-12-03)

On the same Release Reference binary, a full exact P1 capture and camera-source replay aligned all 1,907 presentations and 5,055 ModPos reads with zero sequence/palette mismatches, replay overruns, or renderer fallbacks. The selected 0x0200 final D3D readback confirms the 3D ring remains behind the authored NUKE CODE logo after camera-source lighting. This checks the actual 1280x800 presented result, supplementing the indexed-span unit assertion and the live CPU-RGBA capture in §12.161.

| Exact P1 at 0x0200 | Camera-source P1 at 0x0200 |
|---|---|
| ![Exact P1 ring and foreground logo at 0x0200](lighting-shadow-captures/P1-ring-phase-0200-exact-2026-12-03.png) | ![Camera-source P1 ring and foreground logo at 0x0200](lighting-shadow-captures/P1-ring-phase-0200-camera-source-2026-12-03.png) |

The updated exact/camera D3D PNG SHA-256 values are
`e10d1c027b8bb658c53bf5da064be8a9e0cce2f7d47bb99544a3b64ad86badb9` and
`47050e48aee81700b454c1a0d77f7b32e566a79e3f3f4376fba80eb23221ad10`. The
replay and raw readbacks are retained under
`port/build/p1_overlay_palette_validation_final_20261203/`. This is a selected
phase review, not full-scene art approval or historical image parity.

### 12.167 P1 pre-effect overlay source and palette replay (2026-12-03)

P1's red/blue cut bands are generated by modifying the indexed screen before
the enhanced frame begins. The Reference renderer receives a bounded capture
of that 320x200 pre-effect source at the start of `copy()`, then replays the
ordered INDEX8 spans over camera-lit geometry at 50% opacity after the first
lighting resolve. That initial implementation decoded the tone-mapped RGBA
destination for linear-light composition; §12.168 corrects the order by
compositing into retained HDR radiance before tone mapping. Span operations are
resolved before blending and a compact stack bitset ensures overlapping
operations blend each output pixel once. Pixels without a current HDR geometry
sample retain the indexed background composition path. The original loops and
exact indexed presentation are unchanged; the exact build's capture symbol is
a no-op. The source capture reuses the renderer-owned overlay buffer and sets
the existing pre-frame handoff flag.

The unit fixture deliberately captures an indexed source whose pixel differs
from the later frame-start fallback and checks that the output is distinct
from both the opaque effect palette color and the unmodified lit destination.
Release Validation and Reference builds succeeded, and
`enhanced_renderer.unit` passed. A current-binary P1 live-capture/event-replay
run aligned all 1,906 presentations and 5,064 ModPos reads with zero replay
overruns, sequence/palette mismatches, or renderer fallbacks; its exact
capture replayed byte-for-byte. The selected 0x0200 final D3D readbacks are
shown above. Raw exact and camera-source D3D readback SHA-256 values are
`180c69d2f62f2afc8fddf2d3624716e9a02a07f0a23b131b1a4b0178000e870e` and
`5d14fb4e0e87505b8b6446dae1c01ccd772ff11ab3182188d7533e53cff2ca4e`.

The late P1 replay contains changing DAC palette states during the flash
sequence. Exact and camera-source replay palettes match byte-for-byte across
all aligned presentations. A D3D readback selected by the recorded palette
hash `f5eae5f634d97a8e` captured presentation 1869 at ModPos `0x033D` in both
routes; both final frames resolve near-white:

| Exact P1 flash | Camera-source P1 flash |
|---|---|
| ![Exact P1 late palette flash](lighting-shadow-captures/P1-late-flash-f5eae-exact-2026-12-03.png) | ![Camera-source P1 late palette flash](lighting-shadow-captures/P1-late-flash-f5eae-camera-source-2026-12-03.png) |

Because the exact/classic control shows the same near-white flash and the
camera replay uses identical palette bytes at that presentation, this capture
does not indicate palette-stream corruption. The white-palette diagnostic did
not arm at `0x033E` because that phase is not a uniform all-63 palette; the
palette-hash selector provided a precise capture instead. PNG SHA-256 values
are `9b4da62e3c7f33a8892fa9c8fa550ff6b0136bf3f4821f2b0fe708467dc8a31a` and
`f9aaf626bf3d8c3f471fdb33b7870b1c6af4dc28e4eb858a9e134cbb6d54bf10`.
The replay outputs are under
`port/build/p1_flash_d3d_palettehash_20261203/`.

To reproduce the palette-selected exact/camera target capture:

```powershell
.\port\tools\validate\reference_modpos_read_replay.ps1 `
  -Scene P1 `
  -OutputDirectory .\port\build\p1_flash_d3d_palettehash_20261203 `
  -CameraSourceReplay `
  -PresentedReadbackPaletteHash 0xf5eae5f634d97a8e `
  -Workers 4 `
  -TimeoutSeconds 600
```

This fixes the stale-source compositing defect for P1's copied cut bands. It
does not establish complete phase coverage, historical image parity, art
approval, or broad CPU performance qualification.

### 12.168 P1 cut-band HDR composition and late-flash replay (2026-12-03)

Review of the P1 output path found that the initial 50% linear-light blend
decoded the already tone-mapped RGBA destination. The cut bands were
translucent, but the operation did not follow the architecture's HDR
compositing order. The compositor now reconstructs each covered camera-lit
pixel's current linear radiance from the retained lighting samples (or the
validated temporal resolve history), blends the palette-resolved effect color
at 50% opacity, then applies the selected exposure/tone map once. It uses the
existing raster/refinement/history buffers and overlay scratch; it adds no
per-frame allocation. Indexed background pixels without HDR geometry keep
their palette presentation behavior.

The focused renderer fixture now checks the output against the analytic
scene-linear blend and ACES/sRGB reference to within one final sRGB byte, in
addition to proving the result differs from the opaque effect color and the
unmodified geometry. Release `enhanced_renderer.unit` passed after rebuilding
the test target. The Reference Release target also rebuilt successfully.

A current-binary P1 event replay captured 1,906 presentations and 5,061
ModPos reads. Exact capture/replay was byte-identical; exact/camera presentation
sequences and palette bytes matched on every aligned frame; replay overruns
and enhanced renderer fallbacks were zero. The selected `0x0200` final D3D
images show the red/blue bands over the lit ring and foreground logo:

| Exact P1 at `0x0200` | Camera-source P1 at `0x0200` |
|---|---|
| ![Exact P1 HDR overlay checkpoint](lighting-shadow-captures/P1-HDR-overlay-0200-exact-2026-12-03.png) | ![Camera-source P1 HDR overlay checkpoint](lighting-shadow-captures/P1-HDR-overlay-0200-camera-source-2026-12-03.png) |

The exact/camera PNG SHA-256 values are
`4477c52c5efcbc16a70c96849c22e411ba6a54cb277fcc7704ea2473dfa77c5f` and
`c6718558953cb6b7920caecef76d36ea3c750e39055a7e3ac33cedaab1f5d58`.

A second full replay selected the late P1 palette hash
`f5eae5f634d97a8e` (presentation 1869, ModPos `0x033D`). It again aligned all
1,906 presentations and 5,052 ModPos reads with zero palette-byte mismatches,
replay overruns, or fallbacks. Classic and camera-source D3D outputs both show
the authored near-white flash; the enhanced image retains lighting contrast
within the flash rather than indicating a corrupted DAC stream:

| Exact P1 flash | Camera-source P1 flash |
|---|---|
| ![Exact P1 HDR flash checkpoint](lighting-shadow-captures/P1-HDR-flash-exact-2026-12-03.png) | ![Camera-source P1 HDR flash checkpoint](lighting-shadow-captures/P1-HDR-flash-camera-source-2026-12-03.png) |

PNG SHA-256 values are
`0fd4ec21e9327f5762a431b674aea8ed837ebe491722067aef4eb26f238796d` and
`9172c55645c3f37e8964d1117f58307be567adfaff78745358464805458feb13`.
The raw readback inputs and replay summaries remain in ignored
`port/build/p1_linear_overlay_validation_20261203/` and
`port/build/p1_linear_flash_validation_20261203/`.

Three sequential paced P1 camera-source runs used the current Release
Reference binary, fixed quality, scale 1, four workers, and live audio on an
AMD Ryzen 5 3600. All reached ModPos `0x0400`; each reported zero renderer
fallbacks and audio underruns. Presentation p99 values were 16.175, 16.020,
and 15.937 ms (median 16.020 ms; maximum 16.175 ms). A same-binary exact
control also reached `0x0400`, reported zero audio underruns, and ended its
audio timeline at 25,678,095 us. Two camera-source timelines ended at the same
audio position; the first ended at 25,658,571 us, 19,524 us earlier. The
presentation endpoint is consistent, but audio-timeline endpoint agreement is
not yet consistent. This is a P1 four-worker result for this CPU and capture
setup, not an audible synchronization check or cross-CPU guarantee.
The current Reference executable SHA-256 is
`938276e91e01bc1f0078240784f7276b18e8caca47efdb5e050a2b4ce3e3e301`.

The rerun addresses the reported P1 overlay and late-flash appearance. Broad
scene art approval, historical full-scene parity, endpoint-audible
synchronization, and performance qualification on other CPUs remain open.

### 12.169 P1 post-flash final-output check (2026-12-03)

A fresh current-binary P1 replay captured the actual presented D3D target at
ModPos `0x033E`, immediately after the bright `0x033D` flash. The end-window
capture shows the ring and authored blue/red scene colors back at their normal
late-scene levels. The preceding bright frame is a short authored palette
flash: exact and camera-source playback supplied identical palette bytes at
all aligned presentations, and the flash checkpoint matches the exact-control
appearance. The late-scene capture therefore provides no evidence of a
persistent palette upload or conversion fault.

The paired event replay aligned all 1,907 presentations and 5,088 ModPos reads,
with zero sequence or palette-byte mismatches, replay overruns, or renderer
fallbacks. It rendered 1,453 lit, depth-tested frames. The selected final
1280x800 camera-source D3D readback at `0x033E` has SHA-256
`4a3a318c1c62c0ea00058f5c506cc7d8b69ec6e0ca91f6113c8f10a47a1f84ac`; the
archived PNG conversion has SHA-256
`043ef7b6adcea88d5b1cef00122cf185bc4d139424bb2ab9b5d0e2a5592a8d65`.

![P1 camera-source final D3D target immediately after the late flash](lighting-shadow-captures/P1-post-flash-033E-camera-source-2026-12-03.png)

The replay artifacts remain under
`port/build/p1_late_flash_recheck_20261203/`. The cut-band path continues to
blend at 50% opacity in scene-linear HDR as recorded in §12.168; this selected
late frame is a palette/flash diagnostic, not a full-scene visual sign-off.

### 12.170 P1 paired exact/camera audio and frame-time repeat (2026-12-03)

Three fresh paired live runs used the current Release Reference executable
(`938276e91e01bc1f0078240784f7276b18e8caca47efdb5e050a2b4ce3e3e301`), an
AMD Ryzen 5 3600, fixed quality at scale 1, four workers, and live audio. Each
same-host exact control and camera-source run reached ModPos `0x0400`; the
camera-source runs each presented 1,906 frames, including 1,452 lit frames,
with no enhanced-frame gaps, renderer fallbacks, or audio underruns.

| Paired run | Exact audio terminal | Camera-source audio terminal | Presentation p99 | New-renderer p99 |
|---|---:|---:|---:|---:|
| 1 | 25,658,571 us | 25,658,571 us | 16.297 ms | 16.468 ms |
| 2 | 25,678,095 us | 25,658,571 us | 16.394 ms | 16.521 ms |
| 3 | 25,658,571 us | 25,658,571 us | 16.328 ms | 16.429 ms |

The paired audio timelines agree in two of three runs. In the remaining run,
camera-source ends one tracker row (19,524 us) before its exact control. Both
still reach the terminal ModPos and report zero underruns. This small sample
does not establish the cause of the one-row difference, and endpoint-audible
synchronization is not verified by these timeline captures. The presentation
and new-renderer p99 measurements stay below 16.667 ms in all three paired
runs. A separate current-binary P1 live run measured 16.874 ms presentation
p99 and 17.426 ms new-renderer p99, so sustained P1 performance is not yet
qualified against the 16.667 ms target.

Reproduce each pair with:

```powershell
.\port\tools\validate\camera_source_live_scene.ps1 `
  -Scene P1 `
  -OutputDirectory .\port\build\lighting_l15_p1_sync_paired_20261203 `
  -Workers 4 `
  -CompareExactControl
```

The repeated run artifacts are under
`port/build/lighting_l15_p1_sync_paired{,_run2,_run3}_20261203/`. The timing
result is from the current executable and does not replace the earlier
unpaced event replay or establish synchronization at the audio device output.

### 12.171 P1 camera-light exposure and flash-color follow-up (2026-12-03)

The paired captures confirm the palette stream itself remains correct, but
the previous post-flash camera-source image was too dark to preserve the
authored late-scene colors clearly. P1's camera-source profile now uses a
scene-specific exposure scale of `1.8`; the camera point light, its radiometry,
the scene-linear overlay blend, and the exact/classic renderer are unchanged.
This is a display-preview calibration for P1's low-luminance authored palette,
not a claim that the legacy art has physically calibrated exposure data.

The red/blue cut bands still blend once at 50% opacity in scene-linear HDR
before tone mapping. The selected `0x0200` exact/camera D3D images retain the
foreground geometry and logo while allowing the band colors through:

| Exact P1 at `0x0200` | Camera-source P1 at `0x0200`, exposure 1.8 |
|---|---|
| ![Exact P1 overlay at 0x0200](lighting-shadow-captures/P1-exposure18-overlay-0200-exact-2026-12-03.png) | ![Camera-source P1 translucent overlay at 0x0200](lighting-shadow-captures/P1-exposure18-overlay-0200-camera-source-2026-12-03.png) |

At the end of the scene, exposure 1.8 restores visibility to the ring and the
blue/red scene colors on the frame immediately after the flash (`0x033E`):

| Exact P1 after flash | Camera-source P1 after flash, exposure 1.8 |
|---|---|
| ![Exact P1 after the flash](lighting-shadow-captures/P1-exposure18-postflash-033E-exact-2026-12-03.png) | ![Camera-source P1 after the flash, exposure 1.8](lighting-shadow-captures/P1-exposure18-postflash-033E-camera-source-2026-12-03.png) |

`0x033D` alone does not uniquely identify the near-white flash: the palette
changes during that ModPos. The replay therefore selected the known flash by
palette hash `f5eae5f634d97a8e`. Exact and camera-source D3D targets both show
the authored near-white flash; all 1,907 presentations and 5,067 ModPos reads
aligned, exact capture/replay was byte-identical, and palette-byte mismatches,
replay overruns, and renderer fallbacks were zero. The post-flash replay also
aligned 1,907 presentations and 5,064 reads with the same zero-error counts.

| Exact P1 flash | Camera-source P1 flash, exposure 1.8 |
|---|---|
| ![Exact P1 palette-hash-selected flash](lighting-shadow-captures/P1-exposure18-flash-exact-2026-12-03.png) | ![Camera-source P1 palette-hash-selected flash](lighting-shadow-captures/P1-exposure18-flash-camera-source-2026-12-03.png) |

The analytic renderer fixture now includes the profile exposure in its
scene-linear blend oracle, and the full Release Unit suite passes 107/107
(the AVX2-only CPU crosscheck is skipped by its existing feature gate). These
captures resolve the reported P1 brightness and palette appearance at the
selected phases; broader P1 art review and full-scene timing qualification
remain open. Replay artifacts are retained under
`port/build/p1_exposure_18_{overlay_replay,flash_replay_rerun,flashhash_replay}_20261203/`.

### 12.172 Initial P1 glass-panel composite attempt (superseded, 2026-12-03)

This checkpoint is historical. Its opaque uncovered-pixel fallback did not
meet the requested translucent tint on both the enhanced object and the
background; section 12.173 records the corrected behavior and current evidence.

The enhanced renderer was applying the 50% red/blue cut-band blend even when
the depth/light buffers had no current camera-rendered surface under a panel.
That composited half of the authored palette color over the camera clear and
made the large, empty panel regions look muddy. The compositor now uses the
scene-linear 50% blend only where a current HDR geometry sample exists; where
there is no enhanced surface, it presents the effect's palette color directly.
This keeps the authored color over empty background while retaining the
translucent panel over the lit P1 head/ring. The indexed exact path, source
palette and logo ordering are unchanged.

The renderer unit fixture now checks both paths: the covered geometry pixel
matches the analytic 50% scene-linear HDR blend within one output byte, and a
panel pixel without geometry retains its palette-resolved color within one
byte. `.\port\build.ps1 -Config Release -Test` rebuilt the Release targets
and passed 107/107 tests; `cpu_renderer.crosscheck` was skipped by the existing
AVX2 feature gate. No performance gain is claimed from this visual correction.

A fresh exact-capture/event-replay and camera-source replay used the patched
Release Reference executable (`0e3df52e50b672effdd2297cb966a97990c7e53f5b24d320b2dded72123c8e4f`).
All 1,907 presentations and 5,061 ModPos reads aligned; exact capture/replay
was byte-identical, palette/sequence mismatches and replay overruns were zero,
and the camera renderer reported 1,453 lit frames with zero fallbacks. Exact
and camera D3D readbacks were selected at `0x0200`; their SHA-256 values are
`4477c52c5efcbc16a70c96849c22e411ba6a54cb277fcc7704ea2473dfa77c5f` and
`5e488dcfce21c964a70b41c6825c4853042b1e8a8d88e6efaaf230a6a74789cc`.

| Exact P1 at `0x0200` | Camera-source P1 at `0x0200` after panel fix |
|---|---|
| ![Exact P1 glass panels](lighting-shadow-captures/P1-glass-panels-exact-0200-2026-12-03.png) | ![Camera-source P1 glass panels](lighting-shadow-captures/P1-glass-panels-camera-source-0200-2026-12-03.png) |

The camera-source readback restores saturated panel colors in regions with no
enhanced surface and retains the translucent mix where lit geometry lies
behind the effect. This is a focused P1 checkpoint, not full-scene art approval
or a new sustained-frame-time qualification. Raw paired replay and D3D
readbacks are preserved under
`port/build/p1_glass_panels_fix_20261203/`.

### 12.173 P1 pane tint and dissolve reveal (2026-12-03)

The enhanced camera-source P1 path now maps the authored left/right cut spans
to named blue and red pane tints. It applies a 50% alpha composite in linear
display light after the lit image has been tone-mapped, so the same pane pass
tints both camera-lit pixels and indexed background pixels. The lit object's
left screen half receives the blue tint and its right screen half receives the
red tint; the background retains the original animated P1 cut contours. The
tint colors are sRGB `(24, 80, 224)` and `(224, 40, 16)`. Pane coverage comes
from the existing P1 indexed-span operations and current geometry sample
generations. No per-frame allocations are added. The exact DOS-compatible
renderer, indexed palette operations, and sprite ordering remain unchanged.

P1's three `_wlk` reveal stages also reach the enhanced path. At each original
`.znika` stage, the scene submits the current 64,000-byte indexed image as its
reveal mask. After camera geometry, pane overlays, and legacy sprites are
composed, zero-indexed pixels resolve through the current palette entry 0.
This preserves palette changes during the flash and reveal sequence. The exact
product callback is a no-op, so the archival output path is untouched.

The focused renderer fixture verifies blue and red tint independently over
geometry and background, the 50% linear-light blend, and reveal behavior with
a non-black palette entry 0. `.\port\build.ps1 -Config Release -Test` passed
107/107 tests; `cpu_renderer.crosscheck` was skipped by its existing AVX2
feature gate. No frame-time improvement is claimed; the full P1 replay is
visual and timeline evidence, not sustained performance qualification.

Release Reference replays at `0x0018` (reveal) and `0x0200` (panes) used
executable SHA-256
`daef314f11ff6d02d686fe3d825a986329cc9ec4e94d4108ae71c9b3db18d39f`. The
reveal replay aligned 1,907 exact/camera presentations and 5,073 ModPos reads;
the panel replay aligned 1,906 presentations and 5,076 reads. Both exact
capture/replays were byte-identical, with zero presentation-sequence,
palette-byte, or replay-overrun mismatches. Camera lighting rendered 1,453
reveal-run frames and 1,452 panel-run frames, with zero renderer fallbacks.
Camera presented-readback SHA-256 values are
`3f057bcccf9d4885f2f3dead92a8002b8ccd32d067ee7e6f7464ef5aba6a2cd2` at
`0x0018` and
`3a6cdfb628beb00718d119631070db77d526160aa3e9bd3fc1f91d1fad071e50` at
`0x0200`.

| Exact P1 reveal at `0x0018` | Enhanced P1 reveal at `0x0018` |
|---|---|
| ![Exact P1 reveal](lighting-shadow-captures/P1-reveal-exact-0018-2026-12-03.png) | ![Enhanced P1 reveal](lighting-shadow-captures/P1-reveal-camera-source-0018-2026-12-03.png) |

| Exact P1 panes at `0x0200` | Enhanced P1 pane tint at `0x0200` |
|---|---|
| ![Exact P1 glass panes](lighting-shadow-captures/P1-glass-panels-exact-0200-2026-12-03.png) | ![Enhanced P1 glass panes](lighting-shadow-captures/P1-glass-panels-camera-source-0200-2026-12-03.png) |

This implements a screen-space colored-glass approximation; it does not model
refraction or thickness-dependent absorption. It is a focused P1 visual
checkpoint, not full-scene art approval or sustained frame-time qualification.
Replay and D3D readback artifacts are preserved under
`port/build/p1_reveal_geometry_final_20261203/` and
`port/build/p1_glass_geometry_final_20261203/`.

### 12.174 P1 pane mask and color refinement (2026-12-03)

The initial 12.173 compositor extended tint by screen half across the
camera-rendered object; 12.174 then used fixed sRGB tint swatches. Both are
superseded. The current compositor consumes the original P1 indexed span
operations in order: ADD wraps the palette index as an 8-bit value, and SET
uses the authored edge indices 132 (blue) and 212 (red). The active DAC palette
therefore supplies the tint color for each affected pixel. The same row-span
coverage is applied over the background and lit geometry, preserving the
authored center gap. The source and derived tint are blended at 40% opacity in
linear light. The exact DOS-compatible renderer and its indexed palette path
are unchanged.

The renderer fixture checks palette-derived blue and red blends over geometry
and background, verifies authored edge SET behavior, and compares a center-gap
geometry pixel with its uncomposited tone-mapped radiance. A fresh 1280x800 D3D
presented readback at `0x0200` is compared with the aligned exact frame: RGB
MAE is 9.036 (per-channel 12.53, 9.29, 5.29), versus 44.697 for the preceding
fixed-swatch image using the same readback comparison. The readback SHA-256 is
`4773f99e7af527617a66b1b30223f50d508edbff30cf3f384e68345d422cde82`.

| Enhanced P1 panes using active legacy palette colors, with clear center gap |
|---|
| ![Enhanced P1 palette-derived glass panels](lighting-shadow-captures/P1-glass-panels-camera-source-0200-palette-match-2026-12-03.png) |

The effect remains a screen-space colored-glass approximation without
refraction or thickness-dependent absorption. This visual correction does not
establish a performance improvement or complete P1 art approval. Readback and
replay artifacts are retained under
`port/build/p1_glass_palette_legacy_match_20261203/`.

### 12.175 Reference camera-source GTAO opt-in (2026-12-03)

The enhanced Reference host now exposes optional half-resolution GTAO through
`--lighting-gtao=off|low|high` (off by default; 16 samples for low and 32 for
high). The runtime currently accepts enabled GTAO only with the camera-source
lighting profile, scale 1, fixed quality, depth testing enabled, and AA off.
Those constraints select the single-sample visibility buffer needed for AO
surface reconstruction. Existing forward-plus frames that contain unsupported
or mixed primitives disable GTAO for that frame and retain forward lighting.
P1's signed camera focal values are valid; AO setup uses their magnitudes for
view-space sampling. The exact DOS-compatible path is unchanged. The command
line and validation workflow are documented in `ENHANCED_RENDERER.md`.

The renderer fixture now checks both negative focal lengths with GTAO active
and an unsupported visibility frame where AO must be skipped while forward
radiance remains unchanged. It also checks byte-identical AO output with one
and four workers, plus normal-power-two reconstruction against a `std::pow`
reference. Release Unit passed 107/107 tests; the AVX2-only
CPU cross-check was skipped by its feature gate.

Three alternating paced P1 runs per `off` and `low` used the same Release
executable (`50d35891c0a1a876b465f04b1496bd470cb227ac8b3fee93a7e6e6c8cdefbbf1`),
Ryzen 5 3600, four workers, scale 1, fixed quality, and audio enabled. Every
run reached `0x0400`, reported zero audio underruns, zero frame-ID gaps, and
zero renderer fallbacks. P1 exact/camera event replay also aligned 1,907
presentations and 5,058 ModPos reads with zero palette, sequence, or replay
mismatches; 1,453 frames were lit and depth-tested. The final D3D readback at
`0x0200` has SHA-256
`10e4ff2a61072501ec0ecad0a97e6fedeb402558cf91e91c83f80cbe07c5ea5b`.

| Enhanced P1 with low GTAO at `0x0200` |
|---|
| ![Enhanced P1 low GTAO D3D readback](lighting-shadow-captures/P1-gtao-low-camera-source-0200-2026-12-03.png) |

| Setting | Presentation p99 per run | New-renderer p99 per run | Median new-renderer p99 |
|---|---:|---:|---:|
| GTAO off | 16.518, 16.029, 16.219 ms | 16.893, 16.097, 16.318 ms | 16.318 ms |
| GTAO low | 27.125, 17.590, 19.273 ms | 28.388, 18.660, 19.942 ms | 19.942 ms |
| GTAO high (one run) | 19.242 ms | 19.455 ms | Single run |

The low and high sample counts are functionally validated, but the measured
low-GTAO renderer p99 exceeded the 16.667 ms target in all three runs. GTAO
therefore remains opt-in and is not qualified for real-time P1 playback on
this CPU. One low-GTAO run had a much larger tail, so these results do not
support a speedup or a stable deadline claim. High has one run only and needs
repeated timing validation. The off control also missed its renderer p99
target once, so the baseline itself is borderline. This remains Reference-only
enhanced rendering; it is not shipped in the exact executable. The live host
endpoint and underrun checks do not establish physical DOS timing or
endpoint-audible synchronization. Live runs and aligned replay artifacts are
preserved under `port/build/gtao_p1_*_20261203/`.

A local optimization trial replaced `pow(normalAgreement, 2)` with a square in
the depth/normal-aware upsampler. Three diagnostic runs before the trial
reported GTAO16 raster p50/p95 values of 19.265/21.164, 17.965/23.489, and
18.095/18.590 ms. Three candidate runs reported 18.330/23.382, 21.846/23.599,
and 22.273/27.152 ms. The candidate did not show a repeatable reduction, so the
fast path was removed; the correctness fixture remains. These serially
collected samples have substantial run-to-run variance and are not a frame-time
qualification or evidence of a regression. The GTAO cost remains open for a
better isolated profile and a controlled paired benchmark.

### 12.176 Current-binary P1 playback after pane refinement (2026-12-03)

The final Release Reference executable
(`88a6fdf99613bd1fb6af864f21467a490f120954bf2dc55e249ba344c1a6763c`)
completed one four-worker, scale-1, fixed-quality live P1 run with audio and a
same-host exact control. Both reached `0x0400`; exact-control presentation
metadata and audio terminal positions matched. The camera-source run recorded
1,906 presentations, 1,452 lit renderer frames, zero frame-ID gaps, zero
fallback presentations, and zero audio underruns. Presentation p50/p95/p99 was
14.120/15.421/16.455 ms; new-renderer p50/p95/p99 was
14.327/15.553/16.955 ms on a Ryzen 5 3600.

The pane change did not prevent full scene playback or the endpoint/audio
checks. This is one current-binary run, and the new-renderer p99 remains above
16.667 ms; it does not qualify P1 for the frame-time target or establish
endpoint-audible synchronization. Run summaries and CPU RGBA diagnostic tails
are retained under `port/build/p1_glass_final_full_live_20261203/`. The D3D
readback and muted panel/center-gap review remain in §12.174.

### 12.177 Current-binary P1 playback with legacy palette-derived panes (2026-12-03)

The Release Reference executable
(`74a7c8f9c828a3de5605c16292c39272726094b9b884b2fce80071a7a4021636`)
completed a four-worker, scale-1, fixed-quality P1 run with audio and a same-host
exact control. Both reached `0x0400`; exact-control presentation metadata and
audio terminal positions matched. The camera-source run recorded 1,907
presentations, 1,453 lit and depth-tested renderer frames, zero frame-ID gaps,
zero renderer fallbacks, and zero audio underruns. Presentation p50/p95/p99
was 14.137/15.283/16.152 ms; new-renderer p50/p95/p99 was
14.309/15.409/16.249 ms on a Ryzen 5 3600. This is a single run, so it is not
frame-time qualification or proof of a performance improvement.

Exact capture and camera replay aligned 1,905 presentations and 5,063 ModPos
reads with zero palette, sequence, or replay-overrun mismatches. The D3D
presented readback at `0x0200` was captured from that executable. The visual
comparison and hashes are recorded in §12.174; artifacts are retained under
`port/build/p1_glass_palette_final_live_20261203/` and
`port/build/p1_glass_palette_legacy_match_20261203/`. Endpoint checks do not
establish physical DOS timing or endpoint-audible synchronization, and the
screen-space glass still does not model refraction or thickness-dependent
absorption.

### 12.178 Current P1 post-flash palette and pane checkpoint (2026-12-03)

A current-binary exact capture and per-read event replay at the P1 `0x033E`
post-flash checkpoint used Release Reference executable
`74a7c8f9c828a3de5605c16292c39272726094b9b884b2fce80071a7a4021636`. Exact
capture and replay matched byte-for-byte; all 1,906 presentations and 5,058
ModPos reads aligned in the camera replay, with zero presentation-sequence,
palette-byte, or replay-overrun mismatches. Camera lighting rendered 1,452
frames, all depth-tested, with zero renderer fallbacks. The selected camera
presented readback SHA-256 is
`28d6788beffbde04f8a67f5086593d1a82578d558bbcff749f7ebc48c5ae4d5d`.
Against the paired 320x200 exact indexed frame, the readback has RGB MAE 8.911
(per-channel 11.360, 9.499, 5.874); 20,401 pixels have a maximum-channel
absolute difference greater than 16.

| Exact indexed P1 at `0x033E` | Enhanced camera-source presented P1 at `0x033E` |
|---|---|
| ![Exact P1 post-flash frame](lighting-shadow-captures/P1-post-flash-exact-033E-2026-12-03.png) | ![Enhanced P1 post-flash presented frame](lighting-shadow-captures/P1-post-flash-camera-source-033E-2026-12-03.png) |

This checkpoint shows the scene colors restored after the flash and preserves
the blue/red pane character around the central eye geometry. It is not a
uniform-palette flash frame: the replay found no uniform-palette presentations
in this capture, and this one phase does not qualify every palette transition
or provide full-scene art approval. The raw replay and D3D readback remain in
`port/build/p1_glass_palette_late_20261203/`.

### 12.180 P1 repeated ModPos during late flash (2026-12-03)

A readback selected by ModPos `0x033D` alone captured an ordinary dark
presentation, not the near-white late flash. P1 can present multiple frames
at the same ModPos, so the ModPos selector does not uniquely identify this
phase. Its D3D readback remains useful as a non-flash frame check, but is
superseded for flash review by the palette-hash-selected result in §12.181.
The current-binary capture and replay still aligned 1,907 presentations and
5,058 ModPos reads, with zero sequence/palette mismatches, replay overruns, or
renderer fallbacks. Its raw artifacts are under
`port/build/p1_glass_palette_flash_20261203/`.

### 12.181 Current P1 palette-hash-selected late flash (2026-12-03)

The current Release Reference executable
(`74a7c8f9c828a3de5605c16292c39272726094b9b884b2fce80071a7a4021636`) was
replayed with D3D readback selected by the actual late-flash palette hash
`0xf5eae5f634d97a8e`. Exact capture and replay matched byte-for-byte; all
1,906 presentations and 5,058 ModPos reads aligned in camera replay, with zero
sequence, palette-byte, or replay-overrun mismatches and zero renderer
fallbacks. The selected exact and camera-source 1280x800 targets both show the
near-white flash. RGB MAE is 2.268 (per-channel 2.376, 2.003, 2.426); maximum
per-channel difference is 8, and no pixel differs by more than 16. The exact
and camera-source raw target hashes are
`c55a56b383f6701776bce113c7f201f6ddb49a9d6db4741a9f8d41d06620e71b` and
`aaa9d06c7eb51c7ad40d963e6d2b85abba2204be8318eb7977e3512d6cb4ca49`.

| Exact P1 palette-hash-selected flash | Enhanced P1 palette-hash-selected flash |
|---|---|
| ![Exact P1 late-flash D3D target](lighting-shadow-captures/P1-late-flash-hash-exact-2026-12-03.png) | ![Enhanced P1 late-flash D3D target](lighting-shadow-captures/P1-late-flash-hash-camera-source-2026-12-03.png) |

The current pane compositor therefore preserves this flash presentation's
near-white appearance and matches the exact target within eight RGB levels.
This verifies one hash-selected phase only; it does not qualify every flash
state or constitute full-scene art approval. Capture and readback artifacts
are retained under `port/build/p1_glass_palette_flashhash_20261203/`.

### 12.182 Current-tree Release All validation (2026-12-03)

After the P1 palette-derived pane implementation and current flash-readback
review, `.\port\build.ps1 -Config Release -Test -TestSuite All` completed with
204 tests discovered, 204 passed, zero failed, and two feature/input skips:
`cpu_renderer.crosscheck` (AVX2 unavailable to the test process) and
`pal.repro` (archival P3/P4/P8 OMF inputs absent). The rebuilt Release
Reference executable hash remains
`74a7c8f9c828a3de5605c16292c39272726094b9b884b2fce80071a7a4021636`, matching
the P1 replay and D3D readback evidence above. This validates the current
repository suite and binary; it does not close visual approval, endpoint-
audible synchronization, or representative-CPU performance qualification.

### 12.183 P1 palette-calibrated camera-light experiment (superseded 2026-12-04)

This experiment applied tuned camera lighting to P1. It is retained as historical
evidence; the enhanced default now uses P1's palette-authored appearance as
recorded in §12.184.

P1 camera-source geometry now uses a scene-specific palette-calibrated ambient preview: linear
color `(0.60, 0.96, 0.75)` at `3.0 W/m²`. The camera point light, exposure,
pane span mask, 40% linear-light pane blend, reveal, indexed output, and exact
renderer are unchanged. This tunes the enhanced ring toward the authored
bronze palette while retaining camera-space lighting and per-pixel shading.
The warm-fill values are an artist calibration; the archival content has no
physical radiometry.

The current Release Unit run passed 107/107 tests; the subsequent full Release
All suite passed 204/204 with two documented skips: `cpu_renderer.crosscheck`
(AVX2 unavailable) and `pal.repro` (archival P3/P4/P8 OMF inputs absent). A
fresh exact P1 capture and current-binary camera-source event replay used four
workers and matched all 1,907 presentations and 5,064 ModPos reads. Exact capture/replay
bytes matched, palette and presentation sequence mismatches were zero, and all
1,453 lit frames completed without renderer fallback. At the aligned post-flash
frame `0x033E`, the indexed-resolved exact/camera pair measured RGB MAE
`6.87/255` overall and `9.69/255` across the ring ROI. The separately captured
previous P1 preview measured `8.91/255` overall; because that is not a same-input
A/B run, it is not evidence that the new fill alone caused the lower error.

| Exact P1 at `0x033E` | Enhanced P1 at `0x033E` |
|---|---|
| ![Exact P1 legacy-look sample](lighting-shadow-captures/P1-legacy-look-match-exact-033E-2026-12-03.png) | ![Enhanced P1 legacy-look sample](lighting-shadow-captures/P1-legacy-look-match-camera-source-033E-2026-12-03.png) |

The selected 1280x800 presented readback at `0x0200` was captured with SHA-256
`16fb869b138ca75922a1963f5d4bed64fa76796cacc14ae183562114e3383fed`. The
full-run executable SHA-256 is
`b392b26ec7d24b99eba4b5018e9fa54c9cb8e4b9bcc1b6dc4ba266db73009987`. These
checks validate the current profile and timeline route; human art approval,
controlled same-input visual A/B, endpoint-audible sync, and sustained frame
time qualification remain open L15 gates.

### 12.184 Enhanced default restores the P1 authored palette (2026-12-04)

The enhanced default is now `camera-source-legacy-p1-preview`. At P1 scene entry,
it keeps the palette-authored ring and glass treatment and skips camera-source
lighting; at P2 and later supported 3D scenes it selects the camera-source
profile. The explicit `camera-source-preview` option retains the prior lit P1
preview. The exact/shipped renderer is unchanged. This choice addresses P1 art
parity rather than extending a synthetic light model over effects whose colors
are authored by the original palette and glass spans.

The current Release Unit suite passed 107/107 tests (one platform-dependent
AVX2 check skipped). The full Release Integration suite passed 88/88 tests;
`pal.repro` was skipped because archival OMF inputs are absent. The latest
four-worker, audio-enabled P1 run matched a same-host exact control at both
presentation endpoints and the audio terminal `0x0400`; each reported 1,158,948
device frames and zero underruns. The enhanced run had 1,906 presentations,
1,452 renderer-frame events, zero fallback frames, and zero camera-light
evaluations. Presentation p50/p95/p99 was 14.184/15.017/15.535 ms on a Ryzen 5
3600. This is a single run, not a repeatable performance qualification or
endpoint-audible synchronization check. The renderer validator now uses the
explicit `lighting_evaluations` counter instead of `shaded_samples`, which also
counts palette/index raster work.

Exact and enhanced captures at `0x0018`, `0x0100`, `0x0200`, and `0x033E` are
retained below. The exact-trace samples at `0x0018` and `0x0100` align 51/335
presentations with zero sequence mismatch and no fallback; their RGB MAE is
0.85/255 and 2.72/255, respectively. Same-input sample replay reports RGB MAE
of 3.52/255 overall, 3.95/255 in the ring ROI,
and 3.27/255 across the pane ROIs at `0x0200`; at `0x033E`, overall MAE is
2.86/255 and the ring/post-flash ROI is 2.62/255. These are close image
comparisons, not exact pixel equality or human art approval. The sample replay
had zero route fallback and sequence mismatch. The current-binary full P1
prefix replay aligned 1,878/1,878 exact-control presentations through the final
P1 presentation at `0x033E`, consuming 5,027/5,064 ModPos reads with zero
overruns, sequence mismatches, or fallback frames. All 1,878 aligned palette
hashes matched the exact control; 1,862 indexed-frame hashes differed, as
expected from the enhanced geometry rasterizer. This confirms palette stability
through the full P1 scene prefix without claiming pixel-identical geometry.
Full live playback confirms same-host timeline/audio terminal alignment through
the P1 endpoint; endpoint-audible sync, repeated timing, and cross-CPU timing
remain open.

| Exact P1 reveal at `0x0018` | Enhanced default P1 reveal at `0x0018` |
|---|---|
| ![Exact P1 reveal](lighting-shadow-captures/P1-legacy-look-default-exact-0018-2026-12-04.png) | ![Enhanced P1 reveal](lighting-shadow-captures/P1-legacy-look-default-enhanced-0018-2026-12-04.png) |

| Exact P1 head/ring at `0x0100` | Enhanced default P1 head/ring at `0x0100` |
|---|---|
| ![Exact P1 head and ring](lighting-shadow-captures/P1-legacy-look-default-exact-0100-2026-12-04.png) | ![Enhanced P1 head and ring](lighting-shadow-captures/P1-legacy-look-default-enhanced-0100-2026-12-04.png) |

| Exact P1 at `0x0200` | Enhanced default P1 at `0x0200` |
|---|---|
| ![Exact P1 default-profile comparison](lighting-shadow-captures/P1-legacy-look-default-exact-0200-2026-12-04.png) | ![Enhanced P1 default-profile comparison](lighting-shadow-captures/P1-legacy-look-default-enhanced-0200-2026-12-04.png) |

| Exact P1 at `0x033E` | Enhanced default P1 at `0x033E` |
|---|---|
| ![Exact P1 post-flash comparison](lighting-shadow-captures/P1-legacy-look-default-exact-033E-2026-12-04.png) | ![Enhanced P1 post-flash comparison](lighting-shadow-captures/P1-legacy-look-default-enhanced-033E-2026-12-04.png) |

The live capture used executable SHA-256
`e500e1b08dd827628a3477a95185f26bd01e4395aa7a39ef8c15f6fbc1e2f4ef` and
frame capture SHA-256
`04025e386e30b0df402fde725e981a0d3ca0e5e9cf18f72704b06975689886c2`. The
captured PNGs and replay summaries remain reproducible through
`camera_source_live_scene.ps1` and `camera_source_sample_replay.ps1`. Broader
scene-art approval and repeat timing on additional CPUs remain open L15 gates.

### 12.185 Current-binary paired/scalar lighting repeat (2026-12-04)

The paired GGX Reference executable
(`VOODKA_REFERENCE.exe`, SHA-256
`e500e1b08dd827628a3477a95185f26bd01e4395aa7a39ef8c15f6fbc1e2f4ef`) was
measured in alternating, unprofiled, audio-enabled runs on the Ryzen 5 3600.
All runs used scale 1 and fixed quality: eight workers for P2 and four for
P3/P5. P3/P5 runs used a same-host exact control. The P2 timing validator now
accepts the new default profile startup log and still validates explicit
`camera-source-preview` selection; both branches completed a current live P2
run without fallback or audio underrun.

| Scene/mode | Interval set | p99 per run (ms) | Median (ms) | Endpoint/fallback/audio result |
|---|---|---:|---:|---|
| P2 paired, 8 workers | Presentation | 18.544, 17.883, 17.973 | 17.973 | All reached `0x0B3F`; zero fallback presentations and audio underruns. |
| P2 scalar, 8 workers | Presentation | 14.423, 14.618, 14.435 | 14.435 | All reached `0x0B3F`; zero fallback presentations and audio underruns. |
| P5 paired, 4 workers | New-renderer frames | 14.512, 14.493, 18.660 | 14.512 | All matched exact-control presentation/audio endpoints through `0x1B3F`; zero fallback and underruns. |
| P5 scalar, 4 workers | New-renderer frames | 15.422, 16.309, 15.848 | 15.848 | All matched exact-control presentation/audio endpoints through `0x1B3F`; zero fallback and underruns. |

P2's paired median p99 exceeded the scalar median by 3.538 ms (24.5%) and all
paired samples missed the 16.667 ms target, while the three scalar samples
were below it. P5's paired new-renderer p99 median was 1.336 ms lower than
scalar's, but one paired run reached 18.660 ms. P5's overall presentation p99
remained about 42.9 ms in both modes because 793–796 of roughly 3,420
presentations had no new-renderer interval; compatibility presentations
dominated that tail. P3 was also run in both modes, but its indexed screen-roll
history makes paired GGX ineligible, so those timings are not evidence about the
paired kernel.

These results do not justify a global scalar dispatch change or a
scene-specific override: P2 and P5 move in opposite directions, P5 has one
paired outlier, and only one CPU was tested. Keep the paired kernel
capability-gated and its Reference-only mode override for further
CPU/workload qualification; do not claim a whole-scene speedup. P2's current
paired default misses the frame-tail target on this host. The DOS and shipped
exact renderers are unaffected.

### 12.186 Current-binary P2 four-worker pair-mode repeat (2026-12-04)

To separate the eight-worker result from worker-count effects, the same
Release Reference executable (`e500e1b08dd827628a3477a95185f26bd01e4395aa7a39ef8c15f6fbc1e2f4ef`)
ran six alternating, timing-only P2 playbacks at four workers. All used
`camera-source-preview`, fixed quality, scale 1, live audio, and reached the
pinned `0x0B3F` playback endpoint. Every run reported zero renderer fallbacks
and zero audio underruns. Presentation timing included compatibility frames;
this harness did not run an exact-control capture.

| Mode / run | Presentation p50 / p95 / p99 (ms) | Endpoint / fallback / audio result |
|---|---:|---|
| Paired 1 | 14.286 / 14.288 / 18.849 | `0x0B3F`; 0 / 0 |
| Scalar 1 | 14.286 / 14.293 / 20.810 | `0x0B3F`; 0 / 0 |
| Paired 2 | 14.286 / 14.289 / 18.966 | `0x0B3F`; 0 / 0 |
| Scalar 2 | 14.285 / 19.534 / 25.322 | `0x0B3F`; 0 / 0 |
| Paired 3 | 14.286 / 14.287 / 20.096 | `0x0B3F`; 0 / 0 |
| Scalar 3 | 14.286 / 15.497 / 20.268 | `0x0B3F`; 0 / 0 |

The run medians were 18.966 ms paired and 20.810 ms scalar for presentation
p99; paired p99 samples ranged 18.849–20.096 ms and scalar samples ranged
20.268–25.322 ms. All six p99 values missed the 16.667 ms target. This
four-worker result differs from the eight-worker series in §12.185, where
scalar's p99 median was lower. It also does not qualify four-worker playback
or identify a mode that meets the budget. Keep mode selection explicit and
capability-gated while investigating worker scheduling and collecting other
CPU/workload results; do not infer a global pair-mode win from this host.
Per-run capture summaries and timing-only timeline traces are retained under
`port/build/lighting_p2_4w_{paired,scalar}{,_r2,_r3}_20261204/`.

### 12.187 Current-binary P2 paired/scalar replay of one frozen event trace (2026-12-04)

The pair-mode validation control is now exposed by
`port/tools/validate/camera_source_sample_replay.ps1` as
`-LightingPairMode paired|scalar`; it verifies the selected mode in the
application log and records it in `aligned-sample-summary.json`. Paired and
scalar verification runs against the same current exact P2 capture both
reached `0x0B3F`, matched all 3,512 aligned prefix presentations, reported no
presentation mismatches or renderer fallbacks, and produced the same enhanced
sample SHA-256 `504fbf055830240973d6e9bd55cd7879fc7ef9e941bb2f3e97c9dc30a6cca3ec`.
The sample ends at the P2 boundary, so it consumes the expected trace prefix
(10,466 of 10,486 ModPos reads) without overrun; `modpos_read_trace_complete`
is correctly false for that prefix.

For timing, paired and scalar then replayed the same frozen exact timeline and
all 10,486 per-read ModPos events at eight workers on the Ryzen 5 3600. Each
run rendered 3,518 presentations and all three repetitions per mode consumed
the same trace with zero overruns. Every `frames.raw` stream was byte-identical
across all six runs, with SHA-256
`004f061227a12a3840e7ec08240755f216695c74f1ea6d0d7c25fe007935ed2d`.
The exact source capture was made by the same Release binary
(`e500e1b08dd827628a3477a95185f26bd01e4395aa7a39ef8c15f6fbc1e2f4ef`).

The table gives nearest-rank QPC presentation-interval p50/p95/p99 per run;
the next table summarizes raster wall time and summed material-shading worker
CPU time across those same 3,518 frames.

| Mode / run | QPC interval p50 / p95 / p99 (ms) |
|---|---:|
| Paired 1 | 8.096 / 10.144 / 19.713 |
| Paired 2 | 7.619 / 9.606 / 18.678 |
| Paired 3 | 7.403 / 9.562 / 18.568 |
| Scalar 1 | 8.813 / 11.184 / 23.265 |
| Scalar 2 | 8.272 / 9.857 / 23.050 |
| Scalar 3 | 8.384 / 10.303 / 22.758 |

| Metric (median of run percentiles) | Paired p50 / p95 / p99 | Scalar p50 / p95 / p99 |
|---|---:|---:|
| Raster wall time (ms) | 3.702 / 6.138 / 16.419 | 4.472 / 7.488 / 21.230 |
| Material-shading worker CPU sum (ms) | 26.260 / 33.765 / 39.322 | 35.357 / 47.048 / 54.538 |

On this fixed P2 workload, the paired path lowered the median-of-run QPC
interval p99 by 4.372 ms (19.0%) and raster-wall p99 by 4.812 ms (22.7%), while
the full indexed/palette stream remained byte-identical. However, paired p99
QPC intervals still reached 18.568 ms or higher, above the 16.667 ms target.
This establishes a same-host, same-input paired-kernel improvement over the
scalar oracle; it does not qualify 60 Hz playback, live audio synchronization,
other worker counts, other scenes, or other CPU classes. The paced live-mode
results in §§12.185–12.186 differ by worker count, which remains a separate
frame-time qualification gate. P5 retains one of three new-renderer p99 samples
above budget (§12.185).

The timing replays' logs and CSV summaries are retained under
`port/build/p2_fixed_trace_{paired,scalar}_r{2,3,4}_20261204/`; raw frame files were
removed after their hashes and CSV comparisons were verified. Reproduce the
exact-prefix check with the same exact capture directory and add
`-LightingPairMode paired` or `-LightingPairMode scalar` to
`camera_source_sample_replay.ps1` as appropriate. Its generated PNG and raw
capture outputs are disposable. `.\port\build.ps1 -Config Release -Test
-TestSuite All` completed with 202 passes and two skips: the AVX2-only CPU
crosscheck and `pal.repro`, whose archival P3/P4/P8 OMF inputs are absent.

### 12.188 Paired SSE2 point-light sampling in the camera-source hot path (2026-12-04)

The enhanced renderer now evaluates local point-light direction, length, and
attenuation for two adjacent shaded samples with one allocation-free SSE2
operation. The pair path uses the same squared-distance, square-root,
normalization, source-radius clamp, inverse-square attenuation, and range-window
formulas as `evaluatePointSpotLightSample`. Non-finite, degenerate, subnormal,
or otherwise unsafe inputs go through the scalar evaluator lane by lane. The
camera-source paired GGX path uses this operation for its first camera-coincident
light, reusing both lane attenuations for radiance accumulation; additional
eligible point sources use the same paired sampler. Feature-ineligible raster
work continues through the scalar path. The exact/shipped route and NASM scene
sources are untouched.

The math self-test compares pair and scalar results over 208 distance/radius/
range pairs (416 output lanes), including range cutoffs and source-radius
clamping. It also checks a mixed pair containing a NaN lane and a valid lane,
confirming that per-lane scalar fallback preserves the error result without
discarding the valid sample. The `renderer_lighting.math` and
`enhanced_renderer.unit` tests passed; the latter includes paired/scalar
byte-identical full-frame RGBA checks at one and four workers. Release All then
passed 202/204 tests with zero failures. The two skips are the host-gated AVX2
crosscheck and `pal.repro`, which requires unavailable archival OMF files.
Exact, enhanced, and Reference P1–P8 scene integration checks passed.

Three sequential Release microbenchmark processes on an AMD Ryzen 5 3600 each
ran 500,000 two-lane iterations (one million samples) over a deterministic
128-pair set, with nine alternating paired/scalar timed trials after warm-up.
Paired p50 was 11.07, 10.81, and 10.85 ns/sample; scalar p50 was 13.54, 13.20,
and 13.59 ns/sample. The median-of-process medians was 10.85 versus 13.54
ns/sample (19.9% lower); the median per-process ratio was 0.8173. Each process
produced identical paired and scalar checksums (`25645206.765566710383`). This
measures the local-light math kernel and does
not establish whole-frame or paced-playback improvement.

For visual/deterministic validation, the rebuilt Release Reference binary
(`BD0A813DA6E0F49AB9341C8E0A75125B2A53767B2022494379DAFA44D23977F4`) captured
and replayed a current exact P2 trace with 3,517 presentations and 10,483
ModPos reads; exact capture and replay indexed/palette hashes matched. Paired
and scalar lighting sample replays from that same trace each aligned 3,511
prefix presentations through `0x0B3F`, with zero presentation mismatches,
zero renderer fallbacks, and zero trace overruns. Both produced enhanced sample
SHA-256
`4fd16f807a713071e008c8e505c6ab1b9bf196ee3d724ceef604ff97816b26e9`. The
terminal 320×200 frames were visually inspected and were identical. The paired
sample stops at the P2 boundary by design, so it consumes 10,463 of 10,483
ModPos events and correctly reports an incomplete trace prefix. This does not
qualify live audio synchronization or the 16.667 ms frame-time target; P2's
sustained performance gate remains open.

A separate four-worker scale-1 fixed-quality live run used the same binary and
the exact-control comparison. Both reached presentation and audio terminal
`0x0B3F`; exact presentation metadata matched. The paired run had 3,526
presentations, 3,396 lit renderer frames, zero frame-ID gaps, zero fallbacks,
and zero audio underruns. Presentation p50/p95/p99 was 14.283/14.379/18.243 ms;
new-renderer p50/p95/p99 was 14.283/14.379/18.280 ms. This protects the
timeline/audio gate for that run, but its p99 remains above the 16.667 ms budget
and a single run does not establish sustained frame-time qualification.

Reproduce the P2 visual/scalar A/B with
`reference_modpos_read_replay.ps1 -Scene P2 -CameraSourceReplay` to generate a
current-binary exact trace, then run `camera_source_sample_replay.ps1` twice
against its `capture` directory, selecting `-LightingPairMode paired` and
`scalar` respectively. The ignored current-binary capture and sample artifacts
are retained under `port/build/p2_pair_attenuation_trace_20261204/`,
`port/build/p2_pair_attenuation_paired_20261204/`, and
`port/build/p2_pair_attenuation_scalar_20261204/`.

### 12.189 Current-binary P2 paced pair/scalar repeat after local-light SIMD (2026-12-04)

To check whether the paired local-light kernel changes live P2 timing, six
audio-enabled scale-1 fixed-quality runs used the same Release Reference binary,
four workers, and scene endpoint `0x0B3F` on the Ryzen 5 3600. Each mode completed
the pinned scene window with zero frame-ID gaps, renderer fallbacks, and audio
underruns. The first paired and scalar runs also enabled same-host exact control;
both matched exact presentation metadata and audio terminal ModPos. The other
four runs used the pinned scene endpoint check without the extra exact-control
playback. All six audio timelines reached `0x0B3F`.

| Mode / run | Presentation p99 (ms) | New-renderer p99 (ms) | Presentations | Lit frames |
|---|---:|---:|---:|---:|
| Paired 1 (exact control) | 18.243 | 18.280 | 3,526 | 3,396 |
| Paired 2 | 18.750 | 18.786 | 3,533 | 3,401 |
| Paired 3 | 18.669 | 18.824 | 3,526 | 3,395 |
| Scalar 1 (exact control) | 21.428 | 21.912 | 3,530 | 3,397 |
| Scalar 2 | 16.402 | 16.802 | 3,530 | 3,399 |
| Scalar 3 | 16.830 | 16.951 | 3,530 | 3,399 |

The median-of-run p99 was 18.669/18.786 ms paired and 16.830/16.951 ms scalar
for presentation/new-renderer intervals. The scalar presentation p99 range
(16.402–21.428 ms) spans both sides of the paired range (18.243–18.750 ms),
showing substantial run-to-run variance. The paired mode's kernel microbenchmark
is faster, but this paced series does not establish a full-scene timing benefit;
the paired presentation and renderer medians miss 16.667 ms. Do not mark the P2
performance gate complete or claim a scene-level gain from these results.

The paired runs are retained in
`port/build/p2_pair_attenuation_paired_live_20261204/` and
`port/build/p2_pair_attenuation_paired_live_r{2,3}_20261204/`; scalar runs are
under `port/build/p2_pair_attenuation_scalar_live_20261204/` and
`port/build/p2_pair_attenuation_scalar_live_r{2,3}_20261204/`. All six used
executable SHA-256
`bd0a813da6e0f49ab9341c8e0a75125b2a53767b2022494379dafa44d23977f4`.

### 12.190 P1 legacy texel sampling parity (2026-12-04)

P1's enhanced material now fixes texture sampling to nearest, matching its
indexed legacy texel selection. Other scenes and the global inherited filter
setting remain unchanged. The selection followed a same-executable,
same-captured-timeline A/B at P1 ModPos `0x0018`, `0x0100`, `0x0200`, and
`0x033E`: mean RGB MAE against aligned exact frames fell from 2.519/255 with
bilinear filtering to 2.364/255 with nearest filtering (6.2% lower). Nearest
won at all four checkpoints; per-checkpoint MAEs were
0.659/2.726/3.414/2.658 versus 0.720/3.037/3.449/2.870. This is a visual
parity result, not a performance claim.

The built Release profile was then checked with the sample-replay validator
while the global CLI filter remained at its default `bilinear`; the P1 material
override produced nearest-sampled frames. A fresh exact capture/replay matched
all 1,907 indexed/palette presentations and consumed 5,061 ModPos reads with
zero mismatches or overruns. Four aligned P1 sample replays reached each
checkpoint with zero presentation mismatches and zero fallback frames. Their
post-change exact/enhanced RGB MAEs were 0.719, 2.599, 3.433, and 2.515/255.
Visual review confirms the ring texture and red/blue panes retain the authored
palette treatment and more closely match legacy texel selection. Enhanced
geometry and subpixel raster coverage still differ from the exact renderer;
this does not claim pixel identity or complete art approval.

The Release build succeeded. Focused CTest passed 5/5: enhanced renderer unit
and parallel tests, enhanced P1 scene, Reference assembly P1 scene, and exact
opt-out. The exact/shipped route therefore remains covered and unchanged by the
P1 enhanced material rule. Full-suite and broader scene-art gates remain open.
The current executable SHA-256 is
`18bda2889ff3fc5e81b57758c0d8c958fbb8da7add616f00605eb40ae67ddd1c`; the exact
capture/replay raw SHA-256 is
`6fbc20f0fc38fb445ab71ac611920de581792f681be10e0c384443e43073c238`.

| Checkpoint | Exact P1 | Enhanced P1, nearest material sampler |
|---|---|---|
| Reveal `0x0018` | ![Exact P1 nearest parity reveal](lighting-shadow-captures/P1-nearest-exact-0018-2026-12-04.png) | ![Enhanced P1 nearest parity reveal](lighting-shadow-captures/P1-nearest-enhanced-0018-2026-12-04.png) |
| Head/ring `0x0100` | ![Exact P1 nearest parity head](lighting-shadow-captures/P1-nearest-exact-0100-2026-12-04.png) | ![Enhanced P1 nearest parity head](lighting-shadow-captures/P1-nearest-enhanced-0100-2026-12-04.png) |
| Ring/panes `0x0200` | ![Exact P1 nearest parity ring](lighting-shadow-captures/P1-nearest-exact-0200-2026-12-04.png) | ![Enhanced P1 nearest parity ring](lighting-shadow-captures/P1-nearest-enhanced-0200-2026-12-04.png) |
| Post-flash `0x033E` | ![Exact P1 nearest parity post-flash](lighting-shadow-captures/P1-nearest-exact-033E-2026-12-04.png) | ![Enhanced P1 nearest parity post-flash](lighting-shadow-captures/P1-nearest-enhanced-033E-2026-12-04.png) |

Reproduce the exact input with `reference_modpos_read_replay.ps1 -Scene P1
-CameraSourceReplay`, then run `camera_source_sample_replay.ps1` for the four
ModPos checkpoints against the generated `capture` directory. The validator's
`-EnhancedFilterMode nearest|bilinear` parameter supports same-input sampler
A/B; P1's scene-authored material sampler takes precedence over that inherited
global filter. Captures used above are retained in
`port/build/Release/validation/p1-nearest-final/`.

### 12.191 Selected P1 enhanced look parity (2026-12-04)

The enhanced reference executable now uses a scene-aware camera-input
transform policy by default: P1 uses the original integer/fixed-point
projection in selected-scene and full-demo playback; P3/P4 keep the shared
double-precision projection. Enhanced tiled rasterization, palette-authored
materials, nearest P1 texture sampling, and the ordered red/blue glass spans
remain active. The exact/shipped renderer is unchanged. Explicit
`--enhanced-transform=floating` or `--enhanced-transform=legacy` forces one
transform across all camera-input scenes for comparison.

The P1 choice follows a same-executable, same-captured-timeline comparison with
four workers and P1's `disabled` lighting profile, which isolates geometry and
the palette-authored render. At the reveal, head/ring, pane, and post-flash
checkpoints, mean RGB absolute error fell from 2.333/255 with the floating
transform to 1.130/255 with the selected-scene default (51.5% lower). All four
checkpoint replays shared the same exact capture, timeline, and ModPos-read
trace. The default profile `camera-source-legacy-p1-preview` was separately
replayed through `0x033E`; its enhanced sample hash matched the disabled-profile
sample, confirming that P1 retains the same authored palette output.

| Checkpoint | MAE, selected P1 default | MAE, floating transform | Exact P1 | Selected P1 default | Floating transform |
|---|---:|---:|---|---|---|
| Reveal `0x0018` | 0.323/255 | 0.745/255 | ![Exact P1 reveal](lighting-shadow-captures/P1-look-exact-0018-2026-12-04.png) | ![Selected P1 default reveal](lighting-shadow-captures/P1-look-default-0018-2026-12-04.png) | ![Floating P1 reveal](lighting-shadow-captures/P1-look-floating-0018-2026-12-04.png) |
| Head/ring `0x0100` | 1.583/255 | 2.599/255 | ![Exact P1 head ring](lighting-shadow-captures/P1-look-exact-0100-2026-12-04.png) | ![Selected P1 default head ring](lighting-shadow-captures/P1-look-default-0100-2026-12-04.png) | ![Floating P1 head ring](lighting-shadow-captures/P1-look-floating-0100-2026-12-04.png) |
| Ring/panes `0x0200` | 1.130/255 | 3.402/255 | ![Exact P1 ring panes](lighting-shadow-captures/P1-look-exact-0200-2026-12-04.png) | ![Selected P1 default ring panes](lighting-shadow-captures/P1-look-default-0200-2026-12-04.png) | ![Floating P1 ring panes](lighting-shadow-captures/P1-look-floating-0200-2026-12-04.png) |
| Post-flash `0x033E` | 1.485/255 | 2.584/255 | ![Exact P1 post flash](lighting-shadow-captures/P1-look-exact-033E-2026-12-04.png) | ![Selected P1 default post flash](lighting-shadow-captures/P1-look-default-033E-2026-12-04.png) | ![Floating P1 post flash](lighting-shadow-captures/P1-look-floating-033E-2026-12-04.png) |

The verified exact trace contained 1,906 presentations and 5,058 ModPos reads;
its live capture and deterministic event replay matched byte-for-byte, with
zero mismatches. The enhanced default replay through `0x033E` aligned 1,877
presentations with zero sequence mismatch, fallback, or trace overrun. Focused
Release CTest passed 12/12: enhanced renderer unit/parallel coverage, all P1-P8
scene smokes, Reference assembly P1, and exact opt-out. The Release build
succeeded. Three unpaced same-trace replays per transform, at four workers,
measured median-of-run presentation p99 of 6.841 ms for the selected-scene
default and 6.843 ms for floating. This is a replay-stage diagnostic, not a
live frame-rate qualification; no performance gain is claimed.

A separate live-paced, audio-enabled run with the actual default P1 profile
reached `0x0400` with zero renderer fallbacks and audio underruns. New-renderer
presentation p99 was 15.293 ms on the Ryzen 5 3600. The paired exact control's
audio terminal matched, but its metadata-match flag was false (the initial
ModPos differed), so this run does not establish exact presentation sequence,
historical parity, or endpoint-audible synchronization. The new scene-aware
default removes the selected-scene/full-demo transform-policy difference;
full-demo visual capture and final scene-art sign-off remain open L15 gates.

### 12.192 Scene-aware transform default (2026-12-04)

The default transform policy is evaluated from each transform request's scene
ID. P1 and P8 retain their integer/fixed-point route, while P3/P4 retain the
shared floating transform. This makes selected-scene and full-demo geometry
use the same policy. Explicit
`--enhanced-transform=floating` and `--enhanced-transform=legacy` remain global
overrides. P2/P5 use independent paths, projected-input mode bypasses the
camera transform, and the exact/shipped target remains unchanged.

`enhanced_renderer_scene_depth_selftest` now checks both V1/V2 transform
contracts: scene-aware mode rejects enhanced transformation for P1/P8 but
accepts P3/P4, while explicit floating and legacy modes retain their prior
behavior.

A fresh Release exact P1 capture and ModPos event replay covered `0x0000` to
`0x0400`: 1,906 presentations and 5,052 ModPos reads matched byte-for-byte,
with zero sequence/palette mismatches and zero replay overruns. A camera-source
event replay using the scene-aware default aligned 1,877 presentations and
5,015/5,052 reads through `0x033E`; there were zero presentation mismatches,
zero renderer fallbacks, and 1,443 active enhanced frames. The requested
checkpoint was rendered and the log reported the expected scene-aware policy.
The displayed frame comparison is retained below.

| Exact P1 at `0x033E` | Enhanced scene-aware P1 at `0x033E` |
|---|---|
| ![Exact P1 scene-aware replay at 0x033E](lighting-shadow-captures/P1-scene-aware-exact-033E-2026-12-04.png) | ![Enhanced P1 scene-aware replay at 0x033E](lighting-shadow-captures/P1-scene-aware-default-033E-2026-12-04.png) |

Three matched, four-worker, unpaced event replays per mode produced a stable
but different enhanced sample hash for the scene-aware default
(`08489e1869c634f861f50c853e4a06cfc43ab584d77d92b42c47390c40cd7c0f`) and the
explicit floating override
(`709bdd562157a067560d4f08f3e728347ca7bbc9ec7ce8e5b611e6c0b0a8e614`). Each
run aligned all 1,877 presentations. The recorded presentation-stage
distribution was effectively unchanged:

| Transform | Median p50 | Median p95 | Median p99 | Replays |
|---|---:|---:|---:|---:|
| Scene-aware | 3.96 ms | 6.82 ms | 6.84 ms | 3 × 1,877 presentations |
| Explicit floating | 3.97 ms | 6.82 ms | 6.84 ms | 3 × 1,877 presentations |

These are replay-stage diagnostics, not live frame-rate qualification; no
performance gain is claimed. Release build and focused CTest passed, including
the V1/V2 transform contract, enhanced P1–P8 scene smokes, Reference P1, and
exact opt-out (12/12).

Four current-build, four-worker, scale-1, fixed-quality live P1 runs used the
scene-aware default and reached `0x0400`. Every run matched its exact-control
audio terminal and had zero audio underruns or renderer fallbacks. Three of
four had matching exact-control presentation metadata; in the fourth, startup
ModPos differed while the endpoint matched. The first run and three repeats
measured:

| Run | Presentation p50 | p95 | p99 | New-renderer p99 | Exact metadata match |
|---|---:|---:|---:|---:|---|
| 1 | 14.240 ms | 14.830 ms | 15.305 ms | 15.424 ms | Yes |
| 2 | 14.247 ms | 14.805 ms | 15.085 ms | 15.205 ms | Yes |
| 3 | 14.247 ms | 14.792 ms | 15.124 ms | 15.213 ms | Yes |
| 4 | 14.243 ms | 14.821 ms | 15.218 ms | 15.276 ms | No; startup ModPos differed |
| Median | 14.245 ms | 14.813 ms | 15.171 ms | 15.245 ms | 3/4 |

All four presentation p99 samples were below 16.667 ms on the Ryzen 5 3600.
Additional single-run worker-count diagnostics also reached the endpoint with
matching exact-control audio terminals, zero underruns, and zero fallbacks:
one worker measured presentation/new-renderer p99 of 16.145/16.321 ms, and
eight workers measured 15.003/15.045 ms. These are one run per worker count;
the one-worker result is close to the 16.667 ms ceiling, and the measurements
do not establish repeatable scaling. This is a P1 single-host qualification
only, not a representative-CPU or whole-demo performance claim. Matching audio
terminal positions do not prove endpoint-audible synchronization. Whole-demo
playback, target-class timing, and final scene-art sign-off remain open.
Captures are under
`port/build/Release/validation/p1-scene-aware-live-{current,repeat-02,repeat-03,repeat-04,w1,w8}/`.

### 12.193 Current P3 live and event-replay recheck (2026-12-04)

The current Release executable (`7ec3ce0ad15ae0615712333a913250673db7d2652f2d42713042c7efd5e375d1`) was exercised through the complete P3 scene window. Three live-paced four-worker, fixed-quality camera-source runs reached `0x0D3E`, matched same-host exact-control presentation metadata and audio terminal, and reported zero renderer fallbacks, frame-ID gaps, or audio underruns. They emitted 772–778 lit frames. Median-of-run presentation p50/p95/p99 was 14.260/14.825/15.183 ms; median new-renderer p99 was 15.233 ms. Presentation p99 ranged from 14.856 to 15.209 ms, below 16.667 ms on this Ryzen 5 3600.

A separate exact capture and per-read ModPos event replay covered `0x0B40..0x0D40`: all 932 presentations and 2,501 reads matched with zero replay overruns. The camera-source replay used the same trace and aligned all 932 presentations, with zero presentation-sequence or palette mismatches, 774 lit/depth-tested frames, and zero fallback frames. The D3D-presented 1280x800 frame readback at `0x0D10` had global RGB mean absolute error 3.44/255 and a maximum channel difference of 37 against exact. The P3 structure, authored overlay, and corner emblem are visible in both captures.

| Exact P3 at `0x0D10` | Enhanced P3 at `0x0D10` |
|---|---|
| ![Exact P3 D3D-presented readback at 0x0D10](lighting-shadow-captures/P3-presented-exact-0D10-2026-12-04.png) | ![Enhanced P3 D3D-presented readback at 0x0D10](lighting-shadow-captures/P3-presented-camera-0D10-2026-12-04.png) |

This checkpoint shows the active camera-source path close to exact at this
phase; it does not close P3 full-phase visual review or scene-art approval.
The three timing runs qualify this P3 profile/worker setting on this host only;
they do not qualify other CPU classes or the rest of the lighting workload.
Endpoint-audible synchronization and representative-CPU performance remain
open L15 gates. Source data and run summaries are under
`port/build/Release/validation/p3-scene-aware-{live-current,live-repeat-02,live-repeat-03,event-current}/`.

### 12.194 P8 legacy-look alignment (2026-12-04)

P8's gray metallic ring was visibly blue under the shared cool camera-source
ambient fill, and its floating transform diverged from the legacy projection.
The enhanced-only P8 camera-light profile uses neutral white ambient fill while
keeping the camera-point light active. Scene-aware transform selection now uses
the legacy integer projection for P1 and P8; P3/P4 continue using the shared
floating projection. Explicit `--enhanced-transform=floating|legacy` overrides
remain available. The default profile decision in §12.198 later retained the
authored P8 palette response; the camera-light version remains explicitly
selectable. The exact/shipped route and its palette are unchanged.

A same-binary exact capture and deterministic event replay covered P8
`0x2040..0x2708`: 2,693 presentations and 5,424 ModPos reads matched byte for
byte with zero replay overruns. On that exact trace, enhanced sample replay
through `0x240C` aligned 1,392 presentations with no sequence mismatches,
fallbacks, or trace overruns. The scene-aware transform reduced RGB MAE at
`0x240C` from 12.824/255 with explicit floating projection to 11.783/255
(8.1% lower over the full 320x200 frame and 20.2% lower over the inspected ring
region). At `0x2600`, scene-aware output measured 13.947/255 MAE. These two
checkpoints show improved geometry and a neutral metal appearance; they do not
constitute full-phase art approval or historical parity.

| Checkpoint | Exact P8 | Enhanced P8, scene-aware legacy transform |
|---|---|---|
| Ring/planet `0x240C` | ![Exact P8 at 0x240C](lighting-shadow-captures/P8-parity-exact-240C-2026-12-04.png) | ![Enhanced P8 at 0x240C](lighting-shadow-captures/P8-parity-enhanced-240C-2026-12-04.png) |
| Ring/planet `0x2600` | ![Exact P8 at 0x2600](lighting-shadow-captures/P8-parity-exact-2600-2026-12-04.png) | ![Enhanced P8 at 0x2600](lighting-shadow-captures/P8-parity-enhanced-2600-2026-12-04.png) |

One live-paced, four-worker, scale-1 fixed-quality run reached the same-host
exact-control endpoint at `0x2706`; presentation metadata and audio terminal
matched, with zero renderer fallbacks, frame-ID gaps, or audio underruns.
The final same-binary run matched metadata and audio terminal with zero gaps,
fallbacks, or underruns; presentation p50/p95/p99 was 14.281/14.420/14.514 ms
and new-renderer p99 was 14.514 ms on the Ryzen 5 3600. The historical scene
endpoint is two rows later than this same-host control. This is a single-run,
single-CPU result, not a repeatable performance or endpoint-audible
qualification.

Release CTest passed the enhanced renderer unit test, enhanced P1/P3/P4/P8
scene smokes, Reference assembly P8 scene, and exact opt-out (7/7). Exact and
shipped renderers were not modified. Full P8 phase coverage, visual/art
approval, historical playback parity, endpoint-audible synchronization, and
target-class qualification remain open. Current captures and summaries are under
`port/build/voodka-look-parity-p8-final-20261204/` and
`port/build/voodka-look-parity-p8-live-final-20261204/`.

### 12.195 P5 camera-light look alignment (2026-12-04)

The enhanced P5 camera-point preview lifted the legacy gold surface toward
pale yellow. The P5-only preview intensity is now 1,048,576 W/sr (one eighth
of its previous 8,388,608 W/sr); P2 and the camera-geometry scene profiles are
unchanged. This remains an opt-in enhanced/reference lighting profile. The
indexed exact renderer and its authored palette path were not edited.

A same-binary exact capture and event replay covered P5 through `0x1B40`:
3,423 presentations and 7,406 ModPos reads matched byte-for-byte, with zero
replay overruns. The enhanced camera-source sample through `0x1B3F` aligned
3,417 presentations with no presentation or palette mismatches, no renderer
fallbacks, and active depth-tested frames. Against the aligned exact frame at
`0x1B3F`, the tuned image measured 11.36/255 global RGB MAE. On a gold-surface
sample, the mean RGB moved from `[45.53, 33.77, 8.26]` unlit to
`[61.05, 46.89, 8.81]` with lighting, close to exact `[63.18, 47.30, 9.04]`.
The captured enhanced image preserves a visible gold highlight and darker
surface relief without the previous pale wash:

| Exact P5 at `0x1B3F` | Enhanced P5 at `0x1B3F`, tuned camera light |
|---|---|
| ![Exact P5 at 0x1B3F](lighting-shadow-captures/P5-parity-exact-1B3F-2026-12-04.png) | ![Enhanced P5 at 0x1B3F with tuned camera light](lighting-shadow-captures/P5-parity-enhanced-1B3F-2026-12-04.png) |

The same exact trace was also sampled at earlier P5 phases. All replays had
zero presentation/palette mismatches, zero renderer fallbacks, and active
depth-tested frames. Each captured the final presentation at its requested
ModPos; the varying prefix lengths are shown with full-frame RGB MAE for
context. Because the phases contain different imagery, these MAE values are
not directly comparable across rows.

| Checkpoint | Exact P5 | Enhanced P5, tuned camera light | RGB MAE |
|---|---|---|---:|
| `0x1620`, active torus | ![Exact P5 active torus at 0x1620](lighting-shadow-captures/P5-parity-exact-1620-2026-12-04.png) | ![Enhanced P5 active torus at 0x1620](lighting-shadow-captures/P5-parity-enhanced-1620-2026-12-04.png) | 8.981/255 |
| `0x1900`, mirror | ![Exact P5 mirror at 0x1900](lighting-shadow-captures/P5-parity-exact-1900-2026-12-04.png) | ![Enhanced P5 mirror at 0x1900](lighting-shadow-captures/P5-parity-enhanced-1900-2026-12-04.png) | 10.098/255 |
| `0x1A00`, water/ring | ![Exact P5 water and ring at 0x1A00](lighting-shadow-captures/P5-parity-exact-1A00-2026-12-04.png) | ![Enhanced P5 water and ring at 0x1A00](lighting-shadow-captures/P5-parity-enhanced-1A00-2026-12-04.png) | 16.218/255 |
| `0x1B3F`, gold exit | ![Exact P5 gold exit at 0x1B3F](lighting-shadow-captures/P5-parity-exact-1B3F-2026-12-04.png) | ![Enhanced P5 gold exit at 0x1B3F](lighting-shadow-captures/P5-parity-enhanced-1B3F-2026-12-04.png) | 11.359/255 |

This is a look-alignment improvement on the gold focal surface, not full-frame
pixel parity: the unlit sample's global MAE was 9.40/255 versus 11.36/255 for
the lit sample, and the water, lighting response, and some texture detail
still differ from the indexed renderer. The separate captures previously used
to identify the brighter wash had different exact geometry states, so their
global MAE values are not used as a before/after claim.

Release CTest passed 19/19 focused tests, including enhanced renderer and
lighting math/contract suites, P5 bounds and mirror-sequence tests, enhanced
P5 scene and exit playback, Reference P5 playback, and exact opt-out. A
three-run, four-worker P5 camera-light diagnostic produced 222 presentations
per run, zero renderer fallbacks, and zero audio underruns. Median-of-run
presentation p50/p95/p99 was 11.256/14.536/17.081 ms; renderer-stage p95/p99
was 12.495/13.787 ms on the Ryzen 5 3600. Presentation p99 exceeded 16.667 ms
in two of three runs. This profile-only sample does not establish a performance
change or qualify consistent 60 Hz playback. Full P5 art review, representative
CPU qualification, and endpoint-audible synchronization remain open. Source
captures and benchmark logs are under
`port/build/voodka-p5-look-parity-20261204-tuned-retry/`.

### 12.196 P5 GTAO scene-scale diagnostic (2026-12-04)

The enhanced Reference executable and same-trace validation harness now accept
`--lighting-gtao-radius-meters` / `-LightingGtaoRadiusMeters`, bounded to
0.01–100 m. The override is valid only when GTAO is explicitly set to `low` or
`high`; it defaults to 0.25 m and does not change the exact renderer. The
profile scales depth bias below the chosen radius so the lower bound remains
well-formed. The harness records the selected radius in its replay summary.

The current Release executable (`17c919aee1df6971a6f0ae2a7ab7a161aee1f31aa03394b1d725d10981f81827`)
captured and replayed the full P5 exact input with 3,423/3,423 presentations,
7,409/7,409 ModPos-read events, zero mismatches/overruns, and identical raw
capture/replay hashes. Same-trace four-worker camera-source samples then
replayed through `0x1A00` with 2,549/2,549 aligned presentations and zero
fallbacks for GTAO off, low at 0.25 m, and low at 50 m. The terminal requested
sample was captured as an active renderer frame in all three runs.

At `0x1A00`, default 0.25 m GTAO changed 1,222 pixels against the no-GTAO image
by at most one channel value (mean absolute delta 0.00654/255); exact-image MAE
was 16.21723/255 with GTAO and 16.21708/255 without. At 50 m, 8,472 pixels
changed by at most four channel values (mean delta 0.07446/255), and exact-image
MAE increased to 16.26556/255. Neither tested radius provided a visible
legacy-match improvement. Keep GTAO off for P5 look alignment; retain the
radius override as a diagnostic control for future scene-scale evaluation.

This is one camera angle and one P5 phase, not full-scene visual approval.
No GTAO frame-time benchmark was made, so no performance claim is made. Scene
art approval, broader radius/sample tuning, and target-CPU p95/p99 qualification
remain open. Inputs and summaries are under
`port/build/voodka-p5-gtao-final-20261204/`.

### 12.197 P5 default legacy-look profile (2026-12-04)

The enhanced renderer's default profile is now
`camera-source-legacy-look-preview`. It preserves the authored P1, P5, and P8
palette responses while camera-source lighting remains active by default for
P2, P3, and P4. Explicit `camera-source-preview` remains available for every
supported 3D scene. The updated per-scene scorecard is in §12.199. P5's camera-light preview remains available with
`--lighting-profile=camera-source-preview` or
`--lighting-profile=p5-camera-light-preview`; the earlier
`camera-source-legacy-p1-preview` selector remains available for compatibility.
The exact/shipped renderers are unchanged.

The decision follows a matched Release same-trace comparison on all four P5
phases. Each pair used the same exact capture, timeline, ModPos-read trace,
four-worker scale-1 replay, and requested terminal presentation. Relative to
`camera-source-preview`, the new default reduces full-frame RGB MAE at every
checkpoint:

| Checkpoint | Exact P5 | Enhanced default, legacy-look profile | Camera-source preview MAE | Default / camera-source MAE |
|---|---|---|---:|---:|
| `0x1620`, active torus | ![Exact P5 active torus, legacy-look trace](lighting-shadow-captures/P5-default-legacy-exact-1620-2026-12-04.png) | ![Enhanced P5 active torus, legacy-look default](lighting-shadow-captures/P5-default-legacy-enhanced-1620-2026-12-04.png) | 8.888/255 | 7.843/8.888 (11.8% lower) |
| `0x1900`, mirror | ![Exact P5 mirror, legacy-look trace](lighting-shadow-captures/P5-default-legacy-exact-1900-2026-12-04.png) | ![Enhanced P5 mirror, legacy-look default](lighting-shadow-captures/P5-default-legacy-enhanced-1900-2026-12-04.png) | 10.318/255 | 8.386/10.318 (18.7% lower) |
| `0x1A00`, water/ring | ![Exact P5 water and ring, legacy-look trace](lighting-shadow-captures/P5-default-legacy-exact-1A00-2026-12-04.png) | ![Enhanced P5 water and ring, legacy-look default](lighting-shadow-captures/P5-default-legacy-enhanced-1A00-2026-12-04.png) | 16.217/255 | 13.207/16.217 (18.6% lower) |
| `0x1B3F`, gold exit | ![Exact P5 gold exit, legacy-look trace](lighting-shadow-captures/P5-default-legacy-exact-1B3F-2026-12-04.png) | ![Enhanced P5 gold exit, legacy-look default](lighting-shadow-captures/P5-default-legacy-enhanced-1B3F-2026-12-04.png) | 11.384/255 | 9.416/11.384 (17.3% lower) |

Each legacy-look and camera-source sample replay reached its requested ModPos
with zero presentation mismatch, trace overrun, or renderer fallback. On the
fresh current-binary trace, the P5 legacy-look sample hash is byte-identical to
the explicit `disabled` profile hash (`cadd9aff...`) at `0x1B3F`, confirming
that P5 uses the palette response and enhanced geometry without a second HDR
light resolve. The trace's exact live capture/replay matched 3,423/3,423
presentations and 7,407/7,407 ModPos reads with identical raw hashes.

A paced four-worker audio-enabled P5 run using the legacy-look profile reached
`0x1B3F` with 3,418 presentations, 2,624 geometry route frames, zero frame-ID
gaps, zero lighting frames, zero renderer fallbacks, and zero audio underruns
across 2,246,454 device frames. The audio timeline reached the scene terminal.
New-renderer presentation p99 was 14.576 ms. Overall p99 was 42.915 ms because
compatibility-route presentations still dominate long intervals; this does not
qualify 60 Hz playback. The run did not include a paired live exact-control
endpoint, and visual approval remains open.

Focused Release CTest passed 8/8: enhanced renderer unit/parallel coverage,
lighting contract/AO, application modes, enhanced P2/P5/P5 exit playback, and
exact opt-out. The unit fixture verifies P5 stays palette-only under the new
profile and P2 camera lighting is restored after leaving P5. Scene art review,
full historical playback comparison, audio endpoint comparison against a
current exact control, and representative-CPU timing remain open. Raw inputs
and summaries are under
`port/build/voodka-p5-legacy-look-default-20261204/`.

### 12.198 P8 default legacy-look profile (2026-12-04)

The enhanced default `camera-source-legacy-look-preview` now retains P8's
authored metallic palette response, alongside P1 and P5. P8 remains available
under the explicit `camera-source-preview` profile; the exact and shipped
renderers are unchanged. The decision follows matched exact-trace samples at
the ring/planet and exit phases. Palette-preserving output is materially closer
to exact at both checkpoints:

| Checkpoint | Exact P8 | Enhanced default, legacy-look profile | Camera-source preview MAE | Default / camera-source MAE |
|---|---|---|---:|---:|
| `0x240C`, ring/planet | ![Exact P8 ring/planet](lighting-shadow-captures/P8-default-legacy-exact-240C-2026-12-04.png) | ![Enhanced P8 ring/planet, legacy-look default](lighting-shadow-captures/P8-default-legacy-enhanced-240C-2026-12-04.png) | 13.173/255 | 8.696/13.173 (34.0% lower) |
| `0x2600`, ring/planet exit | ![Exact P8 exit](lighting-shadow-captures/P8-default-legacy-exact-2600-2026-12-04.png) | ![Enhanced P8 exit, legacy-look default](lighting-shadow-captures/P8-default-legacy-enhanced-2600-2026-12-04.png) | 13.726/255 | 9.292/13.726 (32.3% lower) |

The first same-trace comparison uses one exact capture from the current-source
Release Reference build, with the scene-aware P8 transform and four workers.
Each lit and default-profile selected prefix reached its requested ModPos with
zero presentation mismatches, trace overruns, or renderer fallbacks. The exact
capture and event replay matched all
2,714/2,714 presentations and 5,461/5,461 ModPos reads with zero hash mismatch
or overrun. At `0x2600`, the legacy-look profile aligned 2,203 presentations
with zero fallback; its enhanced-sample SHA-256 is byte-identical to the
explicit `disabled` profile (`967a358c874530db0db567df1fbeee52863bc281f3e1cafe9c2210bc1fb2e34f`).
Explicit camera-source lighting also aligned the same 2,203 presentations,
produced a distinct sample hash, and retained depth-tested geometry. Thus the
default changes the shading policy while keeping camera-source preview
selectable.

The profile-routing unit test verifies that P8 remains unlit under the
legacy-look policy and that P2 camera lighting is restored after leaving the
legacy-palette scene. Focused Release CTest passed 7/7: enhanced renderer unit,
app modes, enhanced P2/P5/P8 playback, P5 exit, and exact opt-out. The main Release executable
was held open by an existing startup-configured window, so these checks used an
isolated CMake Release tree; no change was made to the running window.
Full-scene P8 art review, compatible historical playback comparison,
endpoint-audible synchronization, and representative-CPU performance remain
open. Captures and summaries are under
`port/build/voodka-p8-legacy-look-diagnostic-20261204/exact-alt-binary/` and
`port/build/voodka-p8-legacy-look-diagnostic-20261204/sample-legacy-look-alt/`.

### 12.199 Current enhanced-versus-exact scene scorecard (2026-12-04)

This scorecard refreshes selected matched-frame comparisons from the current
source revision using the default enhanced `camera-source-legacy-look-preview`
profile and the same-host exact Reference renderer. It reports **raw color
agreement**, not a perceptual quality rating:

`agreement = 100 * (1 - RGB_MAE / 255)`

RGB MAE is the mean absolute difference over all three 8-bit RGB channels and
all 320x200 pixels. Scores are rounded to two decimals. Checkpoints were
selected per scene and the number and content of checkpoints differ; the mean
is only an average of the listed samples and must not be used as a full-scene
ranking or a substitute for art review.

| Scene | Matched checkpoints and captures | Mean RGB MAE | Raw color agreement |
|---|---|---:|---:|
| P1 | `0x0018` 0.849, `0x0100` 2.720, `0x0200` 3.522, `0x033E` 2.856 ([exact](lighting-shadow-captures/P1-legacy-look-default-exact-0200-2026-12-04.png), [enhanced](lighting-shadow-captures/P1-legacy-look-default-enhanced-0200-2026-12-04.png); see §12.197 for all pairs) | 2.487/255 | 99.02 |
| P2 | `0x0900` 22.058, `0x0B3F` 21.843 ([exact 0x0900](lighting-shadow-captures/P2-scene-score-exact-0900-2026-12-04.png), [enhanced 0x0900](lighting-shadow-captures/P2-scene-score-enhanced-0900-2026-12-04.png), [exact 0x0B3F](lighting-shadow-captures/P2-scene-score-exact-0B3F-2026-12-04.png), [enhanced 0x0B3F](lighting-shadow-captures/P2-scene-score-enhanced-0B3F-2026-12-04.png)) | 21.951/255 | 91.39 |
| P3 | `0x0D10` 3.441 ([exact](lighting-shadow-captures/P3-scene-score-exact-0D10-2026-12-04.png), [enhanced](lighting-shadow-captures/P3-scene-score-enhanced-0D10-2026-12-04.png)) | 3.441/255 | 98.65 |
| P4 | `0x0F10` 16.628 ([exact](lighting-shadow-captures/P4-scene-score-exact-0F10-2026-12-04.png), [enhanced](lighting-shadow-captures/P4-scene-score-enhanced-0F10-2026-12-04.png)) | 16.628/255 | 93.48 |
| P5 | `0x1620` 7.843, `0x1900` 8.386, `0x1A00` 13.207, `0x1B3F` 9.416 ([exact](lighting-shadow-captures/P5-default-legacy-exact-1620-2026-12-04.png), [enhanced](lighting-shadow-captures/P5-default-legacy-enhanced-1620-2026-12-04.png); see §12.197 for all pairs) | 9.713/255 | 96.19 |
| P6 | N/A: indexed bump-map effect, no 3D surface or lighting input | N/A | N/A |
| P7 | N/A: indexed water/ripple effect, no 3D surface or lighting input | N/A | N/A |
| P8 | `0x240C` 8.696, `0x2600` 9.292 ([exact](lighting-shadow-captures/P8-default-legacy-exact-240C-2026-12-04.png), [enhanced](lighting-shadow-captures/P8-default-legacy-enhanced-240C-2026-12-04.png); see §12.198 for both pairs) | 8.994/255 | 96.47 |

P2 has the largest measured gap in this selected sample set (lowest agreement),
followed by P4. This narrows the next visual review to P2 lighting/material
response and P4 scene appearance; it does not establish a whole-scene ordering.
P8's score uses the new palette-preserving default and supersedes older P8
score snapshots that used the explicitly lit profile.

P2/P3/P4 evidence was captured by replaying the current exact Reference build's
ModPos event trace into exact and enhanced outputs. Each exact trace/replay
matched all presentations and ModPos reads with zero hash mismatch or overrun;
the enhanced selected-prefix replay reached its requested checkpoint with zero
presentation mismatch or renderer fallback. P2 exact capture/replay matched
3,522/3,522 presentations and 10,499/10,499 ModPos reads. Its default-profile
replays from that same trace aligned 2,210 presentations through `0x0900` and
3,516 through `0x0B3F`, with zero presentation mismatches, ModPos overruns, or
renderer fallbacks; both current-binary exact controls reproduced the full
indexed/palette stream hash. P3 matched 929/929 and
2,494/2,494; P4 matched 2,559/2,559 and 5,274/5,274. P1, P5, and P8 trace and
replay evidence is recorded in §§12.197–12.198. These deterministic capture
checks establish comparable sample inputs and reproducibility on this host;
they do not establish physical DOS parity, full-scene artistic acceptance,
audio synchronization, or performance qualification. Art review and broad
timeline sampling remain open.

The current-source sample files and trace summaries are under
`port/build/voodka-scene-score-refresh-20261204/`. This scorecard is a
checkpoint report, not a completion claim for lighting architecture gates.

### 12.200 P2 matched-trace intensity check and cross-build exact control (2026-12-04)

The P2 `0x0900` score was the largest current checkpoint gap, so the 4 W/sr
camera-point value was checked against a 2 W/sr candidate using one exact event
trace. The candidate runs used four workers, scale 1, fixed quality, linear
resolve, and the same exact capture SHA-256
`ca7936c202f3ff8652f751c1fe47d42ec4285c600e96195c16dc13bbe49ed8be`. The
cross-build validator first replayed the full exact route in each candidate and
required its complete frame-and-palette stream to match that capture; it then
replayed the enhanced prefix through `0x0900`. Both prefixes aligned all 2,210
presentations through the checkpoint with zero presentation mismatches, ModPos
read-trace overruns, or renderer fallbacks. Each summary records both actual
executable hashes and `cross_executable_exact_control_validated=true`.

At the matched `0x0900` terminal frame, 2 W/sr and 4 W/sr produced identical
8-bit enhanced PNG output and each measured 24.472/255 RGB MAE (90.40 raw color
agreement) against the shared exact frame. The 2 W/sr candidate therefore did
not improve this checkpoint after output quantization; the profile remains at
4 W/sr. This is not a full-scene lighting calibration. In a separate same-trace
profile control from the score refresh, disabling P2 lighting measured
20.333/255 at `0x0900`, lower than the lit preview's 23.697/255. That confirms
the camera light increases raw image error at this checkpoint, even though its
visible surface response is an explicit product requirement. The score remains
a parity diagnostic, not the sole lighting-quality objective. The later
controlled intensity calibration and profile selection are recorded in §12.201;
broader phase sampling and art review remain required before final P2 approval.

The then-current 4 W/sr profile was also replayed through the P2 endpoint `0x0B3F`
on the same exact trace. It aligned 3,516 presentations with zero mismatch,
overrun, or renderer fallback and measured 23.326/255 RGB MAE (90.85 agreement).
Those then-current P2 samples averaged 23.899/255 MAE (90.63 agreement). The
later calibrated profile and updated scores are recorded in §§12.199 and
12.201. The exit pair shows that geometry and lighting remain present at the
endpoint; no full-scene art approval is implied.

`camera_source_sample_replay.ps1 -ValidateCrossExecutableExactControl` now
supports these comparisons without trusting an exact capture merely because
its metadata names another executable. The option runs the current executable's
exact renderer against the input timeline and per-read ModPos tape and requires
the complete indexed frame/palette stream hash and read count to match before
the enhanced sample is run. Without the switch, the existing same-executable
identity requirement remains in force. Candidate binaries, exact trace, paired
images, and summaries are under
`port/build/voodka-scene-score-refresh-20261204/P2/light2-current-trace/`,
`sample-light2-matchedtrace-0900/`, `sample-light4-cross-0900/`, and
`sample-light4-matchedtrace-exit-0B3F/`.

After the validator change, the isolated current-source Release tree built
successfully and the full CTest run passed 202/204 tests with zero failures.
`cpu_renderer.crosscheck` skipped because AVX2/YMM is unavailable on this host;
`pal.repro` skipped because archival P3/P4/P8 OMF inputs are absent. All 88
integration-labeled tests passed. This host run does not close historical
parity, endpoint-audible synchronization, scene-art approval, or target-class
performance gates.

### 12.201 P2 camera-light intensity calibration and live playback (2026-12-04)

The 4 W/sr P2 point source was too weak to produce a visible endpoint response;
raising it to 32 W/sr changed the matched `0x0B3F` image by only
0.000141/255 mean absolute RGB error relative to the 4 W/sr output. A much higher
8,388,608 W/sr diagnostic visibly over-brightened the cave and raised endpoint
exact-image MAE from 23.326 to 30.979/255. The selected 1,048,576 W/sr value
produced a restrained visible camera-source response and reduced MAE at both
scorecard checkpoints:

| Checkpoint | 4 W/sr MAE | 1,048,576 W/sr MAE | Change |
|---|---:|---:|---:|
| `0x0900` | 24.472/255 | 22.058/255 | -2.414/255 |
| `0x0B3F` | 23.326/255 | 21.843/255 | -1.483/255 |

These are raw RGB comparisons to the aligned exact frames, not a perceptual
quality score or complete scene-art approval. Eight-worker live audio-paced
playback on an AMD Ryzen 5 3600 reached `0x0B3F`, matched exact-control
presentation and audio terminal metadata, and had zero renderer fallbacks,
frame-ID gaps, or audio underruns. Presentation p99 was 19.860 ms and
new-renderer p99 was 19.965 ms, both above the 16.667 ms target; this change
does not qualify real-time performance. Endpoint-audible synchronization,
additional P2 phases, other CPU classes, and human art approval remain open.

The calibration candidates were built in an isolated Release tree. Exact
cross-executable controls reproduced the full indexed/palette stream hash; the
enhanced prefixes aligned 2,210 presentations through `0x0900` and 3,516 through
`0x0B3F`, with zero presentation mismatches, ModPos trace overruns, or renderer
fallback frames. The selected executable SHA-256 was
`f581592e7bc8703782b36d4d213d70cbc4148738a3a867b15b1c2d70b9104476`. Full
Release CTest passed 202/204 with zero failures; `cpu_renderer.crosscheck`
skipped because AVX2/YMM was unavailable and `pal.repro` skipped because
archival P3/P4/P8 OMF inputs are absent. The live run reports separate
full-scene metadata and is not mixed with the unpaced screenshot replay.
Captures and machine-readable summaries are under
`port/build/voodka-p2-light1048576-diagnostic-0900-20261204/`,
`port/build/voodka-p2-light1048576-default-0900-20261204/`,
`port/build/voodka-p2-light1048576-default-0B3F-20261204/`, and
`port/build/voodka-p2-light1048576-live-20261204/`.

### 12.202 P2 medium-span tile parallelism and live timing (2026-12-04)

The P2 camera-light hotspot has 38 prepared primitives covering 63,982 pixels
across 260 16-pixel tiles. The previous generic scheduler required at least 48
prepared primitives before dispatching tile rasterization, so this substantial
span ran serially even with eight workers. The threshold is now a named
configuration constant set to 32; the existing minimum tile count and
multi-worker requirements remain in force. This is a general scheduler
threshold, not a P2-only branch.

Three paced, audio-enabled P2 runs used the same Release executable, AMD Ryzen 5
3600, eight workers, scale 1, fixed quality, and exact-control comparison. All
reached `0x0B3F`, matched exact-control presentation and audio terminal metadata,
and reported zero frame gaps, renderer fallbacks, and audio underruns.

| Run | Renderer p99 | Presentation p99 |
|---|---:|---:|
| 1 | 16.152 ms | 15.822 ms |
| 2 | 14.557 ms | 14.555 ms |
| 3 | 14.870 ms | 14.813 ms |

All three renderer p99 samples are below the 16.667 ms target on this host. The
three-run series does not establish a causal improvement over the previous
19.965 ms single-run result: the previous sample used a different executable,
and an alternating same-binary baseline series has not been run. Other worker
counts and CPU classes also remain unqualified.

An unpaced eight-worker replay used the same exact P2 capture and ModPos trace
as the prior four-worker replay. Both aligned 3,516 presentations with zero
presentation mismatches and zero renderer fallback frames, and their enhanced
sample SHA-256 values were identical:
`a7a33ffe7f571947b26af58158a46bc731f12e7da3ba0dfc9329b8d21cdfdbea`.
The ModPos read trace was not fully consumed by the capture and reports 20
remaining events; the presentation prefix itself was aligned through `0x0B3F`.

The complete Release CTest suite passed 202/204 with zero failures. The
`cpu_renderer.crosscheck` test skipped because AVX2/YMM is unavailable on this
host, and `pal.repro` skipped because archival P3/P4/P8 OMF inputs are absent.
The changed source is `port/platform/enhanced_renderer.cpp`; its build produced
`VOODKA_REFERENCE.exe` SHA-256
`87b205feb95acade7fa8cee63635e75cc93e1a7319e26c28d39f44d01a333232`.
This checkpoint validates deterministic replay and the single-host timing
target, not overall lighting completion, visual approval, or broad CPU
performance.
