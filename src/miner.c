#include <string.h>

#include "misc.h"
#include "video.h"
#include "game.h"
#include "audio.h"

#define D_RIGHT 0
#define D_LEFT  1
#define D_JUMP  2

typedef struct {
    int jump;
    int tile;
    int align;
    int length;
    int pitch;
} JUMP;

static u16      minerSprite[16][16];

static JUMP     jumpInfo[] =
{
    {-4, -32, 6, 5, 72},
    {-4, 0, 4, 5, 74},
    {-3, -32, 6, 4, 76},
    {-3, 0, 6, 4, 78},
    {-2, 0, 4, 3, 80},
    {-2, -32, 6, 3, 82},
    {-1, 0, 6, 2, 84},
    {-1, 0, 6, 2, 86},
    {0, 0, 6, 1, 88},
    {0, 0, 6, 1, 88},
    {1, 0, 6, 2, 86},
    {1, 0, 6, 2, 84},
    {2, 32, 4, 3, 82},
    {2, 0, 6, 3, 80},
    {3, 0, 6, 4, 78},
    {3, 32, 4, 4, 76},
    {4, 0, 6, 5, 74},
    {4, 32, 4, 5, 72}
};

static MINER    minerStore;
static int      minerStartRoom, minerStartX, minerStartY;
static MINER_RENDER minerRender;
_Static_assert(sizeof(MINER_RENDER) == sizeof(((MINER_SAVE *)0)->drawn), "MINER_SAVE.drawn holds a MINER_RENDER");
static u16      (*minerFrame)[16];

static u8       minerSeqIndex;
static TIMER    minerTimer;

MINER           minerWilly = {.frame = 0, .dir = D_RIGHT};
int             minerWillyRope;
int             minerAttrSplit;

static int      minerSequence[8] = {0, 1, 2, 3, 7, 6, 5, 4};

void miner_set_sprite(const u16 frames[16][16]) {
    memcpy(minerSprite, frames, sizeof minerSprite);
}

// x is a column and y a row of cells
void miner_set_start(int room, int x, int y) {
    minerStartRoom = room;
    minerStartX = x;
    minerStartY = y;
}

void miner_get_save(MINER_SAVE *save) {
    save->willy = minerWilly;
    save->store = minerStore;
    save->rope = minerWillyRope;
    save->seq = minerSeqIndex;
    memcpy(save->drawn, &minerRender, sizeof save->drawn);
}

void miner_set_save(const MINER_SAVE *save) {
    minerWilly = save->willy;
    minerStore = save->store;
    minerWillyRope = save->rope;
    minerSeqIndex = (u8)save->seq;
    memcpy(&minerRender, save->drawn, sizeof save->drawn);
}

void miner_get_render_data(MINER_RENDER *render) {
    *render = minerRender;
}

int miner_start_room() {
    return minerStartRoom;
}

void miner_set_seq(int index, int speed) {
    timer_set(&minerTimer, 1, speed);
    minerSeqIndex = index;
}

void miner_inc_seq() {
    minerSeqIndex += timer_update(&minerTimer);
    minerSeqIndex &= 7;
}

int miner_seq_frame() {
    return minerSequence[minerSeqIndex];
}

void miner_draw_seq_sprite(int pos, u8 paper, u8 ink) {
    video_draw_sprite(pos, minerSprite[minerSequence[minerSeqIndex]], paper, ink);
}

void miner_restore() {
    minerWilly.x = minerStore.x;
    minerWilly.y = minerStore.y;
    minerWilly.tile = minerStore.tile;
    minerWilly.align = minerStore.align;
    minerWilly.frame = minerStore.frame;
    minerWilly.dir = minerStore.dir;
    minerWilly.move = minerStore.move;
    minerWilly.air = minerStore.air;
    minerWilly.jump = minerStore.jump;
}

void miner_save() {
    minerStore.x = minerWilly.x;
    minerStore.y = minerWilly.y;
    minerStore.tile = minerWilly.tile;
    minerStore.align = minerWilly.align;
    minerStore.frame = minerWilly.frame;
    minerStore.dir = minerWilly.dir;
    minerStore.move = minerWilly.move;
    minerStore.air = minerWilly.air;
    minerStore.jump = minerWilly.jump;

    minerFrame = &minerSprite[0];
    if (gameLevel == NIGHTMAREROOM) {
        minerFrame = &minerSprite[8];
    }
}

static int is_solid(int tile) {
    if (tile < 0 || tile == 512) {
        return 0;
    }

    if (level_get_tile_type(tile) == T_SOLID) {
        return 1;
    }

    if (level_get_tile_type(tile + 32) == T_SOLID) {
        return 1;
    }

    if (tile + 64 > 511) {
        return 0;
    }

    if (level_get_tile_type(tile + 64) != T_SOLID) {
        return 0;
    }

    if (minerWilly.align == 6) {
        return 1;
    }

    if (minerWilly.air == 1 && minerWilly.jump > 9) {
        minerWilly.air = 0;
    }

    return 0;
}

static void move_left_right() {
    int y = 0, offset = 0;

    if (minerWilly.move == 0) {
        return;
    }

    if (minerWillyRope > 0) {
        return;
    }

    if (minerWilly.dir == D_RIGHT) {
        if (minerWilly.frame < 3) {
            minerWilly.frame++;
            return;
        }

        if (minerWilly.air == 0) {
            if (level_get_tile_ramp(minerWilly.tile + 64) == T_RAMPL) {
                y = 8;
                offset = 32;
            } else if (level_get_tile_ramp(minerWilly.tile + 34) == T_RAMPR) {
                y = -8;
                offset = -32;
            }
        }

        if (minerWilly.x == 30 * 8) {
            game_change_level(R_RIGHT);
            return;
        }

        if (is_solid(minerWilly.tile + offset + 2)) {
            return;
        }

        minerWilly.x += 8;
        minerWilly.tile++;
        minerWilly.frame = 0;
    } else if (gameMode != GM_RUNNING) {
        if (minerWilly.frame > 0) {
            minerWilly.frame--;
            return;
        }

        if (minerWilly.air == 0) {
            if (level_get_tile_ramp(minerWilly.tile + 31) == T_RAMPL) {
                y = -8;
                offset = -32;
            } else if (level_get_tile_ramp(minerWilly.tile + 65) == T_RAMPR) {
                y = 8;
                offset = 32;
            }
        }

        if (minerWilly.x == 0) {
            game_change_level(R_LEFT);
            return;
        }

        if (is_solid(minerWilly.tile + offset - 1)) {
            return;
        }

        minerWilly.x -= 8;
        minerWilly.tile--;
        minerWilly.frame = 3;
    }

    minerWilly.y += y;
    minerWilly.tile += offset;
}

static void update_dir(int conveyDir) {
    int dir = 0;

    if ((system_is_key(KEY_LEFT) || system_is_joy_left() || conveyDir == C_LEFT) && gameMode < GM_RUNNING) {
        dir += 1;
    }

    if (system_is_key(KEY_RIGHT) || system_is_joy_right() || conveyDir == C_RIGHT || gameMode == GM_RUNNING) {
        dir += 2;
    }

    if (dir == 0) {
        minerWilly.move = 0;
    } else if (dir == 1) {
        if (minerWilly.dir == D_RIGHT) {
            minerWilly.dir = D_LEFT;
            minerWilly.move = 0;
        } else {
            minerWilly.move = 1;
        }
    } else if (dir == 2) {
        if (minerWilly.dir == D_LEFT) {
            minerWilly.dir = D_RIGHT;
            minerWilly.move = 0;
        } else {
            minerWilly.move = 1;
        }
    }

    if ((system_is_key(KEY_JUMP) || system_is_joy_fire()) && gameMode < GM_RUNNING) {
        minerWilly.air = 1;
        minerWilly.jump = 0;
        if (minerWillyRope > 0) {
            minerWillyRope = -16;
            minerWilly.y &= 120;
            minerWilly.align = 4;
            minerWilly.move = 1;
            return;
        }
    }
}

static void do_miner_ticker() {
    int tile, type[2], y;
    int conveyDir = C_NONE;

    if (minerWillyRope > 0) {
        update_dir(conveyDir);
        return;
    }

    if (minerWilly.air == 1) {
        y = minerWilly.y + jumpInfo[minerWilly.jump].jump;

        if (y < 0) {
            game_change_level(R_ABOVE);
            return;
        }

        tile = minerWilly.tile + jumpInfo[minerWilly.jump].tile;
        if (level_get_tile_type(tile) == T_SOLID || level_get_tile_type(tile + 1) == T_SOLID) {
            minerWilly.y = (y + 8) & 120;
            minerWilly.tile = tile + 32;
            minerWilly.align = 4;

            minerWilly.air = 2;
            minerWilly.move = 0;
            return;
        }

        audioPanX = minerWilly.x;
        audio_willy_sfx(jumpInfo[minerWilly.jump].pitch, jumpInfo[minerWilly.jump].length);

        minerWilly.y = y;
        minerWilly.tile = tile;
        minerWilly.align = jumpInfo[minerWilly.jump].align;
        minerWilly.jump++;

        if (minerWilly.jump == 18) {
            minerWilly.air = 6;
            return;
        }

        if (minerWilly.jump != 13 && minerWilly.jump != 16) {
            move_left_right();
            return;
        }
    }

    if (minerWilly.align == 4) {
        tile = minerWilly.tile + 64;
        if (tile & 512) {
            game_change_level(R_BELOW);
            return;
        }

        type[0] = level_get_tile_type(tile);
        type[1] = level_get_tile_type(tile + 1);
        if (type[0] == T_HARM || type[1] == T_HARM) {
            if (minerWilly.air == 1 && (type[0] <= T_SPACE || type[1] <= T_SPACE)) {
                move_left_right();
            } else {
                action = die_action;
            }
            return;
        }

        if (type[0] > T_SPACE || type[1] > T_SPACE) {
            if (minerWilly.air >= 12) {
                action = die_action;
                return;
            }

            minerWilly.air = 0;

            if (type[0] == T_CONVEYL || type[1] == T_CONVEYL) {
                conveyDir = C_LEFT;
            } else if (type[0] == T_CONVEYR || type[1] == T_CONVEYR) {
                conveyDir = C_RIGHT;
            }

            update_dir(conveyDir);
            move_left_right();
            return;
        }
    }

    if (minerWilly.air == 1) {
        move_left_right();
        return;
    }

    minerWilly.move = 0;
    if (minerWilly.air == 0) {
        minerWilly.air = 2;
        return;
    }

    minerWilly.air++;
    if (minerWilly.air == 16) {
        minerWilly.air = 12;
    }

    audioPanX = minerWilly.x;
    audio_willy_sfx(78 - minerWilly.air, 4);
    minerWilly.y += 4;
    minerWilly.align = 4;
    if (minerWilly.y & 7) {
        minerWilly.align += 2;
    } else {
        minerWilly.tile += 32;
    }
}

void miner_ticker() {
    do_miner_ticker();

    if (minerWilly.y < 0) {
        game_change_level(R_ABOVE);
    }
}

void miner_drawer() {
    int     tile, adj, offset = 0, align;
    int     i;

    align = minerWilly.align;

    if (minerWilly.air == 0) {
        if (level_get_tile_ramp(minerWilly.tile + 64) == T_RAMPL) {
            offset = minerWilly.frame << 1;
            align = YALIGN(offset);
        } else if (level_get_tile_ramp(minerWilly.tile + 65) == T_RAMPR) {
            offset = 6 - (minerWilly.frame << 1);
            align = YALIGN(offset);
        }
    }

    minerRender.x = minerWilly.x & ~7;
    minerRender.y = minerWilly.y + offset;
    minerRender.frame = (int)(minerFrame - minerSprite) + ((minerWilly.dir << 2) | minerWilly.frame);
    minerRender.split = minerAttrSplit;

    if (video_draw_miner(((minerWilly.y + offset) << 8) | minerWilly.x, minerFrame[(minerWilly.dir << 2) | minerWilly.frame], minerAttrSplit)) {
        action = die_action;
        return;
    }

    tile = minerWilly.tile;
    for (i = 0, adj = 1; i < align; i++, tile += adj, adj ^= 30) {
        if (level_get_tile_type(tile) == T_HARM) {
            action = die_action;
            return;
        }
    }

    tile = minerWilly.tile;
    for (i = 0, adj = 1; i < align; i++, tile += adj, adj ^= 30) {
        if (level_get_tile_type(tile) == T_ITEM) {
            level_erase_item(tile);
            game_got_item();
        }
    }
}

void miner_init() {
    minerWilly.x = minerStartX * 8;
    minerWilly.y = minerStartY * 8;
    minerWilly.tile = minerStartY * 32 + minerStartX;
    minerWilly.align = 4;
    minerWilly.move = 0;
    minerWilly.air = 0;

    miner_save();
}
