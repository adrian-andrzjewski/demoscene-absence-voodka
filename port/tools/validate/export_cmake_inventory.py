#!/usr/bin/env python3
"""Export the configured CMake File API codemodel and CTest list as Markdown."""

from __future__ import annotations

import argparse
import datetime as dt
import json
from pathlib import Path
from typing import Any


def read_json(path: Path) -> dict[str, Any]:
    try:
        return json.loads(path.read_text(encoding="utf-8-sig"))
    except (OSError, json.JSONDecodeError) as exc:
        raise SystemExit(f"cannot read JSON {path}: {exc}") from exc


def markdown_code(value: Any) -> str:
    text = str(value).replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    return f"<code>{text}</code>"


def display_path(value: str, source_root: Path, build_root: Path) -> str:
    path = Path(value)
    if not path.is_absolute():
        source_candidate = (source_root / path).resolve()
        try:
            return "<build>/" + source_candidate.relative_to(build_root).as_posix()
        except ValueError:
            return value.replace("\\", "/")
    try:
        return "<build>/" + path.relative_to(build_root).as_posix()
    except ValueError:
        pass
    try:
        return "<source>/" + path.relative_to(source_root).as_posix()
    except ValueError:
        return path.as_posix()


def format_list(values: list[Any], formatter=markdown_code) -> str:
    if not values:
        return "none"
    return ", ".join(formatter(value) for value in values)


def get_test_properties(test: dict[str, Any]) -> dict[str, Any]:
    return {
        item["name"]: item.get("value")
        for item in test.get("properties", [])
        if "name" in item
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--ctest-json", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--configuration", default="Release")
    args = parser.parse_args()

    build_root = args.build_dir.resolve()
    reply_dir = build_root / ".cmake" / "api" / "v1" / "reply"
    indexes = list(reply_dir.glob("index-*.json"))
    if not indexes:
        raise SystemExit(
            f"no CMake File API reply in {reply_dir}; query codemodel-v2 and reconfigure first"
        )
    index = read_json(max(indexes, key=lambda path: path.stat().st_mtime_ns))
    codemodel_ref = index.get("reply", {}).get("codemodel-v2")
    if not codemodel_ref:
        raise SystemExit("latest CMake File API reply has no codemodel-v2 object")
    codemodel = read_json(reply_dir / codemodel_ref["jsonFile"])
    configuration = next(
        (
            item
            for item in codemodel.get("configurations", [])
            if item.get("name") == args.configuration
        ),
        None,
    )
    if configuration is None:
        choices = ", ".join(item.get("name", "") for item in codemodel.get("configurations", []))
        raise SystemExit(
            f"configuration {args.configuration!r} not found; available: {choices or 'none'}"
        )

    source_root = Path(codemodel["paths"]["source"]).resolve()
    target_refs = configuration.get("targets", [])
    target_names = {item["id"]: item["name"] for item in target_refs}
    targets = []
    source_entry_count = 0
    for reference in sorted(target_refs, key=lambda item: item["name"].casefold()):
        target = read_json(reply_dir / reference["jsonFile"])
        sources = target.get("sources", [])
        source_entry_count += len(sources)
        targets.append((reference["name"], reference["id"], target, sources))

    tests_document = read_json(args.ctest_json)
    tests = sorted(tests_document.get("tests", []), key=lambda item: item.get("name", "").casefold())

    generator = index.get("cmake", {}).get("generator", {})
    cmake_version = index.get("cmake", {}).get("version", {}).get("string", "unknown")
    generated_at = dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%d %H:%M UTC")

    lines = [
        "# Configured CMake and CTest Inventory",
        "",
        f"**Snapshot:** {generated_at}",
        "",
        f"**Configuration:** {args.configuration}",
        "",
        f"**CMake:** {cmake_version}; generator {generator.get('name', 'unknown')} "
        f"({generator.get('platform', 'unspecified')})",
        "",
        f"**Source root:** {markdown_code('<source>')}",
        "",
        f"**Build root:** {markdown_code('<build>')}",
        f"**Configured targets:** {len(targets)}; **target source entries:** "
        f"{source_entry_count}; **registered tests:** {len(tests)}",
        "",
        "This is a generated baseline snapshot of the configured Release graph. It includes "
        "CMake utility/internal targets because they are part of the configured graph. "
        "Generated CMake rule files listed as target sources are build-system entries, not "
        "hand-maintained project source files.",
        "",
        "## Refresh procedure",
        "",
        "1. Create "
        f"{markdown_code('<build>/.cmake/api/v1/query/codemodel-v2')} "
        "before the next configure.",
        "2. From the repository root, configure with the vendored NASM compiler: "
        f"{markdown_code('cmake -S port -B port/build/Release -DCMAKE_ASM_NASM_COMPILER=modules/nasm/nasm.exe')}.",
        "3. Save the registered-test inventory: "
        f"{markdown_code('ctest --test-dir port/build/Release -C ' + args.configuration + ' --show-only=json-v1 > port/build/Release/ctest-inventory.json')}.",
        "4. Run "
        f"{markdown_code('python port/tools/validate/export_cmake_inventory.py --build-dir port/build/Release --ctest-json port/build/Release/ctest-inventory.json --output docs/ENGINE_DEMO_TOOLSET_INVENTORY.md --configuration ' + args.configuration)}.",
        "",
        "Paths under the CMake source/build roots are rendered as "
        f"{markdown_code('<source>')} and {markdown_code('<build>')} where absolute paths "
        "are available. Compile groups report effective language, include directories, "
        "definitions, and command fragments from the configured Release codemodel.",
        "",
        "## Targets",
        "",
    ]

    for name, target_id, target, sources in targets:
        lines.extend(
            [
                f"### {markdown_code(name)} - {markdown_code(target_id)}",
                "",
                f"- **Target ID:** {markdown_code(target_id)}",
                f"- **Type:** {markdown_code(target.get('type', 'unknown'))}",
                f"- **Artifacts:** {format_list([display_path(item['path'], source_root, build_root) for item in target.get('artifacts', [])])}",
            ]
        )
        dependencies = [
            target_names.get(item.get("id"), item.get("id", "unknown"))
            + " [" + item.get("id", "unknown") + "]"
            for item in target.get("dependencies", [])
        ]
        lines.append(f"- **Direct target dependencies:** {format_list(sorted(set(dependencies), key=str.casefold))}")
        lines.append(f"- **Sources ({len(sources)}):**")
        if sources:
            for source in sources:
                path = display_path(source.get("path", "unknown"), source_root, build_root)
                suffix = " (generated)" if source.get("isGenerated") else ""
                lines.append(f"  - {markdown_code(path)}{suffix}")
        else:
            lines.append("  - none")
        groups = target.get("compileGroups", [])
        lines.append("- **Compile groups:**")
        if groups:
            for group in groups:
                includes = [
                    display_path(item["path"], source_root, build_root)
                    + (" (system)" if item.get("isSystem") else "")
                    for item in group.get("includes", [])
                ]
                definitions = [
                    item.get("define", "")
                    for item in group.get("defines", [])
                ]
                fragments = [
                    item.get("fragment", "")
                    for item in group.get("compileCommandFragments", [])
                ]
                lines.append(
                    f"  - {markdown_code(group.get('language', 'unknown'))}: "
                    f"includes [{format_list(includes)}]; "
                    f"definitions [{format_list(definitions)}]; "
                    f"options [{format_list(fragments)}]"
                )
        else:
            lines.append("  - none")
        lines.append("")

    lines.extend(
        [
            "## Source-defined generated artifact pipeline",
            "",
            "These outputs and producer/consumer edges were checked in the project's CMake files.",
            "Paths reflect the configured source/build roots above.",
            "",
            "- **voodka_data / vodka_pack:** canonical VODKA.TXT and all 76 listed DANE files produce "
            "`<build>/data/vodka.dat`, isolated to the CMake binary tree. The manifest is a configure "
            "dependency and every listed asset is a file dependency. Product/reference/viewer closures "
            "request this generator explicitly; it is not an unconditional ALL dependency. "
            "See port/CMakeLists.txt and port/tools/vodka_pack/vodka_pack.cpp.",
            "- **voodka_embedded_payloads / compress_assets.py:** vodka.dat and "
            "music/amnezja2.mod produce generated/voodka_payload.bin and "
            "generated/voodka_payload_sizes.inc in the CMake binary tree; embedded_runtime.asm "
            "is configured from demo/voodka/content/embedded_runtime.asm.in.",
            "- **voodka_shaders / d3d11_shader_compile:** the shader compiler source emits "
            "generated/voodka_present_vs.cso and generated/voodka_present_ps.cso; "
            "d3d11_shader_paths.inc is configured from its template and consumed by assembly.",
            "- **voodka_world / world_pack:** WORLD.TXT and both listed V3D inputs are configure/file "
            "dependencies for `<build>/data/world`; VIRTUAL and the asset viewer stage it next to their executables.",
            "- **voodka_sin / sin_tables:** generates `<build>/generated/sin_tables.asm`; "
            "the Toolset-only `tools/validate/fixtures/sin_tables_baseline.asm` is checked by "
            "`toolset.sin_tables_baseline` and is not a runtime input.",
            "- **extract_v3d_assets / extract_v3d:** vodka.dat is extracted into the asset-viewer "
            "binary directory and a .stamp gates the viewer and parser selftest.",
            "- **Runtime binaries:** runtime, library, and archive outputs are rooted at the CMake binary "
            "tree's `bin/<CONFIG>` directory. The explicit config path also keeps independent binary trees separate.",
            "",
            "**Incremental dependency contract:** changing a manifest reconfigures CMake; changing a listed "
            "DANE or V3D file rebuilds only its owning archive. Unlisted files do not trigger these packers. "
            "The configure step validates each manifest count and every resolved input path.",
            "",
            "## Registered CTest tests",
            "",
            "Commands and properties are taken from CTest's show-only JSON output; "
            "no test is run by this exporter.",
            "",
        ]
    )
    for test in tests:
        properties = get_test_properties(test)
        labels = properties.get("LABELS", [])
        if isinstance(labels, str):
            labels = [labels]
        command = [
            display_path(str(item), source_root, build_root)
            if Path(str(item)).is_absolute()
            else str(item)
            for item in test.get("command", [])
        ]
        lines.append(f"### {markdown_code(test.get('name', 'unnamed'))}")
        lines.append(f"- **Labels:** {format_list(labels)}")
        lines.append(f"- **Command:** {format_list(command)}")
        for property_name in ("WORKING_DIRECTORY", "TIMEOUT", "PROCESSORS", "SKIP_RETURN_CODE"):
            if property_name in properties:
                value = properties[property_name]
                if property_name == "WORKING_DIRECTORY":
                    value = display_path(str(value), source_root, build_root)
                if isinstance(value, list):
                    value = ", ".join(str(item) for item in value)
                lines.append(f"- **{property_name}:** {markdown_code(value)}")
        lines.append("")

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", encoding="utf-8", newline="\n") as stream:
        stream.write("\n".join(lines).rstrip() + "\n")
    print(
        f"Wrote {args.output}: {len(targets)} targets, "
        f"{source_entry_count} target source entries, {len(tests)} CTest tests."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
