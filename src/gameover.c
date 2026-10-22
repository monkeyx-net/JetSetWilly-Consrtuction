#include "common.h"
#include "video.h"
#include "audio.h"
#include "game.h"

static int      bootTicks;

static char     textGame[18] = "\x1\x0\x2\x0" "G " "\x2\x0" "a " "\x2\x0" "m " "\x2\x0" "e";
static char     textOver[18] = "\x1\x0\x2\x0" "O " "\x2\x0" "v " "\x2\x0" "e " "\x2\x0" "r";

static void gameover_ticker() {
    int c = bootTicks >> 2;

    textGame[3] = c++ & 0x7;
    textGame[7] = c++ & 0x7;
    textGame[11] = c++ & 0x7;
    textGame[15] = c++ & 0x7;
    textOver[3] = c++ & 0x7;
    textOver[7] = c++ & 0x7;
    textOver[11] = c++ & 0x7;
    textOver[15] = c++ & 0x7;

    bootTicks++;

    if (bootTicks < 256) {
        return;
    }

    action = title_action;
}

static void gameover_init() {
    system_border(0x0);
    video_pixel_fill(0, 128 * WIDTH);
    bootTicks = 0;

    audio_play(MUS_STOP);
    audio_sfx(SFX_GAMEOVER);

    ticker = gameover_ticker;
}

int gameover_get_render(GAMEOVER_RENDER *render) {
    *render = (GAMEOVER_RENDER){bootTicks, {7 * 8, 18 * 8}, 6 * 8, {textGame, textOver}};
    return ticker == gameover_ticker;
}

void gameover_action() {
    responder = do_nothing;
    ticker = gameover_init;
    drawer = do_nothing;    // hires.c draws the screen from gfx/sprites/gameover.png

    action = do_nothing;
}
