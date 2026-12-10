#!/usr/bin/env python3
"""Rasterize the pinned Inter 4.1 typefaces into packed 4-bit alpha masks."""

import argparse
from hashlib import sha256
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


CODEPOINTS = (*range(0x20, 0x7f), *range(0xa0, 0x100), 0xfffd)
SIZES = ((14, 16, 20, 24, 28), (24, 28, 32, 40))
BIOS_SIZES = ((14, 16, 20), (24, 28))
SHA256 = (
    "40d692fce188e4471e2b3cba937be967878f631ad3ebbbdcd587687c7ebe0c82",
    "78a843fade9d4612a5567302fb595b56976eb5fcebf4fea5a5912d638bafcde3",
)


def rasterize(font, char):
    left, top, right, bottom = font.getbbox(char, anchor="ls")
    width, height = right - left, bottom - top
    advance = round(font.getlength(char))
    if not width or not height:
        return (0, 0, 0, 0, advance), b""
    img = Image.new("L", (width, height))
    ImageDraw.Draw(img).text((-left, -top), char, font=font, fill=255, anchor="ls")
    pixels = img.tobytes()
    mask = bytearray()
    for row in range(height):
        for col in range(0, width, 2):
            index = row * width + col
            lo = (pixels[index] + 8) // 17
            hi = (pixels[index + 1] + 8) // 17 if col + 1 < width else 0
            mask.append(lo | (hi << 4))
    return (width, height, left, top, advance), mask


def generate(paths, out):
    faces = []
    print("/* Generated from Inter 4.1, SIL OFL 1.1. */", file=out)
    for bold, sizes in enumerate(SIZES):
        for size in sizes:
            bios = size in BIOS_SIZES[bold]
            tag = f"font_{bold}_{size}"
            font = ImageFont.truetype(str(paths[bold]), size,
                                      layout_engine=ImageFont.Layout.BASIC)
            faces.append((bios, f"{{ {size}, {bold}, {font.getmetrics()[0]}, "
                               f"{tag}_glyphs, {tag}_mask }},"))
            mask = bytearray()
            if not bios:
                print("#ifndef PLATFORM_pcbios", file=out)
            print(f"static const struct gfx_glyph {tag}_glyphs[] = {{", file=out)
            for codepoint in CODEPOINTS:
                metrics, pixels = rasterize(font, chr(codepoint))
                fields = ", ".join(map(str, (len(mask), *metrics)))
                print(f"\t{{ {fields} }},", file=out)
                mask.extend(pixels)
            print(f"}};\nstatic const uint8_t {tag}_mask[] = {{", file=out)
            for offset in range(0, len(mask), 16):
                print("\t" + ", ".join(f"0x{x:02x}" for x in mask[offset:offset + 16]) + ",",
                      file=out)
            print("};", file=out)
            if not bios:
                print("#endif", file=out)
    print("static const struct gfx_font fonts[] = {", file=out)
    for bios, face in faces:
        if not bios:
            print("#ifndef PLATFORM_pcbios", file=out)
        print("\t" + face, file=out)
        if not bios:
            print("#endif", file=out)
    print("};", file=out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("regular", type=Path)
    parser.add_argument("semibold", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    paths = (args.regular, args.semibold)
    for path, expected in zip(paths, SHA256):
        if sha256(path.read_bytes()).hexdigest() != expected:
            parser.error(f"{path} does not match Inter 4.1")
    with args.output.open("w", encoding="ascii", newline="\n") as out:
        generate(paths, out)


if __name__ == "__main__":
    main()
