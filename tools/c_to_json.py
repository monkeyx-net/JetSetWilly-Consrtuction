#!/usr/bin/env python3
"""Extract game data from the C sources in src-reference/ and write levels.json.

Instead of parsing C, each table is read by a small probe program that #includes the
original source file, so the compiler expands the macros (ROBOT_n, POS, CAST) and fills
the unset slots with zeros exactly as the game does. Rope rooms and Willy's start
position live in code (Rope_Init, Miner_Init), so the probes call those functions. The
probes use the original PascalCase names because src-reference/ is never converted.

Needs gcc. Run from anywhere; writes levels.json in the project root.
"""

import json
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src-reference")
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fmt_levels import fmt  # noqa: E402

ROOMS = 60

# Probes print JSON. Functions and data they never touch stay unresolved at link time.
PROBES = {
    "levels": r'''
#include "levels.c"
#include <stdio.h>
int main(void) {
    int r, i, j;
    printf("[");
    for (r = 0; r < 60; r++) {
        LEVEL *l = &levelData[r];
        printf("%s{\"name\":\"%s\",\"map\":[%d,%d,%d,%d],\"data\":[", r ? "," : "", l->title,
               l->map[0], l->map[1], l->map[2], l->map[3]);
        for (i = 0; i < 512; i++) printf("%s%d", i ? "," : "", l->data[i]);
        printf("],\"gfx\":[");
        for (i = 0; i < 10; i++) {
            printf("%s[", i ? "," : "");
            for (j = 0; j < 8; j++) printf("%s%d", j ? "," : "", l->gfx[i][j]);
            printf("]");
        }
        printf("],\"info\":[");
        for (i = 0; i < 10; i++)
            printf("%s{\"attr\":%d,\"type\":%d}", i ? "," : "", l->info[i].attr, l->info[i].type);
        printf("],\"items\":[");
        for (i = 0; i < l->itemCount; i++) printf("%s%d", i ? "," : "", l->item[i]);
        printf("]}");
    }
    printf("]\n");
    return 0;
}
''',
    "game": r'''
#include "game.c"
#include <stdio.h>
int main(void) {
    int r;
    printf("{\"border\":[");
    for (r = 0; r < 60; r++) printf("%s%d", r ? "," : "", levelBorder[r]);
    printf("],\"start_room\":%d}\n", THEBATHROOM);
    return 0;
}
''',
    "rope": r'''
#include "rope.c"
#include <stdio.h>
int gameLevel;
void DoNothing(void) {}
int main(void) {
    int i;
    printf("{\"swing\":[");
    for (i = 0; i < 86; i++) printf("%s[%d,%d]", i ? "," : "", ropeData[i].x, ropeData[i].y);
    printf("],\"rooms\":[");
    for (gameLevel = 0; gameLevel < 60; gameLevel++) {
        Rope_Init();
        if (Rope_Ticker == DoNothing) printf("%snull", gameLevel ? "," : "");
        else printf("%s{\"x\":%d,\"ink\":%d}", gameLevel ? "," : "", ropeX, ropeInk);
    }
    printf("]}\n");
    return 0;
}
''',
    "miner": r'''
#include "miner.c"
#include <stdio.h>
int gameLevel;
int main(void) {
    int i, j;
    Miner_Init();
    printf("{\"x\":%d,\"y\":%d,\"tile\":%d,\"align\":%d,\"sprite\":[",
           minerWilly.x, minerWilly.y, minerWilly.tile, minerWilly.align);
    for (i = 0; i < 16; i++) {
        printf("%s[", i ? "," : "");
        for (j = 0; j < 16; j++) printf("%s%d", j ? "," : "", minerSprite[i][j]);
        printf("]");
    }
    printf("]}\n");
    return 0;
}
''',
    "robots": r'''
#include "robots.c"
#include <stdio.h>
void DoNothing(void) {}
static int move_id(EVENT e) {
    EVENT ids[] = {DoMoveLeft, DoMoveRight, DoMoveUp, DoMoveDown, DoMoveArrowLeft,
                   DoMoveArrowRight, DoMoveStatic, DoMoveMaria, DoNothing};
    int i;
    for (i = 0; i < 9; i++) if (ids[i] == e) return i;
    return -1;
}
static int draw_id(EVENT e) {
    EVENT ids[] = {DoDrawRobot, DoDrawArrow, DoDrawToilet, DoNothing};
    int i;
    for (i = 0; i < 4; i++) if (ids[i] == e) return i;
    return -1;
}
int main(void) {
    int r, s, i;
    printf("[");
    for (r = 0; r < 60; r++) {
        printf("%s[", r ? "," : "");
        for (s = 0; s < 8; s++) {
            ROBOT *b = &robotStart[r][s];
            printf("%s{\"move\":%d,\"draw\":%d,\"pos\":%d,\"min\":%d,\"max\":%d,\"speed\":%d,"
                   "\"ink\":%d,\"update\":%d,\"frame\":%d,\"mask\":%d,\"gfx\":",
                   s ? "," : "", move_id(b->DoMove), draw_id(b->DoDraw), b->pos, b->min, b->max,
                   b->speed, b->ink, b->fUpdate, b->fIndex, b->fMask);
            if (!b->gfx) printf("null");
            else for (i = 0; i < 8 * 16; i++) printf("%s%d", i ? (i % 16 ? "," : "],[") : "[[", b->gfx[i]);
            printf("%s}", b->gfx ? "]]" : "");
        }
        printf("]");
    }
    printf("]\n");
    return 0;
}
''',
}

MOVE_LEFT, MOVE_RIGHT, MOVE_UP, MOVE_DOWN, MOVE_ARROW_LEFT, MOVE_ARROW_RIGHT, MOVE_STATIC, MOVE_MARIA, MOVE_NONE = range(9)
DRAW_NONE = 3


def run_probe(name, tmp):
    c = os.path.join(tmp, "probe_" + name + ".c")
    exe = os.path.join(tmp, "probe_" + name)
    with open(c, "w") as f:
        f.write(PROBES[name])
    subprocess.run(["gcc", "-w", "-I", SRC, c, "-o", exe, "-no-pie",
                    "-Wl,--unresolved-symbols=ignore-all"], check=True)
    out = subprocess.run([exe], check=True, capture_output=True, text=True).stdout
    return json.loads(out)


def fail(msg):
    sys.exit("c_to_json: " + msg)


def convert_npc(b, room, slot, sprites):
    """ROBOT struct -> levels.json NPC; checks the invariants the schema relies on."""
    where = f"npcs[{room}][{slot}]"
    if b["move"] == MOVE_NONE and b["draw"] == DRAW_NONE:
        if any(b[k] for k in ("pos", "min", "max", "speed", "ink", "update", "frame", "mask")) or b["gfx"]:
            fail(f"{where}: empty slot with data")
        return None
    if b["move"] < 0 or b["draw"] < 0:
        fail(f"{where}: unknown move/draw function")
    if b["pos"] & 7:
        fail(f"{where}: pos {b['pos']} is not on a column")

    pos_x, y = (b["pos"] & 255) // 8, b["pos"] >> 8
    lo = hi = [0, 0]
    if b["move"] in (MOVE_ARROW_LEFT, MOVE_ARROW_RIGHT):
        # The arrow's column is its max counter (drawn while < 32); min is always max * 8.
        if pos_x or b["min"] != b["max"] * 8 or b["gfx"]:
            fail(f"{where}: arrow does not match the x/min/max layout")
        x = b["max"]
    else:
        # Walkers' min/max are screen positions, kept as [column, pixel row]. They are not
        # forced onto the NPC's own row or column: robots[38][3] in the reference sets
        # .pos twice and so has min 0 (top-left), which it really walks to.
        x = pos_x
        if (b["min"] | b["max"]) & 7:
            fail(f"{where}: min/max not on a column")
        if b["move"] in (MOVE_LEFT, MOVE_RIGHT, MOVE_UP, MOVE_DOWN):
            lo = [(b["min"] & 255) // 8, b["min"] >> 8]
            hi = [(b["max"] & 255) // 8, b["max"] >> 8]
        elif b["min"] or b["max"]:
            fail(f"{where}: min/max set for an NPC that does not use them")
        if not b["gfx"]:
            fail(f"{where}: NPC without sprite")

    sprite = -1
    if b["gfx"]:
        if b["gfx"] not in sprites:
            sprites.append(b["gfx"])
        sprite = sprites.index(b["gfx"])

    return {"move": b["move"], "draw": b["draw"], "x": x, "y": y, "min": lo, "max": hi,
            "speed": b["speed"], "sprite": sprite, "ink": b["ink"],
            "update": b["update"], "frame": b["frame"], "mask": b["mask"]}


def main():
    with tempfile.TemporaryDirectory() as tmp:
        levels = run_probe("levels", tmp)
        game = run_probe("game", tmp)
        rope = run_probe("rope", tmp)
        miner = run_probe("miner", tmp)
        robots = run_probe("robots", tmp)

    rooms = []
    for r, l in enumerate(levels):
        rooms.append({"name": l["name"], "border": game["border"][r], "map": l["map"],
                      "data": l["data"], "gfx": l["gfx"], "info": l["info"],
                      "items": l["items"], "rope": rope["rooms"][r]})

    sprites = []
    npc_rooms = [[convert_npc(b, r, s, sprites) for s, b in enumerate(room)]
                 for r, room in enumerate(robots)]

    if miner["x"] & 7 or miner["y"] & 7 or miner["align"] != 4 or \
            miner["tile"] != miner["y"] // 8 * 32 + miner["x"] // 8:
        fail("miner_init start position is not tile-aligned")

    data = {
        "rooms": rooms,
        "npcs": npc_rooms,
        "sprites": sprites,
        "willy": {"room": game["start_room"], "x": miner["x"] // 8, "y": miner["y"] // 8},
        "willy_sprite": miner["sprite"],
        "rope_swing": {"x": [p[0] for p in rope["swing"]], "y": [p[1] for p in rope["swing"]]},
    }
    with open(os.path.join(ROOT, "levels.json"), "w") as f:
        f.write(fmt(data))
    print(f"levels.json: {len(rooms)} rooms, "
          f"{sum(r is not None for room in npc_rooms for r in room)} NPCs, "
          f"{len(sprites)} sprites")


if __name__ == "__main__":
    main()
