#!/usr/bin/env python3
"""Report cross-target COFF symbol references from configured MSVC object files."""

from __future__ import annotations

import argparse
import re
import subprocess
from collections import defaultdict
from pathlib import Path
from typing import Any
from xml.etree import ElementTree


SYMBOL_RECORD = re.compile(
    r"^\s*[0-9A-Fa-f]+\s+[0-9A-Fa-f]+\s+"
    r"(?P<section>UNDEF|SECT[0-9A-Fa-f]+|ABS)\s+\S+(?:\s+\([^)]*\))?\s+External\s+\|\s+"
    r"(?P<symbol>.+?)\s*$"
)
OBJECT_SOURCE_SUFFIXES = {".asm", ".c", ".cc", ".cpp", ".cxx", ".s"}


def code(value: Any) -> str:
    text = str(value).replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    return f"<code>{text}</code>"


def parse_groups(values: list[str]) -> dict[str, Path]:
    result: dict[str, Path] = {}
    for value in values:
        if "=" not in value:
            raise SystemExit(f"group must be NAME=OBJECT_DIRECTORY: {value}")
        name, path = value.split("=", 1)
        if not name or not path:
            raise SystemExit(f"group must be NAME=OBJECT_DIRECTORY: {value}")
        if name in result:
            raise SystemExit(f"duplicate group name: {name}")
        result[name] = Path(path)
    if len(result) < 2:
        raise SystemExit("provide at least two --group values")
    return result


def parse_products(values: list[str], groups: dict[str, Path]) -> dict[str, list[str]]:
    result: dict[str, list[str]] = {}
    for value in values:
        if "=" not in value:
            raise SystemExit(f"product must be NAME=GROUP[,GROUP...]: {value}")
        name, group_list = value.split("=", 1)
        selected = [item for item in group_list.split(",") if item]
        if not name or not selected:
            raise SystemExit(f"product must be NAME=GROUP[,GROUP...]: {value}")
        if name in result:
            raise SystemExit(f"duplicate product name: {name}")
        unknown = [item for item in selected if item not in groups]
        if unknown:
            raise SystemExit(f"unknown group(s) for {name}: {', '.join(unknown)}")
        result[name] = selected
    if not result:
        raise SystemExit("provide at least one --product value")
    return result


def abi_category(symbol: str) -> str:
    if symbol.startswith("?"):
        return "MSVC-decorated C++ x64 symbol; argument contract must be checked at source"
    return "unmangled external symbol; source contract determines argument/register use"


def inspect_object(dumpbin: Path, path: Path) -> tuple[set[str], set[str]]:
    result = subprocess.run(
        [str(dumpbin), "/symbols", str(path)],
        check=False,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if result.returncode != 0:
        detail = result.stderr.strip() or result.stdout.strip()
        raise SystemExit(f"dumpbin failed for {path}: {detail}")
    definitions: set[str] = set()
    undefined: set[str] = set()
    for line in result.stdout.splitlines():
        match = SYMBOL_RECORD.match(line)
        if not match:
            continue
        symbol = match.group("symbol").split(" (", 1)[0]
        if match.group("section") == "UNDEF":
            undefined.add(symbol)
        else:
            definitions.add(symbol)
    return definitions, undefined


def current_target_objects(directory: Path) -> tuple[list[Path], list[Path]]:
    """Return active target objects and orphaned incremental-build objects.

    CMake/MSBuild can leave object files behind after a source is removed or
    renamed. The generated target project is the authoritative current source
    list; scan only the objects named by its compilable source items.
    """
    target_name = directory.parent.name.removesuffix(".dir")
    project = directory.parent.parent / f"{target_name}.vcxproj"
    if not project.is_file():
        raise SystemExit(f"generated CMake project not found for {directory}: {project}")
    try:
        root = ElementTree.parse(project).getroot()
    except ElementTree.ParseError as error:
        raise SystemExit(f"could not parse generated CMake project {project}: {error}")

    source_stems: list[str] = []
    for item in root.iter():
        include = item.attrib.get("Include")
        if include and Path(include).suffix.casefold() in OBJECT_SOURCE_SUFFIXES:
            source_stems.append(Path(include).stem.casefold())
    if not source_stems:
        raise SystemExit(f"no compilable source items found in {project}")
    if len(source_stems) != len(set(source_stems)):
        raise SystemExit(
            f"duplicate object basenames in {project}; add an explicit object-name mapping"
        )

    object_paths = sorted(directory.rglob("*.obj"), key=lambda path: path.as_posix().casefold())
    objects_by_stem: dict[str, Path] = {}
    for path in object_paths:
        stem = path.stem.casefold()
        if stem in objects_by_stem:
            raise SystemExit(f"duplicate object basename in {directory}: {stem}.obj")
        objects_by_stem[stem] = path

    missing = sorted(set(source_stems) - set(objects_by_stem))
    if missing:
        raise SystemExit(
            f"active object(s) are missing for {target_name}: " + ", ".join(missing)
        )
    active = [objects_by_stem[stem] for stem in sorted(source_stems)]
    orphaned = [path for stem, path in objects_by_stem.items() if stem not in source_stems]
    return active, orphaned


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dumpbin", type=Path, required=True)
    parser.add_argument("--group", action="append", default=[], metavar="NAME=OBJECT_DIRECTORY")
    parser.add_argument("--product", action="append", default=[], metavar="NAME=GROUP[,GROUP...]")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    dumpbin = args.dumpbin.resolve()
    if not dumpbin.is_file():
        raise SystemExit(f"dumpbin not found: {dumpbin}")
    groups = parse_groups(args.group)
    products = parse_products(args.product, groups)
    object_records: dict[str, dict[str, tuple[set[str], set[str]]]] = {}
    orphaned_objects: dict[str, list[Path]] = {}
    for group, directory in groups.items():
        if not directory.is_dir():
            raise SystemExit(f"object directory not found for {group}: {directory}")
        objects, orphaned = current_target_objects(directory)
        if not objects:
            raise SystemExit(f"no .obj files found for {group}: {directory}")
        orphaned_objects[group] = orphaned
        records = {}
        for path in objects:
            definitions, undefined = inspect_object(dumpbin, path)
            records[path.relative_to(directory).as_posix()] = (definitions, undefined)
        object_records[group] = records

    group_definitions = {
        name: set().union(*(record[0] for record in records.values()))
        for name, records in object_records.items()
    }
    group_undefined = {
        name: set().union(*(record[1] for record in records.values()))
        for name, records in object_records.items()
    }

    lines = [
        "# Configured COFF Symbol Boundary Inventory",
        "",
        "This report is generated from the active Release object files using MSVC dumpbin. "
        "For each configured product, it lists unresolved external names in one object "
        "group that have definitions in another group in that same product. The current "
        "inventory includes exact VOODKA, VOODKA_REFERENCE, and VIRTUAL closures. Each "
        "group's current sources come from its generated CMake/MSBuild project; stale object "
        "files left by incremental source moves are excluded. OS, CRT, "
        "and other library imports are not included.",
        "",
        "## Object groups",
        "",
        f"Orphaned incremental-build objects excluded: {sum(len(items) for items in orphaned_objects.values())}.",
        "",
    ]
    for name, records in object_records.items():
        local_unresolved = group_undefined[name] - group_definitions[name]
        lines.append(
            f"- {code(name)}: {len(records)} object files, "
            f"{len(group_definitions[name])} defined external symbols, "
            f"{len(local_unresolved)} unresolved external names before other groups/libraries."
        )
    lines.extend(["", "## Product-specific cross-group references", ""])
    lines.extend(
        [
            "Each bullet is one undefined external name and lists every consuming and providing object in the selected product. "
            "An edge is object-level evidence, not by itself a CMake target link edge or ownership decision. "
            "The ABI label distinguishes compiler-decorated C++ names from unmangled external names; the actual argument, "
            "register, structure-layout, stack-alignment, and ownership contract still comes from the cited source and ABI checks.",
            "",
        ]
    )

    edge_count = 0
    for product, selected_groups in products.items():
        lines.extend([f"### Product {code(product)}", ""])
        product_edge_count = 0
        for consumer in selected_groups:
            unresolved = group_undefined[consumer] - group_definitions[consumer]
            for provider in selected_groups:
                if provider == consumer:
                    continue
                symbols = sorted(unresolved & group_definitions[provider], key=str.casefold)
                if not symbols:
                    continue
                for symbol in symbols:
                    consumers = sorted(
                        object_name
                        for object_name, (_, undefined) in object_records[consumer].items()
                        if symbol in undefined
                    )
                    providers = sorted(
                        object_name
                        for object_name, (definitions, _) in object_records[provider].items()
                        if symbol in definitions
                    )
                    lines.append(
                        f"- {code(symbol)} -- ABI: {abi_category(symbol)}; "
                        f"consumer group/object(s): {code(consumer)} / "
                        + ", ".join(code(item) for item in consumers)
                        + f"; provider group/object(s): {code(provider)} / "
                        + ", ".join(code(item) for item in providers)
                        + "."
                    )
                    edge_count += 1
                    product_edge_count += 1
        if product_edge_count == 0:
            lines.append("No resolved cross-group symbol references were found.")
        lines.extend(["", f"Product {product.lower()} count: {product_edge_count}.", ""])
    lines.extend(["", "## Shared source basenames", ""])
    names_by_group = {
        group: {Path(object_name).stem.casefold(): object_name for object_name in records}
        for group, records in object_records.items()
    }
    shared: list[str] = []
    group_names = list(object_records)
    for index, left in enumerate(group_names):
        for right in group_names[index + 1 :]:
            overlap = sorted(
                set(names_by_group[left]) & set(names_by_group[right]),
                key=str.casefold,
            )
            if overlap:
                shared.append(
                    f"- {code(left)} and {code(right)} compile the same {len(overlap)} "
                    "object basenames: "
                    + ", ".join(code(names_by_group[left][item]) for item in overlap)
                )
    lines.extend(shared or ["No shared object basenames found."])
    lines.extend(
        [
            "",
            "## Interpretation limits",
            "",
            "- A matching symbol proves an object-level reference/definition, not semantic ownership.",
            "- The supplied groups follow current CMake targets; object-level separation records source ownership, not proof of semantic neutrality.",
            "- Product groups are the actual current link compositions: exact, reference, and VIRTUAL object groups are analyzed separately. A provider in another product is an alternative implementation, not a dependency or link edge.",
            "- Engine.Platform.Win32 links Engine.Core; Demo.VOodka links Engine.Core, Engine.Render, Engine.Platform.Win32, and Demo.ObjectLoader; Demo.Reference consumes Engine.Render.Geometry through its explicit CMake target dependency. Product roots compose these dependencies with product-specific objects; object-level symbol edges must be interpreted together with target dependencies and source ownership.",
            "- ABI labels identify symbol encoding only. They do not claim that every argument and register contract was machine-verified; see the source-backed boundary table in the architecture plan.",
            "- Duplicate basenames are a source overlap clue, not proof that every object is link-identical.",
            "- Re-run after each source-list change. The architecture checklist uses this report to recheck Engine/Demo ownership and each product link closure.",
        ]
    )

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", encoding="utf-8", newline="\n") as stream:
        stream.write("\n".join(lines).rstrip() + "\n")
    print(f"Wrote {args.output}: {edge_count} cross-group symbol references.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
