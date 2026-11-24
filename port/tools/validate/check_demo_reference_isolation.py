#!/usr/bin/env python3
"""Verify exact and reference renderer/audio ownership in MSVC link maps."""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path


MAP_ADDRESS_RE = re.compile(r"^[0-9A-Fa-f]+:[0-9A-Fa-f]+$")
REFERENCE_ARCHIVE = "voodka_demo_reference:"
LIBXMP_ARCHIVE = "libxmp-static:"
EXACT_FORBIDDEN_OBJECTS = frozenset(
    {
        "aa_post_filter.obj",
        "audio.obj",
        "d3d11_present.obj",
        "enhanced_geometry_math.obj",
        "enhanced_renderer.obj",
        "enhanced_renderer_avx2.obj",
        "projected_scene_profile.obj",
        "render_resource_adapter.obj",
        "scene_indexed_compatibility_profile.obj",
        "scene_mesh_plan.obj",
        "scene_pass_plan.obj",
    }
)
REFERENCE_REQUIRED_PROVIDERS = frozenset(
    {
        "voodka_demo_reference:enhanced_renderer.obj",
        "voodka_demo_reference:audio.obj",
        "libxmp-static:control.obj",
    }
)


def map_providers(path: Path) -> set[str]:
    if not path.is_file():
        raise RuntimeError(f"product linker map does not exist: {path}")

    providers: set[str] = set()
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        fields = line.split()
        if len(fields) < 4 or not MAP_ADDRESS_RE.fullmatch(fields[0]):
            continue

        provider_fields = fields[3:]
        while provider_fields and provider_fields[0] in {"f", "i"}:
            provider_fields = provider_fields[1:]
        if provider_fields:
            providers.add(" ".join(provider_fields).casefold())
    return providers


def object_basename(provider: str) -> str:
    return provider.rsplit(":", 1)[-1]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exact-map", type=Path, required=True)
    parser.add_argument("--reference-map", type=Path, required=True)
    args = parser.parse_args()

    try:
        exact = map_providers(args.exact_map.resolve())
        reference = map_providers(args.reference_map.resolve())
    except (OSError, RuntimeError) as exc:
        raise SystemExit(str(exc)) from exc

    failures: list[str] = []
    exact_basenames = {object_basename(provider) for provider in exact}
    leaked = sorted(exact_basenames & EXACT_FORBIDDEN_OBJECTS)
    if leaked:
        failures.append(
            "VOODKA exact link map contains reference renderer/audio object(s): "
            + ", ".join(leaked)
        )
    if any(provider.startswith(REFERENCE_ARCHIVE) for provider in exact):
        failures.append("VOODKA exact link map contains Demo.Reference archive objects")
    if any(provider.startswith(LIBXMP_ARCHIVE) for provider in exact):
        failures.append("VOODKA exact link map contains libxmp playback objects")
    if "enhanced_renderer_stub.obj" not in exact_basenames:
        failures.append(
            "VOODKA exact link map does not select the Demo compatibility renderer stub"
        )

    reference_basenames = {object_basename(provider) for provider in reference}
    if "enhanced_renderer_stub.obj" in reference_basenames:
        failures.append(
            "VOODKA_REFERENCE link map selects the exact product's renderer stub"
        )

    missing = sorted(REFERENCE_REQUIRED_PROVIDERS - reference)
    if missing:
        failures.append(
            "VOODKA_REFERENCE link map is missing expected renderer/audio providers: "
            + ", ".join(missing)
        )

    if failures:
        print("Demo exact/reference isolation audit failed:")
        for failure in failures:
            print(f"  {failure}")
        return 1

    print(
        "Demo exact/reference isolation audit passed: VOODKA selects the Demo-owned "
        "renderer stub without reference renderer/audio or libxmp providers; "
        "VOODKA_REFERENCE selects its enhanced renderer, audio adapter, and libxmp "
        "without the exact stub."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
