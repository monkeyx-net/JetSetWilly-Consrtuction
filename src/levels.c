#include <stdio.h>
#include <string.h>

#include "common.h"
#include "video.h"
#include "game.h"

#define SPACE   {0, 0, 0, 0, 0, 0, 0, 0}

typedef struct {
    u16     attr;
    int     type;
} INFO;

typedef struct {
    char    title[ROOM_NAME_MAX + 1];
    int     map[4];
    int     data[512];
    u8      gfx[10][8];
    INFO    info[10];
    int     itemCount;
    int     item[12];
} LEVEL;

static LEVEL    levelData[ROOMS];

static u8       *conveyRotate[2];
static u8       *gfxSpace = (u8 [8])SPACE;

typedef struct {
    int     type;
    u8      *gfx;
    u8      paper[3];
    u8      ink[3];
    EVENT   do_draw;
    int     slot;   // gfx slot, or -1 for a collected item
    int     drawn;  // slot as last drawn, read by the hi-res renderer
} TILE;

static TILE     levelTile[512], *curTile;
static int      curCell;

// conveyor rotations so far in each room (gfx[2] keeps its rotation between visits), and
// whether the current room's row 0 turns left (0) or right (2)
static int      conveyPhase[ROOMS], conveyDir;

void level_set_border() {
    system_border(levelTile[0].ink[0]);
    levelTile[0].ink[0] = (levelTile[0].ink[0] + 3) & 0xf;
}

void level_set_entry(int level, const char *title, const int map[4], const int data[512],
                     const u8 gfx[10][8], const u16 attr[10], const int type[10],
                     const int *item, int items) {
    LEVEL   *l = &levelData[level];
    int     i;

    snprintf(l->title, sizeof l->title, "%s", title);
    memcpy(l->map, map, sizeof l->map);
    memcpy(l->data, data, sizeof l->data);
    memcpy(l->gfx, gfx, sizeof l->gfx);
    for (i = 0; i < 10; i++) {
        l->info[i].attr = attr[i];
        l->info[i].type = type[i];
    }
    l->itemCount = items;
    for (i = 0; i < items; i++) {
        l->item[i] = item[i];
    }
}

int level_dir(int dir) {
    return levelData[gameLevel].map[dir];
}

int level_item_count() {
    int i, c = 0;

    for (i = 0; i < ROOMS; i++) {
        c += levelData[i].itemCount;
    }

    return c;
}

void level_restore_items() {
    int level, item;

    for (level = 0; level < ROOMS; level++) {
        for (item = 0; item < levelData[level].itemCount; item++) {
            levelData[level].data[levelData[level].item[item]] = 1;
        }
    }
}

static void do_tile() {
    video_draw_tile(curCell, curTile->gfx, curTile->paper[2], curTile->ink[2]);
    curTile->drawn = curTile->slot;
}

static void do_item() {
    curTile->ink[2] = ((curTile->ink[2] - 2) & 3) + 3;
    do_tile();
}

static void do_flash() {
    curTile->paper[2] = curTile->paper[videoFlash];
    curTile->ink[2] = curTile->ink[videoFlash];
    do_tile();
}

void level_erase_item(int tile) {
    levelData[gameLevel].data[tile] = 0;
    levelTile[tile].type = T_SPACE;
    levelTile[tile].gfx = gfxSpace;
    levelTile[tile].paper[0] = levelData[gameLevel].info[0].attr >> 4;
    levelTile[tile].ink[0] = levelData[gameLevel].info[0].attr & 15;
    levelTile[tile].do_draw = do_tile;
    levelTile[tile].slot = -1;
}

const char *level_get_name(int room) {
    return levelData[room].title;
}

void level_get_save(LEVEL_SAVE *save) {
    int room, i;

    for (room = 0; room < ROOMS; room++) {
        for (i = 0; i < 12; i++) {
            save->collected[room][i] = i < levelData[room].itemCount && levelData[room].data[levelData[room].item[i]] == 0;
        }
        save->phase[room] = conveyPhase[room];
        memcpy(save->gfx2[room], levelData[room].gfx[2], 8);
    }
    for (i = 0; i < 512; i++) {
        save->paper[i] = levelTile[i].paper[2];
        save->ink[i] = levelTile[i].ink[2];
    }
}

// The items and conveyors of every room; before the room is set up.
void level_set_save_rooms(const LEVEL_SAVE *save) {
    int room, i;

    level_restore_items();
    for (room = 0; room < ROOMS; room++) {
        for (i = 0; i < levelData[room].itemCount; i++) {
            if (save->collected[room][i]) {
                levelData[room].data[levelData[room].item[i]] = 0;
            }
        }
        conveyPhase[room] = save->phase[room];
        memcpy(levelData[room].gfx[2], save->gfx2[room], 8);
    }
}

// The current room's tile colours; after the room is set up.
void level_set_save_tiles(const LEVEL_SAVE *save) {
    int i;

    for (i = 0; i < 512; i++) {
        levelTile[i].paper[2] = save->paper[i];
        levelTile[i].ink[2] = save->ink[i];
    }
}

// The colours and gfx slot the cell was last drawn with. An item collected this frame is
// still drawn until the room is next drawn, as on the low-res screen.
void level_get_render_tile(int cell, int *slot, u8 *paper, u8 *ink) {
    *slot = levelTile[cell].drawn;
    *paper = levelTile[cell].paper[2];
    *ink = levelTile[cell].ink[2];
}

// How far gfx slot 2 has rotated: its row `*dir` (of 8) by 2 pixels left per step, and
// row `2 - *dir` by 2 pixels right. The phase is 0 to 3.
int level_get_conveyor(int *dir) {
    *dir = conveyDir;
    return conveyPhase[gameLevel] & 3;
}

int level_get_tile_ramp(int tile) {
    int type = levelTile[tile].type;

    if (type == T_RAMPLC) {
        return T_RAMPL;
    }

    if (type == T_RAMPRC) {
        return T_RAMPR;
    }

    return type;
}

int level_get_tile_type(int tile) {
    int type = levelTile[tile].type;

    if (type == T_RAMPLC) {
        return T_CONVEYR;
    }

    if (type == T_RAMPRC) {
        return T_CONVEYL;
    }

    if (type != T_SOLIDFLOOR) {
        return type;
    }

    if (minerWilly.air == 1 && minerWilly.jump == 0) {
        return T_SOLID;
    }

    return T_FLOOR;
}

void level_ticker() {
    conveyPhase[gameLevel]++;
    *conveyRotate[0] = (*conveyRotate[0] << 2) | (*conveyRotate[0] >> 6);
    *conveyRotate[1] = (*conveyRotate[1] >> 2) | (*conveyRotate[1] << 6);
}

void level_drawer() {
    curTile = &levelTile[0];

    for (curCell = 0; curCell < 512; curCell++, curTile++) {
        curTile->do_draw();
    }
}

void level_init() {
    int     cell;
    LEVEL   *level = &levelData[gameLevel];
    int     *data = level->data;
    INFO    *info;
    TILE    *tile = &levelTile[0];
    u8    item = 0;
    int     dir;

    for (cell = 0; cell < 512; cell++, tile++, data++) {
        info = &level->info[*data];
        tile->type = info->type;
        tile->gfx = level->gfx[*data];
        tile->paper[0] = (info->attr >> 4) & 0xf;
        tile->ink[0] = info->attr & 0xf;
        tile->do_draw = do_tile;
        tile->slot = *data;
        if (tile->type == T_ITEM) {
            tile->ink[0] = (item++ & 3) + 3;
            tile->do_draw = do_item;
        } else if (info->attr & 0x100) {
            tile->paper[1] = tile->ink[0];
            tile->ink[1] = tile->paper[0];
            tile->do_draw = do_flash;
        }
        tile->paper[2] = tile->paper[0];
        tile->ink[2] = tile->ink[0];
    }

    dir = info->type == T_CONVEYL ? 0 : 2;
    conveyDir = dir;
    conveyRotate[0] = level->gfx[2] + dir;
    conveyRotate[1] = level->gfx[2] + 2 - dir;

    video_pixel_fill(129 * WIDTH, 8 * WIDTH);
    video_write(0, "\x1\x0\x2\x6");
    video_write((16 * 8 + 1) * WIDTH + (WIDTH - video_text_width(level->title)) / 2, level->title);
}
