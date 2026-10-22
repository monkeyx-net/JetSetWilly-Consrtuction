// Headless regression harness. Links the game modules without main.c, stands in for the
// SDL front end, starts a game in every room with seeded pseudo-random input and prints one
// line of game state per frame. Diff the output of two builds to prove a refactor did not
// change gameplay:
//
//   make sim && ./sim > before.txt      (then change the code)
//   make sim && ./sim > after.txt && diff before.txt after.txt
//
// Columns: run, frame, room, lives, items left, mode, clock ticks, border, Willy
// x/y/tile/align/frame/dir/move/air/jump, rope segment, then a hash of the screen.

#include <SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "../src/misc.h"
#include "../src/video.h"
#include "../src/audio.h"
#include "../src/game.h"
#include "../src/gamedata.h"
#include "../src/assets.h"

EVENT           action = do_nothing;
EVENT           responder = do_nothing;
EVENT           ticker = do_nothing;
EVENT           drawer = do_nothing;
int             gameInput = KEY_NONE;
int             videoFlash = 0;

static u8       screen[WIDTH * HEIGHT];
static int      keys;
static int      border;
static TIMER    timerFlash;

void do_nothing(void) {}
void do_quit(void) {}

void system_set_pixel(int point, int index) { screen[point] = (u8)index; }
void system_border(int index) { border = index; }
int  system_is_key(int key) { return (keys >> key) & 1; }
int  system_is_joy_left(void) { return 0; }
int  system_is_joy_right(void) { return 0; }
int  system_is_joy_fire(void) { return 0; }

static unsigned rng;

static unsigned next_rand(void) {
    rng = rng * 1103515245u + 12345u;
    return rng >> 16;
}

int system_rnd(void) { return (int)next_rand(); }

static unsigned hash(const u8 *p, int n) {
    unsigned h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

static void print_frame(const char *run, int frame) {
    MINER *m = &minerWilly;

    printf("%s %d R%d lives%d items%d mode%d clock%d border%d W%d,%d,%d,%d,%d,%d,%d,%d,%d rope%d S%08x\n",
           run, frame, gameLevel, gameLives, itemCount, gameMode, gameClockTicks, border,
           m->x, m->y, m->tile, m->align, m->frame, m->dir, m->move, m->air, m->jump,
           minerWillyRope, hash(screen, sizeof screen));
}

// One frame of the main loop in main.c, with no events.
static void step(void) {
    action();
    ticker();
    drawer();
    videoFlash ^= timer_update(&timerFlash);
}

// Starts a game in the given room, as title.c's game_start() does for the start room,
// then plays it with random held inputs. When lives run low game_reset() starts a new game
// in place, so deaths keep being tested; simply topping up the lives would let every death
// slow the music further, until its tempo reaches 0, which a real game never can.
static void play_room(const char *run, int room, unsigned seed, int frames) {
    int f, hold = 0;

    rng = seed;

    video_pixel_fill(128 * WIDTH, 64 * WIDTH);
    game_reset();
    game_draw_status();
    gameLevel = room;
    itemCount = level_item_count();
    level_restore_items();
    miner_init();
    gameMode = GM_NORMAL;
    gamePaused = 0;
    game_action();

    for (f = 0; f < frames; f++) {
        if (hold-- <= 0) {
            static const int combos[] = {
                0, 1 << KEY_LEFT, 1 << KEY_RIGHT, 1 << KEY_JUMP,
                (1 << KEY_LEFT) | (1 << KEY_JUMP), (1 << KEY_RIGHT) | (1 << KEY_JUMP),
                1 << KEY_RIGHT, 1 << KEY_LEFT
            };
            keys = combos[next_rand() % 8];
            hold = 2 + (int)(next_rand() % 40);
        }
        if (gameLives < 2) game_reset();
        step();
        print_frame(run, f);
    }
}

// Runs inside a scratch directory that links to the game data, so the config and save
// files the game writes never touch the real ones.
static char scratch_dir[] = "/tmp/jswsimXXXXXX";

static void remove_scratch_dir(void) {
    char cmd[64];
    snprintf(cmd, sizeof cmd, "rm -rf %s", scratch_dir);
    if (system(cmd) != 0) fprintf(stderr, "sim: cannot remove %s\n", scratch_dir);
}

static void enter_scratch_dir(void) {
    static const char *links[] = {"gfx", "sfx", "levels.json"};
    char cwd[4096], src[4200];
    int  i;

    if (!getcwd(cwd, sizeof cwd) || !mkdtemp(scratch_dir) || chdir(scratch_dir) != 0) {
        fprintf(stderr, "sim: cannot create scratch directory\n");
        exit(1);
    }
    for (i = 0; i < 3; i++) {
        snprintf(src, sizeof src, "%s/%s", cwd, links[i]);
        if (symlink(src, links[i]) != 0) {
            fprintf(stderr, "sim: cannot link %s\n", src);
            exit(1);
        }
    }
    atexit(remove_scratch_dir);
}

int main(int argc, char *argv[]) {
    int  frames = argc > 1 ? atoi(argv[1]) : 2000;
    char run[16];
    int  room;

    enter_scratch_dir();

    TTF_Init();
    video_init();
    if (asset_problems()[0] != '\0') {
        fprintf(stderr, "sim: %s", asset_problems());
        return 1;
    }
    if (!game_data_load("levels.json")) {
        fprintf(stderr, "sim: levels.json: %s\n", game_data_error());
        return 1;
    }

    timer_set(&timerFlash, 25, TICKRATE * 8);

    // A long game from the real start room, wandering between rooms.
    play_room("start", THEBATHROOM, 1234u, frames * 10);

    for (room = 0; room < 60; room++) {
        snprintf(run, sizeof run, "R%02d", room);
        play_room(run, room, 1234u + (unsigned)room * 7919u, frames);
    }
    return 0;
}
