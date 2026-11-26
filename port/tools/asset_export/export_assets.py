#!/usr/bin/env python3
"""Export VOODKA's recoverable 2D artwork as indexed PNGs and a local catalog.

Raw demo/source files are read-only inputs. PNG pixel indices remain byte-for-
byte identical except where an input format is a text-cell drawing (FO.TXT),
and each PNG carries the palette needed to display those indices. RGB6 palettes
are expanded with the port's exact VGA-to-RGB8 rule.
"""

from __future__ import annotations

import argparse
import hashlib
import html
import json
import os
import re
import shutil
import struct
import sys
import tempfile
import zlib
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterable


TOOL_ID = "voodka-2d-asset-export"
TOOL_VERSION = 1
ROOT = Path(__file__).resolve().parents[3]
SOURCE_ROOT = ROOT / "demoscene-absence-voodka-master"
DANE = SOURCE_ROOT / "CODE" / "LINKER" / "DANE"
FLI = SOURCE_ROOT / "CODE" / "FLI"
PALETTE_DIR = ROOT / "port" / "demo" / "voodka" / "content" / "palettes"
PORT_PALETTE_DIR = ROOT / "port" / "data" / "pal"
DEFAULT_OUTPUT = ROOT / "assets" / "2d"
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
MARKER_NAME = ".voodka-asset-export.json"


class ExportError(RuntimeError):
    """Raised when a source asset is incomplete or has an unverified layout."""


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def relative(path: Path) -> str:
    return path.resolve().relative_to(ROOT.resolve()).as_posix()


def safe_output_path(value: str) -> Path:
    path = Path(value)
    if path.is_absolute() or ".." in path.parts or not path.parts:
        raise ExportError(f"Unsafe generated path: {value}")
    return path


def escape_preformatted_text(value: str) -> str:
    """HTML-escape text while encoding trailing whitespace as visible entities."""
    rendered: list[str] = []
    for line in value.splitlines(keepends=True):
        content = line.rstrip("\r\n")
        ending = "\n" if line[len(content) :] else ""
        first_content = len(content) - len(content.lstrip(" \t"))
        first_trailing = len(content.rstrip(" \t"))
        if first_content > first_trailing:
            first_content = len(content)
            first_trailing = len(content)

        def encode_spaces(spaces: str) -> str:
            return "".join("&#32;" if char == " " else "&#9;" for char in spaces)

        escaped = encode_spaces(content[:first_content])
        escaped += html.escape(content[first_content:first_trailing])
        escaped += encode_spaces(content[first_trailing:])
        rendered.append(escaped + ending)
    return "".join(rendered)


def normalize_rgb6(value: int) -> int:
    """Match enhanced_renderer.cpp's VGA 6-bit to 8-bit conversion."""
    clamped = min(max(value, 0), 63)
    return (clamped * 255 + 31) // 63


def rgb6_palette(raw: bytes, *, label: str) -> list[tuple[int, int, int]]:
    if not raw or len(raw) % 3:
        raise ExportError(f"{label}: RGB6 palette length is not a positive multiple of 3")
    if len(raw) // 3 > 256:
        raise ExportError(f"{label}: palette exceeds 256 entries")
    if max(raw) > 63:
        raise ExportError(f"{label}: RGB6 component exceeds 63")
    return [
        (normalize_rgb6(raw[i]), normalize_rgb6(raw[i + 1]), normalize_rgb6(raw[i + 2]))
        for i in range(0, len(raw), 3)
    ]


def read_rgb6_file(path: Path) -> tuple[bytes, list[tuple[int, int, int]]]:
    raw = path.read_bytes()
    return raw, rgb6_palette(raw, label=relative(path))


def _chunk(kind: bytes, payload: bytes) -> bytes:
    body = kind + payload
    return struct.pack(">I", len(payload)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)


def encode_indexed_png(
    width: int,
    height: int,
    pixels: bytes,
    palette: list[tuple[int, int, int]],
    *,
    transparent_index: int | None = None,
) -> bytes:
    if width <= 0 or height <= 0 or len(pixels) != width * height:
        raise ExportError(f"Invalid indexed image geometry {width}x{height} for {len(pixels)} bytes")
    if not palette or len(palette) > 256:
        raise ExportError(f"PNG palette must contain 1..256 entries, got {len(palette)}")
    if max(pixels, default=0) >= len(palette):
        raise ExportError(
            f"Pixel index {max(pixels)} exceeds palette with {len(palette)} entries"
        )
    if transparent_index is not None and not 0 <= transparent_index < len(palette):
        raise ExportError(f"Transparent palette index {transparent_index} is out of range")
    plte = bytes(channel for color in palette for channel in color)
    scanlines = b"".join(
        b"\x00" + pixels[y * width : (y + 1) * width]
        for y in range(height)
    )
    chunks = [
        _chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 3, 0, 0, 0)),
        _chunk(b"PLTE", plte),
    ]
    if transparent_index is not None:
        chunks.append(_chunk(b"tRNS", bytes([255] * transparent_index + [0])))
    chunks.extend((_chunk(b"IDAT", zlib.compress(scanlines, level=9)), _chunk(b"IEND", b"")))
    return PNG_SIGNATURE + b"".join(chunks)


def decode_our_indexed_png(data: bytes) -> tuple[int, int, bytes, bytes, bytes]:
    """Validate PNG chunks and decode the exact indexed format emitted here."""
    if not data.startswith(PNG_SIGNATURE):
        raise ExportError("PNG signature is invalid")
    offset = len(PNG_SIGNATURE)
    width = height = 0
    palette = transparency = b""
    compressed = bytearray()
    saw_end = False
    while offset < len(data):
        if offset + 12 > len(data):
            raise ExportError("PNG chunk header is truncated")
        length = struct.unpack_from(">I", data, offset)[0]
        end = offset + 12 + length
        if end > len(data):
            raise ExportError("PNG chunk payload is truncated")
        kind = data[offset + 4 : offset + 8]
        payload = data[offset + 8 : offset + 8 + length]
        crc = struct.unpack_from(">I", data, offset + 8 + length)[0]
        if zlib.crc32(kind + payload) & 0xFFFFFFFF != crc:
            raise ExportError(f"PNG {kind.decode('ascii', 'replace')} CRC mismatch")
        if kind == b"IHDR":
            if len(payload) != 13:
                raise ExportError("PNG IHDR size is invalid")
            width, height, depth, color, compression, filtering, interlace = struct.unpack(
                ">IIBBBBB", payload
            )
            if (depth, color, compression, filtering, interlace) != (8, 3, 0, 0, 0):
                raise ExportError("PNG is not a non-interlaced 8-bit indexed image")
        elif kind == b"PLTE":
            palette = payload
        elif kind == b"tRNS":
            transparency = payload
        elif kind == b"IDAT":
            compressed.extend(payload)
        elif kind == b"IEND":
            saw_end = True
            if length != 0:
                raise ExportError("PNG IEND must be empty")
            break
        offset = end
    if not saw_end or not width or not height or not palette or len(palette) % 3:
        raise ExportError("PNG is missing required indexed-image chunks")
    raw = zlib.decompress(compressed)
    stride = width + 1
    if len(raw) != stride * height:
        raise ExportError("PNG scanline data size does not match IHDR")
    rows = []
    for y in range(height):
        row = raw[y * stride : (y + 1) * stride]
        if row[0] != 0:
            raise ExportError("PNG uses an unexpected scanline filter")
        rows.append(row[1:])
    return width, height, b"".join(rows), palette, transparency


@dataclass(frozen=True)
class Palette:
    key: str
    title: str
    colors: tuple[tuple[int, int, int], ...]
    sources: tuple[dict[str, Any], ...]
    encoding: str
    notes: str = ""


class Exporter:
    def __init__(self, output_root: Path) -> None:
        self.output_root = output_root.resolve()
        self.images: list[dict[str, Any]] = []
        self.non_graphics: list[dict[str, Any]] = []
        self.generated: dict[str, bytes] = {}
        self._image_ids: set[str] = set()

    def add_image(
        self,
        *,
        image_id: str,
        title: str,
        category: str,
        source: list[dict[str, Any]],
        width: int,
        height: int,
        pixels: bytes,
        palette: list[tuple[int, int, int]],
        palette_sources: list[dict[str, Any]],
        palette_description: str,
        output: str,
        transparent_index: int | None = None,
        interpretation: str = "Exact source indices and original palette colors.",
        extra: dict[str, Any] | None = None,
    ) -> dict[str, Any]:
        if image_id in self._image_ids:
            raise ExportError(f"Duplicate asset id: {image_id}")
        self._image_ids.add(image_id)
        destination = safe_output_path(output)
        png = encode_indexed_png(width, height, pixels, palette, transparent_index=transparent_index)
        png_width, png_height, decoded, plte, trns = decode_our_indexed_png(png)
        if (png_width, png_height, decoded) != (width, height, pixels):
            raise ExportError(f"PNG round-trip pixel validation failed for {image_id}")
        expected_plte = bytes(channel for color in palette for channel in color)
        expected_trns = (
            bytes([255] * transparent_index + [0]) if transparent_index is not None else b""
        )
        if plte != expected_plte or trns != expected_trns:
            raise ExportError(f"PNG round-trip palette validation failed for {image_id}")
        if destination.as_posix() in self.generated:
            raise ExportError(f"Generated output collision: {destination}")
        self.generated[destination.as_posix()] = png
        record: dict[str, Any] = {
            "id": image_id,
            "title": title,
            "category": category,
            "kind": "palette" if category.startswith("palettes/") else "image",
            "source": source,
            "width": width,
            "height": height,
            "pixel_indices_sha256": sha256(pixels),
            "palette": {
                "description": palette_description,
                "sources": palette_sources,
                "entry_count": len(palette),
                "rgb8_sha256": sha256(expected_plte),
                "transparent_index": transparent_index,
            },
            "interpretation": interpretation,
            "output": destination.as_posix(),
            "png_sha256": sha256(png),
        }
        if extra:
            record.update(extra)
        self.images.append(record)
        return record

    def add_non_graphic(self, path: Path, reason: str, *, archive_index: int | None = None) -> None:
        data = path.read_bytes()
        record: dict[str, Any] = {
            "source": relative(path),
            "size_bytes": len(data),
            "sha256": sha256(data),
            "reason": reason,
        }
        if archive_index is not None:
            record["archive_index"] = archive_index
        self.non_graphics.append(record)

    def add_palette(
        self,
        *,
        key: str,
        title: str,
        colors: Iterable[tuple[int, int, int]],
        sources: list[dict[str, Any]],
        output: str,
        category: str,
        description: str,
        notes: str = "",
        palette_input: list[tuple[int, int, int]] | None = None,
    ) -> list[tuple[int, int, int]]:
        colors = list(colors)
        if not colors or len(colors) > 256:
            raise ExportError(f"{title}: invalid palette size {len(colors)}")
        swatch_width = max(width for width in range(1, min(16, len(colors)) + 1) if len(colors) % width == 0)
        swatch_height = len(colors) // swatch_width
        # Choose a factorized grid so every pixel corresponds to a real entry.
        pixels = bytes(range(len(colors)))
        output_colors = palette_input if palette_input is not None else colors
        self.add_image(
            image_id=key,
            title=title,
            category=category,
            source=sources,
            width=swatch_width,
            height=swatch_height,
            pixels=pixels,
            palette=output_colors,
            palette_sources=sources,
            palette_description=description,
            output=output,
            interpretation=(
                "Palette swatch; one PNG pixel per real palette entry in source order. "
                "RGB6 values use the port's rounded VGA expansion."
                + (f" {notes}" if notes else "")
            ),
            extra={"palette_entries": len(colors), "palette_notes": notes},
        )
        return colors

    def write(self) -> None:
        self.images.sort(key=lambda item: (item["category"], item["id"]))
        self.non_graphics.sort(key=lambda item: item.get("archive_index", -1))
        self.generated["index.html"] = make_catalog(self.images, self.non_graphics)
        manifest = {
            "format": "voodka-2d-assets",
            "schema_version": 1,
            "generated_by": {"tool": TOOL_ID, "version": TOOL_VERSION},
            "source_root": "demoscene-absence-voodka-master",
            "output_root": (
                self.output_root.relative_to(ROOT).as_posix()
                if self.output_root.is_relative_to(ROOT)
                else "external-output-directory"
            ),
            "summary": {
                "indexed_png_images_and_sprites": sum(x["kind"] == "image" for x in self.images),
                "palette_swatches": sum(x["kind"] == "palette" for x in self.images),
                "non_graphic_source_files": len(self.non_graphics),
                "related_non_graphic_sources": 2,
                "conversion_failures": 0,
            },
            "conversion_failures": [],
            "related_non_graphic_sources": [
                {
                    **source_record(SOURCE_ROOT / "CODE" / "FLI" / "AA.CFG"),
                    "reason": "Autodesk Animator configuration, not pixel or palette data.",
                },
                {
                    **source_record(SOURCE_ROOT / "NFO" / "VOODKA.NFO"),
                    "reason": "CP437 text information file; shown in an HTML preview and not an in-demo font table.",
                },
            ],
            "images": self.images,
            "non_graphics": self.non_graphics,
            "validation": {
                "all_pngs_round_trip_indices_palette_and_transparency": True,
                "source_files_are_read_only": True,
                "rgb6_conversion": "min(value,63) * 255 + 31, integer-divided by 63",
            },
        }
        manifest_bytes = (json.dumps(manifest, indent=2, ensure_ascii=False) + "\n").encode("utf-8")
        self.generated["manifest.json"] = manifest_bytes
        commit_generated_tree(self.output_root, self.generated)


def source_record(path: Path, *, offset: int | None = None, length: int | None = None) -> dict[str, Any]:
    data = path.read_bytes()
    record: dict[str, Any] = {
        "path": relative(path),
        "size_bytes": len(data),
        "sha256": sha256(data),
    }
    if offset is not None:
        record["offset_bytes"] = offset
    if length is not None:
        record["span_bytes"] = length
    return record


def palette_metadata(path: Path) -> tuple[bytes, list[tuple[int, int, int]]]:
    return read_rgb6_file(path)


def build_runtime_palettes() -> dict[str, Palette]:
    paths = {
        "eye": PALETTE_DIR / "eye_glass.rgb6",
        "temple": PALETTE_DIR / "temple_city_world.rgb6",
        "p4_surface": PALETTE_DIR / "processor_surface.rgb6",
        "p4_texture": PALETTE_DIR / "processor_texture_grayscale.rgb6",
        "p4_object": PALETTE_DIR / "processor_object.rgb6",
        "metal": PALETTE_DIR / "shared_metal.rgb6",
        "red_lamp": PALETTE_DIR / "red_lamp.rgb6",
        "jup": PORT_PALETTE_DIR / "jup.pal",
        "tn": PORT_PALETTE_DIR / "tn.pal",
    }
    raw: dict[str, bytes] = {}
    colors: dict[str, list[tuple[int, int, int]]] = {}
    for key, path in paths.items():
        if not path.is_file():
            raise ExportError(f"Required runtime palette is missing: {relative(path)}")
        raw[key], colors[key] = palette_metadata(path)

    p3_source = [tuple(raw["jup"][i : i + 3]) for i in range(0, len(raw["jup"]), 3)]
    tn_source = [tuple(raw["tn"][i : i + 3]) for i in range(0, len(raw["tn"]), 3)]
    if len(p3_source) != 16 or len(tn_source) != 16:
        raise ExportError("P3 source palettes must each contain exactly 16 RGB6 entries")
    p3_raw: list[tuple[int, int, int]] = []
    level = 63
    for _ in range(16):
        for color in p3_source:
            p3_raw.append(tuple(min(63, max(0, component + level)) for component in color))
        level -= 11
    p3_raw[240:256] = tn_source

    p4_raw = [(0, 0, 0)] * 256
    surface = [tuple(raw["p4_surface"][i : i + 3]) for i in range(0, len(raw["p4_surface"]), 3)]
    texture = [tuple(raw["p4_texture"][i : i + 3]) for i in range(0, len(raw["p4_texture"]), 3)]
    obj = [tuple(raw["p4_object"][i : i + 3]) for i in range(0, len(raw["p4_object"]), 3)]
    metal = [tuple(raw["metal"][i : i + 3]) for i in range(0, len(raw["metal"]), 3)]
    if (len(surface), len(texture), len(obj), len(metal)) != (64, 22, 33, 64):
        raise ExportError("P4 runtime palette inputs must contain 64/22/33/64 entries")
    p4_raw[0:64] = surface
    p4_raw[64:128] = [
        (min(63, max(0, r - 2)), min(63, max(0, g + 4)), min(63, max(0, b + 6)))
        for r, g, b in surface
    ]
    p4_raw[128:150] = [
        (max(0, r - 22), max(0, g - 22), max(0, b - 22))
        for r, g, b in texture
    ]
    p4_raw[144:177] = obj
    p4_raw[192:256] = metal

    def make(key: str, title: str, raw_colors: list[tuple[int, int, int]], sources: list[Path], encoding: str, notes: str = "") -> Palette:
        expanded = tuple(
            (normalize_rgb6(color[0]), normalize_rgb6(color[1]), normalize_rgb6(color[2]))
            for color in raw_colors
        )
        return Palette(
            key,
            title,
            expanded,
            tuple(source_record(path) for path in sources),
            encoding,
            notes,
        )

    return {
        "eye": make("runtime-eye-glass", "P1 eye and glass runtime palette", colors["eye"], [paths["eye"]], "RGB6", "Includes the 256-color lookup used by P1 logos and dissolve screens."),
        "temple": make("runtime-temple-city", "P2 temple-city runtime palette", colors["temple"], [paths["temple"]], "RGB6", "Recovered inline jjdj world palette."),
        "p3": make("runtime-tunnel-composite", "P3 generated tunnel palette", p3_raw, [paths["jup"], paths["tn"]], "RGB6", "Exact make_pal ramp (16 levels, signed clamp) plus tn.pal at entries 240..255."),
        "p4": make("runtime-processor-composite", "P4 generated processor palette", p4_raw, [paths["p4_surface"], paths["p4_texture"], paths["p4_object"], paths["metal"]], "RGB6", "Rebuilt from source make_pal offsets and subsequent set_pal ranges."),
        "red_lamp": make("runtime-red-lamp", "P8 red-lamp runtime palette", colors["red_lamp"], [paths["red_lamp"]], "RGB6", "Port runtime table assembled from the recovered P8 palette sources."),
    }


def add_source_palette_swatches(exporter: Exporter) -> dict[str, list[tuple[int, int, int]]]:
    palette_sources: list[tuple[Path, str]] = []
    palette_sources.extend((p, "palettes/source") for p in sorted((SOURCE_ROOT / "CODE").rglob("*.PAL")))
    palette_sources.extend((p, "palettes/port-source") for p in sorted(PORT_PALETTE_DIR.glob("*.pal")))
    palette_sources.extend((p, "palettes/port-runtime") for p in sorted(PALETTE_DIR.glob("*.rgb6")))
    result: dict[str, list[tuple[int, int, int]]] = {}
    for path, category in palette_sources:
        raw = path.read_bytes()
        label = relative(path)
        if path.name.upper() == "TN.PAL" and any(byte in raw for byte in b"0123456789") and max(raw) > 63:
            values = [int(value) for value in re.findall(rb"\d+", raw)]
            if len(values) != 60 or any(value > 63 for value in values):
                raise ExportError(f"{label}: expected 60 textual RGB6 values")
            palette_bytes = bytes(values[:48])
            colors = rgb6_palette(palette_bytes, label=label)
            note = "Original text contains 60 values; P3 reads the first 48 (16 RGB triplets)."
            source_size = len(raw)
        else:
            colors = rgb6_palette(raw, label=label)
            note = ""
            source_size = len(raw)
        key = "palette-" + re.sub(r"[^a-z0-9]+", "-", label.lower()).strip("-")
        result[label] = colors
        exporter.add_palette(
            key=key,
            title=label,
            colors=colors,
            sources=[source_record(path)],
            output=f"images/{category}/{key}.png",
            category=category,
            description=f"{len(colors)} RGB6 entries from {label}",
            notes=note,
        )
        exporter.images[-1]["source_bytes"] = source_size
    return result


def add_composite_palette_swatches(exporter: Exporter, palettes: dict[str, Palette]) -> None:
    descriptions = {
        "p3": ("palettes/runtime", "images/palettes/runtime/p3-tunnel-composite.png"),
        "p4": ("palettes/runtime", "images/palettes/runtime/p4-processor-composite.png"),
    }
    for key, (category, output) in descriptions.items():
        palette = palettes[key]
        exporter.add_palette(
            key=palette.key,
            title=palette.title,
            colors=palette.colors,
            sources=list(palette.sources),
            output=output,
            category=category,
            description=palette.encoding,
            notes=palette.notes,
        )


def mapped_palette(palette: Palette, *, offset: int = 0, count: int | None = None) -> list[tuple[int, int, int]]:
    if offset < 0 or offset >= len(palette.colors):
        raise ExportError(f"{palette.title}: palette offset {offset} is out of range")
    end = len(palette.colors) if count is None else offset + count
    if end > len(palette.colors):
        raise ExportError(f"{palette.title}: palette range {offset}..{end} exceeds its size")
    return list(palette.colors[offset:end])


def palette_source_record(path: Path, *, note: str = "") -> dict[str, Any]:
    record = source_record(path)
    if note:
        record["note"] = note
    return record


def archive_specs(palettes: dict[str, Palette], dane_palettes: dict[str, list[tuple[int, int, int]]]) -> tuple[dict[int, dict[str, Any]], dict[int, str]]:
    def pal_from_dane(filename: str) -> tuple[list[tuple[int, int, int]], list[dict[str, Any]], str]:
        path = DANE / filename
        colors = dane_palettes[relative(path)]
        return colors, [palette_source_record(path)], relative(path)

    def runtime(name: str) -> tuple[list[tuple[int, int, int]], list[dict[str, Any]], str]:
        palette = palettes[name]
        return list(palette.colors), list(palette.sources), palette.title

    specs: dict[int, dict[str, Any]] = {}

    def one(index: int, width: int, height: int, palette_name: str, *, category: str, title: str | None = None, transparent: int | None = None, palette_offset: int = 0, diagnostic: bool = False) -> None:
        if palette_name == "gray":
            colors, sources, description = [(v, v, v) for v in range(256)], [], "Diagnostic identity grayscale; source indices are unchanged and no source RGB palette is claimed."
        elif palette_name in palettes:
            colors, sources, description = runtime(palette_name)
        else:
            colors, sources, description = pal_from_dane(palette_name)
        if palette_offset:
            description += f"; effective palette starts at source entry {palette_offset}"
        specs[index] = {
            "width": width,
            "height": height,
            "colors": colors,
            "palette_sources": sources,
            "palette_description": description,
            "category": category,
            "title": title,
            "transparent": transparent,
            "diagnostic": diagnostic,
            "palette_offset": palette_offset,
        }

    one(0, 128, 128, "OBRAZEK.PAL", category="runtime/p2", title="P2 unused obrazek bitmap")
    one(1, 256, 128, "temple", category="runtime/p2", title="P2 texture T001")
    specs[2] = {
        "width": 256, "height": 160, "colors": list(palettes["temple"].colors),
        "palette_sources": list(palettes["temple"].sources), "palette_description": palettes["temple"].title,
        "category": "runtime/p2", "title": "P2 texture T002 (truncated source row)", "transparent": None,
        "diagnostic": False, "partial": True,
    }
    one(3, 256, 256, "temple", category="runtime/p2", title="P2 environment map")
    one(4, 256, 200, "eye", category="runtime/p1", title="P1 eye head texture")
    for index, name, width in ((5, "_LOGO1.INC", 140), (6, "_LOGO2.INC", 231), (7, "_LOGO3.INC", 150), (8, "_LOGO4.INC", 162)):
        one(index, width, 42, "eye", category="runtime/p1", title=f"P1 logo {name[5]}", transparent=0, palette_offset=240)
    for index in (9, 10, 11):
        one(index, 320, 200, "eye", category="runtime/p1", title=f"P1 dissolve image WLK{index - 8}")
    one(16, 64, 64, "temple", category="runtime/p2", title="P2 sun sprite", transparent=0)
    for index, title in ((17, "P2 water source image"), (19, "P2 water background")):
        one(index, 320, 200, "ABSENCE.PAL", category="runtime/p2", title=title)
    one(20, 256, 152, "p3", category="runtime/p3", title="P3 Jupiter texture")
    one(21, 256, 200, "gray", category="runtime/p3", title="P3 shifted light-map values", diagnostic=True)
    one(22, 256, 256, "p3", category="runtime/p3", title="P3 tunnel texture", palette_offset=240)
    one(23, 64, 64, "p3", category="runtime/p3", title="P3 sun sprite", transparent=0x60)
    one(24, 256, 172, "p4", category="runtime/p4", title="P4 and P8 surface texture")
    for index, title in ((25, "P4 texture grayscale source"), (26, "P4 object texture"), (27, "P4 and P8 metal texture")):
        one(index, 256, 200, "p4", category="runtime/p4", title=title)
    one(28, 64, 50, "p4", category="runtime/p4", title="P4 animated logo", transparent=0)
    one(29, 320, 200, "TULL.PAL", category="runtime/p4", title="P4 outro image")
    one(36, 128, 128, "2WORLD.PAL", category="runtime/p5", title="P5 water source image")
    one(38, 256, 256, "2WORLD.PAL", category="runtime/p5", title="P5 environment map")
    for index in (39, 40):
        one(index, 256, 128, "2WORLD.PAL", category="runtime/p5", title=f"P5 texture T00{index - 38}")
    for index in range(41, 45):
        one(index, 320, 200, "2WORLD.PAL", category="runtime/p5", title=f"P5 screen image W{index - 40}")
    for index in range(46, 50):
        one(index, 156, 96, "2WORLD.PAL", category="runtime/p5", title=f"P5 unused overlay H{index - 45}", transparent=0)
    one(50, 320, 200, "gray", category="runtime/p6", title="P6 bump height field", diagnostic=True)
    one(52, 128, 128, "gray", category="runtime/p6", title="P6 bump lighting lookup table", diagnostic=True)
    one(53, 320, 200, "gray", category="runtime/p6", title="P6 image-selection mask", diagnostic=True)
    for index, title in ((54, "pulse"), (56, "camorra"), (58, "poison"), (60, "substanc"), (62, "tcman"), (64, "hypnotiz"), (66, "motion"), (68, "woda")):
        one(index, 160, 100, "WODA.PAL", category="runtime/p7", title=f"P7 water image {title}", transparent=0)
    one(71, 320, 199, "LAST.PAL", category="runtime/p8", title="P8 outro image")
    one(72, 64, 64, "2WORLD.PAL", category="runtime/p5", title="P5 sun sprite", transparent=0)
    one(73, 64, 64, "red_lamp", category="runtime/p8", title="P8 sun sprite", transparent=0)
    return specs, {
        12: "3D V3D wall object; not a 2D image",
        13: "3D V3D wall object; not a 2D image",
        14: "3D V3D wall object; not a 2D image",
        15: "3D V3D torus object; not a 2D image",
        18: "768-byte RGB6 palette; exported as a palette swatch",
        30: "768-byte RGB6 palette; exported as a palette swatch",
        31: "3D V3D wall object; not a 2D image",
        32: "3D V3D wall object; not a 2D image",
        33: "3D V3D wall object; not a 2D image",
        34: "3D V3D torus object; not a 2D image",
        35: "3D V3M morph target; not a 2D image",
        37: "768-byte RGB6 palette; exported as a palette swatch",
        45: "One-byte placeholder, not an image",
        51: "768-byte RGB6 palette; exported as a palette swatch",
        55: "Signed 16-bit water-simulation initial state, not an image",
        57: "Signed 16-bit water-simulation initial state, not an image",
        59: "Signed 16-bit water-simulation initial state, not an image",
        61: "Signed 16-bit water-simulation initial state, not an image",
        63: "Signed 16-bit water-simulation initial state, not an image",
        65: "Signed 16-bit water-simulation initial state, not an image",
        67: "Signed 16-bit water-simulation initial state, not an image",
        69: "768-byte RGB6 palette; exported as a palette swatch",
        70: "768-byte RGB6 palette; exported as a palette swatch",
        74: "Binary camera path (9 dwords per node), not an image",
        75: "Binary camera path (9 dwords per node), not an image",
    }


def parse_archive_manifest() -> list[Path]:
    manifest = SOURCE_ROOT / "CODE" / "LINKER" / "VODKA.TXT"
    lines = [line.strip() for line in manifest.read_text(encoding="ascii").splitlines() if line.strip()]
    if not lines or not lines[0].isdigit():
        raise ExportError("VODKA.TXT has no valid declared file count")
    count = int(lines[0])
    entries = lines[1:]
    if count != len(entries) or count != 76:
        raise ExportError(f"VODKA.TXT count is {count}, with {len(entries)} entries (expected 76)")
    paths: list[Path] = []
    for entry in entries:
        normalized = entry.replace("\\", "/").split("/")[-1]
        if not normalized:
            raise ExportError(f"Empty archive manifest entry: {entry}")
        path = DANE / normalized
        if not path.is_file():
            raise ExportError(f"Archive payload is missing: {relative(path)}")
        paths.append(path)
    return paths


def export_archive_images(exporter: Exporter, palettes: dict[str, Palette]) -> list[Path]:
    entries = parse_archive_manifest()
    dane_palette_paths = {
        p.name.upper(): p for p in DANE.glob("*.PAL")
    }
    dane_palettes = {
        relative(path): read_rgb6_file(path)[1]
        for path in dane_palette_paths.values()
    }
    specs, non_graphics = archive_specs(palettes, dane_palettes)
    expected_indices = set(range(76))
    if set(specs) | set(non_graphics) != expected_indices:
        missing = sorted(expected_indices - set(specs) - set(non_graphics))
        extra = sorted((set(specs) | set(non_graphics)) - expected_indices)
        raise ExportError(f"Archive classification is incomplete: missing={missing}, extra={extra}")

    # Export every archive palette as a catalog image and account for the archive record.
    for index, path in enumerate(entries):
        if index in non_graphics:
            exporter.add_non_graphic(path, non_graphics[index], archive_index=index)
            continue
        spec = specs[index]
        data = path.read_bytes()
        title = spec["title"] or path.name
        if spec.get("partial"):
            stride = spec["width"]
            full_size = (len(data) // stride) * stride
            rem = len(data) - full_size
            if full_size:
                exporter.add_image(
                    image_id=f"archive-{index:02d}-{path.stem.lower()}-complete-rows",
                    title=title + " complete rows",
                    category=spec["category"],
                    source=[source_record(path, offset=0, length=full_size)],
                    width=stride,
                    height=full_size // stride,
                    pixels=data[:full_size],
                    palette=spec["colors"],
                    palette_sources=spec["palette_sources"],
                    palette_description=spec["palette_description"],
                    output=f"images/{spec['category']}/archive-{index:02d}-{path.stem.lower()}-complete.png",
                    interpretation="Exact source rows; trailing incomplete row is exported separately.",
                    extra={"archive_index": index, "source_total_bytes": len(data)},
                )
            if rem:
                exporter.add_image(
                    image_id=f"archive-{index:02d}-{path.stem.lower()}-partial-row",
                    title=title + " trailing partial row",
                    category=spec["category"],
                    source=[source_record(path, offset=full_size, length=rem)],
                    width=rem,
                    height=1,
                    pixels=data[full_size:],
                    palette=spec["colors"],
                    palette_sources=spec["palette_sources"],
                    palette_description=spec["palette_description"],
                    output=f"images/{spec['category']}/archive-{index:02d}-{path.stem.lower()}-partial-row.png",
                    interpretation="Exact trailing source bytes; no missing columns are padded or invented.",
                    extra={"archive_index": index, "source_total_bytes": len(data)},
                )
            continue
        if index in (16, 23, 28, 72, 73):
            frame_size = spec["width"] * spec["height"]
            if len(data) % frame_size:
                raise ExportError(f"{relative(path)} does not divide evenly into declared frames")
            frame_count = len(data) // frame_size
            expected_frames = {16: 36, 23: 36, 28: 15, 72: 19, 73: 19}[index]
            if frame_count != expected_frames:
                raise ExportError(f"{relative(path)} has {frame_count} frames, expected {expected_frames}")
            for frame in range(frame_count):
                pixels = data[frame * frame_size : (frame + 1) * frame_size]
                colors = spec["colors"]
                if max(pixels) >= len(colors):
                    raise ExportError(f"{relative(path)} frame {frame} indexes past its palette")
                exporter.add_image(
                    image_id=f"archive-{index:02d}-{path.stem.lower()}-frame-{frame:02d}",
                    title=f"{title}, frame {frame + 1:02d}/{frame_count:02d}",
                    category=spec["category"],
                    source=[source_record(path, offset=frame * frame_size, length=frame_size)],
                    width=spec["width"],
                    height=spec["height"],
                    pixels=pixels,
                    palette=colors,
                    palette_sources=spec["palette_sources"],
                    palette_description=spec["palette_description"],
                    output=f"images/{spec['category']}/archive-{index:02d}-{path.stem.lower()}/frame-{frame:02d}.png",
                    transparent_index=spec["transparent"],
                    interpretation="Exact frame bytes from a headerless fixed-size sprite stack.",
                    extra={"archive_index": index, "frame_index_zero_based": frame, "frame_count": frame_count},
                )
            continue
        if len(data) != spec["width"] * spec["height"]:
            raise ExportError(
                f"Archive image {index} {path.name}: {len(data)} bytes != "
                f"{spec['width']}x{spec['height']} pixels"
            )
        colors = spec["colors"]
        palette_offset = spec.get("palette_offset", 0)
        if palette_offset:
            used = max(data) + 1
            colors = mapped_palette(
                Palette("temporary", "effective", tuple(colors), (), "RGB8"),
                offset=palette_offset,
                count=used,
            )
        if max(data) >= len(colors):
            raise ExportError(f"Archive image {index} {path.name} indexes past its assigned palette")
        exporter.add_image(
            image_id=f"archive-{index:02d}-{path.stem.lower()}",
            title=title,
            category=spec["category"],
            source=[source_record(path)],
            width=spec["width"],
            height=spec["height"],
            pixels=data,
            palette=colors,
            palette_sources=spec["palette_sources"],
            palette_description=spec["palette_description"],
            output=f"images/{spec['category']}/archive-{index:02d}-{path.stem.lower()}.png",
            transparent_index=spec["transparent"],
            interpretation=(
                "Diagnostic grayscale view of exact source indices; source uses the values as effect data."
                if spec["diagnostic"]
                else "Exact source indices and the scene's effective runtime palette."
            ),
            extra={"archive_index": index, "source_total_bytes": len(data)},
        )
    return entries


def export_historical_bitmaps(exporter: Exporter, palettes: dict[str, Palette]) -> None:
    p2 = SOURCE_ROOT / "CODE" / "P2"
    p2_pal_path = p2 / "T001.PAL"
    p2_raw_pal, p2_colors = read_rgb6_file(p2_pal_path)
    p2_pal_source = [palette_source_record(p2_pal_path)]
    if (p2 / "BAQ" / "T001.DAT").read_bytes() != (DANE / "T001.DAT").read_bytes():
        raise ExportError("CODE/P2/BAQ/T001.DAT no longer matches the DANE T001 payload")
    if (p2 / "T001.DAT").read_bytes() == (DANE / "T001.DAT").read_bytes():
        raise ExportError("CODE/P2/T001.DAT unexpectedly became byte-identical to the DANE payload")
    for source_path, title, out_id in (
        (p2 / "T001.DAT", "P2 source T001 texture", "p2-source-t001"),
        (p2 / "BAQ" / "T001.DAT", "P2 BAQ source T001 texture", "p2-baq-t001"),
    ):
        data = source_path.read_bytes()
        if len(data) != 256 * 128:
            raise ExportError(f"{relative(source_path)} is not the verified 256x128 T001 source")
        exporter.add_image(
            image_id=out_id,
            title=title,
            category="source/legacy-p2",
            source=[source_record(source_path)],
            width=256,
            height=128,
            pixels=data,
            palette=p2_colors,
            palette_sources=p2_pal_source,
            palette_description="CODE/P2/T001.PAL (RGB6)",
            output=f"images/source/legacy-p2/{out_id}.png",
            interpretation="Exact source indices and paired source RGB6 palette.",
        )
    cel_path = p2 / "T001.CEL"
    cel = cel_path.read_bytes()
    width, height = struct.unpack_from("<HH", cel, 2)
    if (width, height) != (256, 128) or len(cel) != 32 + 768 + width * height:
        raise ExportError("P2 T001.CEL does not match its verified 32-byte header + palette + pixels layout")
    cel_palette_raw = cel[32:800]
    cel_pixels = cel[800:]
    if cel_palette_raw != p2_raw_pal or cel_pixels != (p2 / "T001.DAT").read_bytes():
        raise ExportError("P2 T001.CEL disagrees with the paired .PAL or .DAT")
    exporter.add_image(
        image_id="p2-source-t001-cel",
        title="P2 T001 Autodesk CEL source",
        category="source/legacy-p2",
        source=[source_record(cel_path)],
        width=width,
        height=height,
        pixels=cel_pixels,
        palette=rgb6_palette(cel_palette_raw, label=relative(cel_path)),
        palette_sources=[palette_source_record(cel_path, note="Embedded RGB6 palette bytes 32..799")],
        palette_description="RGB6 palette embedded at offset 32; pixel plane starts at byte 800.",
        output="images/source/legacy-p2/p2-source-t001-cel.png",
        interpretation="Exact pixel plane from the CEL container; its embedded palette and sidecar match byte-for-byte.",
        extra={"container_header_bytes": 32, "palette_offset_bytes": 32, "pixel_offset_bytes": 800},
    )

    # Old CODE/WATER copies are truncated; show every complete row and final fragment without padding.
    water_dir = SOURCE_ROOT / "CODE" / "WATER"
    for name, stride, palette_name in (
        ("OBRAZEK.DAT", 128, "OBRAZEK.PAL"),
        ("T001.DAT", 256, "WORLD.PAL"),
        ("T002.DAT", 256, "WORLD.PAL"),
        ("ENV.DAT", 256, "WORLD.PAL"),
    ):
        path = water_dir / name
        data = path.read_bytes()
        palette_path = DANE / palette_name if palette_name == "OBRAZEK.PAL" else water_dir / palette_name
        if not palette_path.is_file():
            raise ExportError(f"Missing palette for legacy image {relative(path)}")
        _, colors = read_rgb6_file(palette_path)
        full_size = len(data) // stride * stride
        remainder = len(data) % stride
        stem = path.stem.lower()
        if full_size:
            exporter.add_image(
                image_id=f"legacy-water-{stem}-complete-rows",
                title=f"Truncated CODE/WATER {name} complete rows",
                category="source/legacy-water",
                source=[source_record(path, offset=0, length=full_size)],
                width=stride,
                height=full_size // stride,
                pixels=data[:full_size],
                palette=colors,
                palette_sources=[palette_source_record(palette_path)],
                palette_description=f"{relative(palette_path)} (RGB6)",
                output=f"images/source/legacy-water/{stem}-complete-rows.png",
                interpretation="Historical source is truncated; this image contains only complete rows.",
                extra={"source_total_bytes": len(data), "truncated_source": True},
            )
        if remainder:
            exporter.add_image(
                image_id=f"legacy-water-{stem}-partial-row",
                title=f"Truncated CODE/WATER {name} final partial row",
                category="source/legacy-water",
                source=[source_record(path, offset=full_size, length=remainder)],
                width=remainder,
                height=1,
                pixels=data[full_size:],
                palette=colors,
                palette_sources=[palette_source_record(palette_path)],
                palette_description=f"{relative(palette_path)} (RGB6)",
                output=f"images/source/legacy-water/{stem}-partial-row.png",
                interpretation="Exact trailing source bytes; no missing columns are padded or invented.",
                extra={"source_total_bytes": len(data), "truncated_source": True},
            )

    p6 = SOURCE_ROOT / "CODE" / "P6"
    for name, width, height, title in (
        ("DEATH.DAT", 320, 200, "P6 source bump height field"),
        ("JASZCZUR.DAT", 320, 200, "P6 source overlay mask"),
    ):
        path = p6 / name
        data = path.read_bytes()
        if len(data) != width * height:
            raise ExportError(f"{relative(path)} has an unexpected size")
        colors = [(v, v, v) for v in range(256)]
        exporter.add_image(
            image_id=f"legacy-p6-{path.stem.lower()}",
            title=title,
            category="source/legacy-p6",
            source=[source_record(path)],
            width=width,
            height=height,
            pixels=data,
            palette=colors,
            palette_sources=[],
            palette_description="Diagnostic identity grayscale; effect data has no standalone display palette.",
            output=f"images/source/legacy-p6/{path.stem.lower()}.png",
            interpretation="Diagnostic grayscale view; source bytes are exact effect values, not direct color pixels.",
        )
    map_path = p6 / "MAPA.DAT"
    map_data = map_path.read_bytes()
    if len(map_data) != 5999:
        raise ExportError("CODE/P6/MAPA.DAT changed from its known 5,999-byte partial table")
    full, rem = len(map_data) // 128 * 128, len(map_data) % 128
    gray = [(v, v, v) for v in range(256)]
    for suffix, offset, pixels, width, height in (
        ("complete-rows", 0, map_data[:full], 128, full // 128),
        ("partial-row", full, map_data[full:], rem, 1),
    ):
        if not pixels:
            continue
        exporter.add_image(
            image_id=f"legacy-p6-mapa-{suffix}",
            title=f"P6 historical MAPA.DAT {suffix.replace('-', ' ')}",
            category="source/legacy-p6",
            source=[source_record(map_path, offset=offset, length=len(pixels))],
            width=width,
            height=height,
            pixels=pixels,
            palette=gray,
            palette_sources=[],
            palette_description="Diagnostic identity grayscale; the original DANE table is the complete 128x128 LUT.",
            output=f"images/source/legacy-p6/mapa-{suffix}.png",
            interpretation="Historical partial table; exact bytes shown without padding.",
            extra={"source_total_bytes": len(map_data), "truncated_source": True},
        )


def _pillow_image(path: Path):
    try:
        from PIL import Image  # type: ignore[import-not-found]
    except ImportError as exc:
        raise ExportError(
            "Pillow is required to read GIF and FLC sources; install "
            "port/tools/asset_export/requirements.txt"
        ) from exc
    try:
        return Image.open(path)
    except Exception as exc:  # Pillow exposes several format-specific exceptions.
        raise ExportError(f"Cannot decode {relative(path)}: {exc}") from exc


def palette_from_pillow(image: Any, previous: list[tuple[int, int, int]] | None = None) -> list[tuple[int, int, int]]:
    raw = image.getpalette()
    if raw is None:
        if previous is None:
            raise ExportError("Indexed animation frame has no palette and no preceding palette")
        return previous
    if len(raw) < 3 or len(raw) > 768 or len(raw) % 3:
        raise ExportError(f"Pillow returned invalid palette length {len(raw)}")
    colors = [tuple(raw[i : i + 3]) for i in range(0, len(raw), 3)]
    return colors


def transparency_from_pillow(image: Any) -> int | None:
    value = image.info.get("transparency")
    if isinstance(value, int):
        return value
    return None


def export_gif_sources(exporter: Exporter) -> None:
    paths = sorted(FLI.glob("EYE_AN[0-9][0-9].GIF"))
    if len(paths) != 36:
        raise ExportError(f"Expected 36 eye GIF source sheets, found {len(paths)}")
    for path in paths:
        image = _pillow_image(path)
        if image.format != "GIF" or image.n_frames != 1 or image.mode != "P":
            raise ExportError(f"{relative(path)} is not a single-frame indexed GIF")
        pixels = image.tobytes()
        palette = palette_from_pillow(image)
        if len(pixels) != image.width * image.height:
            raise ExportError(f"{relative(path)} indexed pixel plane is truncated")
        if max(pixels, default=0) >= len(palette):
            raise ExportError(f"{relative(path)} references an absent GIF palette entry")
        transparent = transparency_from_pillow(image)
        ident = path.stem.lower().replace("_", "-")
        exporter.add_image(
            image_id=f"source-{ident}",
            title=f"Source art sheet {path.name}",
            category="source/fli-gif",
            source=[source_record(path)],
            width=image.width,
            height=image.height,
            pixels=pixels,
            palette=palette,
            palette_sources=[source_record(path)],
            palette_description="Embedded GIF palette (8-bit RGB).",
            output=f"images/source/fli-gif/{ident}.png",
            transparent_index=transparent,
            interpretation="Exact indexed GIF frame and embedded palette, exported to indexed PNG without resampling.",
            extra={"source_format": "GIF", "source_frame_count": image.n_frames},
        )


def export_flc_sources(exporter: Exporter) -> None:
    paths = [FLI / "EYE_ANI.FLC", FLI / "EYE_AN2.FLC"]
    for path in paths:
        header = path.read_bytes()[:128]
        if len(header) != 128:
            raise ExportError(f"{relative(path)} has a truncated FLC header")
        file_size, magic, frame_count, width, height, depth, _flags, delay_ms = struct.unpack_from(
            "<IHHHHHHH", header, 0
        )
        if (file_size, magic, frame_count, width, height, depth, delay_ms) != (
            path.stat().st_size, 0xAF12, 36, 64, 64, 8, 71
        ):
            raise ExportError(f"{relative(path)} header differs from the inspected 36x64x64 FLC contract")
        image = _pillow_image(path)
        if image.format != "FLI" or image.size != (64, 64) or image.n_frames != 36:
            raise ExportError(f"{relative(path)} is not the verified 36-frame 64x64 FLC")
        previous_palette: list[tuple[int, int, int]] | None = None
        for frame in range(image.n_frames):
            image.seek(frame)
            frame_image = image.copy()
            if frame_image.mode != "P":
                raise ExportError(f"{relative(path)} frame {frame} is not indexed")
            palette = palette_from_pillow(frame_image, previous_palette)
            previous_palette = palette
            pixels = frame_image.tobytes()
            if len(pixels) != 64 * 64 or max(pixels, default=0) >= len(palette):
                raise ExportError(f"{relative(path)} frame {frame} has invalid indexed data")
            stem = path.stem.lower().replace("_", "-")
            exporter.add_image(
                image_id=f"source-{stem}-frame-{frame:02d}",
                title=f"{path.name}, frame {frame + 1:02d}/36",
                category="source/fli-flc",
                source=[source_record(path)],
                width=64,
                height=64,
                pixels=pixels,
                palette=palette,
                palette_sources=[palette_source_record(path, note="Palette decoded from the FLC chunk stream for this frame")],
                palette_description="Per-frame indexed palette decoded from Autodesk FLC chunks (8-bit RGB).",
                output=f"images/source/fli-flc/{stem}/frame-{frame:02d}.png",
                interpretation="Pillow Autodesk FLC decoder output written as indexed PNG; frame indices and effective palette are verified on output.",
                extra={"source_format": "FLC", "frame_index_zero_based": frame, "frame_count": image.n_frames, "frame_delay_ms": delay_ms},
            )


def export_fli_raw_frames(exporter: Exporter, palettes: dict[str, Palette]) -> None:
    p3_palette = list(palettes["p3"].colors)
    root_stack = bytearray()
    clat_stack = bytearray()
    # Root K*.DAT images pair with K*.PAL, except K15..K19 which use EYE_AN15..19.PAL.
    for frame in range(1, 37):
        path = FLI / f"K{frame}.DAT"
        palette_path = FLI / f"K{frame}.PAL"
        if not palette_path.is_file():
            palette_path = FLI / f"EYE_AN{frame:02d}.PAL"
        data = path.read_bytes()
        if len(data) != 64 * 64:
            raise ExportError(f"{relative(path)} is not a 64x64 frame")
        root_stack.extend(data)
        _, colors = read_rgb6_file(palette_path)
        if max(data) >= len(colors):
            raise ExportError(f"{relative(path)} indexes past {relative(palette_path)}")
        exporter.add_image(
            image_id=f"source-fli-k{frame:02d}-raw",
            title=f"FLI raw source frame K{frame:02d}.DAT",
            category="source/fli-raw",
            source=[source_record(path)],
            width=64,
            height=64,
            pixels=data,
            palette=colors,
            palette_sources=[palette_source_record(palette_path)],
            palette_description=f"{relative(palette_path)} (RGB6)",
            output=f"images/source/fli-raw/k{frame:02d}-raw.png",
            interpretation="Exact 64x64 pixel bytes and paired RGB6 palette.",
        )

        cel_path = FLI / "CLAT" / f"K{frame}.CEL"
        cel = cel_path.read_bytes()
        width, height = struct.unpack_from("<HH", cel, 2)
        if (width, height) != (64, 64) or len(cel) != 32 + 768 + 4096:
            raise ExportError(f"{relative(cel_path)} has an unexpected CEL layout")
        cel_palette_raw = cel[32:800]
        cel_pixels = cel[800:]
        clat_path = FLI / "CLAT" / f"K{frame}.DAT"
        if cel_pixels != clat_path.read_bytes():
            raise ExportError(f"{relative(cel_path)} pixel plane disagrees with CLAT/{cel_path.stem}.DAT")
        clat_stack.extend(cel_pixels)
        exporter.add_image(
            image_id=f"source-fli-clat-k{frame:02d}",
            title=f"FLI CLAT CEL frame K{frame:02d}",
            category="source/fli-clat",
            source=[source_record(cel_path), source_record(clat_path)],
            width=64,
            height=64,
            pixels=cel_pixels,
            palette=rgb6_palette(cel_palette_raw, label=relative(cel_path)),
            palette_sources=[palette_source_record(cel_path, note="Embedded palette bytes 32..799")],
            palette_description="Autodesk CEL-style source: 32-byte header, 768-byte RGB6 palette, 4096-byte pixels.",
            output=f"images/source/fli-clat/k{frame:02d}.png",
            interpretation="Exact pixel bytes from CLAT/Kxx.DAT with the palette embedded in CLAT/Kxx.CEL.",
            extra={"container_header_bytes": 32, "palette_offset_bytes": 32, "pixel_offset_bytes": 800},
        )

    stack_path = FLI / "2"
    stack = stack_path.read_bytes()
    frame_size = 64 * 64
    if len(stack) != 36 * frame_size:
        raise ExportError("CODE/FLI/2 is not the verified 36-frame raw stack")
    if bytes(root_stack) != stack or stack != (DANE / "S2.DAT").read_bytes():
        raise ExportError("Root K frames, CODE/FLI/2, and DANE S2.DAT no longer match byte-for-byte")
    if bytes(clat_stack) != (DANE / "KLATKI.DAT").read_bytes():
        raise ExportError("CLAT frames no longer match DANE KLATKI.DAT byte-for-byte")
    for frame in range(36):
        pixels = stack[frame * frame_size : (frame + 1) * frame_size]
        if max(pixels) >= len(p3_palette):
            raise ExportError(f"CODE/FLI/2 frame {frame} indexes past the P3 palette")
        exporter.add_image(
            image_id=f"source-fli-stack2-frame-{frame:02d}",
            title=f"Raw FLI stack 2, frame {frame + 1:02d}/36",
            category="source/fli-raw",
            source=[source_record(stack_path, offset=frame * frame_size, length=frame_size)],
            width=64,
            height=64,
            pixels=pixels,
            palette=p3_palette,
            palette_sources=list(palettes["p3"].sources),
            palette_description="P3 generated tunnel palette; exact make_pal ramp and tn.pal tail.",
            output=f"images/source/fli-raw/stack2/frame-{frame:02d}.png",
            transparent_index=0x60,
            interpretation="Exact raw frame bytes from CODE/FLI/2 with the P3 scene's effective palette and transparency key.",
            extra={"frame_index_zero_based": frame, "frame_count": 36},
        )


def export_text_art(exporter: Exporter) -> None:
    fo_path = SOURCE_ROOT / "NFO" / "FO.TXT"
    raw = fo_path.read_bytes()
    lines = raw.split(b"\r\n")
    while lines and lines[-1] == b"":
        lines.pop()
    if len(lines) != 27 or any(len(line) not in (42, 80) for line in lines) or any(
        value not in (0, 0xDB) for line in lines for value in line
    ):
        raise ExportError("FO.TXT no longer matches the verified NUL/DB 80-column text drawing")
    width, height = 80, 27
    pixels = bytearray(width * height)
    for y, line in enumerate(lines):
        for x, value in enumerate(line):
            pixels[y * width + x] = 1 if value == 0xDB else 0
    exporter.add_image(
        image_id="nfo-fo-text-drawing",
        title="FO.TXT CP437 block drawing",
        category="source/nfo",
        source=[source_record(fo_path)],
        width=width,
        height=height,
        pixels=bytes(pixels),
        palette=[(0, 0, 0), (255, 255, 255)],
        palette_sources=[palette_source_record(fo_path, note="Source encodes blank as NUL and set cells as CP437 0xDB full block")],
        palette_description="Deterministic monochrome text-art view: NUL=black, CP437 full block=white.",
        output="images/source/nfo/fo-text-drawing.png",
        interpretation="The source is 27 CRLF-separated text rows. The final row contains 42 recorded cells; its absent trailing cells are left at the blank/background value.",
        extra={"source_format": "CP437-like text cells", "recorded_line_widths": [len(line) for line in lines]},
    )

    for name in ("VOODKA.NFO", "FO.TXT"):
        path = SOURCE_ROOT / "NFO" / name
        text = path.read_bytes().decode("cp437")
        if name == "FO.TXT":
            text = text.replace("\x00", " ")
        preview = (
            "<!doctype html><html><head><meta charset=\"utf-8\"><title>"
            + html.escape(name)
            + "</title><style>body{background:#111;color:#ddd;font-family:Consolas,monospace}pre{white-space:pre;line-height:1.1}</style></head><body><pre>"
            + escape_preformatted_text(text)
            + "</pre></body></html>\n"
        ).encode("utf-8")
        output = f"text/{name.lower()}.html"
        exporter.generated[output] = preview


def make_catalog(images: list[dict[str, Any]], non_graphics: list[dict[str, Any]]) -> bytes:
    title = "VOODKA 2D Asset Catalog"
    grouped: dict[str, list[dict[str, Any]]] = {}
    for image in images:
        grouped.setdefault(image["category"], []).append(image)
    sections: list[str] = []
    for category, items in sorted(grouped.items()):
        cards = []
        for item in items:
            output = html.escape(item["output"])
            sources = "<br>".join(
                f'<a href="../../{html.escape(source["path"])}">{html.escape(source["path"])}</a>'
                for source in item["source"]
            )
            palette = item["palette"]["description"]
            alpha = item["palette"]["transparent_index"]
            alpha_text = "" if alpha is None else f"; transparent index {alpha}"
            cards.append(
                "<article class=\"card\"><a href=\""
                + output
                + "\"><img loading=\"lazy\" src=\""
                + output
                + "\" alt=\""
                + html.escape(item["title"])
                + "\"></a><h3>"
                + html.escape(item["title"])
                + "</h3><p>"
                + str(item["width"])
                + " × "
                + str(item["height"])
                + " px"
                + alpha_text
                + "</p><p>Palette: "+html.escape(palette)+"</p><p>Source:<br>"
                + sources
                + "</p><p><a href=\""
                + output
                + "\">Open PNG</a></p></article>"
            )
        sections.append(
            "<section id=\""
            + html.escape(category.replace("/", "-"))
            + "\"><h2>"
            + html.escape(category)
            + " <small>("
            + str(len(items))
            + " images)</small></h2><div class=\"grid\">"
            + "".join(cards)
            + "</div></section>"
        )
    archive_rows = "".join(
        "<tr><td>"
        + html.escape(str(item.get("archive_index", "")))
        + "</td><td><a href=\"../../"
        + html.escape(item["source"])
        + "\">"
        + html.escape(item["source"])
        + "</a></td><td>"
        + str(item["size_bytes"])
        + "</td><td>"
        + html.escape(item["reason"])
        + "</td></tr>"
        for item in non_graphics
    )
    nav = "".join(
        f'<a href="#{html.escape(category.replace("/", "-"))}">{html.escape(category)} ({len(items)})</a> '
        for category, items in sorted(grouped.items())
    )
    page = f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>{title}</title><style>
body{{margin:0;background:#111;color:#e5e5e5;font:15px/1.45 system-ui,sans-serif}}main{{max-width:1500px;margin:auto;padding:24px}}
a{{color:#8dc6ff}}nav{{display:flex;gap:8px;flex-wrap:wrap;margin:1em 0 2em}}nav a{{padding:5px 9px;background:#222;border-radius:5px}}
.grid{{display:grid;grid-template-columns:repeat(auto-fill,minmax(230px,1fr));gap:12px}}.card{{background:#1b1b1b;border:1px solid #333;border-radius:6px;padding:10px;overflow-wrap:anywhere}}
.card img{{display:block;max-width:100%;max-height:240px;object-fit:contain;image-rendering:pixelated;background:#000;margin:auto}}
h1,h2{{line-height:1.2}}h2{{border-bottom:1px solid #555;padding-bottom:8px;margin-top:34px}}h3{{font-size:1rem}}small{{color:#aaa;font-size:.8em}}
table{{border-collapse:collapse;width:100%;font-size:.9em}}td,th{{border:1px solid #444;padding:6px;text-align:left;vertical-align:top}}code{{color:#ddd}}
</style></head><body><main><h1>{title}</h1>
<p>Indexed PNG exports retain source pixel indices. RGB6 tables use the runtime port's exact rounded 6-bit to 8-bit conversion. See <a href="../../docs/2D_ASSET_CATALOG.md">the format and usage notes</a> and <a href="manifest.json">the machine-readable manifest</a>.</p>
<p>Text previews: <a href="text/voodka.nfo.html">VOODKA.NFO</a> · <a href="text/fo.txt.html">FO.TXT</a></p>
<nav>{nav}</nav>{''.join(sections)}
<section><h2>Archive entries that are not 2D graphics</h2><p>These sources are retained and listed in the manifest. They are 3D geometry, palette data, simulation state, camera data, or a placeholder.</p>
<table><thead><tr><th>Archive index</th><th>Source</th><th>Bytes</th><th>Reason</th></tr></thead><tbody>{archive_rows}</tbody></table></section>
<footer><p>Generated by <code>{TOOL_ID}</code>; no original source file was modified.</p></footer></main></body></html>
"""
    return page.encode("utf-8")


def _tree_files(root: Path) -> set[str]:
    return {
        path.relative_to(root).as_posix()
        for path in root.rglob("*")
        if path.is_file()
    }


def _read_marker(root: Path) -> dict[str, Any] | None:
    marker = root / MARKER_NAME
    if not root.exists():
        return None
    if not marker.is_file():
        if any(root.iterdir()):
            raise ExportError(f"Refusing to replace non-generated output directory: {root}")
        return None
    try:
        data = json.loads(marker.read_text(encoding="utf-8"))
    except Exception as exc:
        raise ExportError(f"Generated-output marker is unreadable: {marker}") from exc
    if data.get("tool") != TOOL_ID or data.get("version") != TOOL_VERSION:
        raise ExportError(f"Output directory is owned by an unsupported generator: {root}")
    known = data.get("files")
    if not isinstance(known, dict):
        raise ExportError(f"Generated-output marker has no file inventory: {marker}")
    expected = set(known) | {MARKER_NAME}
    actual = _tree_files(root)
    if actual != expected:
        raise ExportError(
            "Generated output has user/unknown files or missing files; refusing cleanup. "
            f"Extra={sorted(actual - expected)}, missing={sorted(expected - actual)}"
        )
    for name, digest in known.items():
        safe = safe_output_path(name)
        existing = root / safe
        if sha256(existing.read_bytes()) != digest:
            raise ExportError(f"Generated file was modified; refusing to overwrite: {existing}")
    return data


def commit_generated_tree(output_root: Path, files: dict[str, bytes]) -> None:
    output_root = output_root.resolve()
    parent = output_root.parent
    parent.mkdir(parents=True, exist_ok=True)
    _read_marker(output_root)
    for name in files:
        safe_output_path(name)
    file_hashes = {name: sha256(data) for name, data in files.items()}
    marker = json.dumps(
        {"tool": TOOL_ID, "version": TOOL_VERSION, "files": file_hashes},
        indent=2,
        sort_keys=True,
    ).encode("utf-8") + b"\n"
    staging = Path(tempfile.mkdtemp(prefix=f".{output_root.name}.staging-", dir=parent))
    backup: Path | None = None
    try:
        for name, data in files.items():
            destination = staging / safe_output_path(name)
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(data)
        (staging / MARKER_NAME).write_bytes(marker)
        for name, digest in file_hashes.items():
            if sha256((staging / safe_output_path(name)).read_bytes()) != digest:
                raise ExportError(f"Staged output hash mismatch: {name}")
        if output_root.exists():
            backup = parent / f".{output_root.name}.backup-{os.getpid()}"
            if backup.exists():
                raise ExportError(f"Refusing to replace existing backup path: {backup}")
            os.replace(output_root, backup)
        try:
            os.replace(staging, output_root)
        except Exception:
            if backup is not None and backup.exists() and not output_root.exists():
                os.replace(backup, output_root)
                backup = None
            raise
        if backup is not None:
            if backup.resolve().parent != parent.resolve() or not (backup / MARKER_NAME).is_file():
                raise ExportError(f"Backup directory failed ownership validation: {backup}")
            shutil.rmtree(backup)
    finally:
        if staging.exists():
            if staging.resolve().parent == parent.resolve() and staging.name.startswith(f".{output_root.name}.staging-"):
                shutil.rmtree(staging)


def verify_export(output_root: Path) -> tuple[int, int]:
    output_root = output_root.resolve()
    marker = _read_marker(output_root)
    if marker is None:
        raise ExportError(f"No valid generated asset catalog exists at {output_root}")
    manifest_path = output_root / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if manifest.get("format") != "voodka-2d-assets" or manifest.get("schema_version") != 1:
        raise ExportError("Manifest format or schema version is unsupported")
    checked = 0
    for record in manifest["images"]:
        png_path = output_root / safe_output_path(record["output"])
        png = png_path.read_bytes()
        if sha256(png) != record["png_sha256"]:
            raise ExportError(f"PNG digest mismatch: {png_path}")
        width, height, pixels, plte, trns = decode_our_indexed_png(png)
        if (width, height) != (record["width"], record["height"]):
            raise ExportError(f"PNG dimensions differ from manifest: {png_path}")
        if sha256(pixels) != record["pixel_indices_sha256"]:
            raise ExportError(f"PNG source-index digest mismatch: {png_path}")
        if sha256(plte) != record["palette"]["rgb8_sha256"]:
            raise ExportError(f"PNG palette digest mismatch: {png_path}")
        transparent = record["palette"]["transparent_index"]
        expected_trns = bytes([255] * transparent + [0]) if transparent is not None else b""
        if trns != expected_trns:
            raise ExportError(f"PNG transparency differs from manifest: {png_path}")
        standard_image = _pillow_image(png_path)
        if standard_image.format != "PNG" or standard_image.mode != "P":
            raise ExportError(f"Standard decoder did not read an indexed PNG: {png_path}")
        standard_image.load()
        if standard_image.size != (width, height) or standard_image.tobytes() != pixels:
            raise ExportError(f"Pillow decoded different pixels from the PNG stream: {png_path}")
        pillow_palette = standard_image.getpalette()
        if pillow_palette is None or bytes(pillow_palette[: len(plte)]) != plte:
            raise ExportError(f"Pillow decoded a different PNG palette: {png_path}")
        palette_rgb = [tuple(plte[i : i + 3]) for i in range(0, len(plte), 3)]
        expected_rgba = bytearray()
        for index in pixels:
            expected_rgba.extend(palette_rgb[index])
            expected_rgba.append(0 if index == transparent else 255)
        if standard_image.convert("RGBA").tobytes() != bytes(expected_rgba):
            raise ExportError(f"Standard PNG display colors/transparency differ: {png_path}")
        for source in record["source"]:
            source_path = ROOT / safe_output_path(source["path"])
            if not source_path.is_file():
                raise ExportError(f"Image source disappeared: {source_path}")
            source_data = source_path.read_bytes()
            if len(source_data) != source["size_bytes"] or sha256(source_data) != source["sha256"]:
                raise ExportError(f"Image source changed: {source_path}")
        checked += 1
    for item in manifest["non_graphics"]:
        path = ROOT / safe_output_path(item["source"])
        if not path.is_file():
            raise ExportError(f"Non-graphic source disappeared: {path}")
        data = path.read_bytes()
        if len(data) != item["size_bytes"] or sha256(data) != item["sha256"]:
            raise ExportError(f"Non-graphic source changed: {path}")
    for item in manifest.get("related_non_graphic_sources", []):
        path = ROOT / safe_output_path(item["path"])
        if not path.is_file():
            raise ExportError(f"Related source disappeared: {path}")
        data = path.read_bytes()
        if len(data) != item["size_bytes"] or sha256(data) != item["sha256"]:
            raise ExportError(f"Related source changed: {path}")
    return checked, len(manifest["non_graphics"])


def build_export(output_root: Path) -> Exporter:
    if not SOURCE_ROOT.is_dir() or not DANE.is_dir():
        raise ExportError(f"Expected original source tree is missing: {SOURCE_ROOT}")
    exporter = Exporter(output_root)
    palettes = build_runtime_palettes()
    source_palette_colors = add_source_palette_swatches(exporter)
    add_composite_palette_swatches(exporter, palettes)
    archive_entries = export_archive_images(exporter, palettes)
    export_historical_bitmaps(exporter, palettes)
    export_gif_sources(exporter)
    export_flc_sources(exporter)
    export_fli_raw_frames(exporter, palettes)
    export_text_art(exporter)

    # The complete VODKA.TXT manifest is explicitly classified as image or non-image.
    handled = {
        record["archive_index"]
        for record in exporter.images
        if "archive_index" in record
    } | {
        record["archive_index"]
        for record in exporter.non_graphics
        if "archive_index" in record
    }
    if handled != set(range(len(archive_entries))):
        raise ExportError(f"Archive item coverage failed: {sorted(set(range(76)) - handled)}")
    # Include all palette candidates found in the canonical source and port-owned palette directories.
    if len(source_palette_colors) < 55:
        raise ExportError(f"Palette source inventory unexpectedly small: {len(source_palette_colors)}")
    return exporter


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path, default=DEFAULT_OUTPUT, help="Generated asset directory (default: assets/2d)")
    parser.add_argument("--verify-only", action="store_true", help="Validate an existing manifest and every indexed PNG")
    args = parser.parse_args(argv)
    try:
        if args.verify_only:
            images, non_graphics = verify_export(args.output_dir)
            print(f"Verified {images} indexed PNGs and {non_graphics} classified non-graphic sources.")
            return 0
        exporter = build_export(args.output_dir)
        exporter.write()
        images, non_graphics = verify_export(args.output_dir)
        print(
            f"Exported and verified {images} indexed PNGs; classified {non_graphics} "
            f"non-graphic source files at {args.output_dir.resolve()}."
        )
        return 0
    except (ExportError, OSError, ValueError, struct.error, zlib.error) as exc:
        print(f"asset export failed: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
