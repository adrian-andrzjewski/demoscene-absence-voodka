#!/usr/bin/env python3
"""Verify each product selects its intended Engine.Memory provider."""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path


MAP_ADDRESS_RE = re.compile(r"^[0-9A-Fa-f]+:[0-9A-Fa-f]+$")
EXACT_OBJECT = "arena_memory_win32.obj"
REFERENCE_OBJECT = "arena_memory_win32_reference.obj"
def map_records(path: Path) -> tuple[dict[str, set[str]], set[str]]:
    if not path.is_file():
        raise RuntimeError(f"product linker map does not exist: {path}")

    symbols: dict[str, set[str]] = {}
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
        if not provider_fields:
            continue

        provider = " ".join(provider_fields).casefold()
        symbol = fields[1].casefold()
        symbols.setdefault(symbol, set()).add(provider)
        providers.add(provider)
    return symbols, providers


def provider_matches(providers: set[str], object_name: str) -> bool:
    object_name = object_name.casefold()
    return any(
        provider.endswith(f"({object_name})")
        or provider.endswith(f":{object_name}")
        for provider in providers
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exact-map", type=Path, required=True)
    parser.add_argument("--reference-map", type=Path, required=True)
    parser.add_argument("--virtual-map", type=Path, required=True)
    args = parser.parse_args()

    try:
        exact_symbols, exact_providers = map_records(args.exact_map.resolve())
        reference_symbols, reference_providers = map_records(
            args.reference_map.resolve()
        )
        virtual_symbols, virtual_providers = map_records(args.virtual_map.resolve())
    except (OSError, RuntimeError) as exc:
        raise SystemExit(str(exc)) from exc

    failures: list[str] = []
    for label, symbols, providers, expected, forbidden, required_symbols in (
        (
            "VOODKA",
            exact_symbols,
            exact_providers,
            EXACT_OBJECT,
            REFERENCE_OBJECT,
            (
                "vk_arena_get",
                "vk_arena_size",
                "vk_engine_memory_initialize_v1",
                "vk_engine_memory_shutdown_v1",
                "vk_engine_memory_allocate_v1",
                "vk_engine_memory_release_v1",
            ),
        ),
        (
            "VOODKA_REFERENCE",
            reference_symbols,
            reference_providers,
            REFERENCE_OBJECT,
            EXACT_OBJECT,
            (
                "vk_arena_get",
                "vk_arena_size",
                "vk_engine_memory_initialize_v1",
                "vk_engine_memory_shutdown_v1",
                "vk_engine_memory_allocate_v1",
            ),
        ),
        (
            "VIRTUAL",
            virtual_symbols,
            virtual_providers,
            REFERENCE_OBJECT,
            EXACT_OBJECT,
            (
                "vk_arena_get",
                "vk_engine_memory_initialize_v1",
                "vk_engine_memory_shutdown_v1",
                "vk_engine_memory_allocate_v1",
            ),
        ),
    ):
        if not provider_matches(providers, expected):
            failures.append(f"{label} does not link {expected}")
        if provider_matches(providers, forbidden):
            failures.append(f"{label} also links the other provider {forbidden}")
        for symbol in required_symbols:
            selected = symbols.get(symbol.casefold(), set())
            if not any(expected in provider for provider in selected):
                failures.append(f"{label} resolves {symbol} outside {expected}")

    virtual_text = "\n".join(virtual_providers)
    for forbidden in (
        "archive_reference.obj",
        "demo_compatibility_reference.obj",
        "voodka_demo_reference:",
    ):
        if forbidden in virtual_text:
            failures.append(f"VIRTUAL link map contains Demo provider {forbidden}")
    if not any("loader.obj" in provider for provider in virtual_providers):
        failures.append("VIRTUAL link map does not include the shared object loader")

    if failures:
        print("Engine.Memory provider selection audit failed:")
        for failure in failures:
            print(f"  {failure}")
        return 1

    print(
        "Engine.Memory selection passed: VOODKA uses the exact provider; "
        "VOODKA_REFERENCE and VIRTUAL use the C++ provider; VIRTUAL links the "
        "shared loader without Demo content."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
