#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "misc.h"
#include "audio.h"
#include "video.h"
#include "savestate.h"

int gameConfigLives = MAX_LIVES;
int gameConfigSlowMusic = 1;
int gameConfigBestItems = 0;
int gameConfigBestTime = -1;

void game_config_save() {
    FILE *f = fopen(CONFIG_FILE, "w");

    if (!f) return;
    fprintf(f, "lives=%d\nslowmusic=%d\nbestitems=%d\nbesttime=%d\n", gameConfigLives, gameConfigSlowMusic,
            gameConfigBestItems, gameConfigBestTime);
    fclose(f);
}

// Reads the settings and bests saved last time; a missing file or line keeps the default.
void game_config_load() {
    FILE *f = fopen(CONFIG_FILE, "r");
    char line[128], *k, *v;
    int  n;

    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        k = strtok(line, "=\n");
        v = strtok(NULL, "\n");
        if (!k || !v) continue;
        n = atoi(v);
        if (!strcmp(k, "lives") && n >= 1 && n <= MAX_LIVES) gameConfigLives = n;
        else if (!strcmp(k, "slowmusic") && (n == 0 || n == 1)) gameConfigSlowMusic = n;
        else if (!strcmp(k, "bestitems") && n >= 0) gameConfigBestItems = n;
        else if (!strcmp(k, "besttime") && n >= -1) gameConfigBestTime = n;
    }
    fclose(f);
}

// snapshots ---------------------------------------------------------------------
// A snapshot is written as "key=a,b,c" lines. Each field is a run of ints or bytes in
// the SNAPSHOT, all of whose values must lie in lo..hi when read back.

#define VERSION     1
#define MAX_FIELDS  32

typedef struct {
    char    key[16];
    int     *i;
    u8      *b;
    int     n, lo, hi;
} FIELD;

static int field_list(SNAPSHOT *s, FIELD f[MAX_FIELDS]) {
    int n = 0, r;

#define INTS(k, p, cnt, l, h)   f[n++] = (FIELD){k, (int *)(p), NULL, cnt, l, h}
#define BYTES(k, p, cnt, l, h)  f[n++] = (FIELD){k, NULL, (u8 *)(p), cnt, l, h}
    INTS("room", &s->game.room, 1, 0, ROOMS - 1);
    INTS("lives", &s->game.lives, 1, 0, MAX_LIVES);
    INTS("itemsleft", &s->game.itemsLeft, 1, 0, ROOMS * 12);
    INTS("mode", &s->game.mode, 1, GM_NORMAL, GM_TOILET);
    INTS("clock", s->game.clock, 3, 0, 59);
    INTS("clockticks", &s->game.clockTicks, 1, 0, 256);
    INTS("items", &s->game.scoreItems, 1, 0, ROOMS * 12);
    INTS("timer", &s->game.timerAcc, 1, 0, TICKRATE);
    INTS("music", &s->game.music, 1, MUS_STOP, MUS_PLAY);
    INTS("deaths", &s->game.deaths, 1, 0, MAX_LIVES);
    INTS("inactive", &s->game.inactive, 1, 0, 0x7fffffff);
    BYTES("collected", s->level.collected, ROOMS * 12, 0, 1);
    INTS("conveyor", s->level.phase, ROOMS, 0, 0x7fffffff);
    BYTES("gfx2", s->level.gfx2, ROOMS * 8, 0, 255);
    BYTES("paper", s->level.paper, 512, 0, 15);
    BYTES("ink", s->level.ink, 512, 0, 15);
    INTS("willy", &s->miner.willy, 9, -32, 512);
    INTS("willystore", &s->miner.store, 9, -32, 512);
    INTS("willyrope", &s->miner.rope, 1, -16, 32);
    INTS("willyseq", &s->miner.seq, 1, 0, 7);
    INTS("willydrawn", s->miner.drawn, 4, 0, 255);
    for (r = 0; r < 8; r++) {
        f[n] = (FIELD){"", (int *)&s->npc[r], NULL, 11, -1, 0x7fffffff};
        snprintf(f[n++].key, sizeof f[0].key, "npc%d", r);
    }
    INTS("rope", &s->rope, 4, 0, 54);
    INTS("ropedrawn", s->rope.drawn, 33, 0, WIDTH * 128 - 1);
#undef INTS
#undef BYTES
    return n;
}

void savestate_capture(SNAPSHOT *s) {
    game_get_save(&s->game);
    level_get_save(&s->level);
    miner_get_save(&s->miner);
    npcs_get_save(s->npc);
    rope_get_save(&s->rope);
}

void savestate_write(FILE *out, const SNAPSHOT *snapshot) {
    SNAPSHOT s = *snapshot;
    FIELD    f[MAX_FIELDS];
    int      n = field_list(&s, f), i, j;

    fprintf(out, "version=%d\n", VERSION);
    for (i = 0; i < n; i++) {
        fprintf(out, "%s=", f[i].key);
        for (j = 0; j < f[i].n; j++) {
            fprintf(out, "%s%d", j ? "," : "", f[i].i ? f[i].i[j] : f[i].b[j]);
        }
        fputc('\n', out);
    }
}

// Reads a snapshot written by savestate_write, up to a blank line or the end. Returns 0
// if any field is missing or out of range, so a damaged file cannot upset the game.
int savestate_read(FILE *in, SNAPSHOT *s) {
    static char line[8192];
    FIELD       f[MAX_FIELDS];
    int         n = field_list(s, f), seen = 0, version = 0, i, j, v;
    char        *k, *list, *tok, *ctx;

    memset(s, 0, sizeof *s);
    while (fgets(line, sizeof line, in) && line[0] != '\n') {
        k = strtok_r(line, "=\n", &ctx);
        list = strtok_r(NULL, "\n", &ctx);
        if (!k || !list) continue;
        if (!strcmp(k, "version")) {
            version = atoi(list);
            continue;
        }
        for (i = 0; i < n && strcmp(k, f[i].key); i++) ;
        if (i == n) continue;
        for (j = 0, tok = strtok_r(list, ",", &ctx); tok && j < f[i].n; j++, tok = strtok_r(NULL, ",", &ctx)) {
            v = atoi(tok);
            if (v < f[i].lo || v > f[i].hi) return 0;
            if (f[i].i) f[i].i[j] = v;
            else f[i].b[j] = (u8)v;
        }
        if (j != f[i].n) return 0;
        seen++;
    }
    if (version != VERSION || seen != n) return 0;

    // the NPCs' sprite, move and draw are indexes
    for (i = 0; i < 8; i++) {
        if (s->npc[i].sprite >= npcs_sprite_count() || s->npc[i].move > MOVE_MARIA ||
            s->npc[i].draw > DRAW_TOILET) return 0;
    }
    if (s->miner.willy.tile > 511 || s->miner.store.tile > 511) return 0;
    return 1;
}

static SNAPSHOT     pending;
static int          hasPending;

// Starts the game from a snapshot, after game_reset: the rooms and the game now, and the
// rest once game_init_room has set the room up (savestate_apply_pending).
void savestate_start(const SNAPSHOT *s) {
    game_set_save(&s->game);
    level_set_save_rooms(&s->level);
    gameLevel = s->game.room;
    minerWilly = s->miner.willy;
    pending = *s;
    hasPending = 1;
}

// Starts a game from a snapshot, as the title's start does from the beginning.
void savestate_play(const SNAPSHOT *s) {
    video_pixel_fill(0, WIDTH * HEIGHT);
    game_reset();
    savestate_start(s);
    game_draw_status();
    gamePaused = 0;
    game_action();
}

int savestate_pending() {
    return hasPending;
}

void savestate_apply_pending() {
    if (!hasPending) return;
    hasPending = 0;
    level_set_save_tiles(&pending.level);
    miner_set_save(&pending.miner);
    npcs_set_save(pending.npc);
    rope_set_save(&pending.rope);
    game_set_timer(pending.game.timerAcc, pending.game.inactive);
}

// slots ---------------------------------------------------------------------------
static int      nextSlot = 1;

static const char *slot_file(int slot) {
    static char name[32];

    snprintf(name, sizeof name, "savestate_%d.dat", slot);
    return name;
}

// Saves the game in the next slot, 1 to NUM_SLOTS and round again. Returns the slot, or 0.
int savestate_save_next() {
    SNAPSHOT    s;
    FILE        *f = fopen(slot_file(nextSlot), "w");
    int         slot = nextSlot;

    if (!f) return 0;
    savestate_capture(&s);
    savestate_write(f, &s);
    if (fclose(f) != 0) return 0;
    nextSlot = nextSlot % NUM_SLOTS + 1;
    return slot;
}

int savestate_load(int slot, SNAPSHOT *s) {
    FILE    *f = fopen(slot_file(slot), "r");
    int     ok;

    if (!f) return 0;
    ok = savestate_read(f, s);
    fclose(f);
    return ok;
}

int savestate_exists(int slot) {
    FILE *f = fopen(slot_file(slot), "r");

    if (!f) return 0;
    fclose(f);
    return 1;
}

int savestate_get_info(int slot, SAVE_INFO *info) {
    static SNAPSHOT s;

    if (!savestate_load(slot, &s)) return 0;
    info->room = s.game.room;
    info->items = s.game.scoreItems;
    memcpy(info->clock, s.game.clock, sizeof info->clock);
    return 1;
}

void savestate_delete(int slot) {
    remove(slot_file(slot));
}
