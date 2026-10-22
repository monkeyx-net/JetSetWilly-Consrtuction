#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "misc.h"
#include "video.h"
#include "game.h"
#include "savestate.h"
#include "replay.h"

// A replay is the snapshot taken when recording started, then an entry per frame: the
// keys the game polls (left, right, jump) and up to two keys pressed in that frame, which
// the responders saw. Keys that would save, record or leave are kept only as "a key was
// pressed", which is what the game's inactivity count needs. A third key pressed within
// the same 1/60 s is not kept.

#define REPLAY_FILE     "replay.dat"
#define BIT_LEFT        1
#define BIT_RIGHT       2
#define BIT_JUMP        4
#define TOUCH           (KEY_NONE + 1)
#define EVENT_BITS      7
#define OSD_POS         (139 * WIDTH + 216)

int             replayMode = REPLAY_NONE;

static SNAPSHOT start;
static int      *frames, frameCount, frameCap, framePos;
static int      events[2], eventCount;
static int      keys;           // playback: the keys of this frame
static int      osdShown;

static void push(int value) {
    if (frameCount == frameCap) {
        frameCap = frameCap ? frameCap * 2 : 4096;
        frames = realloc(frames, sizeof *frames * (size_t)frameCap);
    }
    frames[frameCount++] = value;
}

void replay_start_recording() {
    savestate_capture(&start);
    frameCount = 0;
    eventCount = 0;
    replayMode = REPLAY_RECORDING;
}

static void save_file() {
    FILE    *f = fopen(REPLAY_FILE, "w");
    int     i;

    if (!f) return;
    savestate_write(f, &start);
    fprintf(f, "\nframes=%d\ninput=", frameCount);
    for (i = 0; i < frameCount; i++) {
        fprintf(f, "%s%d", i ? "," : "", frames[i]);
    }
    fputc('\n', f);
    fclose(f);
}

// Ends recording, saving the replay, or playback. Leaving the game for the title does too.
void replay_stop() {
    if (replayMode == REPLAY_RECORDING) {
        save_file();
    }
    replayMode = REPLAY_NONE;
}

static void play_action() {
    savestate_play(&start);
    framePos = 0;
    keys = 0;
    replayMode = REPLAY_PLAYING;
}

// Reads replay.dat and starts playing it. Returns 0 if it is missing or damaged.
int replay_start_playback() {
    FILE    *f = fopen(REPLAY_FILE, "r");
    char    key[16];
    int     n = -1, ok, value;

    if (!f) return 0;
    ok = savestate_read(f, &start);
    frameCount = 0;
    // the input line is long, so it is read a number at a time
    while (ok && fscanf(f, " %15[a-z]=", key) == 1) {
        if (!strcmp(key, "frames")) {
            if (fscanf(f, "%d", &n) != 1) break;
        } else if (!strcmp(key, "input")) {
            while (fscanf(f, "%d", &value) == 1) {
                push(value);
                if (fgetc(f) != ',') break;
            }
        }
    }
    fclose(f);
    if (!ok || n != frameCount) return 0;

    action = play_action;
    return 1;
}

// Every key pressed goes through here. While a replay plays, the player's keys are not
// used: R or Escape ends it. While recording, the key is kept for this frame.
int replay_input(int input) {
    if (replayMode == REPLAY_PLAYING) {
        if (input == KEY_R || input == KEY_ESCAPE) {
            replayMode = REPLAY_NONE;
            action = title_action;
        }
        return KEY_NONE;
    }
    if (replayMode == REPLAY_RECORDING && eventCount < 2) {
        events[eventCount++] = input == KEY_R || input == KEY_U || input == KEY_ESCAPE ? TOUCH : input;
    }
    return input;
}

// Once a frame, after the keys and before the ticker: records the frame, or plays it back.
void replay_tick() {
    int value, i, event;

    if (replayMode == REPLAY_RECORDING) {
        value = (system_is_key(KEY_LEFT) || system_is_joy_left() ? BIT_LEFT : 0) |
                (system_is_key(KEY_RIGHT) || system_is_joy_right() ? BIT_RIGHT : 0) |
                (system_is_key(KEY_JUMP) || system_is_joy_fire() ? BIT_JUMP : 0);
        for (i = 0; i < eventCount; i++) {
            value |= (events[i] + 1) << (3 + i * EVENT_BITS);
        }
        push(value);
        eventCount = 0;
    } else if (replayMode == REPLAY_PLAYING) {
        if (savestate_pending()) {
            return;     // the frame that sets the room up, before recording's first frame
        }
        if (framePos == frameCount) {
            replayMode = REPLAY_NONE;
            action = title_action;
            return;
        }
        value = frames[framePos++];
        keys = value & 7;
        for (i = 0; i < 2; i++) {
            event = (value >> (3 + i * EVENT_BITS) & ((1 << EVENT_BITS) - 1)) - 1;
            if (event == TOUCH) {
                game_input_seen();
            } else if (event >= 0) {
                gameInput = event;
                responder();
            }
        }
        gameInput = KEY_NONE;
    }
}

int replay_is_key(int key) {
    return (key == KEY_LEFT && keys & BIT_LEFT) || (key == KEY_RIGHT && keys & BIT_RIGHT) ||
           (key == KEY_JUMP && keys & BIT_JUMP);
}

// "REC" (flashing) or "REPLAY" in the status bar.
void replay_draw_osd() {
    if (replayMode == REPLAY_RECORDING) {
        video_write(OSD_POS, videoFlash ? "\x1\x0\x2\x2" "REC   " : "\x1\x0\x2\x0" "REC   ");
        osdShown = 1;
    } else if (replayMode == REPLAY_PLAYING) {
        video_write(OSD_POS, "\x1\x0\x2\x4" "REPLAY");
        osdShown = 1;
    } else if (osdShown) {
        int row;

        for (row = 0; row < 8; row++) {
            video_pixel_fill(OSD_POS + row * WIDTH, WIDTH - 216);
        }
        osdShown = 0;
    }
}

int replay_exists() {
    FILE *f = fopen(REPLAY_FILE, "r");

    if (!f) return 0;
    fclose(f);
    return 1;
}

void replay_delete() {
    remove(REPLAY_FILE);
}
