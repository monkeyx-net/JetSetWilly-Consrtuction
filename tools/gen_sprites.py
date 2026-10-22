#!/usr/bin/env python3
"""Generate the hi-res sprite sheets in gfx/sprites/ from the bitmaps in levels.json.

Every sheet is a white-on-transparent mask, drawn 2x (each low-res pixel becomes 2x2), so
the game looks as it always has until the sheets are redrawn by hand. The game tints the
set pixels with the colour from levels.json (tiles: set pixels ink, clear pixels paper).

  willy.png    512x32     16 frames of 32x32: Willy 0-7, the Nightmare Room pig 8-15
  npcs.png     256x(n*32) one row per levels.json sprite, 8 frames of 32x32
  tiles.png    160x960    one row per room, 10 tile slots of 16x16
  arrow.png    32x6       the arrow, 16x6, for speed (direction) 0 then 1

Collisions still use the low-res bitmaps in levels.json; these sheets only change the look.
"""

import json
import os
import struct
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'gfx', 'sprites')

TILE = 16   # hi-res tile cell: an 8x8 low-res tile drawn 2x
CELL = 32   # hi-res sprite cell: a 16x16 low-res sprite drawn 2x

WHITE = (255, 255, 255, 255)
CLEAR = (0, 0, 0, 0)


def _chunk(tag, data):
    c = tag + data
    return struct.pack('>I', len(data)) + c + struct.pack('>I', zlib.crc32(c) & 0xffffffff)


def write_png(path, width, height, pixels):
    """pixels: flat list of (r,g,b,a) tuples, row-major."""
    raw = bytearray()
    for y in range(height):
        raw.append(0)  # filter = None
        for x in range(width):
            raw.extend(pixels[y * width + x])
    png = b'\x89PNG\r\n\x1a\n'
    png += _chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0))
    png += _chunk(b'IDAT', zlib.compress(bytes(raw), 9))
    png += _chunk(b'IEND', b'')
    with open(path, 'wb') as f:
        f.write(png)
    print(f'wrote {os.path.relpath(path, ROOT)}  ({width}x{height})')


class Sheet:
    def __init__(self, width, height):
        self.w, self.h = width, height
        self.px = [CLEAR] * (width * height)

    def plot2x(self, x, y):
        """Sets the 2x2 block for low-res pixel (x, y) of the sheet."""
        for dy in (0, 1):
            for dx in (0, 1):
                self.px[(y * 2 + dy) * self.w + x * 2 + dx] = WHITE

    def bitmap(self, ox, oy, rows, bits):
        """Draws rows of `bits`-wide bitmaps (MSB = leftmost) at low-res (ox, oy)."""
        for r, word in enumerate(rows):
            for c in range(bits):
                if (word >> (bits - 1 - c)) & 1:
                    self.plot2x(ox + c, oy + r)

    def save(self, name):
        write_png(os.path.join(OUT, name), self.w, self.h, self.px)


def main():
    with open(os.path.join(ROOT, 'levels.json')) as f:
        data = json.load(f)
    os.makedirs(OUT, exist_ok=True)

    willy = data['willy_sprite']
    s = Sheet(len(willy) * CELL, CELL)
    for i, frame in enumerate(willy):
        s.bitmap(i * 16, 0, frame, 16)
    s.save('willy.png')

    sprites = data['sprites']
    s = Sheet(8 * CELL, len(sprites) * CELL)
    for i, frames in enumerate(sprites):
        for j, frame in enumerate(frames):
            s.bitmap(j * 16, i * 16, frame, 16)
    s.save('npcs.png')

    rooms = data['rooms']
    s = Sheet(10 * TILE, len(rooms) * TILE)
    for i, room in enumerate(rooms):
        for j, gfx in enumerate(room['gfx']):
            s.bitmap(j * 8, i * 8, gfx, 8)
    s.save('tiles.png')

    # video_draw_arrow: a shaft of 8 pixels on the middle row, and a pixel above and below
    # it at columns d and d + 6, where d is the arrow's speed (its direction).
    s = Sheet(2 * TILE, 6)
    for d in (0, 1):
        s.bitmap(d * 8, 0, [0x82 >> d, 0xff, 0x82 >> d], 8)
    s.save('arrow.png')


if __name__ == '__main__':
    main()
