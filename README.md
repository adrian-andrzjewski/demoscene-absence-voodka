# VOODKA - 30th Anniversary Windows x64 Port (1996–2026)

**VOODKA** is the 30th Anniversary Windows x64 port of the 1996 MS-DOS demo by the
Polish demogroup **Absence**. The original was written in 32-bit x86 assembly
for a 386-class PC, an FPU, 8 MB of RAM, VGA mode 13h, and a Sound Blaster.
The port runs the production's eight scenes on modern Windows hardware while
preserving its 320×200 indexed-palette character, fixed-point arithmetic,
music-driven timeline, and wonderfully strange late-1990s atmosphere.

This repository contains both the modern port and the original source and
release as archival material. The original trees are provenance, not build
scratch space; all active development happens under `port/` and `docs/`.


## The short version

```powershell
cd port
.\build.ps1 -Config Release -Test
.\build\Release\bin\Release\VOODKA.exe
```

With no arguments, VOODKA opens its native startup settings dialog before
initializing the demo. It configures Classic or Enhanced rendering, window or
fullscreen output, monitor, graphics adapter, audio output, resolution,
pixel-aspect correction, scale mode, and filtering. Settings are saved per
Windows user under `%LOCALAPPDATA%\Absence\VOODKA\settings.ini`. Existing
command-line runs skip the dialog; pass `--configure` to open it for a
diagnostic launch or `--no-startup-dialog` to opt out. See
[`docs/STARTUP_CONFIGURATION.md`](docs/STARTUP_CONFIGURATION.md).

The build produces the production `VOODKA.exe` in
`port/build/Release/bin/Release/`; the same directory also contains development
and validation tools. Generated assets stay inside their CMake build tree, so
separate configurations and alternate build trees cannot overwrite one another.
The executable
contains the packed data and soundtrack, so it runs from an otherwise empty
directory. The window is 1280×800: an exact 4×, point-sampled presentation of
the original 320×200 logical framebuffer. Use
`VOODKA.exe --fullscreen-1920x1080` for an opt-in borderless fullscreen
presentation. On a 1920×1080 display it uses a centered 5× image (1600×1000)
with 160-pixel side bars and 40-pixel top/bottom bars; all unused output
pixels are pure black. The demo targets the original eight-scene, music-driven
timeline at approximately 70 frames per second.
`VOODKA.exe` combines NASM x64 scene/audio code, a freestanding C XZ/LZMA2
decoder, and the freestanding Engine Win32 window provider. It has no CRT,
C++ runtime, STL, exception runtime, or third-party tracker dependency.

## Visual showcase - production port

These are clean production frames captured directly from the current native
`VOODKA.exe` with its indexed 320×200 recorder, then enlarged 4× with nearest
neighbour sampling. There is no window chrome, debug overlay, or development
annotation in the images. The two frames for each scene show a meaningful
camera, effect, or animation phase; the names use the production terminology,
with the historical `P1`–`P8` identifier in parentheses.

<table>
<tr>
<td valign="top"><strong>oko + szklo (P1)</strong><br><img src="reference/captures/port-production/oko-szklo-head-glints.png" alt="oko + szklo: head with glints" width="320"><br><sub>Rotating head and glints</sub></td>
<td valign="top"><strong>oko + szklo (P1)</strong><br><img src="reference/captures/port-production/oko-szklo-head-turn.png" alt="oko + szklo: head turning" width="320"><br><sub>Later head turn</sub></td>
</tr>
<tr>
<td valign="top"><strong>swiatynia city (P2)</strong><br><img src="reference/captures/port-production/swiatynia-city-stadium.png" alt="swiatynia city: stadium world" width="320"><br><sub>Stadium world and reflective water</sub></td>
<td valign="top"><strong>swiatynia city (P2)</strong><br><img src="reference/captures/port-production/swiatynia-city-close-flyby.png" alt="swiatynia city: close flyby" width="320"><br><sub>Close camera flyby</sub></td>
</tr>
<tr>
<td valign="top"><strong>tunel + wygibasy (P3)</strong><br><img src="reference/captures/port-production/tunel-wygibasy-gold-loop.png" alt="tunel + wygibasy: gold loop" width="320"><br><sub>Textured gold loop</sub></td>
<td valign="top"><strong>tunel + wygibasy (P3)</strong><br><img src="reference/captures/port-production/tunel-wygibasy-tunnel.png" alt="tunel + wygibasy: tunnel" width="320"><br><sub>Twisted tunnel phase</sub></td>
</tr>
<tr>
<td valign="top"><strong>processorek Nevosolek (P4)</strong><br><img src="reference/captures/port-production/processorek-nevosolek-morphing-world.png" alt="processorek Nevosolek: morphing world" width="320"><br><sub>Morphing plate/world</sub></td>
<td valign="top"><strong>processorek Nevosolek (P4)</strong><br><img src="reference/captures/port-production/processorek-nevosolek-logo-pass.png" alt="processorek Nevosolek: logo pass" width="320"><br><sub>Logo pass and camera shift</sub></td>
</tr>
<tr>
<td valign="top"><strong>torus ustep village (P5)</strong><br><img src="reference/captures/port-production/torus-ustep-village-colosseum.png" alt="torus ustep village: colosseum" width="320"><br><sub>Colosseum ring over water</sub></td>
<td valign="top"><strong>torus ustep village (P5)</strong><br><img src="reference/captures/port-production/torus-ustep-village-reflection.png" alt="torus ustep village: reflection" width="320"><br><sub>Torus and reflection pass</sub></td>
</tr>
<tr>
<td valign="top"><strong>gratki (P6)</strong><br><img src="reference/captures/port-production/gratki-bump-map.png" alt="gratki: green bump-mapped lettering" width="320"><br><sub>2D bump-mapped lettering</sub></td>
<td valign="top"><strong>gratki (P6)</strong><br><img src="reference/captures/port-production/gratki-bump-scroll.png" alt="gratki: scrolling bump-mapped lettering" width="320"><br><sub>Scrolling lettering phase</sub></td>
</tr>
<tr>
<td valign="top"><strong>gratki + woda (P7)</strong><br><img src="reference/captures/port-production/gratki-woda-water-title.png" alt="gratki + woda: water title" width="320"><br><sub>Water texture and title</sub></td>
<td valign="top"><strong>gratki + woda (P7)</strong><br><img src="reference/captures/port-production/gratki-woda-morph-phase.png" alt="gratki + woda: morph phase" width="320"><br><sub>Rippling title phase</sub></td>
</tr>
<tr>
<td valign="top"><strong>nad czerwonym lampa (P8)</strong><br><img src="reference/captures/port-production/nad-czerwonym-lampa-ring.png" alt="nad czerwonym lampa: ring viewer" width="320"><br><sub>Rotating ring viewer</sub></td>
<td valign="top"><strong>nad czerwonym lampa (P8)</strong><br><img src="reference/captures/port-production/nad-czerwonym-lampa-object-viewer.png" alt="nad czerwonym lampa: object viewer" width="320"><br><sub>Object viewer over the outro world</sub></td>
</tr>
</table>

## Why this port exists

This project is personal before it is technical. I first discovered **Voodka**,
together with **Budyn**, as a kid on a CD bundled with *CD-Action*. They were
among my first encounters with the demoscene, and Voodka in particular became
one of the productions that made me fall in love with it.

My first experiences with it were not straightforward. I repeatedly had
problems getting Voodka to run correctly on my computer. At one point I tried
downloading different copies from several sources over a **56 kbps modem**—a
slow and expensive process at the time—only to find that the versions I could
get were incomplete or broken.

Eventually I managed to "hack" one of those copies enough to make the demo
run. The original soundtrack/MOD was missing or corrupted, though, so I
substituted another module simply to experience the visuals. I never found a
working copy of the original soundtrack back then. As a result, I never
experienced the complete production correctly on my original machine.

Much later, I finally saw Voodka as it was meant to look and sound: first in
recordings such as YouTube captures, and eventually by running the original
production through DOSBox. That history is a major reason this port exists.
It is an attempt to preserve the thing I could not properly experience as a
child, and to make it easy to experience on a current Windows system.

The **2026 Windows x64 port was created with substantial assistance from AI**
for programming, reverse engineering, analysis, and debugging. Some people
in the demoscene may dismiss AI-assisted work as "AI slop", and I understand
that reaction. I do not pretend that this port represents the same kind of
achievement as writing an MS-DOS demo in assembly in 1996. The original
authors did that work themselves, under severe limits on hardware, memory,
CPU time, graphics, tools, and information.

This release is a **30th Anniversary Windows x64 Port of Voodka (1996–2026)**:
an act of preservation and a personal tribute to **Warlock and the original
team**, to the programmers, musicians, artists, and scene people who created
Voodka, and more broadly to the creativity and technical ingenuity of the
1996 demoscene. Modern hardware and AI-assisted development make the technical
environment completely different from the one in which the demo was made.
The purpose of this port is not to compete with or diminish that achievement,
but to understand it, preserve it, and keep it accessible. Without the
original authors and their work there would be nothing here to port; this
project exists because a demo found on a CD-ROM by a kid remained memorable
enough to come back to three decades later.

## A little history

VOODKA came from the intensely inventive PC demoscene of the mid-1990s. The
release package describes it as first presented at **Digital Art 1.5** and as
a democompo winner. Its feature list is a charming snapshot of the era:
virtual-reality scenes, toonel shading, twisted Phong-mapped textures, water,
reflections, 2D bump mapping, palette fades, text, and more effects than a
386 had any reasonable right to perform.

The original program is not a conventional application. It is a linked DOS
executable built from TASM assembly, custom include files, hand-packed binary
assets, and the EOS kernel. A filename such as `TABLICA3`, `WORLD.P!`, or
`P5.AS^` is not a missing extension or an accident: it is part of the
production's build language. The code writes VGA memory directly, changes the
DAC palette as an effect in its own right, patches instructions while running,
and uses a music position called `ModPos` as its clock.

Nearly thirty years later, the goal was not to redesign VOODKA as a modern
3D demo. The goal was to understand what the original actually did, replace
only the pieces that belonged to DOS, and let the old assembly keep speaking
for itself.

## The porting story

The first step was archaeology. The original source, the shipped executable,
the linker manifest, the DOS release notes, and DOSBox captures each answered
different questions. Some answers were in the source; others had to be
recovered from binary objects or inferred from the code that consumed them.

The most interesting discoveries included:

- The Borland Pascal linker packs 76 named files behind an 8000-byte offset
  table. The rebuilt archive is checked against the archive embedded in the
  original `VOODKA.EXE`.
- VGA palettes are 6-bit values, not ordinary 8-bit RGB. The port keeps the
  original palette arithmetic and converts to 8-bit only when uploading the
  palette texture.
- `.V3D` and `.V3M` are custom virtual-reality mesh formats. Their headers,
  vertex data, UV blocks, face records, Phong modes, and morph targets were
  reconstructed from the loader and validated against the real assets.
- The swiatynia city and torus ustep village scenes are authored world tables with object
  records, camera paths, painter sorting, back-face tests, and texture
  selectors—not pre-rendered scenes.
- torus ustep village's torus is a morphing 3D object over a render-to-texture water polygon.
  The reflection pass has its own precise object composition, mirror step,
  ripple tables, palette behavior, and 16-bit wraparound rules.
- Several palettes lived inside assembled OMF object files rather than as
  obvious standalone assets. They were recovered byte-for-byte, including the
  distinct processorek Nevosolek and nad czerwonym lampa material palettes.
- The original modifies instruction immediates for water, bump maps, fades,
  and animation. Since executable code is read-only under modern DEP, those
  sites became explicit state variables with the same widths and wraparound.

Then came the less glamorous archaeology: a 64-bit load that swallowed a
neighboring dword, a missing painter sort, an x64 ABI stack alignment error, a
selector that could no longer be represented by `fs`, and a single extra
word in a torus ustep village water reset that corrupted the reflection composition. Each bug
looked like an artistic problem until the assembly, the memory layout, and the
reference frame were compared together. That is the satisfying part of this
project: the strange image on screen is usually a precise clue about a tiny
piece of old machine code.

## Migration completion

The Windows production migration is complete. `VOODKA.exe` contains the
ported demo, EOS replacement, Win32 startup/window/input services, D3D11
presentation, dedicated tracker/audio worker, asset loading, logging, timing,
controls, and shutdown as NASM x64 modules, plus one small freestanding
XZ/LZMA2 decoder for its compressed runtime payload. It enters through a
native assembly process entry and disables the default C/C++ libraries.

The C++ sources intentionally retained under `port/platform/` and
`port/tools/` are not production remnants: they form the separate
`VOODKA_REFERENCE.exe`, asset packers, viewers, and differential validators.
They provide migration evidence and cannot be linked into the shipped image.
The complete migration record is in
[`docs/history/ASSEMBLY_MIGRATION_PHASE3.md`](docs/history/ASSEMBLY_MIGRATION_PHASE3.md).

## What is preserved

The port retains the original eight-scene structure and its music-driven progression.
The parenthesized `P1`–`P8` labels below are historical source/build identifiers:

1. oko + szklo (P1) — the head, texture work, logos, and palette fades
2. swiatynia city — the stadium virtual-reality scene and reflective water (`P2`)
3. tunel + wygibasy (P3) — the twisted toonel and its textured hero object
4. processorek Nevosolek — the morphing plate/world sequence and picture outro (`P4`)
5. torus ustep village — the torus, colosseum ring, sun sprite, morph animation, and water (`P5`)
6. gratki (P6) — 2D bump mapping
7. gratki + woda (P7) — the multi-phase water effect
8. nad czerwonym lampa — the rotating object viewer and final outro (`P8`)

The port's video path is deliberately simple and faithful: the assembly draws
indexed pixels into a 320×200 backbuffer, the platform layer presents that
frame, and a D3D11 shader looks up each index through a 256-entry palette
texture. Nearest-neighbour sampling and integer scaling keep the hard-edged
VGA look instead of smoothing it into a modern texture.

The original soundtrack is the 14-channel FastTracker module `<>Amnezja<>`
by Szudi, dated 29 July 1996 in the recovered asset metadata. The shipped port
uses a dedicated NASM tracker, mixer, ring, and event-driven WASAPI worker at
44.1 kHz stereo. Its `ModPos` value is represented as `(order << 8) | row`, just
as the demo expects, so scene changes, palette flashes, morphs, camera movement,
and animation are driven by the same musical timeline rather than by an
unrelated wall clock. `VOODKA_REFERENCE.exe` now uses the same project-owned
tracker, mixer, transport ring, and WASAPI service as the shipped product.

## Original authors: tribute and credits

> **The work that made VOODKA belongs to Absence and its original
> collaborators.** The Windows port is a preservation and appreciation
> project. It does not replace, re-author, or claim ownership of the 1996
> production, its code, its graphics, its music, or its tools.

The following is the credit block from the shipped release's `VOODKA.NFO`,
preserved here with the original names and roles:

| Original credit | Name(s) |
| --- | --- |
| Code | **Warlock & Nuke** |
| Music | **Szudi** |
| Graphics | **Grass, Orgy, Nuke & Warlock** |
| Design | **Warlock & Nuke** |
| Objects | **Walker** |
| Kernel | **E.O.S.** |
| Palette fading | **Warlock** |
| Moral support and some graphics | **Walker** |
| Exit to DOS | **Nuke** |
| “Bulka & Coclet” support | **Nuke's mother** |
| Rama | The release's playful “bzdety” credit |

The archival source NFO spells the musician's name `Sudi`; the shipped release
uses `Szudi`, and the module metadata identifies the author as Szudi / Szymon
Szuchaja. The complete original notes—including the authors' tool list,
special greetings, jokes, and period spelling—remain in
[`reference/release/abc_voda/VOODKA.NFO`](reference/release/abc_voda/VOODKA.NFO).

The original release also acknowledges the EOS kernel, the graphics catalog
sources used by the authors, and the people named in its extensive greetings.
Those acknowledgements remain part of the archival release and are not
silently rewritten as modern port credits.

## Building on Windows

### Requirements

- Windows 10 or 11, x64
- Visual Studio 2022 or its Build Tools, with the x64 C++ toolchain and Windows
  SDK (`build.ps1` can also locate a newer Visual Studio installation)
- CMake 3.24 or newer on `PATH`
- PowerShell 7 or newer

NASM 2.16.03 is vendored under `modules/`. Python 3 is used at build time by
the standard-library XZ compressor. No package manager, DOS compiler, TASM
installation, or external runtime audio library is needed by the native
products.

### Build and test

```powershell
cd port
.\build.ps1 -Config Release
.\build.ps1 -Config Release -Test
.\build.ps1 -Config Release -Test -TestSuite All
```

For a clean rebuild:

```powershell
.\build.ps1 -Clean -Config Release -Test
```

The script initializes the Visual Studio environment, configures CMake for
x64, explicitly selects the vendored NASM, builds the requested area, and can
run the portable unit suite or the full local matrix. Test counts vary with
the CMake configuration and optional targets; see
[`docs/BUILDING.md`](docs/BUILDING.md) for the latest verified Release count
and skip reasons. The Validation and Viewers build profiles also select tests
by their `area-validation` and `area-viewers` ownership labels. `pal.repro` is
skipped when the archival P3/P4/P8 OMF inputs are absent. The suites cover
assembly/reference equivalence, enhanced
rendering, all eight scene routes, archive and palette reproducibility, V3D/V3M
decoding, water tables, tracker/mixer PCM, WASAPI lifecycle, timeline behavior,
shutdown, relocation hygiene, and asset-viewer parsing. See
[`docs/BUILDING.md`](docs/BUILDING.md) for suite definitions and labels.

`-Clean` removes the complete ignored `port/build/` tree, including locally
retained captures and logs. With an existing build tree it uses Git to inspect
registered worktrees and refuses if one is nested there; move or remove those
worktrees explicitly before requesting a clean build. Normal builds do not
need this preflight.

If configuring CMake manually, pass the vendored assembler explicitly, and
use the generator that matches your Visual Studio major version
(`Visual Studio 17 2022` for VS2022, `Visual Studio 18 2026` for VS2026):

```powershell
cmake -S . -B build\Release -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_ASM_NASM_COMPILER="$pwd\..\modules\nasm\nasm.exe"
```

Using a different NASM version can silently break `[rel X]` references in
high-address data and produce convincing but corrupted failures. The build
script avoids that trap by selecting the vendored copy and deriving the
generator from the detected Visual Studio installation.

### Tagged releases

Pushing a tag named `voodka-port-v<major>.<minor>.<patch>` starts the GitHub
Actions release workflow. It performs a clean Release x64 build, runs the
portable Unit suite, runs the production PE/import/source-contract verifier,
validates the release package layout and ZIP, then publishes
`VOODKA-<tag>.zip` to the matching GitHub Release. Hosted CI skips interactive
desktop, D3D11, WASAPI, packaged smoke, and full-playback validation. The
workflow runs on `windows-2022` and uses the vendored NASM; no local tag or
commit is created by CI.

### Build output

The default Release CMake tree is `port/build/Release/`:

```text
bin/Release/               executables and development/validation tools
data/vodka.dat             canonical packed runtime archive
data/world                 packed VIRTUAL world archive
generated/sin_tables.asm  build-local sine table; source copy is baseline only
```

`VOODKA.exe` contains one compressed VPK1 payload: separate XZ/LZMA2 streams
for `vodka.dat` and `amnezja2.mod`. Startup decodes them directly into their
final runtime buffers, and the validator proves the results are bit-identical
to the loose canonical inputs. The loose `port/build/Release/data/vodka.dat`
and `music/amnezja2.mod` files are build and validation inputs only; the shipped
executable never opens them at runtime. To reproduce the single-file release
package after building, run:

```powershell
.\port\package_release.ps1 -Config Release -Version voodka-port-v1.2.0
```

This creates `port/release/VOODKA-voodka-port-v1.2.0.zip` containing only
`VOODKA.exe`. Copying that executable to an otherwise empty directory is
sufficient to run the complete demo.

## Running the demo

From `port`:

```powershell
.\build\Release\bin\Release\VOODKA.exe
```

Useful entry and diagnostic options:

```text
VOODKA.exe --scene <name>       start by canonical scene slug
VOODKA.exe --part N             historical numeric scene selector (1..8)
VOODKA.exe --modpos N           start at an absolute (order<<8)|row position
VOODKA.exe --order N            start at a module order
VOODKA.exe --ms N               start at a millisecond offset
VOODKA.exe --music <file>       override the module path
VOODKA.exe --fullscreen-1920x1080
                                borderless fullscreen output, integer-scaled
VOODKA.exe --configure        show startup settings before the selected run
VOODKA.exe --no-startup-dialog skip startup settings for automation
VOODKA.exe --record <directory> record each 320x200 frame and its palette
VOODKA.exe --diag <directory>   enable GPU readback diagnostics
VOODKA_REFERENCE.exe --diag <dir> --diag-readback-modpos=0xNNNN
                                capture the actual D3D frame at a ModPos
VOODKA.exe --audiocheck [sec]   exercise the audio path without the demo
VOODKA.exe --selftest           show the built-in presentation test pattern
```

Enhanced anti-aliasing controls are available on `VOODKA_REFERENCE.exe` only;
the shipped `VOODKA.exe` and DOS renderer remain exact. Try
`--aa=coverage4`, `--aa=adaptive --aa-budget=262144`, or `--post-aa=fxaa`.
Coverage4 and FXAA remain opt-in, and adaptive refinement is an offline quality
mode. See [`docs/ENHANCED_RENDERER.md`](docs/ENHANCED_RENDERER.md) for the CLI
contract and [`docs/SOFTWARE_ANTIALIASING_ARCHITECTURE.md`](docs/SOFTWARE_ANTIALIASING_ARCHITECTURE.md)
for measured quality, performance, and the open lower-end CPU qualification.

Enhanced water tiers are also reference-only: `--water-reflection=on|off`,
`--water-caustics=on|off`, `--water-underwater=on|off`, and
`--water-fft=off|64|128` control P2/P5/P7 enhanced-water submissions. Reflection
and caustics default to on, underwater defaults to off, and FFT defaults to off;
the FFT value is validated and logged but no scene consumes the spectrum yet.

Controls:

- **Space** pauses or resumes the demo, including its retrace-paced timeline
  and audio.
- **Esc** exits immediately from every scene, effect, loading phase, and
  playback position. It stops audio/rendering, joins worker threads, releases
  platform resources, closes the window, and terminates the process.
- The window is intentionally topmost; normal Alt+Tab switching remains
  available.

For a silent timing run, set `VOODKA_NOAUDIO=1` before launching. The file
`voodka.log` beside the executable records initialization, asset paths, scene
transitions, and crash diagnostics.

## Explorers and debugging tools

The port includes tools that make the reconstruction inspectable rather than
turning it into a black box:

- `asset_viewer.exe` loads every shipped 3D asset: archive V3D/V3M files,
  compile-time `CODE/DATAS` meshes, and the two VIRTUAL objects. Number keys
  select models, `[` and `]` browse, **Space** toggles wireframe, **R** toggles
  rotation, and mouse drag/wheel controls the orbit camera.
- `VIRTUAL.exe --check` loads the standalone world archive through the real
  ported object loader and exits; without `--check`, it opens the interactive
  viewer.
- `frames2img.exe` converts `frames.raw` from `--record` into PNG frames for
  phase-aligned visual comparison.
- [`assets/2d/index.html`](assets/2d/index.html) browses the recovered 2D
  textures, screens, sprites, palette swatches, and source-animation frames as
  indexed PNGs. `docs/2D_ASSET_CATALOG.md` describes the formats and rebuild
  command.
- `vodka_pack`, `world_pack`, `tabl2nasm`, `extract_v3d`, palette extractors,
  and the `*_selftest.exe` programs expose the data and format pipeline used
  during reconstruction.

The most useful debugging loop is often: run a single scene with
`--scene torus-ustep-village`, record a short sequence, convert it with
`frames2img`, and compare it with the
matching DOSBox capture under [`reference/captures/`](reference/captures/).
The raw indexed frame and palette are more informative than a screenshot when
the question is whether an old DAC effect, texture index, or rasterizer branch
is correct.

## Architecture

```text
VOODKA.exe
  port/engine/                 reusable math, audio, memory, render and Win32 services
  port/demo/                   VOODKA scenes, effects, data, timeline and compatibility
  port/platform/               exact and reference product composition roots
  port/tools/                  packers, converters, viewers, diagnostics and validation
  port/tools/validate/         CTest probes, test support and source fixtures
  Windows import libraries     Win32, COM, D3D11, DXGI and WASAPI support
  generated shaders/payloads   build-local inputs embedded into the exact image

VOODKA_REFERENCE.exe + host tools      C++ differential/oracle and packaging
                                        programs; never linked into VOODKA.exe

reference/                              original source, release, and captures
```

The scene and tracker code remains assembly where that preserves the original
16-bit and 32-bit truncation, signed arithmetic, x87 operations, fixed-point
formats, save/restore discipline, and deliberately unusual data layout. The
reference renderer remains a separate enhanced-rendering host; both products
share the project-owned tracker implementation. The production image also uses
one freestanding Engine C++ window provider.
The root CMake project registers owner-local Engine, Demo, and validation
modules. Area targets select build closures from that shared configure graph;
they are not separate standalone CMake projects.

The major platform substitutions are:

- EOS memory, selectors, timing, input, file, logging, and lifecycle semantics
  are provided by Engine Win32 services and Demo compatibility adapters over
  one 64 MiB arena.
- The original `fs`-based selector convention becomes an explicit selector
  table because user-mode x64 cannot assign arbitrary segment bases.
- VGA framebuffer copies become an R8 index texture plus a 256×1 palette
  lookup texture in D3D11.
- The original Sound Blaster/DIAMOND path becomes the dedicated NASM tracker,
  mixer, and WASAPI worker.
- DOS retrace waits become a QPC-paced ~70 Hz tick source. The audio position
  still supplies the scene timeline, so visual timing and soundtrack remain
  coupled.

For the source-level details, see [`docs/README.md`](docs/README.md) (an index
of the active reconstruction documentation) and the key notes below:

- [`docs/BUILDING.md`](docs/BUILDING.md) — build, run, test, and tool reference
- [`docs/ENHANCED_RENDERER.md`](docs/ENHANCED_RENDERER.md) — reference renderer
  options, scene adapters, and fallback behavior
- [`docs/SOFTWARE_ANTIALIASING_ARCHITECTURE.md`](docs/SOFTWARE_ANTIALIASING_ARCHITECTURE.md)
  — AA modes, measured trade-offs, and qualification checklist
- [`docs/CPU_RENDERER_MODERNIZATION.md`](docs/CPU_RENDERER_MODERNIZATION.md) —
  CPU kernel analysis and SIMD measurements
- [`docs/GEOMETRY_PROCESSING_ARCHITECTURE.md`](docs/GEOMETRY_PROCESSING_ARCHITECTURE.md)
  — geometry-processing architecture and completed implementation checklist
- [`docs/GEOMETRY_PROCESSING_BASELINE.md`](docs/GEOMETRY_PROCESSING_BASELINE.md)
  — measured geometry changes, validation evidence, and benchmark boundaries
- [`docs/PORTING_NOTES.md`](docs/PORTING_NOTES.md) — architecture and hard-won
  invariants
- [`docs/ASSET_FORMATS.md`](docs/ASSET_FORMATS.md) — reconstructed binary
  formats and color pipeline
- [`docs/WORLD_ARCHITECTURE.md`](docs/WORLD_ARCHITECTURE.md) — swiatynia city and
  torus ustep village worlds,
  camera paths, sorting, morphs, and water
- [`docs/P4_P8_SCENES.md`](docs/P4_P8_SCENES.md) — detailed processorek Nevosolek
  and nad czerwonym lampa scene
  reconstruction
- [`docs/ASSETS.md`](docs/ASSETS.md) — the 76-entry archive inventory
- [`docs/KNOWN_DIFFERENCES.md`](docs/KNOWN_DIFFERENCES.md) — measured port
  differences and validation notes
- [`docs/FLASH_EFFECTS.md`](docs/FLASH_EFFECTS.md) — palette/DAC flash timing

Historical migration-phase records (the assembly-migration plan and the Phase
0–3 assembly-oracle logs) are archived under `docs/history/` and are not linked
as active documentation.

## Known differences from the 1996 release

The port aims for behavioral and visual fidelity, but it is not pretending to
be the same hardware:

- The default presentation is a windowed 1280×800 D3D11 surface rather than
  fullscreen VGA mode 13h. `--fullscreen-1920x1080` selects a borderless
  monitor-sized D3D11 surface and preserves the source aspect ratio with the
  largest centered integer scale; black bars fill the remainder. Both paths
  use square pixels and point sampling, while the original CRT/DOS display had
  a different physical pixel aspect.
- The original uses its binary-only DIAMOND player and Sound Blaster output.
  Both native products use the same project-owned tracker at 44.1 kHz through
  WASAPI. Under DOSBox/SB16 the original's measured playback is about five percent slower;
  both versions remain internally synchronized because scene changes are driven by
  `ModPos`.
- The original's FPU precalculation creates a visible startup pause in DOSBox;
  the port performs the same required work much faster.
- A few extreme out-of-grid water samples in the swiatynia city/gratki + woda effects read undefined
  DOS memory in the original. The port clamps those edge reads for safety;
torus ustep village retains its original 16-bit sample wrap.
- The regenerated sine table uses the mathematically equivalent port table
  where the original source table is absent; the measured deviation is small
  and documented.
- Space-to-pause is a small port addition. ESC is intentionally a global
  platform quit override so it remains reliable while the assembly core is
  loading or rendering a scene that does not consume keyboard input.

The archive, world records, mesh decoders, palettes, camera data, rasterizer
math, effects, synchronized flashes, and final presentation stages are covered
by the reconstruction tests and reference captures. Differences that are
hardware-specific or not safely defined by the original are documented rather
than hidden.

## Repository map and provenance

```text
demoscene-absence-voodka-master/   working archival source tree (build source)
reference/source/                  byte-identical read-only source mirror
reference/release/                 shipped 1996 release and original NFO
reference/captures/                DOSBox reference frames and comparisons
music/amnezja2.mod                 canonical build/validation input; embedded
                                   once into the shipped VOODKA.exe
modules/                           vendored NASM
port/                              active native Windows x64 implementation
docs/                              reconstruction and validation notes
```

The `CODE/`, `VIRTUAL/`, and `NFO/` directories under the repository root are
not part of the layout: the original 1996 source trees live once under
`demoscene-absence-voodka-master/` (the build's archive source) with a
byte-identical mirror under `reference/source/`, and the original release
(including `VOODKA.NFO`) under `reference/release/`. `docs/` is indexed by
[`docs/README.md`](docs/README.md); superseded migration-phase records remain
available under `docs/history/` for provenance. The
[Migration completion](#migration-completion) section and `docs/` point to the
current architecture.

Please preserve the base source and release trees. They are part of the
historical record, and the port is most useful when its modern code can still
be compared directly with the material that inspired it.

## License and respect for the source

This repository is a preservation/reconstruction project. The original
VOODKA code, art, music, names, and release materials remain associated with
their original authors and respective rights holders. Please retain the
original credits and archive contents when redistributing or building on this
work, and do not present the modern port as the original production.

The most important result is simple: VOODKA can once again be run, inspected,
and enjoyed without needing a 386, a Sound Blaster, or a trip through a DOS
memory map. The old demo gets to keep its palette flashes, its impossible
water, its wobbly virtual worlds, and its soundtrack—and we get to see how it
was done.
