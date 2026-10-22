#include "common.h"
#include "video.h"
#include "game.h"
#include "audio.h"

static int      dieLevel;

static void die_drawer() {
    // die_ticker has taken dieLevel below 0 on the effect's last frame, which has no colour
    if (dieLevel < 0) {
        return;
    }
    video_pixel_ink_fill(0, 128 * WIDTH, dieLevel >> 1);
}

// While Willy dies, the playfield's paper is black and its ink this colour.
int die_get_ink(u8 *ink) {
    if (drawer != die_drawer) {
        return 0;
    }
    // on the last frame nothing is drawn, so the screen keeps the colour of dieLevel 0
    *ink = dieLevel < 0 ? 0 : dieLevel >> 1;
    return 1;
}

static void die_ticker() {
    if (dieLevel-- > 0) {
        return;
    }

    if (gameLives < 0) {
        action = gameover_action;
        return;
    }

    game_erase_life();

    miner_restore();

    audio_reduce_music_speed();

    action = game_action;
}

static void die_init() {
    gameLives--;

    dieLevel = 15;

    system_border(0x0);
    video_pixel_paper_fill(0, 128 * WIDTH, 0x0);

    audioPanX = minerWilly.x;
    audio_sfx(SFX_DIE);

    ticker = die_ticker;
}

void die_action() {
    responder = do_nothing;
    ticker = die_init;
    drawer = die_drawer;

    action = do_nothing;
}
