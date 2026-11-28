# AGENTS.md

## What this is / where to edit

- VOODKA is a 1996 DOS demo (Absence) plus an active native Windows x64 port. Work happens in `port/` (NASM core + no-CRT Win32/D3D11/WASAPI host) and `docs/`.
- `demoscene-absence-voodka-master/` is the working archival source tree — edit here for original-source changes. `reference/source/demoscene-absence-voodka-master/` is a byte-identical read-only mirror and `reference/release/` is the shipped 1996 release; never modify either.
- There is no root-level `CODE/`, `VIRTUAL/`, or `NFO/`; those live inside `demoscene-absence-voodka-master/`.

## Build and test

- `.\port\build.ps1 -Config Release` — locates VS2022/2026 via vswhere, applies vcvars, configures CMake and builds. Needs PowerShell 7+, CMake 3.24+, Python 3 for payload areas; NASM and libxmp are vendored in `modules/`. Output: `port/build/Release/bin/Release/`.
- Suites: `.\port\build.ps1 -Config Release -Test` (portable Unit), `-Test -TestSuite Integration`, `-Test -TestSuite All`, `-Test -TestSuite Viewers`. Integration/All require the default `-Area All`; `-Area` also accepts `Engine`, `Exact`, `Reference`, `Toolset`, `Validation`. Areas are build closures in one CMake project, not standalone projects.
- One test after a build: `ctest --test-dir port\build\Release -C Release --output-on-failure -R <test-name>`; suite filters use `-L "^unit$"` / `-L "^integration$"`. `pal.repro` skips when the archival P3/P4/P8 OMF inputs are absent; `cpu_renderer.crosscheck` skips AVX2-only checks without AVX2.
- Unit = deterministic checks with in-process fakes; Integration = real archives/window/D3D11/WASAPI/playback (`requires-desktop`, `requires-d3d11`, `requires-wasapi` labels explain failures, do not excuse them). Integration is the manual validation path, not tagged-release CI.
- **Vendored NASM gotcha:** if you configure CMake by hand, pass `-DCMAKE_ASM_NASM_COMPILER=<repo>/modules/nasm/nasm.exe` and a generator matching the VS major version (`Visual Studio 17 2022` / `18 2026`). System NASM 3.x silently miscompiles `[rel X]` high-VA references; `build.ps1` avoids this.
- `-Clean` deletes the whole ignored `port/build/` tree (including captures/reports); with an existing tree it needs Git and refuses if a registered worktree is nested there.
- Release: tag `voodka-port-v<major>.<minor>.<patch>` triggers `.github/workflows/release.yml` (clean build, Unit suite, static PE/import/source audits, executable-only ZIP, no hardware smoke). Locally: `.\port\package_release.ps1 -Config Release -Version <tag>`. Full hardware validation: `.\port\verify_production.ps1 -Config Release -RunTests -TestSuite Integration -PackageRun -FullRun`.

## Run and debug

- `VOODKA.exe` with no args opens the native startup settings dialog (`%LOCALAPPDATA%\Absence\VOODKA\settings.ini`); any CLI arg bypasses it. `--no-startup-dialog` forces skip; `--configure` forces show.
- Diagnostics: `--scene <slug>`, `--part N`, `--modpos N`, `--ms N`, `--music <file>`, `--record <dir>`, `--fullscreen-1920x1080`, `--selftest`, `--audiocheck`. Space pauses; Esc quits globally. `VOODKA_NOAUDIO=1` for silent timing; `voodka.log` is written beside the exe.
- Best debugging loop: `--scene <slug> --record <dir>` -> `frames2img.exe` -> compare with DOSBox frames in `reference/captures/`. Raw indexed frame + palette beats a screenshot for DAC/texture/rasterizer questions.
- The shipped exe is self-contained: one embedded VPK1 holding two XZ/LZMA2 streams (`vodka.dat` + `amnezja2.mod`); the loose files under `port/build/<Config>/data/` and `music/` are build/validation inputs only. `VOODKA_REFERENCE.exe` and `port/tools/` are C++/libxmp oracles and converters, never linked into the shipped image.
- Enhanced renderer/AA flags are reference-only; shipped `VOODKA.exe` is exact-only (`docs/ENHANCED_RENDERER.md`). `asset_viewer.exe`, `VIRTUAL.exe --check`, and the `*_selftest.exe` tools expose the data pipeline (`docs/BUILDING.md`).

## Load-bearing invariants (full detail: docs/PORTING_NOTES.md)

- ABI: `RSP % 16 == 0` at every NASM -> C/Win32 `call` (entry is 8; `push rbp` makes it 0; each extra push changes it by 8; rbp + 7 regs needs `sub rsp,0x28`). Getting this wrong crashes in Win32/COM/D3D — the #1 crash source.
- One 64 MiB arena: parts store 32-bit `Code32_addr`-relative offsets in dwords and add the qword base before dereferencing. VGA overlays are fixed: backbuffer `0x10000` (drawn into), framebuffer `0x20000` (presented). There is no module `.data`/`.bss` capacity limit (~40 KB combined).
- EOS services (Allocate_Memory, Allocate_Selector, wait_vbl, Get_Info, file/mod load) go through `demo/voodka/compatibility/eos_dispatch.asm` with ids in `eos.inc` (the original EOS.INC is absent). `wait_vbl` returns retrace tick DELTA, not microseconds; `ModPos = (order << 8) | row` drives the whole scene timeline.
- User-mode x64 cannot set fs/gs bases: selectors map to base pointers through a table and texture mappers read the base up front.
- Original self-modifying instruction immediates (P6 bump map, water patch sites, P8 `DESTINY`) are explicit memory state under DEP.
- Port arithmetic exactly: use spare registers (r8+) for scratch, never clobber a register the original leaves live, preserve its push/pop save-restore discipline. Fixed-point, x87 and 16/32-bit truncation are intentional, not cleanup targets.
- Presentation: framebuffer writes *and* DAC/palette changes need an explicit `vk_present_frame` to reach the window. Palette math stays 6-bit; round to 8-bit only at palette-texture upload, `(v*255+31)/63`.
- Do not infer physical DOS/EOS behavior or endpoint-audible sync from host tests/captures (`docs/KNOWN_DIFFERENCES.md`, `docs/ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md`).

## Original DOS source (reference only)

- Needs TASM/TASMX + TLINK and external EOS headers not in this repo (inconsistent absolute `\TASM\EOS\EOS.INC` paths). `CODE/M.BAT` links all eight parts.
- `.AS^`/`.ASM` are TASM source; `.PM` and extension-less `CODE/INC/` files are INCLUDEs, not junk. Comments are Polish and often crude. Heavy x87 use means 286-style refactors will not work.
- All data is packed by `CODE/LINKER/LINKER.PAS` from `CODE/LINKER/VODKA.TXT` (first line `76`, then 76 `dane\...` paths) into `vodka.dat` with an offset table. Assets are addressed by **position in that manifest** via `vodka <index>, <addr>`; reordering shifts every call site. The linker writes `vodka.dat`, the source loads `voodka.dat` — do not "fix" either spelling without checking the whole pipeline.

## Docs

Start at `docs/README.md` (index). Highest value: `docs/BUILDING.md`, `docs/PORTING_NOTES.md`, `docs/ASSET_FORMATS.md`, `docs/WORLD_ARCHITECTURE.md`, `docs/KNOWN_DIFFERENCES.md`. `docs/history/` holds superseded phase records, not active references.
