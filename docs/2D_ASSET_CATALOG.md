# VOODKA 2D asset catalog

The checked-in gallery at [`../assets/2d/index.html`](../assets/2d/index.html)
shows the recoverable 2D artwork in a browser. Its companion
[`manifest.json`](../assets/2d/manifest.json) records every export's source
path and SHA-256, dimensions, decoded pixel-index hash, palette provenance,
transparency key, and output hash. The original files remain in their existing
locations and are not rewritten by the exporter.

## Rebuild and verify

The repeatable converter is `port/tools/asset_export/export_assets.py`. Python
3.10 or later and Pillow 12.3.0 are required to decode the source GIF and
Autodesk FLC files and independently validate the PNG display. The PNG writer,
indexed-PNG parser, RGB6 handling, manifest generation, and output checks use
Python's standard library.

```powershell
python -m pip install -r port/tools/asset_export/requirements.txt
python port/tools/asset_export/export_assets.py
python port/tools/asset_export/export_assets.py --verify-only
python -m unittest discover -s port/tools/asset_export -p "test_*.py" -v
```

The default output is `assets/2d/`. `--output-dir` selects another dedicated
directory. The tool refuses to replace a directory that it does not own and
checks the generated-output marker before replacing a previous export. The
gallery is static HTML and works offline.

## What is included

The exporter inventories the canonical 76-entry `VODKA.TXT` archive manifest,
all source palette files under `CODE/`, the legacy P2/P6/WATER bitmap files,
all source art under `CODE/FLI/`, and the port-owned RGB6 palette inputs. At
this revision the catalog contains **468 indexed PNGs**: 404 image, sprite, or
frame exports and 64 palette swatches. All 76 archive entries are classified;
25 are non-image records (3D object data, palettes, the placeholder, signed
water simulation state, or camera paths). The six archived palettes have
swatches in the gallery and remain identified as palette records in the
manifest.

The browseable families are:

- Runtime scene images and texture data from archive entries 0–11, 16–29,
  36–44, 46–53, 54, 56, 58, 60, 62, 64, 66, 68, 71–73. This includes
  individually exported frames from the 36-, 19-, and 15-frame raw sprite
  stacks.
- 36 `EYE_AN01..36.GIF` source sheets at their actual 320×200 dimensions.
- Both 36-frame 64×64 Autodesk FLC sequences, decoded frame by frame with
  each frame's effective palette.
- The distinct `CODE/FLI/K1..K36.DAT` frames and their paired palette files,
  plus the `CLAT/K1..K36.CEL` / `CLAT/K1..K36.DAT` family using the palette
  embedded in each CEL file.
- The 36 frames in `CODE/FLI/2`, the P2 `T001.DAT` and `T001.CEL` sources,
  the separate `P2/BAQ/T001.DAT`, old truncated `CODE/WATER/` bitmaps, and
  the P6 source copies including its partial `MAPA.DAT`.
- Original RGB6 palette files, port source/runtime RGB6 tables, and the P3
  and P4 runtime palettes reconstructed from their palette-building code.
- `NFO/FO.TXT` as a monochrome CP437 block drawing. `VOODKA.NFO` and `FO.TXT`
  also have text previews beside the gallery.

The gallery groups frames and palettes by their role and links each entry back
to its unchanged source. Full-resolution PNGs are the deliverables; HTML CSS
may scale them for browsing, but the PNG pixel planes are never resized.

## PNG fidelity rules

- Raster exports use 8-bit indexed-color PNG (PNG color type 3). Source pixel
  bytes remain the PNG indices, including frames extracted from headerless
  stacks and complete rows from partial files.
- RGB6 palette channels are mapped exactly as the native port does:
  `min(value, 63) * 255 + 31`, integer-divided by 63. Palettes are not
  quantized, dithered, gamma-adjusted, or reordered.
- Indexed transparency is emitted only for documented blitter keys: index 0
  for P1 logos, the P2/P4/P5/P8 sun/logo sprites, P5's unused overlay images,
  and P7's water overlays; index `0x60` for P3's sun sprite. Other zero values
  remain opaque.
- P1 logo PNGs and the P3 tunnel texture preserve their source indices while
  using the corresponding palette range at entries 240–255. P3's generated
  palette is rebuilt from the `jup.pal` 16-color ramp and `tn.pal` top range.
  P4's composite palette follows its `make_pal` deltas and the subsequent
  `set_pal` ranges; the input component tables are listed in the manifest.
- Data fields with no standalone color palette (P3's shifted light map and
  P6's bump height, lighting lookup, and image-selection mask) are shown using
  an identity grayscale diagnostic palette. Their byte values are unchanged;
  the grayscale is explicitly marked as a viewing aid, not an original
  palette. Seven 160×100 signed-16-bit P7 wave-state files are simulation
  state, not indexed images, and remain classified as non-image archive data.
- `T002.DAT` in DANE has 40,896 bytes: 159 complete 256-byte rows and a
  192-byte final row. The PNG export uses a 256×159 image plus a 192×1
  fragment. It does not pad the missing 64 pixels. The same rule is used for
  truncated historical source files and the 5,999-byte P6 `MAPA.DAT` copy.
- `FO.TXT` has 27 CRLF-separated text rows of NUL and CP437 `0xDB` cells.
  The PNG is 80×27; the last row contains only 42 recorded cells and the
  remaining cells use the blank/background value. The original file hash and
  recorded row widths remain in the manifest.

## Source-format findings

The `CODE/FLI/` names represent several distinct assets, not interchangeable
copies. The 36 GIFs are 320×200 indexed art sheets. `EYE_ANI.FLC` and
`EYE_AN2.FLC` each contain 36 64×64 frames. The root `K1..K36.DAT` files are
64×64 frames with 31 `K*.PAL` files; frames 15–19 use `EYE_AN15..19.PAL`.
Those raw frames are distinct from `CLAT/K1..K36.DAT`. Each CLAT CEL is 4,896
bytes: 32-byte header, 768-byte RGB6 palette at offsets 32–799, then 4,096
pixels at offsets 800–4895. The CEL pixel plane matches its CLAT `.DAT` file.

Concatenating all 36 CLAT DAT files reproduces DANE `KLATKI.DAT` byte for
byte (SHA-256
`8e5b12ecc8925a0c95e369a6c662a6491b7523bdac91ea0be25082a46817e949`).
Concatenating the root `K*.DAT` frames reproduces `CODE/FLI/2` and DANE
`S2.DAT` byte for byte (SHA-256
`220e2791b2fdb866c90e7921f1e41637f46cf37c5759fd54570d3c0ade784b3c`).
The CEL palettes differ from the sidecar K palettes; the catalog keeps both
representations and their palette provenance separate.

`CODE/P2/T001.CEL` follows the same 32-byte header + RGB6 palette + raw-pixel
layout at 256×128. Its embedded palette matches `CODE/P2/T001.PAL`, and its
pixel plane matches `CODE/P2/T001.DAT`. `CODE/P2/BAQ/T001.DAT` is a separate
source path whose bytes match the DANE `T001.DAT`; the `CODE/P2/T001.DAT`
bytes differ. The gallery keeps these names and identities separate.

No in-demo bitmap font table or font file was found. The original NFO text is
not a runtime graphics asset; it is included for completeness and displayed
as CP437 text. The orphaned `CODE/DATAS/*.INC` files encode 3D mesh data and
are documented separately, not treated as 2D artwork.

## Validation and limits

The exporter checks the 76-entry archive classification and every known raw
asset size/layout before writing. Its indexed-PNG parser checks PNG chunk CRCs,
dimensions, indices, palette bytes, and transparency, then Pillow independently
decodes each output and verifies its indexed pixels and displayed RGBA values.
`--verify-only` rechecks all PNGs and source-file SHA-256 values. The manifest
currently reports 0 conversion failures.

This is an asset extraction and browsing catalog. It does not reconstruct
palette animation over time, render textures on their 3D meshes, or simulate
the P6/P7 effects. Those behaviors remain the responsibility of the demo and
are not needed to inspect the source pixel data.

## Windows application icon

`port/platform/resources/voodka_app.ico` is derived from the indexed P5
`2WORLD` sprite shown in this catalog. The sprite already uses palette index 0
for transparency. `port/tools/asset_export/build_voodka_icon.py` trims only the
transparent canvas margin and preserves the visible 4:3 artwork. It creates
16, 20, 24, 32, 40, 48, 64, 128, and 256-pixel variants directly from the
source: small icons use premultiplied-alpha Lanczos downsampling, while larger
icons keep the original palette colors crisp and antialias the silhouette's
alpha. Rebuild it with:

```powershell
python port/tools/asset_export/build_voodka_icon.py
```

The Win32 resource is embedded in both `VOODKA.exe` and `VOODKA_REFERENCE.exe`.
The shared Engine window provider supplies large and small icons to the class,
the title bar, and the taskbar, and refreshes them when Windows sends
`WM_DPICHANGED`.
