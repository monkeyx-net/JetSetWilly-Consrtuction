#include <string.h>

#include "common.h"
#include "game.h"
#include "video.h"
#include "audio.h"

#define NONPC       {.do_move = do_nothing, .do_draw = do_nothing}

typedef struct {
    int         pos;
    int         min, max;
    EVENT       do_move, do_draw;
    int         speed;
    u16         *gfx;
    u8          ink;
    int         fUpdate;
    int         fIndex;
    int         fMask;
} NPC;

static void do_move_left(void);
static void do_move_right(void);
static void do_move_up(void);
static void do_move_down(void);
static void do_move_arrow_left(void);
static void do_move_arrow_right(void);
static void do_move_static(void);
static void do_move_maria(void);
static void do_draw_npc(void);
static void do_draw_arrow(void);
static void do_draw_toilet(void);

static NPC      npcStart[ROOMS][8];

static u16      npcSprite[NPC_SPRITES][8][16];
static int      npcSprites;

static NPC      npcThis[8], *curNpc;

void npcs_flush() {
    npcThis[1].fMask = 0b011;
    npcThis[1].fIndex = 2;
    npcThis[1].fUpdate = 0;
}

static const EVENT npcMove[] = {
    do_move_left, do_move_right, do_move_up, do_move_down,
    do_move_arrow_left, do_move_arrow_right, do_move_static, do_move_maria
};

static const EVENT npcDraw[] = {do_draw_npc, do_draw_arrow, do_draw_toilet};

void npcs_get_render_data(NPC_RENDER render[8]) {
    NPC     *npc = &npcThis[0];
    int     i;

    for (i = 0; i < 8; i++, npc++) {
        NPC_RENDER *r = &render[i];

        r->draw = npc->do_draw == do_draw_npc ? DRAW_NPC : npc->do_draw == do_draw_arrow ? DRAW_ARROW :
                  npc->do_draw == do_draw_toilet ? DRAW_TOILET : -1;
        r->y = npc->pos / WIDTH;
        r->ink = npc->ink;
        if (r->draw == DRAW_ARROW) {
            // drawn only while its counter is on screen
            if (npc->max >= 32) r->draw = -1;
            r->x = npc->min;
            r->frame = npc->speed;
            r->sprite = -1;
        } else if (r->draw >= 0) {
            r->x = npc->pos % WIDTH;
            r->frame = npc->fIndex & npc->fMask;
            r->sprite = (int)((npc->gfx - npcSprite[0][0]) / (8 * 16));
        }
    }
}

static int event_index(EVENT e, const EVENT *table, int n) {
    int i;

    for (i = 0; i < n; i++) {
        if (table[i] == e) return i;
    }
    return -1;
}

void npcs_get_save(NPC_SAVE save[8]) {
    int i;

    for (i = 0; i < 8; i++) {
        NPC *r = &npcThis[i];

        save[i] = (NPC_SAVE){r->pos, r->min, r->max, event_index(r->do_move, npcMove, 8),
                             event_index(r->do_draw, npcDraw, 3), r->speed,
                             r->gfx ? (int)((r->gfx - npcSprite[0][0]) / (8 * 16)) : -1,
                             r->ink, r->fUpdate, r->fIndex, r->fMask};
    }
}

void npcs_set_save(const NPC_SAVE save[8]) {
    int i;

    for (i = 0; i < 8; i++) {
        NPC *r = &npcThis[i];

        r->pos = save[i].pos;
        r->min = save[i].min;
        r->max = save[i].max;
        r->do_move = save[i].move < 0 ? do_nothing : npcMove[save[i].move];
        r->do_draw = save[i].draw < 0 ? do_nothing : npcDraw[save[i].draw];
        r->speed = save[i].speed;
        r->gfx = save[i].sprite < 0 ? NULL : npcSprite[save[i].sprite][0];
        r->ink = (u8)save[i].ink;
        r->fUpdate = save[i].update;
        r->fIndex = save[i].frame;
        r->fMask = save[i].mask;
    }
}

void npcs_clear_room(int room) {
    int slot;

    for (slot = 0; slot < 8; slot++) {
        npcStart[room][slot] = (NPC)NONPC;
    }
}

void npcs_set_sprite(int sprite, const u16 frames[8][16]) {
    memcpy(npcSprite[sprite], frames, sizeof npcSprite[sprite]);
    if (sprite >= npcSprites) {
        npcSprites = sprite + 1;
    }
}

int npcs_sprite_count() {
    return npcSprites;
}

// x is a column and y a pixel row; min and max are [column, pixel row]. An arrow's x is
// its position counter, which runs 0 to 255 and is drawn while under 32.
void npcs_set_start(int room, int slot, int move, int draw, int x, int y, const int min[2],
                      const int max[2], int speed, int sprite, u8 ink, int update, int frame,
                      int mask) {
    NPC     *npc = &npcStart[room][slot];

    npc->do_move = npcMove[move];
    npc->do_draw = npcDraw[draw];
    if (move == MOVE_ARROW_LEFT || move == MOVE_ARROW_RIGHT) {
        npc->pos = y * WIDTH;
        npc->max = x;
        npc->min = x * 8;
    } else {
        npc->pos = y * WIDTH + x * 8;
        npc->min = min[1] * WIDTH + min[0] * 8;
        npc->max = max[1] * WIDTH + max[0] * 8;
    }
    npc->speed = speed;
    npc->gfx = sprite < 0 ? NULL : npcSprite[sprite][0];
    npc->ink = ink;
    npc->fUpdate = update;
    npc->fIndex = frame;
    npc->fMask = mask;
}

static void do_move_left() {
    if (curNpc->fIndex > 0) {
        curNpc->fIndex--;
    } else {
        if (curNpc->pos > curNpc->min) {
            curNpc->pos -= 8;
            curNpc->fIndex = 3;
        } else {
            curNpc->do_move = do_move_right;
            curNpc->fIndex += 4;
        }
    }
}

static void do_move_right() {
    if (curNpc->fIndex < 7) {
        curNpc->fIndex++;
    } else {
        if (curNpc->pos < curNpc->max) {
            curNpc->pos += 8;
            curNpc->fIndex = 4;
        } else {
            curNpc->do_move = do_move_left;
            curNpc->fIndex &= 3;
        }
    }
}

static void do_move_up() {
    curNpc->fUpdate ^= 1;
    if (curNpc->fUpdate) {
        curNpc->fIndex++;
    }

    curNpc->pos -= curNpc->speed * WIDTH;
    if (curNpc->pos <= curNpc->min) {
        curNpc->pos = curNpc->min;
        curNpc->do_move = do_move_down;
    }
}

static void do_move_down() {
    curNpc->fUpdate ^= 1;
    if (curNpc->fUpdate) {
        curNpc->fIndex++;
    }

    curNpc->pos += curNpc->speed * WIDTH;
    if (curNpc->pos >= curNpc->max) {
        curNpc->do_move = do_move_up;
    }
}

static void do_move_static() {
    curNpc->fUpdate ^= 1;
    if (curNpc->fUpdate) {
        curNpc->fIndex ^= 1;
    }
}

static void do_move_arrow_left() {
    curNpc->max--;
    if (curNpc->max == 44) {
        audioPanX = 256;
        audio_sfx(SFX_ARROW);
    }

    if (curNpc->max < 0) {
        curNpc->max = 255;
    }

    curNpc->min = curNpc->max * 8;
}

static void do_move_arrow_right() {
    curNpc->max++;
    if (curNpc->max == 244) {
        audioPanX = 0;
        audio_sfx(SFX_ARROW);
    }

    if (curNpc->max > 255) {
        curNpc->max = 0;
    }

    curNpc->min = curNpc->max * 8;
}

static void do_move_maria() {
    if (minerWilly.y < 96 && minerWilly.air == 0) {
        curNpc->fIndex = 3;
    } else if (minerWilly.y < 104 && minerWilly.air == 0) {
        curNpc->fIndex = 2;
    } else {
        curNpc->fIndex = (gameClockTicks & 2) >> 1;
    }
}

void npcs_ticker() {
    int     count;

    curNpc = &npcThis[0];

    for (count = 0; count < 8; count++, curNpc++) {
        curNpc->do_move();
    }
}

static void do_draw_npc() {
    video_draw_npc(curNpc->pos, curNpc->gfx + (curNpc->fIndex & curNpc->fMask) * 16, curNpc->ink);
}

static void do_draw_toilet() {
    video_draw_sprite(curNpc->pos, curNpc->gfx + (curNpc->fIndex & curNpc->fMask) * 16, 0x0, 0x7);
}

static void do_draw_arrow() {
    if (curNpc->max < 32) {
        video_draw_arrow(curNpc->pos + curNpc->min, curNpc->speed);
    }
}

void npcs_drawer() {
    int     count;

    curNpc = &npcThis[0];

    for (count = 0; count < 8; count++, curNpc++) {
        curNpc->do_draw();
    }
}

void npcs_init() {
    int     count;
    NPC     *npc = &npcThis[0];
    NPC     *start = &npcStart[gameLevel][0];

    for (count = 0; count < 8; count++, npc++, start++) {
        npc->fMask = start->fMask;
        npc->fIndex = start->fIndex;
        npc->fUpdate = start->fUpdate;
        npc->do_move = start->do_move;
        npc->do_draw = start->do_draw;
        npc->pos = start->pos;
        npc->min = start->min;
        npc->max = start->max;
        npc->speed = start->speed;
        npc->gfx = start->gfx;
        npc->ink = start->ink;
    }

    if (gameLevel == MASTERBEDROOM && gameMode == GM_MARIA) {
        npcThis[0].do_move = do_nothing;
        npcThis[0].do_draw = do_nothing;
        npcThis[1].do_move = do_nothing;
        npcThis[1].do_draw = do_nothing;
    }
}
