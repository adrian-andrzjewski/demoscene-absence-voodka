# Windows startup configuration

The native `VOODKA.exe` and `VOODKA_REFERENCE.exe` products show a Windows
settings dialog before starting the demo when launched without arguments. The
dialog reads and writes `%LOCALAPPDATA%\Absence\VOODKA\settings.ini`. Cancel
leaves the demo stopped; Start validates and saves the choices before the
rendering host and audio stream are initialized.

## Options

| Setting | Behavior |
| --- | --- |
| Classic renderer | Starts the shipped indexed DOS-compatible render path. The default filter remains nearest-neighbor and the original scene code, palette, timing, and audio clock are unchanged. |
| Enhanced renderer | Starts `VOODKA_REFERENCE.exe` with its enhanced software renderer. From `VOODKA.exe`, this choice requires `VOODKA_REFERENCE.exe` beside the executable. |
| Display mode | Windowed or fullscreen. Fullscreen validates the requested display mode before changing it and restores the prior display mode when the window closes. |
| Display monitor | Selects the monitor on which the window is placed. Monitor identity is saved by Windows display-device name; a disconnected saved monitor falls back to the primary display. |
| Rendering device | Selects a DXGI hardware adapter by its stable LUID. This is the rendering GPU; it is a separate choice from the monitor. If device creation on the preferred adapter fails, D3D11 retries on the system-selected hardware adapter. |
| Window/fullscreen size | Fullscreen choices come from modes enumerated for the selected monitor. Windowed choices include common sizes and display modes that fit the selected monitor's work area. |
| Scale mode | Integer scaling uses whole pixel blocks when the selected pixel aspect fits, and falls back to aspect fit when it cannot; Aspect fit preserves the chosen pixel aspect and adds black bars as needed; Stretch fills the output. |
| Filter | Nearest-neighbor preserves sharp source pixels. Bilinear blends palette-expanded colors, not palette indices. |
| Pixel aspect | Square pixels preserve the 320x200 source's 16:10 ratio. DOS VGA uses 5:6 physical pixel correction, producing 4:3. |
| Audio output | Selects a Windows render endpoint. System default follows Windows' current default; if a saved endpoint is disconnected or cannot be opened, playback falls back to the Windows default endpoint. |

Defaults for `VOODKA.exe` are Classic, windowed 1280x800, integer scaling,
nearest-neighbor, square pixels, and Windows default graphics/audio devices.
Launching `VOODKA_REFERENCE.exe` directly defaults to Enhanced. Fullscreen display
modes are tested with `ChangeDisplaySettingsEx(CDS_TEST)` before switching; if
a mode becomes unavailable after enumeration, startup returns to the desktop
mode rather than leaving the display changed. The window API also returns to
the previous mode during normal shutdown.

## Launch behavior

```text
VOODKA.exe                    open the startup dialog, then launch
VOODKA.exe --configure        show the dialog even when other arguments follow
VOODKA.exe --no-startup-dialog skip the dialog
VOODKA.exe --part 1           preserve command-line automation/diagnostic flow
VOODKA_REFERENCE.exe          open the same dialog for the reference product
```

Existing command-line runs with arguments bypass the dialog so scene captures,
automated tests, and diagnostics retain their launch contract. `--configure`
forces the dialog in those runs. The dialog stores a renderer selection in
the same per-user settings file for both executables. The Classic executable
hands an Enhanced selection to its sibling `VOODKA_REFERENCE.exe`; that child
uses an internal `--startup-configured` launch token to avoid a second dialog.
`--renderer=exact` or `--renderer=enhanced` on the reference product remains an
explicit command-line override.

## Ownership and data flow

- `port/platform/startup_config_win32.cpp` owns the native dialog, device
  discovery, display choices, and renderer handoff.
- `port/platform/startup_settings_win32.cpp` owns versioned defaults and
  `%LOCALAPPDATA%` INI persistence. It accepts the configuration record and
  target kind directly, without depending on dialog controls or state.
- Both modules are product startup policy, not part of the reusable renderer.
- `port/engine/platform/win32/engine_platform_settings_win32.*` owns a
  versioned settings ABI and exposes the selected adapter, audio endpoint,
  presentation filter, and computed viewport to Engine services.
- Engine.Win32 applies monitor/window/fullscreen state, creates the D3D11
  presenter on the preferred GPU with fallback, applies viewport/filter
  policy, and opens the selected WASAPI endpoint with default-device fallback.
- Demo scene code receives no UI or settings structures. It continues to
  render the existing 320x200 indexed frame and palette.
- Enhanced startup prepares the embedded MOD through Demo.Content before the
  reference host starts the unchanged assembly audio player. This preserves the
  soundtrack and synchronization path while Engine.Audio opens the selected
  WASAPI endpoint.

The settings ABI is process-local and versioned. Its configuration is
committed before Engine startup; no renderer or audio subsystem reads the INI
file directly. When `%LOCALAPPDATA%` is unavailable, the dialog still runs
with in-memory settings, but persistence is skipped.

## Validation

The `win32.startup_dialog` integration probe opens the real resource-backed
dialog, selects the classic renderer, a second monitor, and explicit GPU/audio
rows when available, saves settings, reopens the dialog to verify restoration,
and checks Cancel. It also verifies the reference product's enhanced default
selection and configured command-line handoff.
It then resolves the selected DXGI adapter, opens the selected WASAPI endpoint,
and creates a hidden window to verify the chosen monitor and client size reached
Engine.Win32. `engine.platform_settings` verifies the settings ABI, rejects
invalid updates atomically, and checks viewport calculations. The live Engine
presenter probe compares nearest-neighbor output at integer scales and bilinear
indexed/RGBA output at a fractional DOS-VGA aspect-fit scale against CPU
references. Its bilinear RGBA check allows at most two 8-bit channel levels for
GPU interpolation precision; nearest output is compared exactly. The assembly
presenter probe separately verifies the Classic indexed path with both exact
nearest scaling and bilinear DOS-VGA aspect-fit output. The dialog probe also
verifies that renderer handoff preserves command-line options with quoted paths
while removing startup-only switches. `win32.app_host`, audio endpoint,
scene-smoke, and production-entry tests cover the remaining affected runtime
boundaries.

## Validation record

On 2026-11-26, Release and Debug exact/reference products built. The startup
configuration and presentation probes passed 5/5 in both configurations; after
the final window rollback-order and scaling-label clarifications, the six focused
window, host, presenter, settings, and dialog tests passed 6/6 in both Release
and Debug. The full serial
Release CTest matrix registered 172 tests: 170 passed, two were skipped, and
none failed. The skips are the host's unavailable AVX2
CPU-renderer check and palette reproduction requiring absent archived OMF
inputs. All eight enhanced and reference scene smokes, exact P4 full-frame
checkpoints, D3D11 present probes (including the new bilinear reference
comparison), startup-dialog persistence/device checks, and the WASAPI long-run
test passed. Direct import-table inspection found no CRT/C++ runtime imports in
either exact executable.

The validation host exposed two monitors, one hardware GPU, and two Windows
audio render endpoints; the probe exercised its second monitor, explicit GPU
row, and an explicit audio endpoint. It validated a hidden fullscreen window on
the selected monitor at that monitor's current mode, without changing the
desktop display mode. This does not qualify multi-GPU adapter switching, every
monitor mode, physical device removal/reconnection, or every Windows DPI/theme
combination. Switching to a different fullscreen mode was not manually
exercised because it would change the active desktop display mode. The
`win32.startup_dialog` probe uses the actual native dialog and a hidden Engine
window; a separate manual appearance review under alternate DPI and Windows
light/dark themes remains open.

On 2026-11-29, defaults and INI persistence moved to
`port/platform/startup_settings_win32.cpp`; the dialog source retains UI,
device discovery, display selection, and renderer handoff. The settings module
accepts only the versioned config record and target kind, and the public ABI
layout is unchanged. Release exact/reference products and the dialog probe
built; `win32.startup_dialog`, `win32.app_startup`, and
`engine.platform_settings` passed 3/3. `verify_production.ps1 -RunTests
-TestSuite Unit -SkipHardwareRuns` passed, including all 104 unit-labeled tests
(one existing `cpu_renderer.crosscheck` skip), embedded-payload checks, and the
no-CRT PE/import audit. That command skipped full D3D11/WASAPI playback.
