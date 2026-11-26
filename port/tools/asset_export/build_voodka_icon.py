#!/usr/bin/env python3
"""Build the multi-resolution Windows icon from the canonical indexed sprite."""

from __future__ import annotations

import argparse
from collections import deque
from pathlib import Path

from PIL import Image, ImageFilter


ROOT = Path(__file__).resolve().parents[3]
DEFAULT_SOURCE = ROOT / "assets" / "2d" / "images" / "runtime" / "p5" / "archive-72-2world" / "frame-00.png"
DEFAULT_OUTPUT = ROOT / "port" / "platform" / "resources" / "voodka_app.ico"
ICON_SIZES = (16, 20, 24, 32, 40, 48, 64, 128, 256)
CANVAS_SIZE = 256
MAX_FILL = 0.72
SOURCE_EDGE_PADDING = 2
EDGE_SMOOTHING = 0.35


def make_icon_images(source_path: Path) -> dict[int, Image.Image]:
    with Image.open(source_path) as source:
        if source.mode != "P" or source.info.get("transparency") != 0:
            raise ValueError("The source must be the indexed VOODKA sprite with transparent palette index 0")
        source.load()
        rgba = source.convert("RGBA")

    alpha = rgba.getchannel("A")
    bounds = alpha.getbbox()
    if bounds is None:
        raise ValueError("The source sprite has no visible pixels")

    artwork = rgba.crop(bounds)
    padded = Image.new(
        "RGBA",
        (
            artwork.width + SOURCE_EDGE_PADDING * 2,
            artwork.height + SOURCE_EDGE_PADDING * 2,
        ),
        (0, 0, 0, 0),
    )
    padded.alpha_composite(artwork, (SOURCE_EDGE_PADDING, SOURCE_EDGE_PADDING))
    source_alpha = padded.getchannel("A")
    source_colors = list(padded.convert("RGB").get_flattened_data())
    alpha_values = list(source_alpha.get_flattened_data())
    filled_colors: list[tuple[int, int, int] | None] = [
        color if alpha else None
        for color, alpha in zip(source_colors, alpha_values, strict=True)
    ]
    frontier = deque(index for index, color in enumerate(filled_colors) if color is not None)
    artwork_width, artwork_height = padded.size
    while frontier:
        index = frontier.popleft()
        x, y = index % artwork_width, index // artwork_width
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                nx, ny = x + dx, y + dy
                if (dx == 0 and dy == 0) or not (
                    0 <= nx < artwork_width and 0 <= ny < artwork_height
                ):
                    continue
                neighbor = ny * artwork_width + nx
                if filled_colors[neighbor] is None:
                    filled_colors[neighbor] = filled_colors[index]
                    frontier.append(neighbor)
    color_layer = Image.new("RGB", padded.size)
    color_layer.putdata([color for color in filled_colors if color is not None])

    images: dict[int, Image.Image] = {}
    for size in ICON_SIZES:
        fill_pixels = round(size * MAX_FILL)
        scale = fill_pixels / max(artwork.size)
        content_width = max(1, round(artwork.width * scale))
        content_height = max(1, round(artwork.height * scale))
        edge_padding = max(1, round(SOURCE_EDGE_PADDING * scale))
        width = content_width + edge_padding * 2
        height = content_height + edge_padding * 2

        if scale >= 1.0:
            # Keep the source's metallic pixel values crisp at large sizes,
            # while independently antialiasing the transparent silhouette.
            resized_color = color_layer.resize(
                (width, height), Image.Resampling.NEAREST
            )
            smoothed_alpha = source_alpha.filter(
                ImageFilter.GaussianBlur(EDGE_SMOOTHING)
            )
            resized_alpha = smoothed_alpha.resize(
                (width, height), Image.Resampling.LANCZOS
            )
            resized = Image.merge("RGBA", (*resized_color.split(), resized_alpha))
        else:
            # Downsample RGB and alpha together in premultiplied-alpha mode to
            # retain detail without pulling hidden background colors outward.
            resized = artwork.convert("RGBa").resize(
                (width, height), Image.Resampling.LANCZOS
            ).convert("RGBA")

        canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        canvas.alpha_composite(
            resized,
            (
                (size - content_width) // 2 - edge_padding,
                (size - content_height) // 2 - edge_padding,
            ),
        )
        images[size] = canvas
    return images


def validate_icon(path: Path) -> None:
    with Image.open(path) as icon:
        available = icon.ico.sizes()
        expected = {(size, size) for size in ICON_SIZES}
        if available != expected:
            raise ValueError(f"ICO sizes {sorted(available)} do not match {sorted(expected)}")

        for size in ICON_SIZES:
            frame = icon.ico.getimage((size, size)).convert("RGBA")
            if frame.size != (size, size):
                raise ValueError(f"ICO frame {size}px has unexpected dimensions {frame.size}")
            alpha = frame.getchannel("A")
            if alpha.getextrema() != (0, 255):
                raise ValueError(f"ICO frame {size}px does not contain true transparency and opaque pixels")
            if alpha.getbbox() is None:
                raise ValueError(f"ICO frame {size}px is empty")


def build_icon(source: Path, output: Path) -> None:
    images = make_icon_images(source)
    output.parent.mkdir(parents=True, exist_ok=True)
    images[CANVAS_SIZE].save(
        output,
        format="ICO",
        sizes=[(size, size) for size in ICON_SIZES],
        append_images=[images[size] for size in ICON_SIZES if size != CANVAS_SIZE],
    )
    validate_icon(output)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT)
    args = parser.parse_args()

    build_icon(args.source, args.output)
    print(f"Wrote and verified {len(ICON_SIZES)} transparent icon sizes to {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
