#include <string.h>

#include "misc.h"
#include "audio.h"
#include "video.h"

#include "game.h"
#include "savestate.h"
#include "replay.h"

static int      gameMusic = MUS_PLAY;

static int      levelBorder[ROOMS];

static char     gameScoreItems;
static char     gameScoreClock[3];
static EVENT    do_clock_update;

static int      gameInactivityTimer;

#define SAVED_POS       ((19 * 8) * WIDTH + 136)

static int      savedTimer;     // frames left showing "Saved in slot N"

static u8       lifeInk[] = {0x2, 0x4, 0x6, 0x1, 0x3, 0x5, 0x7};
static int      livesDrawn, livesFrame;     // the life figures as last drawn
static int      pauseCycles;                // colour cycles since the game paused

int      gameFrame;
static TIMER    gameTimer;

int             gamePaused = 0;
int             gameLevel;
int             gameLives;
int             gameClockTicks;
int             gameMode;

int             itemCount;

static void do_draw_clock() {
    char    text[24] = "\x1\x0\x2\x7" " " "\x2\x6" " " "\x2\x5" ":" "\x2\x4" " " "\x2\x3" " " "\x2\x2" " " "\x2\x1" "m";

    text[19] = gameScoreClock[2] ? 'p' : 'a';
    text[16] = (gameScoreClock[0] % 10) + '0';
    text[13] = (gameScoreClock[0] / 10) + '0';
    text[7] = (gameScoreClock[1] % 10) + '0';
    if (gameScoreClock[1] > 9) {
        text[4] = (gameScoreClock[1] / 10) + '0';
    }

    video_write_large(WIDTH - 60, STATUS, text);

    do_clock_update = do_nothing;
}

static void draw_items() {
    char    text[9] = "\x1\x0\x2\x6" " " "\x2\x7" " ";

    text[7] = (gameScoreItems % 10) + '0';
    if (gameScoreItems > 9) {
        text[4] = (gameScoreItems / 10) + '0';
    }

    video_write_large(6 * 8 + 4, STATUS, text);
}

static void draw_lives() {
    int l;

    for (l = 0; l < gameLives; l++) {
        miner_draw_seq_sprite(LIVES + l * 16, 0x0, lifeInk[l]);
    }
    livesDrawn = gameLives;
    livesFrame = miner_seq_frame();
}

// Rubs out the life figure Willy has just lost.
void game_erase_life() {
    int row;

    for (row = 0; row < 16; row++) {
        video_pixel_fill(LIVES + gameLives * 16 + row * WIDTH, 16);
    }
    livesDrawn = gameLives;
}

// The life figures in the status bar: how many, their willy_sprite frame and their inks.
int game_get_lives_render(int *frame, const u8 **ink) {
    *frame = livesFrame;
    *ink = lifeInk;
    return livesDrawn;
}

void game_draw_status() {
    video_pixel_paper_fill(128 * WIDTH, 64 * WIDTH, 0x0);
    video_pixel_ink_fill(129 * WIDTH, 8 * WIDTH, 0x6);

    video_write_large(4, STATUS, "\x1\x0\x2\x1" "I" "\x2\x2" "t" "\x2\x3" "e" "\x2\x4" "m" "\x2\x5" "s");
    draw_items();

    do_draw_clock();

    draw_lives();
}

void game_change_level(int dir) {
    int     level = level_dir(dir);

    if (dir == R_ABOVE) {
        if ((level == THEDRIVE && minerWilly.x > 22 && minerWilly.x < 32) || (level == FIRSTLANDING && minerWilly.x > 182)) {
            minerWilly.air = 2;
            return;
        }
    }

    gameLevel = level;

    switch (dir) {
      case R_ABOVE:
        minerWilly.y = 13 * 8;
        minerWilly.x = (minerWilly.tile & 31) * 8;
        minerWilly.tile = 13 * 32 + (minerWilly.tile & 31);
        minerWilly.align = 4;
        minerWilly.air = 0;
        break;

      case R_RIGHT:
        minerWilly.x = 0;
        minerWilly.tile &= ~31;
        break;

      case R_BELOW:
        if (minerWilly.air < 11) {
            minerWilly.air = 2;
        }

        minerWilly.y = 0;
        minerWilly.tile &= 31;
        break;

      case R_LEFT:
        minerWilly.x = 30 * 8;
        minerWilly.tile |= 30;
        break;
    }

    game_init_room();
}

static void clock_ticker() {
    if (gameClockTicks++ < 256) {
        return;
    }

    gameClockTicks = 0;

    gameScoreClock[0]++;
    if (gameScoreClock[0] == 60) {
        gameScoreClock[0] = 0;
        gameScoreClock[1]++;
        if (gameScoreClock[1] == 12) {
            gameScoreClock[2] = 1 - gameScoreClock[2];
            if (gameScoreClock[2] == 0 && gameMode < GM_MARIA) {
                action = gameover_action;
            }
        } else if (gameScoreClock[1] == 13) {
            gameScoreClock[1] = 1;
        }
    }

    do_clock_update = do_draw_clock;
}


// Shows "Saved in slot N" in the status bar for 2 seconds; 0 says the save failed.
void game_show_saved(int slot) {
    char text[24] = "\x1\x0\x2\x7" "Saved in slot  ";

    if (slot) {
        text[18] = (char)('0' + slot);
    } else {
        memcpy(text + 4, "Cannot save   ", 15);
    }
    video_write(SAVED_POS, text);
    savedTimer = 2 * TICKRATE;
}

void game_get_save(GAME_SAVE *save) {
    *save = (GAME_SAVE){gameLevel, gameLives, itemCount, gameMode,
                        {gameScoreClock[0], gameScoreClock[1], gameScoreClock[2]}, gameClockTicks, gameScoreItems,
                        gameTimer.acc, gameMusic, audio_music_deaths(), gameInactivityTimer};
}

// Everything but the room and the timer; after game_reset.
void game_set_save(const GAME_SAVE *save) {
    int i;

    gameLives = save->lives;
    itemCount = save->itemsLeft;
    gameMode = save->mode;
    for (i = 0; i < 3; i++) {
        gameScoreClock[i] = (char)save->clock[i];
    }
    gameClockTicks = save->clockTicks;
    gameScoreItems = (char)save->scoreItems;
    gameMusic = save->music;
    audio_play(gameMusic);
    for (i = 0; i < save->deaths; i++) {
        audio_reduce_music_speed();
    }
}

// The game timer's phase (5 frames to a tick) and the inactivity count; after the room is
// set up. The restored game was saved after its room was drawn, so nothing is drawn (or
// checked) until the next tick, as in the game between ticks.
void game_set_timer(int acc, int inactive) {
    gameTimer.acc = acc;
    gameInactivityTimer = inactive;
    gameFrame = 0;
}

// A key was pressed: as do_game_responder notes for any key.
void game_input_seen() {
    gameInactivityTimer = 0;
}

void game_set_border(int room, int border) {
    levelBorder[room] = border;
}

// Minutes after 7:00am on the game clock.
static int clock_minutes() {
    int hour = gameScoreClock[1] % 12 + (gameScoreClock[2] ? 12 : 0);

    return (hour - 7) * 60 + gameScoreClock[0];
}

// Willy has reached the toilet: keeps the time if it is the best.
static void game_note_finish() {
    int minutes = clock_minutes();

    if (gameConfigBestTime < 0 || minutes < gameConfigBestTime) {
        gameConfigBestTime = minutes;
        game_config_save();
    }
}

void game_got_item() {
    gameScoreItems++;
    draw_items();

    if (gameScoreItems > gameConfigBestItems) {
        gameConfigBestItems = gameScoreItems;
        game_config_save();
    }

    if (--itemCount == 0) {
        gameMode = GM_MARIA;
    }

    audioPanX = minerWilly.x;
    audio_sfx(SFX_ITEM);
}

static void do_pause_drawer() {
    if (gamePaused == 16 * 5) {
        level_set_border();
        video_cycle_colours();
        pauseCycles++;
    }
}

// While paused, how many times every colour on screen has moved on 3; else -1.
int game_pause_cycles() {
    return drawer == do_pause_drawer ? pauseCycles : -1;
}

static void do_pause_ticker() {
    if (gamePaused++ == 16 * 5) {
        gamePaused = 1;
    }
}

static void do_game_drawer() {
    if (gameMusic == MUS_PLAY) {
        draw_lives();
    }

    if (savedTimer > 0 && --savedTimer == 0) {
        int row;

        for (row = 0; row < 8; row++) {
            video_pixel_fill(SAVED_POS + row * WIDTH, WIDTH - 136);
        }
    }

    if (gameFrame == 0) {
        return;
    }

    level_drawer();
    npcs_drawer();

    if (gameMode == GM_TOILET) {
        return;
    }

    miner_drawer();
    rope_drawer();

    do_clock_update();
}

static void do_draw_once() {
    do_game_drawer();

    drawer = do_nothing;
}

// demo ----------------------------------------------------------------------------
// The title's attract mode: each room in turn for about 5 seconds, its NPCs and rope
// moving, without Willy. Any key, or the last room, goes back to the title.
#define DEMO_TICKS  64

static int      demoTicks;

static void do_demo_drawer() {
    if (gameFrame == 0) {
        return;
    }
    level_drawer();
    npcs_drawer();
    rope_drawer();
}

static void demo_room(void);

static void do_demo_ticker() {
    gameFrame = timer_update(&gameTimer);
    if (gameFrame == 0) {
        return;
    }
    level_ticker();
    npcs_ticker();
    rope_ticker();

    if (++demoTicks < DEMO_TICKS) {
        return;
    }
    demoTicks = 0;
    if (++gameLevel == ROOMS) {
        action = title_action;
    } else {
        action = demo_room;
    }
}

static void do_demo_responder() {
    action = title_action;
}

static void demo_room() {
    game_init_room();
    ticker = do_demo_ticker;
    drawer = do_demo_drawer;
}

void game_demo_action() {
    video_pixel_fill(128 * WIDTH, 64 * WIDTH);
    game_reset();
    game_draw_status();
    itemCount = level_item_count();
    level_restore_items();
    gameMode = GM_NORMAL;
    gamePaused = 0;
    gameLevel = 0;
    demoTicks = 0;
    responder = do_demo_responder;
    demo_room();
}

int game_is_demo() {
    return drawer == do_demo_drawer;
}

// Whether the playfield shows the game: not paused, between rooms or on another screen.
int game_is_playing() {
    return drawer == do_game_drawer || drawer == do_draw_once || drawer == do_demo_drawer;
}

static void do_game_ticker() {
    if (gameMusic == MUS_STOP && gameInactivityTimer++ == 256 * 5 && gameMode < GM_RUNNING) {
        game_pause(1);

        return;
    }

    if (gameMusic == MUS_PLAY) {
        miner_inc_seq();
    }

    gameFrame = timer_update(&gameTimer);
    if (gameFrame == 0) {
        return;
    }

    level_ticker();
    npcs_ticker();

    if (gameMode == GM_TOILET) {
        if (gameClockTicks++ == 256) {
            action = title_action;
        }

        return;
    }

    miner_ticker();

    if (gameMode == GM_RUNNING) {
        minerWilly.frame |= 1;

        if (minerWilly.x == 224 && gameLevel == THEBATHROOM) {
            gameMode = GM_TOILET;
            game_note_finish();
            npcs_flush();
            gameClockTicks = 0;
        }

        return;
    }

    if (gameMode == GM_MARIA && gameLevel == MASTERBEDROOM) {
        if (minerWilly.air == 0 && minerWilly.x == 40) {
            gameMode = GM_RUNNING;
        }
    }

    rope_ticker();

    clock_ticker();
}

void game_pause(int state) {
    if (gamePaused == state || gameMode >= GM_RUNNING) {
        return;
    }

    gamePaused = state;
    pauseCycles = 0;

    if (gamePaused) {
        ticker = do_pause_ticker;
        drawer = do_pause_drawer;
        audio_play(MUS_STOP);
    } else {
        ticker = do_game_ticker;
        drawer = do_game_drawer;
        audio_play(gameMusic);

        gameInactivityTimer = 0;
        game_draw_status();
        system_border(levelBorder[gameLevel]);
    }
}

static void do_game_responder() {
    gameInactivityTimer = 0;

    if (gameInput == KEY_PAUSE) {
        game_pause(gamePaused ? 0 : 1);
    } else if (gameInput == KEY_MUTE) {
        gameMusic = gameMusic == MUS_PLAY ? MUS_STOP : MUS_PLAY;
        audio_play(gameMusic);

        game_pause(0);
    } else if (gameInput == KEY_ESCAPE) {
        action = title_action;
    } else if (gameInput == KEY_U) {
        // not before the room is set up (after a death), whose NPCs would be saved as they were
        if (ticker != game_init_room) {
            game_show_saved(savestate_save_next());
        }
    } else if (gameInput == KEY_R) {
        // a replay starts unpaused, from a room that is set up
        if (replayMode == REPLAY_RECORDING) {
            replay_stop();
        } else if (!gamePaused && ticker != game_init_room) {
            replay_start_recording();
        }
    } else {
        game_pause(0);
    }
}

void game_init_room() {
    level_init();
    npcs_init();
    rope_init();
    system_border(levelBorder[gameLevel]);
    miner_save();

    minerAttrSplit = 6;
    if (gameLevel == SWIMMINGPOOL) {
        minerAttrSplit = 5;
    }

    timer_set(&gameTimer, 12, TICKRATE);
    gameFrame = 1;
    gameInactivityTimer = 0;

    minerWillyRope = 0;

    if (gamePaused) {
        ticker = do_nothing;
        drawer = do_draw_once;
    } else {
        ticker = do_game_ticker;
    }

    action = do_nothing;

    savestate_apply_pending();
}

void game_reset() {
    gameScoreItems = 0;

    gameScoreClock[0] = 0;
    gameScoreClock[1] = 7;
    gameScoreClock[2] = 0;
    do_clock_update = do_draw_clock;

    gameClockTicks = 0;

    gamePaused = 0;

    miner_set_seq(0, 20);
    gameLives = gameConfigLives;

    audio_music(MUS_GAME, gameMusic);
}

void game_action() {
    responder = do_game_responder;
    ticker = game_init_room;
    drawer = do_game_drawer;
}
