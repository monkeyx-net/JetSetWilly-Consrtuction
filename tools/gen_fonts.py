#!/usr/bin/env python3
"""Turn Jet Set Willy's two bitmap fonts into fonts the game loads with SDL_ttf.

  gfx/fonts/JetSetWilly-Small.ttf   proportional, 8 pixels tall (room names, loader)
  gfx/fonts/JetSetWilly-Large.ttf   fixed 8x16 (status bar, title ticker, game over)

The bitmaps are read from src-reference/video.c by compiling a probe that #includes it.
Each set pixel becomes a square in the outline, on a grid of PIXEL units, so at a size of
one pixel per grid square (CELL_HEIGHT points) the glyphs render exactly as the bitmaps.
The characters are ' ' to '~', and byte 0x7f, the copyright sign, as U+00A9.

The files are OpenType with TrueType outlines and can be restyled in a font editor; the
game checks that each glyph still fits its cell. Needs gcc. Standard library only.
"""

import json
import os
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src-reference")
OUT = os.path.join(ROOT, "gfx", "fonts")

UPM = 1024          # units per em
CHARS = list(range(0x20, 0x7f)) + [0x7f]


def codepoint(ch):
    return 0xa9 if ch == 0x7f else ch


PROBE = r'''
#include "video.c"
#include <stdio.h>
int main(void) {
    int i, j;
    printf("{\"small\":[");
    for (i = 0; i < 128; i++) {
        printf("%s[", i ? "," : "");
        for (j = 0; j < 10; j++) printf("%s%d", j ? "," : "", charSet[i][j]);
        printf("]");
    }
    printf("],\"large\":[");
    for (i = 0; i < 96; i++) {
        printf("%s[", i ? "," : "");
        for (j = 0; j < 8; j++) printf("%s%d", j ? "," : "", charSetLarge[i][j]);
        printf("]");
    }
    printf("]}\n");
    return 0;
}
'''


def read_fonts():
    with tempfile.TemporaryDirectory() as tmp:
        c, exe = os.path.join(tmp, "probe_fonts.c"), os.path.join(tmp, "probe_fonts")
        with open(c, "w") as f:
            f.write(PROBE)
        subprocess.run(["gcc", "-w", "-I", SRC, c, "-o", exe, "-no-pie",
                        "-Wl,--unresolved-symbols=ignore-all"], check=True)
        return json.loads(subprocess.run([exe], check=True, capture_output=True, text=True).stdout)


def small_glyphs(table):
    """charSet: width, then one byte per column, bit 0 = top row."""
    glyphs = {}
    for ch in CHARS:
        width, cols = table[ch][0], table[ch][1:]
        rows = [[(cols[c] >> r) & 1 for c in range(width)] for r in range(8)]
        glyphs[ch] = (width, rows)
    return glyphs


def large_glyphs(table):
    """charSetLarge: 8 columns of 16 bits, bit 0 = top row, from ' '."""
    glyphs = {}
    for ch in CHARS:
        cols = table[ch - 0x20]
        rows = [[(cols[c] >> r) & 1 for c in range(8)] for r in range(16)]
        glyphs[ch] = (8, rows)
    return glyphs


# ---------------------------------------------------------------------------
# TrueType writer
# ---------------------------------------------------------------------------

def glyph_data(rows, height, pixel):
    """A simple glyph of one rectangle per horizontal run of set pixels, clockwise,
    with the bottom of the cell on the baseline. Returns (bytes, bbox, points, contours)."""
    rects = []
    for r, row in enumerate(rows):
        c = 0
        while c < len(row):
            if row[c]:
                start = c
                while c < len(row) and row[c]:
                    c += 1
                top, bottom = (height - r) * pixel, (height - r - 1) * pixel
                rects.append([(start * pixel, bottom), (start * pixel, top),
                              (c * pixel, top), (c * pixel, bottom)])
            else:
                c += 1
    if not rects:
        return b"", (0, 0, 0, 0), 0, 0

    points = [p for rect in rects for p in rect]
    xs, ys = [p[0] for p in points], [p[1] for p in points]
    bbox = (min(xs), min(ys), max(xs), max(ys))
    data = struct.pack(">hhhhh", len(rects), *bbox)
    data += b"".join(struct.pack(">H", 4 * i + 3) for i in range(len(rects)))
    data += struct.pack(">H", 0)                     # no instructions
    data += bytes([1] * len(points))                 # all points on the curve
    px = py = 0
    xd, yd = b"", b""
    for x, y in points:
        xd += struct.pack(">h", x - px)
        yd += struct.pack(">h", y - py)
        px, py = x, y
    data += xd + yd
    if len(data) % 4:
        data += b"\0" * (4 - len(data) % 4)
    return data, bbox, len(points), len(rects)


def checksum(data):
    data += b"\0" * (-len(data) % 4)
    return sum(struct.unpack(">%dI" % (len(data) // 4), data)) & 0xffffffff


def name_table(family):
    names = {1: family, 2: "Regular", 3: family + " Regular", 4: family + " Regular",
             5: "Version 1.0", 6: family.replace(" ", "") + "-Regular"}
    strings, records, offset = b"", b"", 0
    for name_id, text in names.items():
        s = text.encode("utf-16-be")
        records += struct.pack(">HHHHHH", 3, 1, 0x409, name_id, len(s), offset)
        strings += s
        offset += len(s)
    return struct.pack(">HHH", 0, len(names), 6 + 12 * len(names)) + records + strings


def cmap_table(chars):
    """Format 4, one segment per character, glyph i + 1 for chars[i]."""
    segs = [(codepoint(ch), (i + 1 - codepoint(ch)) & 0xffff) for i, ch in enumerate(chars)]
    segs.sort()
    segs.append((0xffff, 1))
    n = len(segs)
    search = 2 ** (n.bit_length() - 1) * 2
    sub = struct.pack(">HHHHHHH", 4, 16 + 8 * n, 0, 2 * n, search, search.bit_length() - 2, 2 * n - search)
    sub += b"".join(struct.pack(">H", c) for c, _ in segs) + struct.pack(">H", 0)
    sub += b"".join(struct.pack(">H", c) for c, _ in segs)
    sub += b"".join(struct.pack(">H", d) for _, d in segs)
    sub += b"\0\0" * n
    return struct.pack(">HHHHI", 0, 1, 3, 1, 12) + sub


def write_font(path, family, glyphs, height):
    pixel = UPM // height
    chars = CHARS
    # glyph 0 is .notdef: empty, advance of a space
    entries = [(glyphs[0x20][0], [[]])] + [glyphs[ch] for ch in chars]

    glyf, loca, hmtx = b"", [0], b""
    max_points = max_contours = 0
    xmin = ymin = xmax = ymax = 0
    adv_max = 0
    for width, rows in entries:
        data, bbox, npts, ncont = glyph_data(rows, height, pixel)
        glyf += data
        loca.append(len(glyf))
        advance = width * pixel
        hmtx += struct.pack(">Hh", advance, bbox[0])
        max_points, max_contours = max(max_points, npts), max(max_contours, ncont)
        adv_max = max(adv_max, advance)
        if data:
            xmin, ymin = min(xmin, bbox[0]), min(ymin, bbox[1])
            xmax, ymax = max(xmax, bbox[2]), max(ymax, bbox[3])
    num = len(entries)
    ascent = height * pixel

    tables = {
        b"head": struct.pack(">IIIIHHqqhhhhHHhhh", 0x00010000, 0x00010000, 0, 0x5f0f3cf5, 0x000b, UPM,
                             0, 0, xmin, ymin, xmax, ymax, 0, height, 2, 1, 0),
        b"hhea": struct.pack(">IhhhHhhhhhhhhhhhH", 0x00010000, ascent, 0, 0, adv_max, 0, 0, xmax,
                             1, 0, 0, 0, 0, 0, 0, 0, num),
        b"maxp": struct.pack(">IHHHHHHHHHHHHHH", 0x00010000, num, max_points, max_contours,
                             0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0),
        b"OS/2": struct.pack(">HhHHHhhhhhhhhhhh10sIIII4sHHHhhhHHIIhhHHH",
                             4, adv_max, 400, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, b"\0" * 10,
                             1, 0, 0, 0, b"JSW ", 0x40, 0x20, 0xa9, ascent, 0, 0, ascent, 0,
                             1, 0, 0, 0, 0x20, 0x20, 1),
        b"hmtx": hmtx,
        b"cmap": cmap_table(chars),
        b"loca": b"".join(struct.pack(">I", o) for o in loca),
        b"glyf": glyf,
        b"name": name_table(family),
        b"post": struct.pack(">IIhhIIIII", 0x00030000, 0, -pixel, pixel, 0, 0, 0, 0, 0),
    }

    tags = sorted(tables)
    n = len(tags)
    search = 2 ** (n.bit_length() - 1) * 16
    head = struct.pack(">IHHHH", 0x00010000, n, search, search.bit_length() - 5, n * 16 - search)
    offset = 12 + 16 * n
    directory, body = b"", b""
    for tag in tags:
        data = tables[tag]
        directory += struct.pack(">4sIII", tag, checksum(data), offset, len(data))
        padded = data + b"\0" * (-len(data) % 4)
        body += padded
        offset += len(padded)
    font = bytearray(head + directory + body)

    # head.checkSumAdjustment makes the whole file sum to 0xB1B0AFBA
    head_offset = 12 + 16 * n + sum(len(tables[t]) + (-len(tables[t]) % 4) for t in tags[:tags.index(b"head")])
    struct.pack_into(">I", font, head_offset + 8, (0xb1b0afba - checksum(bytes(font))) & 0xffffffff)

    with open(path, "wb") as f:
        f.write(font)
    print(f"wrote {os.path.relpath(path, ROOT)}  ({num} glyphs, {height} pixels tall: open at size {height})")


def main():
    fonts = read_fonts()
    os.makedirs(OUT, exist_ok=True)
    write_font(os.path.join(OUT, "JetSetWilly-Small.ttf"), "Jet Set Willy Small", small_glyphs(fonts["small"]), 8)
    write_font(os.path.join(OUT, "JetSetWilly-Large.ttf"), "Jet Set Willy Large", large_glyphs(fonts["large"]), 16)


if __name__ == "__main__":
    sys.exit(main())
