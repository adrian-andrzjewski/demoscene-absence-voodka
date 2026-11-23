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


def nasm_declarations(root: Path) -> tuple[dict[str, list[str]], dict[str, list[str]], list[str]]:
    imports: dict[str, list[str]] = defaultdict(list)
    providers: dict[str, list[str]] = defaultdict(list)
    decorated: list[str] = []
    roots = (root / "port" / "core", root / "port" / "platform",
             root / "port" / "demo", root / "port" / "tools" / "validate")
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
    roots = (root / "port" / "core", root / "port" / "platform",
             root / "port" / "demo")
    for base in roots:
        for path in sorted((*base.rglob("*.h"), *base.rglob("*.hpp"))):
            text = clean_header(path.read_text(encoding="utf-8-sig"))
            rel = path.relative_to(root).as_posix()
            c_ranges = c_linkage_ranges(text)
            for match in re.finditer(r"\b((?:vk_|voodka_)[A-Za-z0-9_]*)\s*(?=\(|;|\[)", text):
                direct_c = re.search(
                    r'extern\s+"C"\s+[^;{}]*$', text[max(0, match.start() - 256):match.start()]
                )
                if direct_c or any(start <= match.start() < end for start, end in c_ranges):
                    declarations[match.group(1)].append(rel)
    return declarations


def production_cpp_references(root: Path) -> set[str]:
    names: set[str] = set()
    roots = (root / "port" / "core", root / "port" / "platform",
             root / "port" / "demo")
    for base in roots:
        for path in sorted((*base.rglob("*.c"), *base.rglob("*.cc"), *base.rglob("*.cpp"), *base.rglob("*.cxx"))):
            text = clean_header(path.read_text(encoding="utf-8-sig"))
            names.update(re.findall(r"\b(?:vk_|voodka_)[A-Za-z0-9_]*\b", text))
    return names


def assembly_call_sites(root: Path) -> dict[str, list[str]]:
    calls: dict[str, list[str]] = defaultdict(list)
    roots = (root / "port" / "core", root / "port" / "platform",
             root / "port" / "demo", root / "port" / "tools" / "validate")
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

    failures = bool(decorated or missing)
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
