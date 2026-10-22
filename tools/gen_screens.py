#!/usr/bin/env python3
"""Generate the hi-res pictures of the title and game-over screens in gfx/sprites/.

  title.png        512x256  the title picture, in the game's palette colours: the game
                            recolours it by palette index for the title's colour cycling
  title_logo.png   512x256  mask of the logo cells, drawn in the logo's flashing colour
  gameover.png     96x32    the plinth, the boot and Willy, white on clear: the game tints them

Read from src-reference/ by compiling probes that #include the original title.c and
gameover.c: the title picture is captured as the original drew it. Each low-res pixel is
drawn 2x2, so the screens look as before until the pictures are redrawn by hand.
Needs gcc. Standard library only.
"""

import json
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_sprites import Sheet, OUT, ROOT  # noqa: E402

SRC = os.path.join(ROOT, "src-reference")

TITLE_PROBE = r'''
#include "title.c"
#include <stdio.h>
EVENT Action, Responder, Ticker, Drawer;
int gameInput, videoFlash;
static unsigned char screen[WIDTH * HEIGHT];
void DoNothing(void) {}
void System_SetPixel(int point, int index) { screen[point] = (unsigned char)index; }
void System_Border(int index) { (void)index; }
void Audio_Music(int music, int playing) { (void)music; (void)playing; }
extern const struct { unsigned char r, g, b, padding; } videoColour[16];   // COLOUR in misc.h
int main(void) {
    int i;
    DoTitleInit();
    printf("{\"palette\":[");
    for (i = 0; i < 16; i++) printf("%s[%d,%d,%d]", i ? "," : "", videoColour[i].r, videoColour[i].g, videoColour[i].b);
    printf("],\"picture\":[");
    for (i = 0; i < WIDTH * 128; i++) printf("%s%d", i ? "," : "", screen[i]);
    printf("],\"logo\":[");
    for (i = 0; i < 100; i++) printf("%s%d", i ? "," : "", titleJSW[i]);
    printf("]}\n");
    return 0;
}
'''

GAMEOVER_PROBE = r'''
#include "gameover.c"
#include <stdio.h>
static void rows(const u16 *r) { int i; printf("["); for (i = 0; i < 16; i++) printf("%s%d", i ? "," : "", r[i]); printf("]"); }
int main(void) {
    printf("{\"plinth\":"); rows(plinthSprite);
    printf(",\"boot\":"); rows(bootSprite);
    printf(",\"willy\":"); rows(minerSprite);
    printf("}\n");
    return 0;
}
'''


def run_probe(name, source, extra, tmp):
    c, exe = os.path.join(tmp, f"probe_{name}.c"), os.path.join(tmp, f"probe_{name}")
    with open(c, "w") as f:
        f.write(source)
    subprocess.run(["gcc", "-w", "-I", SRC, c] + [os.path.join(SRC, x) for x in extra] +
                   ["-o", exe, "-no-pie", "-Wl,--unresolved-symbols=ignore-all"], check=True)
    return json.loads(subprocess.run([exe], check=True, capture_output=True, text=True).stdout)


def main():
    with tempfile.TemporaryDirectory() as tmp:
        title = run_probe("title", TITLE_PROBE, ["video.c", "misc.c"], tmp)
        gameover = run_probe("gameover", GAMEOVER_PROBE, [], tmp)
    os.makedirs(OUT, exist_ok=True)

    palette = [tuple(c) + (255,) for c in title["palette"]]
    picture = Sheet(512, 256)
    for i, index in enumerate(title["picture"]):
        x, y = i % 256, i // 256
        for dy in (0, 1):
            for dx in (0, 1):
                picture.px[(y * 2 + dy) * 512 + x * 2 + dx] = palette[index]
    picture.save("title.png")

    logo = Sheet(512, 256)
    for cell in title["logo"]:
        logo.bitmap((cell % 32) * 8, (cell // 32) * 8, [0xff] * 8, 8)
    logo.save("title_logo.png")

    s = Sheet(96, 32)
    for i, name in enumerate(("plinth", "boot", "willy")):
        s.bitmap(i * 16, 0, gameover[name], 16)
    s.save("gameover.png")


if __name__ == "__main__":
    main()
