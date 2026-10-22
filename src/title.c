#include <stdio.h>

#include "common.h"
#include "video.h"
#include "audio.h"
#include "game.h"
#include "savestate.h"
#include "replay.h"

static int      logoColour = 0x2;   // the logo flashes between this and dark red

static char     textTicker[] = "      Press ENTER to Start                                JET-SET WILLY by Matthew Smith   1984 SOFTWARE PROJECTS Ltd                                Guide Willy to collect all the items around the house before Midnight so Maria will let you get to your bed                                O = Options   L = Load   U = Save   R = Record   F11 = Full screen                                Press ENTER to Start      ";

#define TITLE_KEYS  "O = Options   L = Load"

static int      textPos, textEnd = (int)sizeof(textTicker) - 33;
static int      titleCycles;    // colour cycles so far
static int      logoInk;        // the logo's colour as last drawn, or -1
static int      textFrame;
static u8       colourCycle;
static int      colourCycleAdj[6] = {1, 2, 3, 4, 5, 1};

static void game_start() {
    video_pixel_fill(128 * WIDTH, 64 * WIDTH);

    game_reset();
    game_draw_status();

    gameLevel = miner_start_room();
    itemCount = level_item_count();
    level_restore_items();

    miner_init();

    gameMode = GM_NORMAL;
    gamePaused = 0;

    game_action();
}

static void do_title_ticker() {
    if (audioMusicPlaying) {
        logoColour = videoFlash ? 0xb : 0x2;

        return;
    }

    colourCycle = colourCycleAdj[colourCycle];

    if (textPos < textEnd) {
        if (textFrame < 6) {
            textFrame += 2;
            return;
        }
        textPos++;
        textFrame = 0;

        return;
    }

    action = game_demo_action;
}

static void do_title_drawer() {
    // the picture and its logo are drawn by hires.c from gfx/sprites/title*.png
    if (audioMusicPlaying) {
        logoInk = logoColour;

        return;
    }

    if (colourCycle == 1) {
        system_border(video_cycle_colours());
        titleCycles++;
    }

    video_write_large(0, 0, "\x1\x1\x2\x7");
    video_write_large(-(textFrame & 6), 19 * 8, textTicker + textPos);
}

// The logo's colour as last drawn (-1: not yet) and the colour cycles so far, while the
// title is on screen.
int title_get_render(int *ink, int *cycles) {
    *ink = logoInk;
    *cycles = titleCycles;
    return drawer == do_title_drawer;
}

// options -------------------------------------------------------------------------
static int      optionLives, optionSlowMusic, optionSel, optionCount;  // lines: lives, music, then replay if there is one

// Writes text in the large font at a column and row of cells, in paper and ink. The colour
// codes are written on their own: paper 0 would end a formatted string.
static void write_large(int col, int row, char *codes, char *text) {
    video_write_large(col * 8, row * 8, codes);
    video_write_large(col * 8, row * 8, text);
}

// The time `minutes` after 7:00am, as the game clock shows it.
static void format_time(char *text, int size, int minutes) {
    int hour = (7 * 60 + minutes) / 60 % 24;

    snprintf(text, size, "%d:%02d%s", hour % 12 ? hour % 12 : 12, minutes % 60, hour < 12 ? "am" : "pm");
}

static void draw_options() {
    char text[32];

    video_pixel_fill(48 * WIDTH, 48 * WIDTH);
    write_large(5, 6, optionSel == 0 ? "\x1\x0\x2\x6" : "\x1\x0\x2\x5", "Lives");
    snprintf(text, sizeof text, "< %d >", optionLives);
    write_large(12, 6, "\x1\x0\x2\x7", text);
    write_large(5, 8, optionSel == 1 ? "\x1\x0\x2\x6" : "\x1\x0\x2\x5", "Music");
    write_large(12, 8, "\x1\x0\x2\x7", optionSlowMusic ? "< slows >" : "< steady >");
    if (optionCount > 2) {
        write_large(5, 10, optionSel == 2 ? "\x1\x0\x2\x6" : "\x1\x0\x2\x5", "Replay");
        write_large(12, 10, "\x1\x0\x2\x7", "play");
    }
}

static void do_options_responder() {
    if (gameInput == KEY_UP || gameInput == KEY_DOWN) {
        optionSel = (optionSel + (gameInput == KEY_UP ? optionCount - 1 : 1)) % optionCount;
        draw_options();
    } else if (gameInput == KEY_LEFT && optionSel == 0 && optionLives > 1) {
        optionLives--;
        draw_options();
    } else if (gameInput == KEY_RIGHT && optionSel == 0 && optionLives < MAX_LIVES) {
        optionLives++;
        draw_options();
    } else if ((gameInput == KEY_LEFT || gameInput == KEY_RIGHT) && optionSel == 1) {
        optionSlowMusic ^= 1;
        draw_options();
    } else if (gameInput == KEY_ENTER && optionSel == 2) {
        if (!replay_start_playback()) {
            write_large(12, 10, "\x1\x0\x2\x2", "damaged");
        }
    } else if (gameInput == KEY_DELETE && optionSel == 2) {
        replay_delete();
        optionCount = 2;
        optionSel = 0;
        draw_options();
    } else if (gameInput == KEY_ENTER) {
        gameConfigLives = optionLives;
        gameConfigSlowMusic = optionSlowMusic;
        game_config_save();
        action = title_action;
    } else if (gameInput == KEY_ESCAPE) {
        action = title_action;
    }
}

static void do_options_init() {
    char text[32];

    system_border(0x0);
    video_pixel_fill(0, WIDTH * HEIGHT);
    write_large(12, 1, "\x1\x0\x2\x5", "Options");

    draw_options();

    write_large(5, 13, "\x1\x0\x2\x4", "Best");
    snprintf(text, sizeof text, "%d of %d items", gameConfigBestItems, level_item_count());
    write_large(12, 13, "\x1\x0\x2\x7", text);
    write_large(5, 16, "\x1\x0\x2\x4", "Done");
    if (gameConfigBestTime < 0) {
        snprintf(text, sizeof text, "not yet");
    } else {
        format_time(text, sizeof text, gameConfigBestTime);
    }
    write_large(12, 16, "\x1\x0\x2\x7", text);

    video_write(168 * WIDTH + 8, "\x1\x0\x2\x3" "Up/Down choose   Left/Right change");
    video_write(177 * WIDTH + 8, "\x1\x0\x2\x3" "Enter keep or play   Del erase replay   Esc cancel");

    audio_play(MUS_STOP);
    ticker = do_nothing;
    drawer = do_nothing;
}

// The menu's state is set here, not in its init: a key can reach the responder first.
static void options_action() {
    optionLives = gameConfigLives;
    optionSlowMusic = gameConfigSlowMusic;
    optionSel = 0;
    optionCount = replay_exists() ? 3 : 2;
    responder = do_options_responder;
    ticker = do_options_init;
    drawer = do_nothing;
    action = do_nothing;
}

// load game -----------------------------------------------------------------------
static int      loadSlot;
static SNAPSHOT loadSnapshot;

static void draw_slots() {
    SAVE_INFO   info;
    char        text[80], time[16];
    int         slot;

    video_pixel_fill(40 * WIDTH, 120 * WIDTH);
    for (slot = 1; slot <= NUM_SLOTS; slot++) {
        int  row = 40 + (slot - 1) * 24;
        char *ink = slot == loadSlot ? "\x1\x0\x2\x6" : "\x1\x0\x2\x7";

        video_write(row * WIDTH + 16, ink);
        if (savestate_get_info(slot, &info)) {
            snprintf(text, sizeof text, "%d   %s", slot, level_get_name(info.room));
            video_write(row * WIDTH + 16, text);
            format_time(time, sizeof time, ((info.clock[1] % 12 + (info.clock[2] ? 12 : 0)) - 7) * 60 + info.clock[0]);
            snprintf(text, sizeof text, "%d items   %s", info.items, time);
            video_write((row + 9) * WIDTH + 32, text);
        } else {
            snprintf(text, sizeof text, "%d   %s", slot, savestate_exists(slot) ? "(damaged)" : "empty");
            video_write(row * WIDTH + 16, text);
        }
    }
}

static void load_start() {
    savestate_play(&loadSnapshot);
}

static void do_load_responder() {
    if (gameInput == KEY_UP) {
        loadSlot = (loadSlot + NUM_SLOTS - 2) % NUM_SLOTS + 1;
        draw_slots();
    } else if (gameInput == KEY_DOWN) {
        loadSlot = loadSlot % NUM_SLOTS + 1;
        draw_slots();
    } else if (gameInput == KEY_ENTER) {
        if (savestate_load(loadSlot, &loadSnapshot)) {
            action = load_start;
        }
    } else if (gameInput == KEY_DELETE) {
        savestate_delete(loadSlot);
        draw_slots();
    } else if (gameInput == KEY_ESCAPE) {
        action = title_action;
    }
}

static void do_load_init() {
    system_border(0x0);
    video_pixel_fill(0, WIDTH * HEIGHT);
    write_large(10, 1, "\x1\x0\x2\x5", "Load game");
    draw_slots();
    video_write(176 * WIDTH + 8, "\x1\x0\x2\x3" "Up/Down choose   Enter load   Del erase   Esc back");

    audio_play(MUS_STOP);
    ticker = do_nothing;
    drawer = do_nothing;
}

static void load_action() {
    loadSlot = 1;
    responder = do_load_responder;
    ticker = do_load_init;
    drawer = do_nothing;
    action = do_nothing;
}

static void do_title_responder() {
    if (gameInput == KEY_ENTER || system_is_joy_fire()) {
        action = game_start;
    } else if (gameInput == KEY_O) {
        action = options_action;
    } else if (gameInput == KEY_L) {
        action = load_action;
    } else if (gameInput == KEY_ESCAPE) {
        do_quit();
    }
}

static void do_title_init() {
    system_border(0x0);
    video_pixel_fill(0, WIDTH * HEIGHT);

    video_write_large(0, 0, "\x1\x0\x2\x4");
    video_write_large(0, 19 * 8, textTicker);
    video_write(176 * WIDTH + (WIDTH - video_text_width(TITLE_KEYS)) / 2, "\x1\x0\x2\x5" TITLE_KEYS);

    textPos = 0;
    textFrame = -1;
    colourCycle = 1;
    titleCycles = 0;
    logoInk = -1;

    audio_music(MUS_TITLE, MUS_PLAY);

    ticker = do_title_ticker;
}

void title_action() {
    replay_stop();
    responder = do_title_responder;
    ticker = do_title_init;
    drawer = do_title_drawer;

    action = do_nothing;
}
