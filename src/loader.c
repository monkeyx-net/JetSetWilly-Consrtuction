#include "misc.h"
#include "video.h"
#include "audio.h"

static int      loaderTicks = 0;
static char     loaderText[25] = "\x1\x7\x2\x2" "JetSet Willy Loading";

static void do_loader_responder() {
    action = title_action;
}

static void do_loader_ticker() {
    if (videoFlash) {
        loaderText[1] = '\x7';
        loaderText[3] = '\x2';
    } else {
        loaderText[1] = '\x2';
        loaderText[3] = '\x7';
    }

    if (loaderTicks++ == 256) {
        action = title_action;
    }
}

static void do_loader_drawer3() {
    video_write_large(6 * 8, 11 * 8, loaderText);
}

static void do_loader_drawer2() {
    int row;

    if (audioMusicPlaying) {
        return;
    }

    // the yellow block behind the text: 22 cells by 4
    for (row = 80; row < 112; row++) {
        video_pixel_paper_fill(row * WIDTH + 5 * 8, 22 * 8, 0x6);
    }
    do_loader_drawer3();

    responder = do_loader_responder;
    ticker = do_loader_ticker;
    drawer = do_loader_drawer3;
}

static void do_loader_drawer1() {
    system_border(0x1);
    video_pixel_paper_fill(0, WIDTH * HEIGHT, 0x1);
    video_write(23 * 8 * WIDTH, "\x1\x1\x2\x7" "monkeyx");
    video_write(23 * 8 * WIDTH + WIDTH - video_text_width(__DATE__), "\x2\x0" __DATE__);

    audio_music(MUS_LOADER, MUS_PLAY);

    drawer = do_loader_drawer2;
}

void loader_action() {
    drawer = do_loader_drawer1;

    action = do_nothing;
}
