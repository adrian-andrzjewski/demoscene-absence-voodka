#!/usr/bin/env python3
"""Export source-backed VOODKA asset and protected-tree ownership evidence."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
from pathlib import Path


CALL_RE = re.compile(
    r"^\s*(?:[A-Za-z_.$?@][\w.$?@]*:\s*)?"
    r"(?:vodka|texsel_from_vodka)\s+([A-Za-z_.$?@][\w.$?@]*|\d+)\s*,",
    re.IGNORECASE,
)
ASSET_RANGE_START_RE = re.compile(
    r"\b_obidx\s*\]\s*,\s*(VOODKA_ASSET_[A-Za-z0-9_]+)", re.IGNORECASE
)
ASSET_RANGE_END_RE = re.compile(
    r"\bcmp\s+eax\s*,\s*(VOODKA_ASSET_[A-Za-z0-9_]+)\s*\+\s*1",
    re.IGNORECASE,
)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def inventory(root: Path) -> list[tuple[str, str, int]]:
    files = sorted(path for path in root.rglob("*") if path.is_file())
    return [
        (path.relative_to(root).as_posix(), sha256(path), path.stat().st_size)
        for path in files
    ]


def tree_hash(rows: list[tuple[str, str, int]]) -> str:
    canonical = json.dumps(rows, separators=(",", ":"), ensure_ascii=True)
    return hashlib.sha256(canonical.encode("ascii")).hexdigest()


def manifest_paths(path: Path, expected_count: int) -> list[str]:
    lines = path.read_text(encoding="ascii", errors="replace").splitlines()
    if not lines or int(lines[0].strip()) != expected_count:
        raise ValueError(f"{path} does not declare {expected_count} entries")
    entries = [line.strip().replace("/", "\\") for line in lines[1:] if line.strip()]
    if len(entries) != expected_count:
        raise ValueError(f"{path} declares {expected_count}, has {len(entries)} rows")
    return entries


def asset_symbol(path: str) -> str:
    filename = path.replace("/", "\\").rsplit("\\", 1)[-1]
    filename = filename.lstrip("_")
    return "VOODKA_ASSET_" + re.sub(r"[^A-Za-z0-9]", "_", filename).upper()


def resolve_case_insensitive(root: Path, relative: str) -> Path:
    current = root
    for component in relative.replace("\\", "/").split("/"):
        matches = [child for child in current.iterdir() if child.name.lower() == component.lower()]
        if len(matches) != 1:
            raise FileNotFoundError(f"cannot uniquely resolve {relative!r} below {root}")
        current = matches[0]
    if not current.is_file():
        raise FileNotFoundError(current)
    return current


def source_references(
    root: Path,
    source_roots: list[Path],
    entries: list[str],
) -> dict[int, list[str]]:
    count = len(entries)
    result: dict[int, list[str]] = {index: [] for index in range(count)}
    symbol_to_index = {asset_symbol(path): index for index, path in enumerate(entries)}
    suffixes = {".asm", ".as", ".inc", ".pm", ".!", ".^"}
    for source_root in source_roots:
        if not source_root.exists():
            continue
        for path in sorted(candidate for candidate in source_root.rglob("*") if candidate.is_file()):
            if (
                path.suffix
                and path.suffix.lower() not in suffixes
                and not path.name.lower().endswith(".as^")
            ):
                continue
            try:
                lines = path.read_text(encoding="latin-1").splitlines()
            except (OSError, UnicodeError):
                continue
            range_start: int | None = None
            range_start_line: int | None = None
            range_end: int | None = None
            for line_number, line in enumerate(lines, 1):
                match = CALL_RE.match(line)
                if match:
                    token = match.group(1)
                    if token.isdigit():
                        index = int(token)
                    else:
                        index = symbol_to_index.get(token.upper(), -1)
                    if not 0 <= index < count:
                        raise ValueError(
                            f"unknown or out-of-range VODKA ID {token} at {path}:{line_number}"
                        )
                    relative = path.relative_to(root).as_posix()
                    result[index].append(f"{relative}:{line_number}")

                start_match = ASSET_RANGE_START_RE.search(line)
                if start_match:
                    token = start_match.group(1).upper()
                    range_start = symbol_to_index.get(token)
                    range_start_line = line_number
                end_match = ASSET_RANGE_END_RE.search(line)
                if end_match:
                    token = end_match.group(1).upper()
                    range_end = symbol_to_index.get(token)
                if range_start is not None and range_end is not None:
                    if range_start > range_end:
                        raise ValueError(
                            f"invalid dynamic VODKA range {range_start}..{range_end} at {path}"
                        )
                    relative = path.relative_to(root).as_posix()
                    reference = f"{relative}:{range_start_line} (dynamic VODKA object range)"
                    for index in range(range_start, range_end + 1):
                        result[index].append(reference)
                    range_start = None
                    range_start_line = None
                    range_end = None
    return result


def protected_tree(root: Path, relative: str) -> tuple[list[tuple[str, str, int]], str]:
    rows = inventory(root / relative)
    return rows, tree_hash(rows)


def render(root: Path, build_dir: Path) -> str:
    try:
        build_label = build_dir.relative_to(root).as_posix()
    except ValueError:
        build_label = build_dir.as_posix()
    active = root / "demoscene-absence-voodka-master"
    manifest = active / "CODE/LINKER/VODKA.TXT"
    entries = manifest_paths(manifest, 76)
    original_refs = source_references(root, [active / "CODE"], entries)
    port_refs = source_references(
        root, [root / "port/core", root / "port/demo"], entries
    )

    rows = []
    for index, listed_path in enumerate(entries):
        source = resolve_case_insensitive(manifest.parent, listed_path)
        original = ", ".join(original_refs[index]) or "(no direct lookup)"
        port = ", ".join(port_refs[index]) or "(no direct lookup)"
        rows.append(
            f"| {index} | `{listed_path}` | {source.stat().st_size} | `{sha256(source)}` | {original} | {port} |"
        )

    source_tree, source_digest = protected_tree(root, "demoscene-absence-voodka-master")
    mirror_tree, mirror_digest = protected_tree(root, "reference/source/demoscene-absence-voodka-master")
    release_tree, release_digest = protected_tree(root, "reference/release")
    if source_tree != mirror_tree:
        raise ValueError("active source and protected reference mirror differ")

    music = root / "music/amnezja2.mod"
    world_manifest = active / "VIRTUAL/OBJECTS/WORLD.TXT"
    world_lines = [line.strip() for line in world_manifest.read_text(encoding="ascii").splitlines() if line.strip()]
    if len(world_lines) < 2 or int(world_lines[0]) != len(world_lines) - 2:
        raise ValueError("WORLD.TXT count/header is inconsistent")
    world_files = []
    for listed_path in world_lines[2:]:
        path = world_manifest.parent / listed_path
        world_files.append(
            f"| `{listed_path}` | {path.stat().st_size} | `{sha256(path)}` |"
        )
    world_archive = active / "VIRTUAL/OBJECTS/WORLD"
    reference_world = root / "reference/source/demoscene-absence-voodka-master/VIRTUAL/OBJECTS/WORLD"
    generated_archive = build_dir / "data/world"
    world_archive_status = (
        "byte-identical to the protected WORLD archive"
        if generated_archive.exists() and generated_archive.read_bytes() == reference_world.read_bytes()
        else "not yet verified against the protected WORLD archive"
    )
    generated_vodka = build_dir / "data/vodka.dat"
    vodka_status = (
            f"{generated_vodka.stat().st_size} bytes, SHA-256 `{sha256(generated_vodka)}`; "
        "release identity is gated by `vodka.golden_hash`"
        if generated_vodka.exists()
        else "generated archive not present in this build tree"
    )

    return "\n".join(
        [
            "# Asset and protected-tree baseline",
            "",
            "This report is generated by `port/tools/validate/export_asset_ownership.py`. It maps the canonical source manifest to original positional calls and port named-ID calls, including P2's dynamic object range; it does not infer ownership from directory names.",
            f"Generated archive status uses build tree `{build_label}`.",
            "",
            "## VODKA archive manifest",
            "",
            f"`CODE/LINKER/VODKA.TXT` declares {len(entries)} entries. Index is the zero-based manifest row. The original `LINKER.PAS` reads paths relative to `CODE/LINKER`; the port packer strips the `dane\\` prefix and reads the same files from that directory. Manifest order and spelling are compatibility data.",
            "",
            f"The current generated archive is {vodka_status}. Existing `vodka.golden_hash` validates the packed bytes against the archive embedded in the protected release executable.",
            "",
            "| Index | Manifest path | Source bytes | Source SHA-256 | Original TASM call sites | Port NASM call sites |",
            "|---:|---|---:|---|---|---|",
            *rows,
            "",
            "## Other runtime and viewer inputs",
            "",
            f"- Music: `music/amnezja2.mod`, {music.stat().st_size} bytes, SHA-256 `{sha256(music)}`. The port embeds this module; it is not a VODKA manifest entry.",
            f"- Viewer manifest: `VIRTUAL/OBJECTS/WORLD.TXT` declares {int(world_lines[0])} objects and output name `{world_lines[1]}`.",
            "",
            "| WORLD.TXT input | Bytes | SHA-256 |",
            "|---|---:|---|",
            *world_files,
            "",
            f"- Shipped WORLD archive: {world_archive.stat().st_size} bytes, SHA-256 `{sha256(world_archive)}`; generated port archive is {world_archive_status}.",
            "- Runtime V3D/V3M sources used by the viewer are listed separately in `docs/ASSETS.md`; compile-time `CODE/DATAS` meshes are not VODKA archive rows.",
            "",
            "## Protected source and release identity",
            "",
            "Tree SHA-256 is SHA-256 over compact ASCII JSON for the sorted array of `[relative POSIX path, file SHA-256, byte length]` tuples. This makes path, bytes, and size part of the identity.",
            "",
            "| Protected tree | Files | Bytes | Tree SHA-256 |",
            "|---|---:|---:|---|",
            f"| `demoscene-absence-voodka-master/` | {len(source_tree)} | {sum(row[2] for row in source_tree)} | `{source_digest}` |",
            f"| `reference/source/demoscene-absence-voodka-master/` | {len(mirror_tree)} | {sum(row[2] for row in mirror_tree)} | `{mirror_digest}` |",
            f"| `reference/release/` | {len(release_tree)} | {sum(row[2] for row in release_tree)} | `{release_digest}` |",
            "",
            "The active source and `reference/source` inventories are byte-identical at this baseline. Migration work must leave all three trees unchanged.",
            "",
        ]
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo-root", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--build-dir", type=Path, default=Path("port/build/Release"))
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    root = args.repo_root.resolve()
    build_dir = args.build_dir if args.build_dir.is_absolute() else root / args.build_dir
    report = render(root, build_dir.resolve())
    if args.output:
        output = args.output if args.output.is_absolute() else root / args.output
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(report, encoding="utf-8", newline="\n")
        print(f"wrote {output}")
    else:
        print(report, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
