#!/usr/bin/env python3
"""Convert offline slippy-map PNG tiles to raw RGB565 .565 files.

Input layout:  <in>/{z}/{x}/{y}.png
Output layout: <out>/{z}/{x}/{y}.565

Each .565 file is 256x256 little-endian RGB565 pixels, 131072 bytes.
Copy the output folder to the SD card as /maps.
"""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path

try:
    from PIL import Image
except ImportError:
    sys.stderr.write("Install Pillow first: python3 -m pip install pillow\n")
    sys.exit(1)


def rgb565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def convert_png(src: Path, dst: Path) -> None:
    image = Image.open(src).convert("RGB")
    if image.size != (256, 256):
        image = image.resize((256, 256), Image.Resampling.BILINEAR)
    pixels = image.load()
    dst.parent.mkdir(parents=True, exist_ok=True)
    with dst.open("wb") as out:
        for y in range(256):
            for x in range(256):
                r, g, b = pixels[x, y]
                out.write(struct.pack("<H", rgb565(r, g, b)))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input_dir", type=Path)
    parser.add_argument("output_dir", type=Path)
    args = parser.parse_args()

    converted = 0
    for png in sorted(args.input_dir.rglob("*.png")):
        rel = png.relative_to(args.input_dir).with_suffix(".565")
        convert_png(png, args.output_dir / rel)
        converted += 1
    print(f"converted {converted} tiles")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
