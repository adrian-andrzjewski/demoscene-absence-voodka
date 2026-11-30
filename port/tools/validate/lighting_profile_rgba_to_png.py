"""Convert raw tightly packed RGBA8 frames from VOODKA --diag to PNG files."""

import argparse
import pathlib
import struct
import zlib


def _chunk(kind: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + kind
        + payload
        + struct.pack(">I", zlib.crc32(kind + payload) & 0xFFFFFFFF)
    )


def _write_png(path: pathlib.Path, pixels: bytes, width: int, height: int) -> None:
    stride = width * 4
    scanlines = b"".join(
        b"\x00" + pixels[row * stride:(row + 1) * stride]
        for row in range(height)
    )
    png = (
        b"\x89PNG\r\n\x1a\n"
        + _chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
        + _chunk(b"IDAT", zlib.compress(scanlines, 6))
        + _chunk(b"IEND", b"")
    )
    path.write_bytes(png)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input_raw", type=pathlib.Path)
    parser.add_argument("output_directory", type=pathlib.Path)
    parser.add_argument("width", type=int)
    parser.add_argument("height", type=int)
    args = parser.parse_args()

    if args.width <= 0 or args.height <= 0:
        parser.error("width and height must be positive")
    frame_bytes = args.width * args.height * 4
    data = args.input_raw.read_bytes()
    if len(data) == 0 or len(data) % frame_bytes != 0:
        parser.error(
            f"{args.input_raw} contains {len(data)} bytes; expected a nonempty "
            f"multiple of {frame_bytes} RGBA bytes"
        )

    args.output_directory.mkdir(parents=True, exist_ok=True)
    frame_count = len(data) // frame_bytes
    for frame_index in range(frame_count):
        begin = frame_index * frame_bytes
        output = args.output_directory / f"frame_{frame_index:02d}.png"
        _write_png(
            output,
            data[begin:begin + frame_bytes],
            args.width,
            args.height,
        )
        print(output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
