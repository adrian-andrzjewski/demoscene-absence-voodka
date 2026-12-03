#!/usr/bin/env python3
"""Audit NASM imports that cross into or are also consumed by C/C++.

The production ABI is intentionally small and source-declared. Assembly-only
imports are checked against assembly providers; any vk_*/voodka_* import that
has no NASM provider, or is also used by production C/C++, must have a
declaration in a shared project header. This is a source audit, while product
linking remains the authority for per-product provider uniqueness.
"""

from __future__ import annotations

import argparse
import re
import sys
from collections import defaultdict
from pathlib import Path


SYMBOL_RE = re.compile(r"^[A-Za-z_.$?@][A-Za-z0-9_.$?@]*$")
PREFIX_RE = re.compile(r"^(?:vk_|voodka_)")
DECORATED_RE = re.compile(r"^(?:\?|_Z|_GLOBAL__|_imp_\?)|@@")
DIRECTIVE_RE = re.compile(r"^\s*(extern|global)\s+(.+?)\s*$", re.IGNORECASE)
COMMENT_RE = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
ENGINE_ABI_HEADERS = (
    Path("port/engine/core/memory/engine_memory_abi.h"),
    Path("port/engine/platform/win32/engine_indexed_presenter.h"),
    Path("port/engine/platform/win32/engine_window_title.h"),
    Path("port/engine/platform/win32/engine_file_writer.h"),
    Path("port/engine/platform/win32/engine_diagnostics_win32.h"),
    Path("port/engine/platform/win32/engine_window.h"),
    Path("port/engine/platform/win32/engine_input_win32.h"),
    Path("port/engine/platform/win32/engine_timer_win32.h"),
)
DEMO_ABI_HEADERS = (
    Path("port/demo/voodka/compatibility/demo_product_abi.h"),
    Path("port/demo/voodka/compatibility/demo_compatibility_abi.h"),
    Path("port/demo/voodka/timeline/demo_timeline_abi.h"),
    Path("port/demo/voodka/scenes/p4/textured_triangle_raster_abi.h"),
)
DEMO_COMPATIBILITY_HEADER = Path(
    "port/demo/voodka/compatibility/demo_compatibility_abi.h"
)
DEMO_COMPATIBILITY_SYMBOLS = frozenset(
    {
        "sel_base_table",
        "vk_arena_alloc",
        "vk_arena_free",
        "vk_selector_alloc",
        "vk_selector_free",
        "vk_selector_base",
        "vk_selector_reset_impl",
        "vk_wait_vbl",
        "vk_get_modpos",
        "vk_get_modpos_snapshot",
        "vk_audio_elapsed_us",
        "vk_load_internal_file",
        "vk_set_palette",
        "vk_get_palette",
        "vk_set_palette_range",
        "vk_present_frame",
        "vk_submit_legacy_indexed_sprite_v1",
        "vk_submit_legacy_indexed_span_batch_v1",
        "vk_capture_legacy_indexed_overlay_source_v1",
        "vk_capture_legacy_indexed_reveal_mask_v1",
        "vk_submit_sprite_v1",
        "vk_submit_projected_sprite_polygon_v1",
        "vk_submit_camera_sprite_quad_v1",
        "vk_backbuffer_ptr",
        "vk_framebuffer_ptr",
        "vk_framebuffer_offset",
        "vk_backbuffer_offset",
        "vk_render_active_scene_id",
        "vk_audio_play",
        "vk_audio_stop",
        "vk_audio_clear",
        "vk_audio_set_pattern",
        "vk_audio_seek_rows",
        "vk_audio_seek_ms",
        "vk_audio_seek_order",
        "vk_key_map_copy",
    }
)


def nasm_declarations(root: Path) -> tuple[dict[str, list[str]], dict[str, list[str]], list[str]]:
    imports: dict[str, list[str]] = defaultdict(list)
    providers: dict[str, list[str]] = defaultdict(list)
    decorated: list[str] = []
    roots = (root / "port" / "engine", root / "port" / "core",
             root / "port" / "platform", root / "port" / "demo",
             root / "port" / "tools" / "validate")
    for base in roots:
        if not base.is_dir():
            continue
        sources = (*base.rglob("*.asm"), *base.rglob("*.inc"),
                   *base.rglob("*.asm.in"), *base.rglob("*.inc.in"))
        for path in sorted(sources):
            try:
                lines = path.read_text(encoding="utf-8-sig").splitlines()
            except (OSError, UnicodeError) as exc:
                raise RuntimeError(f"cannot read {path}: {exc}") from exc
            rel = path.relative_to(root).as_posix()
            for line_no, raw in enumerate(lines, 1):
                line = raw.split(";", 1)[0].strip()
                match = DIRECTIVE_RE.match(line)
                if not match:
                    continue
                kind, body = match.groups()
                for item in body.split(","):
                    name = item.strip().split(":", 1)[0].strip()
                    if not SYMBOL_RE.fullmatch(name):
                        continue
                    location = f"{rel}:{line_no}"
                    if DECORATED_RE.search(name):
                        decorated.append(f"{location}: {kind.lower()} {name}")
                    target = imports if kind.lower() == "extern" else providers
                    target[name].append(location)
    return imports, providers, decorated


def clean_header(text: str) -> str:
    # Preserve line breaks so regexes cannot accidentally join adjacent tokens.
    return COMMENT_RE.sub(lambda m: "\n" * m.group(0).count("\n"), text)


def c_linkage_ranges(text: str) -> list[tuple[int, int]]:
    ranges: list[tuple[int, int]] = []
    for match in re.finditer(r'extern\s+"C"\s*\{', text):
        opening = text.find("{", match.start(), match.end())
        depth = 0
        in_string = False
        escaped = False
        for index in range(opening, len(text)):
            char = text[index]
            if in_string:
                if escaped:
                    escaped = False
                elif char == "\\":
                    escaped = True
                elif char == '"':
                    in_string = False
                continue
            if char == '"':
                in_string = True
            elif char == "{":
                depth += 1
            elif char == "}":
                depth -= 1
                if depth == 0:
                    ranges.append((opening, index))
                    break
    return ranges


def shared_header_declarations(root: Path) -> dict[str, list[str]]:
    declarations: dict[str, list[str]] = defaultdict(list)
    roots = (root / "port" / "engine", root / "port" / "core",
             root / "port" / "platform", root / "port" / "demo")
    for base in roots:
        for path in sorted((*base.rglob("*.h"), *base.rglob("*.hpp"))):
            text = clean_header(path.read_text(encoding="utf-8-sig"))
            rel = path.relative_to(root).as_posix()
            c_ranges = c_linkage_ranges(text)
            for match in re.finditer(
                r"\b((?:vk_|voodka_)[A-Za-z0-9_]*|sel_base_table)\s*(?=\(|;|\[)",
                text,
            ):
                direct_c = re.search(
                    r'extern\s+"C"\s+[^;{}]*$', text[max(0, match.start() - 256):match.start()]
                )
                if direct_c or any(start <= match.start() < end for start, end in c_ranges):
                    declarations[match.group(1)].append(rel)
    return declarations


def demo_compatibility_header_symbols(root: Path) -> list[str]:
    """Read the explicit Demo ABI contract independently of broad header scans."""
    path = root / DEMO_COMPATIBILITY_HEADER
    if not path.is_file():
        raise RuntimeError(f"missing Demo compatibility ABI header: {path}")
    text = clean_header(path.read_text(encoding="utf-8-sig"))
    ranges = c_linkage_ranges(text)
    symbols: list[str] = []
    for start, end in ranges:
        symbols.extend(
            match.group(1)
            for match in re.finditer(
                r"\b((?:vk_|voodka_)[A-Za-z0-9_]*|sel_base_table)\s*(?=\(|;|\[)",
                text[start:end],
            )
        )
    return symbols


def c_contract_symbols(root: Path, relative: Path) -> list[str]:
    path = root / relative
    if not path.is_file():
        raise RuntimeError(f"missing ABI contract header: {path}")
    text = clean_header(path.read_text(encoding="utf-8-sig"))
    ranges = c_linkage_ranges(text)
    symbols: list[str] = []
    for start, end in ranges:
        symbols.extend(
            match.group(1)
            for match in re.finditer(
                r"\b((?:vk_|voodka_)[A-Za-z0-9_]*|sel_base_table)\s*(?=\(|;|\[)",
                text[start:end],
            )
        )
    return symbols


def demo_compatibility_boundary_failures(
    root: Path, declarations: dict[str, list[str]]
) -> list[str]:
    failures: list[str] = []
    declared = demo_compatibility_header_symbols(root)
    counts: dict[str, int] = defaultdict(int)
    for name in declared:
        counts[name] += 1
    actual = set(counts)
    if actual != DEMO_COMPATIBILITY_SYMBOLS:
        missing = sorted(DEMO_COMPATIBILITY_SYMBOLS - actual)
        unexpected = sorted(actual - DEMO_COMPATIBILITY_SYMBOLS)
        if missing:
            failures.append(
                "Demo compatibility ABI header is missing declared contract symbols: "
                + ", ".join(missing)
            )
        if unexpected:
            failures.append(
                "Demo compatibility ABI header has unreviewed contract symbols: "
                + ", ".join(unexpected)
            )
    duplicates = sorted(name for name, count in counts.items() if count != 1)
    if duplicates:
        failures.append(
            "Demo compatibility ABI header must declare each contract symbol once: "
            + ", ".join(duplicates)
        )

    header_name = DEMO_COMPATIBILITY_HEADER.as_posix()
    for name in sorted(DEMO_COMPATIBILITY_SYMBOLS):
        if header_name not in declarations.get(name, []):
            failures.append(
                f"Demo compatibility symbol {name} is not recognized by the declaration scan"
            )

    demo_symbols = {
        name
        for relative in DEMO_ABI_HEADERS
        for name in c_contract_symbols(root, relative)
    }
    for relative in ENGINE_ABI_HEADERS:
        path = root / relative
        if not path.is_file():
            failures.append(f"missing Engine ABI header required by the audit: {path}")
            continue
        locations = path.relative_to(root).as_posix()
        names = set(c_contract_symbols(root, relative))
        leaked = sorted(names & demo_symbols)
        if leaked:
            failures.append(f"Engine header {locations} declares Demo symbols: " + ", ".join(leaked))

    duplicates = {
        name: sorted(set(locations))
        for name, locations in declarations.items()
        if len(locations) != 1
    }
    if duplicates:
        failures.append(
            "C-linkage contract symbols must have one authoritative declaration header: "
            + "; ".join(
                f"{name} ({', '.join(locations)})"
                for name, locations in sorted(duplicates.items())
            )
        )
    return failures


def production_cpp_references(root: Path) -> set[str]:
    names: set[str] = set()
    roots = (root / "port" / "engine", root / "port" / "core",
             root / "port" / "platform", root / "port" / "demo")
    for base in roots:
        for path in sorted((*base.rglob("*.c"), *base.rglob("*.cc"), *base.rglob("*.cpp"), *base.rglob("*.cxx"))):
            text = clean_header(path.read_text(encoding="utf-8-sig"))
            names.update(re.findall(r"\b(?:vk_|voodka_)[A-Za-z0-9_]*\b", text))
    return names


def assembly_call_sites(root: Path) -> dict[str, list[str]]:
    calls: dict[str, list[str]] = defaultdict(list)
    roots = (root / "port" / "engine", root / "port" / "core",
             root / "port" / "platform", root / "port" / "demo",
             root / "port" / "tools" / "validate")
    call_re = re.compile(r"^\s*(call|jmp)\s+(?:near\s+)?([A-Za-z_.$?@][A-Za-z0-9_.$?@]*)\b", re.IGNORECASE)
    for base in roots:
        if not base.is_dir():
            continue
        sources = (*base.rglob("*.asm"), *base.rglob("*.inc"),
                   *base.rglob("*.asm.in"), *base.rglob("*.inc.in"))
        for path in sorted(sources):
            rel = path.relative_to(root).as_posix()
            for line_no, raw in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
                match = call_re.match(raw.split(";", 1)[0])
                if match:
                    operation, name = match.groups()
                    kind = "tail-jump" if operation.lower() == "jmp" else "call"
                    calls[name].append(f"{rel}:{line_no} ({kind})")
    return calls


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--report-calls", action="store_true",
                        help="list NASM calls and tail jumps that cross the C/C++ boundary")
    args = parser.parse_args()
    root = args.root.resolve()
    imports, providers, decorated = nasm_declarations(root)
    headers = shared_header_declarations(root)
    boundary_failures = demo_compatibility_boundary_failures(root, headers)
    cpp_references = production_cpp_references(root)
    call_sites = assembly_call_sites(root) if args.report_calls else {}

    prefixed_imports = sorted(name for name in imports if PREFIX_RE.match(name))
    missing: list[tuple[str, str]] = []
    assembly_only: list[str] = []
    cross_language: list[str] = []
    for name in prefixed_imports:
        crosses_language = not providers.get(name) or name in cpp_references
        if not crosses_language:
            assembly_only.append(name)
        else:
            cross_language.append(name)
            if name not in headers:
                locations = ", ".join(imports[name])
                missing.append((name, locations))

    failures = bool(decorated or missing or boundary_failures)
    print(
        f"NASM ABI audit: {len(prefixed_imports)} distinct prefixed imports; "
        f"{len(assembly_only)} assembly-only; "
        f"{len(prefixed_imports) - len(assembly_only)} shared C/C++ boundaries; "
        f"{len(decorated)} decorated declarations."
    )
    if decorated:
        print("Decorated NASM imports/exports are forbidden:")
        for item in decorated:
            print(f"  {item}")
    if missing:
        print("Cross-language NASM imports missing a shared-header declaration:")
        for name, locations in missing:
            print(f"  {name}: {locations}")
    if boundary_failures:
        print("C ABI declaration ownership failures:")
        for item in boundary_failures:
            print(f"  {item}")
    if not failures:
        print("All cross-language vk_*/voodka_* imports are declared in project headers.")
    if args.report_calls:
        print("NASM calls and tail jumps crossing to C/C++:")
        total_sites = sum(len(call_sites.get(name, [])) for name in cross_language)
        print(f"  {total_sites} total call/tail-jump sites across {len(cross_language)} imported boundaries")
        for name in cross_language:
            sites = call_sites.get(name, [])
            if sites:
                print(f"  {name} ({len(sites)}): " + ", ".join(sites))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
