#include <string.h>

#include "common.h"
#include "video.h"
#include "game.h"

#define ROPE_SEGS   33

typedef struct {
    int     x, y;
} DATA;

static DATA     ropeData[86];

typedef struct {
    int     on;
    int     x;
    u8      ink;
} ROOM;

static ROOM     ropeRoom[ROOMS];

static int      ropeSeg[ROPE_SEGS];    // pixel of each segment as last drawn

static int      ropeMove[2] = {-1, 1};

static int      ropeDir, ropePos, ropeHold;
static int      ropeX, ropeSide;
static u8       ropeInk;

EVENT           rope_ticker, rope_drawer;

static void do_rope_drawer() {
    int     x, y, pos;
    int     seg;
    DATA    *data = &ropeData[ropePos];

    x = ropeX * 8;
    y = 0;

    video_draw_rope_seg(x, ropeInk);
    ropeSeg[0] = x;

    if (ropePos == 0) {
        ropeSide ^= 1;
    }

    for (seg = 1; seg < ROPE_SEGS; seg++, data++) {
        y += data->y;
        x -= data->x * ropeMove[ropeSide];

        pos = y * WIDTH + x;
        if (minerWillyRope == 0 && (video_get_pixel(pos) & B_WILLY)) {
            minerWillyRope = seg;
            ropeHold = 1;
        }

        if (minerWillyRope == seg && ropeHold) {
            minerWilly.x = x & 248;
            minerWilly.y = y - 8;

            if ((x & 6) == 6) {
                minerWilly.frame = 1;
            } else if (x & 4) {
                minerWilly.frame = 0;
            } else {
                minerWilly.x -= 8;
                if (x & 2) {
                    minerWilly.frame = 3;
                } else {
                    minerWilly.frame = 2;
                }
            }

            minerWilly.tile = minerWilly.y / 8 * 32 + minerWilly.x / 8;
            minerWilly.align = YALIGN(y);
        }

        video_draw_rope_seg(pos, ropeInk);
        ropeSeg[seg] = pos;
    }

    if (minerWillyRope < 0) {
        minerWillyRope++;
        ropeHold = 0;
        return;
    }

    if (ropeHold && minerWilly.move) {
        seg = minerWillyRope + ropeMove[ropeDir ^ minerWilly.dir];

        if (level_dir(R_ABOVE) == 0 && seg < 15) {
            seg = 15;
        }

        if (seg < ROPE_SEGS) {
            minerWillyRope = seg;
            return;
        }

        minerWillyRope = -16;
        minerWilly.y &= 124;
        minerWilly.air = 0;
    }
}

static void do_rope_ticker() {
    ropePos += ropeMove[ropeDir ^ ropeSide] * 2;
    if (ropePos < 16) {
        ropePos += ropeMove[ropeDir ^ ropeSide] * 2;
    } else if (ropePos == 54) {
        ropeDir ^= 1;
    }
}

void rope_set_swing(const int x[86], const int y[86]) {
    int i;

    for (i = 0; i < 86; i++) {
        ropeData[i].x = x[i];
        ropeData[i].y = y[i];
    }
}

void rope_set_room(int room, int on, int x, u8 ink) {
    ropeRoom[room].on = on;
    ropeRoom[room].x = x;
    ropeRoom[room].ink = ink;
}

void rope_get_save(ROPE_SAVE *save) {
    *save = (ROPE_SAVE){ropeDir, ropePos, ropeHold, ropeSide, {0}};
    memcpy(save->drawn, ropeSeg, sizeof save->drawn);
}

void rope_set_save(const ROPE_SAVE *save) {
    ropeDir = save->dir;
    ropePos = save->pos;
    ropeHold = save->hold;
    ropeSide = save->side;
    memcpy(ropeSeg, save->drawn, sizeof ropeSeg);
}

// The pixel of each segment as last drawn, or 0 if the room has no rope.
int rope_get_render_data(int seg[ROPE_SEGS], u8 *ink) {
    if (rope_drawer != do_rope_drawer) {
        return 0;
    }
    memcpy(seg, ropeSeg, sizeof ropeSeg);
    *ink = ropeInk;
    return ROPE_SEGS;
}

void rope_init() {
    if (ropeRoom[gameLevel].on) {
        ropeX = ropeRoom[gameLevel].x;
        ropeInk = ropeRoom[gameLevel].ink;
    } else {
        rope_ticker = do_nothing;
        rope_drawer = do_nothing;
        return;
    }

    ropeDir = 0;
    ropePos = 34;
    ropeSide = 0;

    ropeHold = 0;

    rope_ticker = do_rope_ticker;
    rope_drawer = do_rope_drawer;
}
