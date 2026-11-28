#!/usr/bin/env python3
"""Verify exact and reference renderer/audio ownership in MSVC link maps."""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path


MAP_ADDRESS_RE = re.compile(r"^[0-9A-Fa-f]+:[0-9A-Fa-f]+$")
REFERENCE_ARCHIVE = "voodka_demo_reference:"
ENGINE_PCM_STREAM_PROVIDER = (
    "voodka_engine_audio_stream_win32:audio_pcm_stream.obj"
)
ENGINE_TIMER_PROVIDER = "voodka_engine_win32:engine_timer_win32.obj"
EXACT_FORBIDDEN_OBJECTS = frozenset(
    {
        "aa_post_filter.obj",
        "d3d11_present.obj",
        "d3d11_presenter_coordinator.obj",
        "enhanced_renderer.obj",
        "enhanced_renderer_avx2.obj",
        "geometry_pipeline.obj",
        "projected_scene_profile.obj",
        "render_resource_adapter.obj",
        "scene_geometry_policy.obj",
        "scene_indexed_compatibility_profile.obj",
        "scene_mesh_plan.obj",
        "scene_pass_plan.obj",
    }
)
REFERENCE_REQUIRED_PROVIDERS = frozenset(
    {
        "voodka_demo_reference:enhanced_renderer.obj",
        "voodka_engine_render_geometry:geometry_pipeline.obj",
        "voodka_engine_d3d11_presenter_win32:engine_d3d11_presenter.obj",
        "voodka_demo_reference:audio_native.obj",
    }
)
ENGINE_PCM_FORBIDDEN_IMPORTS = ("xmp_", "vk_", "demostart32", "getmodpos")
ENGINE_PLATFORM_SETTINGS_IMPORTS = frozenset(
    {
        "vk_engine_win32_audio_endpoint_id_v1",
        "vk_engine_win32_selected_adapter_v1",
        "vk_engine_win32_presentation_filter_v1",
        "vk_engine_win32_presentation_viewport_v1",
    }
)
ENGINE_SYMBOL_RE = re.compile(
    r"(?:__imp_|_imp_)?_?(?:vk_[A-Za-z0-9_]+|xmp_[A-Za-z0-9_]+|DemoStart32|GetModPos)",
    re.IGNORECASE,
)


def is_forbidden_engine_import(name: str) -> bool:
    normalized = name.casefold()
    for prefix in ("__imp_", "_imp_"):
        if normalized.startswith(prefix):
            normalized = normalized[len(prefix):]
    while normalized.startswith("_"):
        normalized = normalized[1:]
    if normalized in ENGINE_PLATFORM_SETTINGS_IMPORTS:
        return False
    return any(fragment in normalized for fragment in ENGINE_PCM_FORBIDDEN_IMPORTS)


def forbidden_engine_imports(symbols: str) -> list[str]:
    return sorted(
        {
            name for name in ENGINE_SYMBOL_RE.findall(symbols)
            if is_forbidden_engine_import(name)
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


def archive_symbols(dumpbin: Path, archive: Path) -> str:
    result = subprocess.run(
        [str(dumpbin), "/symbols", str(archive)],
        check=False,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if result.returncode != 0:
        raise RuntimeError(
            f"dumpbin /symbols failed ({result.returncode}): {result.stderr.strip()}"
        )
    return result.stdout


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exact-map", type=Path, required=True)
    parser.add_argument("--reference-map", type=Path, required=True)
    parser.add_argument("--dumpbin", type=Path, required=True)
    parser.add_argument("--engine-pcm-stream-archive", type=Path, required=True)
    parser.add_argument("--engine-d3d11-presenter-archive", type=Path, required=True)
    args = parser.parse_args()

    try:
        exact = map_providers(args.exact_map.resolve())
        reference = map_providers(args.reference_map.resolve())
        pcm_stream_symbols = archive_symbols(
            args.dumpbin.resolve(), args.engine_pcm_stream_archive.resolve()
        )
        d3d11_presenter_symbols = archive_symbols(
            args.dumpbin.resolve(), args.engine_d3d11_presenter_archive.resolve()
        )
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
    if any("libxmp" in provider or "xmp_static" in provider
           for provider in exact):
        failures.append("VOODKA exact link map contains tracker dependency objects")
    if any(provider.startswith("voodka_engine_audio_stream_win32:")
           for provider in exact):
        failures.append("VOODKA exact link map contains the C++ Engine PCM stream")
    if any(provider.startswith("voodka_engine_d3d11_presenter_win32:")
           for provider in exact):
        failures.append(
            "VOODKA exact link map contains the C++ Engine D3D11 presenter"
        )
    if "enhanced_renderer_stub.obj" not in exact_basenames:
        failures.append(
            "VOODKA exact link map does not select the Demo compatibility renderer stub"
        )
    if ENGINE_TIMER_PROVIDER not in exact:
        failures.append(
            "VOODKA exact link map is missing the shared Engine timer provider"
        )
    if ENGINE_TIMER_PROVIDER not in reference:
        failures.append(
            "VOODKA_REFERENCE link map is missing the shared Engine timer provider"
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
    if any(provider.startswith(ENGINE_PCM_STREAM_PROVIDER.rsplit(":", 1)[0] + ":")
           for provider in reference):
        failures.append(
            "VOODKA_REFERENCE unexpectedly links the unused C++ Engine PCM stream"
        )

    forbidden_pcm_imports = forbidden_engine_imports(pcm_stream_symbols)
    for name in forbidden_pcm_imports:
        failures.append(f"Engine PCM stream archive references Demo/libxmp symbol {name}")

    forbidden_presenter_imports = forbidden_engine_imports(
        d3d11_presenter_symbols
    )
    for name in forbidden_presenter_imports:
        failures.append(
            f"Engine D3D11 presenter archive references Demo/libxmp symbol {name}"
        )

    if failures:
        print("Demo exact/reference isolation audit failed:")
        for failure in failures:
            print(f"  {failure}")
        return 1

    print(
        "Demo exact/reference isolation audit passed: VOODKA selects the Demo-owned "
        "renderer stub without reference providers; VOODKA_REFERENCE selects its "
        "enhanced renderer and Demo.Reference native tracker adapter without the "
        "exact stub or unused C++ PCM stream. The independent Engine stream and "
        "presenter archives have no Demo tracker imports."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
