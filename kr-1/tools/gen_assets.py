#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Generate the KR-1 module's RGB565 picture headers.

    python3 kr-1/tools/gen_assets.py        # or ./scripts/gen-assets.sh

The module has no PNG/SVG decoder. This is an offline tool, not part of the
build: the generated headers are committed and the build compiles them as-is
(no Pillow needed). Run it when the art changes; it rasterizes the kr79 KR
logo and the two swing-note PNGs and writes kr_logo.h / kr_notes.h as RGB565
C data. Only Pillow is required.

The logo SVG uses only M/L/H/V/Z absolute path commands, so it is rasterized
here without a general SVG library. The note bitmaps are already rasterized
from Noto Music; the font itself is not shipped.
"""
from __future__ import annotations

import argparse
import re
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

HERE = Path(__file__).resolve().parent
MODULE = HERE.parent
ASSETS = MODULE / "assets"

SS = 4                                      # supersample the logo, then shrink


def rgb565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def parse_svg(path: Path):
    text = path.read_text()
    vb = re.search(r'viewBox="([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)"', text)
    d = re.search(r'\bd="([^"]+)"', text)
    fill = re.search(r'\bfill="#([0-9a-fA-F]{6})"', text)
    if not vb or not d:
        raise SystemExit(f"{path}: expected a viewBox and one path")
    vx, vy, vw, vh = (float(x) for x in vb.groups())
    color = tuple(int(fill.group(1)[i:i + 2], 16) for i in (0, 2, 4)) if fill else (255, 255, 255)
    return (vx, vy, vw, vh), d.group(1), color


def svg_subpaths(d: str):
    """M/L/H/V/Z (absolute and relative); enough for the KR logo path."""
    tokens = re.findall(r"[MmLlVvHhCcZz]|-?\d*\.?\d+(?:[eE][-+]?\d+)?", d)
    subpaths: list[list[tuple[float, float]]] = []
    cur: list[tuple[float, float]] = []
    x = y = 0.0
    cmd = ""
    i = 0

    def num() -> float:
        nonlocal i
        v = float(tokens[i])
        i += 1
        return v

    while i < len(tokens):
        t = tokens[i]
        if t.isalpha():
            cmd = t
            i += 1
            if cmd in "Zz":
                if cur:
                    cur.append(cur[0])
                    subpaths.append(cur)
                    cur = []
                continue
        if cmd in "Mm":
            nx, ny = num(), num()
            if cmd == "m":
                nx, ny = x + nx, y + ny
            x, y = nx, ny
            if cur:
                subpaths.append(cur)
            cur = [(x, y)]
            cmd = "L" if cmd == "M" else "l"
        elif cmd in "Ll":
            nx, ny = num(), num()
            if cmd == "l":
                nx, ny = x + nx, y + ny
            x, y = nx, ny
            cur.append((x, y))
        elif cmd in "Hh":
            nx = num()
            x = x + nx if cmd == "h" else nx
            cur.append((x, y))
        elif cmd in "Vv":
            ny = num()
            y = y + ny if cmd == "v" else ny
            cur.append((x, y))
        elif cmd in "Cc":
            x1, y1, x2, y2, nx, ny = (num() for _ in range(6))
            if cmd == "c":
                x1, y1, x2, y2, nx, ny = x + x1, y + y1, x + x2, y + y2, x + nx, y + ny
            x0, y0 = x, y
            for step in range(1, 13):
                t = step / 12.0
                u = 1.0 - t
                px = u * u * u * x0 + 3.0 * u * u * t * x1 + 3.0 * u * t * t * x2 + t * t * t * nx
                py = u * u * u * y0 + 3.0 * u * u * t * y1 + 3.0 * u * t * t * y2 + t * t * t * ny
                cur.append((px, py))
            x, y = nx, ny
        else:
            raise SystemExit(f"unsupported SVG path command {cmd!r}")
    if cur:
        subpaths.append(cur)
    return subpaths


def render_logo(path: Path, out_h: int, background: tuple[int, int, int]) -> Image.Image:
    (vx, vy, vw, vh), d, color = parse_svg(path)
    out_w = max(1, round(vw * out_h / vh))
    scale = out_h * SS / vh
    size = (round(vw * scale), round(vh * scale))
    mask = Image.new("1", size, 0)
    for pts in svg_subpaths(d):
        xy = [((px - vx) * scale, (py - vy) * scale) for px, py in pts]
        if len(xy) < 3:
            continue
        part = Image.new("1", size, 0)
        ImageDraw.Draw(part).polygon(xy, fill=1)
        mask = ImageChops.logical_xor(mask, part)
    mask = mask.convert("L").resize((out_w, out_h), Image.LANCZOS)
    im = Image.new("RGB", (out_w, out_h), background)
    im.paste(color, (0, 0), mask)
    return im


def load_note(path: Path, out_h: int, background: tuple[int, int, int]) -> Image.Image:
    src = Image.open(path).convert("RGBA")
    out_w = max(1, round(src.width * out_h / src.height))
    src = src.resize((out_w, out_h), Image.LANCZOS)
    bg = Image.new("RGB", src.size, background)
    bg.paste(src, (0, 0), src)
    return bg


def c_array(name: str, im: Image.Image) -> str:
    data = im.get_flattened_data() if hasattr(im, "get_flattened_data") else im.getdata()
    # blit() sends the array's bytes as the panel takes them (high byte
    # first), so store each pixel byte-swapped for the little-endian target.
    px = [rgb565(r, g, b) for r, g, b in data]
    px = [((p >> 8) | ((p & 0xFF) << 8)) for p in px]
    lines = []
    for i in range(0, len(px), 12):
        lines.append("    " + ", ".join(f"0x{v:04x}u" for v in px[i:i + 12]) + ",")
    return (f"static const uint16_t {name}[{len(px)}] = {{\n" + "\n".join(lines) + "\n};\n")


def write_header(path: Path, what: str, images: list[tuple[str, str, Image.Image]]):
    text = (f"/* Generated by kr-1/tools/gen_assets.py: {what}.\n"
            " * RGB565, high byte first, as hb_host_t.blit() takes it. Do not edit. */\n"
            "#pragma once\n\n#include <stdint.h>\n\n")
    for prefix, name, im in images:
        text += f"#define {prefix}_W {im.width}u\n#define {prefix}_H {im.height}u\n"
        text += c_array(name, im)
        text += "\n"
    path.write_text(text)
    print(f"{path}: " + ", ".join(f"{name} {im.width}x{im.height}" for _, name, im in images))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--logo", type=Path, default=ASSETS / "kr.svg")
    ap.add_argument("--straight", type=Path, default=ASSETS / "note-straight.png")
    ap.add_argument("--swung", type=Path, default=ASSETS / "note-swung.png")
    ap.add_argument("--logo-height", type=int, default=58)
    ap.add_argument("--note-height", type=int, default=20)
    ap.add_argument("--out", type=Path, default=MODULE)
    a = ap.parse_args()

    black = (0, 0, 0)
    panel = (54, 55, 47)                # HB_RGB(54, 55, 47), the KR-1 screen face
    logo = render_logo(a.logo, a.logo_height, panel)
    straight = load_note(a.straight, a.note_height, panel)
    swung = load_note(a.swung, a.note_height, panel)

    write_header(a.out / "kr_logo.h", "KR logo", [("KR_LOGO", "kr_logo", logo)])
    write_header(a.out / "kr_notes.h", "swing-note symbols",
                 [("KR_NOTE_STRAIGHT", "kr_note_straight", straight),
                  ("KR_NOTE_SWUNG", "kr_note_swung", swung)])


if __name__ == "__main__":
    main()
