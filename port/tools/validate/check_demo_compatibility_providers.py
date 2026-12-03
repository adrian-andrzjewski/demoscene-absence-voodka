#!/usr/bin/env python3
"""Verify Demo compatibility declarations and selected product providers."""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

from check_asm_abi import DEMO_COMPATIBILITY_SYMBOLS
from export_symbol_boundaries import inspect_object


MAP_ADDRESS_RE = re.compile(r"^[0-9A-Fa-f]+:[0-9A-Fa-f]+$")
EXACT_PROVIDER_OBJECTS = frozenset(
    {"bridge_services.obj", "bridge_timing_audio.obj", "bridge_file_input.obj"}
)
REFERENCE_PROVIDER_OBJECT = "demo_compatibility_reference.obj"
# The indexed sprite submission is a renderer bridge with product-specific
# implementations: the exact product forwards directly to the Engine kernel,
# while the reference renderer records the operation for enhanced composition.
PRODUCT_RENDERER_ADAPTERS = {
    "vk_submit_legacy_indexed_sprite_v1": {
        "VOODKA exact": "enhanced_renderer_stub.obj",
        "VOODKA_REFERENCE": "enhanced_renderer.obj",
    },
    "vk_submit_legacy_indexed_span_batch_v1": {
        "VOODKA exact": "enhanced_renderer_stub.obj",
        "VOODKA_REFERENCE": "enhanced_renderer.obj",
    },
    "vk_capture_legacy_indexed_overlay_source_v1": {
        "VOODKA exact": "enhanced_renderer_stub.obj",
        "VOODKA_REFERENCE": "enhanced_renderer.obj",
    },
    "vk_capture_legacy_indexed_reveal_mask_v1": {
        "VOODKA exact": "enhanced_renderer_stub.obj",
        "VOODKA_REFERENCE": "enhanced_renderer.obj",
    },
    "vk_submit_sprite_v1": {
        "VOODKA exact": "enhanced_renderer_stub.obj",
        "VOODKA_REFERENCE": "enhanced_renderer.obj",
    },
    "vk_submit_projected_sprite_polygon_v1": {
        "VOODKA exact": "enhanced_renderer_stub.obj",
        "VOODKA_REFERENCE": "enhanced_renderer.obj",
    },
    "vk_submit_camera_sprite_quad_v1": {
        "VOODKA exact": "enhanced_renderer_stub.obj",
        "VOODKA_REFERENCE": "enhanced_renderer.obj",
    },
}
EXACT_PROVIDER_ANCHORS = {
    "vk_selector_alloc": "bridge_services.obj",
    "vk_wait_vbl": "bridge_timing_audio.obj",
    "vk_load_internal_file": "bridge_file_input.obj",
}
REFERENCE_PROVIDER_ANCHORS = (
    "vk_selector_alloc",
    "vk_wait_vbl",
    "vk_load_internal_file",
)
TIMER_ENGINE_FORBIDDEN_IMPORTS = frozenset(
    {
        "vk_platform_update_input",
        "vk_audio_is_paused",
        "vk_platform_quit_requested",
        "vk_app_shutdown_and_exit",
        "vk_app_shutdown_all",
        "vk_perf_init",
        "vk_perf_stamp_begin",
        "vk_perf_stamp_end",
        "vk_perf_frame_close",
        "vk_progress_update",
        "vk_log_printf",
    }
)
DEMO_DIAGNOSTIC_OBJECTS = {
    "exact": frozenset({"demo_logging_win32.obj", "demo_crash_report.obj"}),
    "reference": frozenset(
        {
            "log.obj",
            "demo_logging_reference.obj",
            "demo_crash_report_reference.obj",
        }
    ),
}
FORBIDDEN_DEMO_DIAGNOSTIC_APIS = frozenset(
    {
        "createfilea",
        "createfilew",
        "writefile",
        "flushfilebuffers",
        "closehandle",
        "setunhandledexceptionfilter",
    }
)
ENGINE_DIAGNOSTIC_IMPORTS = frozenset(
    {
        "vk_log_printf",
        "vk_demo_install_crash_filter_v1",
    }
)
ENGINE_DIAGNOSTIC_PROVIDER_ANCHORS = {
    "vk_engine_win32_log_open_executable_sidecar_v1": "engine_log_sink_win32.obj",
    "vk_engine_win32_log_write_v1": "engine_log_sink_win32.obj",
    "vk_engine_win32_crash_filter_install_v1": "engine_crash_filter_win32.obj",
    "vk_engine_win32_file_open_create_always_wide_v1": "engine_file_writer.obj",
}


def source_basename(provider: str) -> str:
    candidates = re.findall(r"[^\\/()]+\.obj", provider, re.IGNORECASE)
    return candidates[-1].rsplit(":", 1)[-1].lower() if candidates else ""


def normalized_import(name: str) -> str:
    value = name.casefold()
    for prefix in ("__imp_", "_imp_"):
        if value.startswith(prefix):
            value = value[len(prefix):]
    while value.startswith("_"):
        value = value[1:]
    if "@" in value:
        value = value.split("@", 1)[0]
    return value


def object_records(dumpbin: Path, directory: Path) -> dict[Path, tuple[set[str], set[str]]]:
    if not directory.is_dir():
        raise RuntimeError(f"object directory does not exist: {directory}")
    objects = sorted(directory.rglob("*.obj"), key=lambda path: path.as_posix().casefold())
    if not objects:
        raise RuntimeError(f"no COFF objects found under {directory}")
    return {path: inspect_object(dumpbin, path) for path in objects}


def map_publics(path: Path) -> dict[str, list[str]]:
    if not path.is_file():
        raise RuntimeError(f"product linker map does not exist: {path}")
    publics: dict[str, list[str]] = {}
    in_publics = False
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if "Publics by Value" in line:
            in_publics = True
            continue
        if in_publics and line.strip().startswith("Static symbols"):
            break
        if not in_publics:
            continue
        fields = line.split()
        if len(fields) < 4 or not MAP_ADDRESS_RE.fullmatch(fields[0]):
            continue
        symbol = fields[1]
        provider_fields = fields[3:]
        while provider_fields and provider_fields[0] in {"f", "i"}:
            provider_fields = provider_fields[1:]
        if provider_fields:
            publics.setdefault(symbol, []).append(
                source_basename(" ".join(provider_fields))
            )
    return publics


def map_archive_providers(path: Path) -> set[str]:
    if not path.is_file():
        raise RuntimeError(f"product linker map does not exist: {path}")
    providers: set[str] = set()
    in_publics = False
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if "Publics by Value" in line:
            in_publics = True
            continue
        if in_publics and line.strip().startswith("Static symbols"):
            break
        if not in_publics:
            continue
        fields = line.split()
        if len(fields) < 4 or not MAP_ADDRESS_RE.fullmatch(fields[0]):
            continue
        provider_fields = fields[3:]
        while provider_fields and provider_fields[0] in {"f", "i"}:
            provider_fields = provider_fields[1:]
        if provider_fields:
            providers.add(" ".join(provider_fields).casefold())
    return providers


def report_failure(failures: list[str], message: str) -> None:
    failures.append(message)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dumpbin", type=Path, required=True)
    parser.add_argument("--exact-objects", type=Path, required=True)
    parser.add_argument("--reference-objects", type=Path, required=True)
    parser.add_argument("--reference-entry-objects", type=Path, required=True)
    parser.add_argument("--engine-objects", type=Path, action="append", default=[])
    parser.add_argument("--exact-map", type=Path, required=True)
    parser.add_argument("--reference-map", type=Path, required=True)
    parser.add_argument("--virtual-map", type=Path, required=True)
    args = parser.parse_args()

    dumpbin = args.dumpbin.resolve()
    if not dumpbin.is_file():
        raise SystemExit(f"dumpbin not found: {dumpbin}")

    failures: list[str] = []
    try:
        exact_records = object_records(dumpbin, args.exact_objects.resolve())
        reference_records = object_records(dumpbin, args.reference_objects.resolve())
        reference_entry_records = object_records(
            dumpbin, args.reference_entry_objects.resolve()
        )
        engine_records = {
            path: record
            for directory in args.engine_objects
            for path, record in object_records(dumpbin, directory.resolve()).items()
        }
        exact_map = map_publics(args.exact_map.resolve())
        reference_map = map_publics(args.reference_map.resolve())
        virtual_map = map_publics(args.virtual_map.resolve())
    except (OSError, RuntimeError) as exc:
        raise SystemExit(str(exc)) from exc

    for label, records, expected_objects in (
        ("exact", exact_records, EXACT_PROVIDER_OBJECTS),
        ("reference", reference_records, frozenset({REFERENCE_PROVIDER_OBJECT})),
    ):
        observed_objects = {path.name.lower() for path in records}
        missing_objects = sorted(expected_objects - observed_objects)
        if missing_objects:
            report_failure(
                failures,
                f"{label} Demo target is missing compatibility provider object(s): "
                + ", ".join(missing_objects),
            )
        for symbol in sorted(DEMO_COMPATIBILITY_SYMBOLS):
            if symbol in PRODUCT_RENDERER_ADAPTERS:
                continue
            providers = [
                path
                for path, (definitions, _) in records.items()
                if symbol in definitions
            ]
            if len(providers) != 1:
                report_failure(
                    failures,
                    f"{label} Demo target must define {symbol} exactly once; "
                    f"found {len(providers)} provider objects",
                )
                continue
            basename = providers[0].name.lower()
            if basename not in expected_objects:
                report_failure(
                    failures,
                    f"{label} Demo target defines {symbol} from unexpected owner {basename}",
                )
        for path, (_, undefined) in records.items():
            if path.name.casefold() not in DEMO_DIAGNOSTIC_OBJECTS[label]:
                continue
            leaked = sorted(
                name for name in undefined
                if normalized_import(name) in FORBIDDEN_DEMO_DIAGNOSTIC_APIS
            )
            if leaked:
                report_failure(
                    failures,
                    f"{label} Demo log/crash object {path.name} imports direct "
                    "Win32 file/filter API(s): " + ", ".join(leaked),
                )

    for path, (_, undefined) in reference_entry_records.items():
        leaked = sorted(
            name for name in undefined
            if normalized_import(name) in FORBIDDEN_DEMO_DIAGNOSTIC_APIS
        )
        if leaked:
            report_failure(
                failures,
                f"reference product entry object {path.name} imports direct "
                "Win32 file/filter API(s): " + ", ".join(leaked),
            )

    compatibility_symbols = DEMO_COMPATIBILITY_SYMBOLS
    for path, (_, undefined) in engine_records.items():
        leaked = sorted(undefined & compatibility_symbols)
        if leaked:
            report_failure(
                failures,
                f"Engine object {path.name} imports Demo compatibility symbol(s): "
                + ", ".join(leaked),
            )
        engine_demo_imports = sorted(
            undefined & ENGINE_DIAGNOSTIC_IMPORTS
        )
        if engine_demo_imports:
            report_failure(
                failures,
                f"Engine object {path.name} imports Demo log/crash policy: "
                + ", ".join(engine_demo_imports),
            )
        if path.name.casefold() == "engine_timer_win32.obj":
            leaked_timer_policy = sorted(
                undefined & TIMER_ENGINE_FORBIDDEN_IMPORTS
            )
            if leaked_timer_policy:
                report_failure(
                    failures,
                    "Engine timer imports Demo policy/hook symbol(s): "
                    + ", ".join(leaked_timer_policy),
                )

    for label, publics, anchors, expected_objects, forbidden_objects in (
        (
            "VOODKA exact",
            exact_map,
            EXACT_PROVIDER_ANCHORS,
            EXACT_PROVIDER_OBJECTS,
            {REFERENCE_PROVIDER_OBJECT},
        ),
        (
            "VOODKA_REFERENCE",
            reference_map,
            {symbol: REFERENCE_PROVIDER_OBJECT for symbol in REFERENCE_PROVIDER_ANCHORS},
            frozenset({REFERENCE_PROVIDER_OBJECT}),
            EXACT_PROVIDER_OBJECTS,
        ),
    ):
        selected_objects: set[str] = set()
        for symbol in sorted(compatibility_symbols):
            providers = publics.get(symbol, [])
            distinct = {provider for provider in providers if provider}
            if len(distinct) > 1:
                report_failure(
                    failures,
                    f"{label} linker map selects multiple providers for {symbol}: "
                    + ", ".join(sorted(distinct)),
                )
            selected_objects.update(distinct)
            if distinct & forbidden_objects:
                report_failure(
                    failures,
                    f"{label} linker map selected the other product's provider for {symbol}",
                )
        for symbol, expected_object in anchors.items():
            providers = {provider for provider in publics.get(symbol, []) if provider}
            if providers != {expected_object}:
                report_failure(
                    failures,
                    f"{label} must resolve {symbol} from {expected_object}; "
                    f"linker map reports {sorted(providers) or 'no active provider'}",
                )
        selected_expected = selected_objects & expected_objects
        if selected_expected != expected_objects:
            report_failure(
                failures,
                f"{label} linker map does not select every expected compatibility object: "
                + ", ".join(sorted(expected_objects - selected_expected)),
            )
    for product_label, publics in (("VOODKA exact", exact_map),
                                   ("VOODKA_REFERENCE", reference_map)):
        for symbol, product_providers in PRODUCT_RENDERER_ADAPTERS.items():
            expected_object = product_providers[product_label]
            providers = {provider for provider in publics.get(symbol, []) if provider}
            if providers != {expected_object}:
                report_failure(
                    failures,
                    f"{product_label} must resolve {symbol} from {expected_object}; "
                    f"linker map reports {sorted(providers) or 'no active provider'}",
                )

    for product_label, publics in (("VOODKA exact", exact_map),
                                   ("VOODKA_REFERENCE", reference_map)):
        for symbol, expected_object in ENGINE_DIAGNOSTIC_PROVIDER_ANCHORS.items():
            providers = {
                provider for provider in publics.get(symbol, []) if provider
            }
            if providers != {expected_object}:
                report_failure(
                    failures,
                    f"{product_label} must resolve {symbol} from "
                    f"{expected_object}; linker map reports "
                    f"{sorted(providers) or 'no active provider'}",
                )

    virtual_log_provider = {
        provider for provider in virtual_map.get(
            "vk_engine_win32_log_open_executable_sidecar_v1", []
        ) if provider
    }
    if virtual_log_provider != {"engine_log_sink_win32.obj"}:
        report_failure(
            failures,
            "VIRTUAL must use Engine.Diagnostics' log sink; linker map reports "
            f"{sorted(virtual_log_provider) or 'no active provider'}",
        )
    virtual_providers = map_archive_providers(args.virtual_map.resolve())
    forbidden_virtual = sorted(
        provider for provider in virtual_providers
        if provider.startswith((
            "voodka_engine_win32:",
            "voodka_engine_audio_stream_win32:",
            "voodka_engine_d3d11_presenter_win32:",
        ))
    )
    if forbidden_virtual:
        report_failure(
            failures,
            "VIRTUAL pulls unrelated audio/D3D Engine providers: "
            + ", ".join(forbidden_virtual),
        )

    if failures:
        print("Demo compatibility provider ownership audit failed:")
        for failure in failures:
            print(f"  {failure}")
        return 1

    declared_count = len(DEMO_COMPATIBILITY_SYMBOLS)
    print(
        f"Demo compatibility provider audit passed: {declared_count} ABI names have one "
        "definition in each Demo target; product maps select the exact NASM or "
        "reference C++ providers, and Engine objects import none of them."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
