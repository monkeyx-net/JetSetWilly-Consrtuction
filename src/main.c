#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "misc.h"
#include "video.h"
#include "audio.h"
#include "gamedata.h"
#include "hires.h"
#include "assets.h"
#include "savestate.h"
#include "replay.h"

static SDL_Window           *sdlWindow;
static SDL_Renderer         *sdlRenderer;
static SDL_Texture          *sdlTexture, *sdlTarget;
static SDL_Surface          *sdlSurface;
static SDL_Rect             sdlViewport;
static int                  multiply;

static const u8             *keyState;
static SDL_GameController   *controller;

const COLOUR                *sysBorder = &videoColour[0];

static int                  gameRunning = 1;
static int                  isFullscreen = 1;
static int                  windowScale = 3;
static int                  noSticks = 0;
static const char           *screenshotPath = NULL;
static int                  screenshotFrames = 0;

static TIMER                timerFlash;
#ifndef __EMSCRIPTEN__
static Uint64               tickLast, tickAcc;
static int                  tickSlept;
#endif

int                         gameInput;

int                         videoFlash = 0;

EVENT                       action = loader_action;
EVENT                       responder = do_nothing;
EVENT                       ticker = do_nothing;
EVENT                       drawer = do_nothing;

// the keys system_is_key polls, by KEY_*
static const SDL_Keycode    sdlKey[] = {SDLK_LEFT, SDLK_RIGHT, SDLK_SPACE};

void do_nothing() {
}

void do_quit() {
    gameRunning = 0;
    drawer = do_nothing;
    ticker = do_nothing;
}

void system_set_pixel(int point, int index) {
    Uint8   *pixel = (Uint8 *)sdlSurface->pixels;

    pixel += (point / WIDTH) * sdlSurface->pitch;
    pixel += (point & 255) * sdlSurface->format->BytesPerPixel;

    *pixel++ = videoColour[index].b;
    *pixel++ = videoColour[index].g;
    *pixel++ = videoColour[index].r;
}

// game controller ---------------------------------------------------------------
// One controller at a time: the first found, or the next when it is unplugged.
static void ctrl_open(int index) {
    if (!controller && SDL_IsGameController(index)) {
        controller = SDL_GameControllerOpen(index);
    }
}

static void ctrl_close(SDL_JoystickID id) {
    int i;

    if (!controller || SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller)) != id) {
        return;
    }
    SDL_GameControllerClose(controller);
    controller = NULL;
    for (i = 0; i < SDL_NumJoysticks(); i++) {
        ctrl_open(i);
    }
}

static int ctrl_button(SDL_GameControllerButton button) {
    return controller && SDL_GameControllerGetButton(controller, button);
}

static int ctrl_axis_x() {
    return controller ? SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX) : 0;
}

int system_is_joy_left() {
    if (replayMode == REPLAY_PLAYING) return 0;
    return ctrl_button(SDL_CONTROLLER_BUTTON_DPAD_LEFT) || ctrl_axis_x() < -8000;
}

int system_is_joy_right() {
    if (replayMode == REPLAY_PLAYING) return 0;
    return ctrl_button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || ctrl_axis_x() > 8000;
}

int system_is_joy_fire() {
    if (replayMode == REPLAY_PLAYING) return 0;
    return ctrl_button(SDL_CONTROLLER_BUTTON_A) || ctrl_button(SDL_CONTROLLER_BUTTON_B);
}

int system_is_key(int key) {
    if (replayMode == REPLAY_PLAYING) {
        return replay_is_key(key);
    }
    if (key < 0 || key >= (int)(sizeof sdlKey / sizeof sdlKey[0])) {
        return 0;
    }
    return keyState[SDL_GetScancodeFromKey(sdlKey[key])];
}

int system_rnd() {
    return rand();
}

void system_border(int index) {
    sysBorder = &videoColour[index];
}

// display -------------------------------------------------------------------------
// Fits the viewport into the renderer's output and recreates the render target. The frame is
// drawn into the target at a whole-number scale, then copied to the viewport: 1:1 when that
// scale fits, otherwise shrunk with smooth filtering so every pixel stays the same size.
static void set_viewport(void) {
    int w, h;

    SDL_GetRendererOutputSize(sdlRenderer, &w, &h);
    multiply = video_viewport(w, h, &sdlViewport.x, &sdlViewport.y, &sdlViewport.w, &sdlViewport.h);
    if (sdlTarget) {
        SDL_DestroyTexture(sdlTarget);
    }
    sdlTarget = SDL_CreateTexture(sdlRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, WIDTH * multiply, HEIGHT * multiply);
    if (sdlTarget) {
        SDL_SetTextureScaleMode(sdlTarget, sdlViewport.w == WIDTH * multiply ? SDL_ScaleModeNearest : SDL_ScaleModeLinear);
    }
}

// Switches between fullscreen (the desktop's size) and a window of windowScale.
static void apply_display_mode(int fullscreen) {
    isFullscreen = fullscreen;
    if (fullscreen) {
        SDL_SetWindowFullscreen(sdlWindow, SDL_WINDOW_FULLSCREEN_DESKTOP);
    } else {
        SDL_SetWindowFullscreen(sdlWindow, 0);
        SDL_SetWindowSize(sdlWindow, WIDTH * windowScale, HEIGHT * windowScale);
        SDL_SetWindowPosition(sdlWindow, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    set_viewport();
}

// Loads the levels and checks every asset the game needs. If anything is missing or wrong,
// shows what and returns 0: the game does not run with parts of it missing.
static int game_ready(const char *levels) {
    char message[2400];

    if (!game_data_load(levels)) {
        snprintf(message, sizeof message, "levels.json: %s", game_data_error());
    } else {
        hires_check_sheets();
        if (asset_problems()[0] == '\0') return 1;
        snprintf(message, sizeof message, "%s", asset_problems());
    }
    SDL_Log("Cannot start: %s", message);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Jet Set Willy cannot start", message, sdlWindow);
    return 0;
}

// Polls one event and turns keys and controller buttons into gameInput. The window size
// and the fullscreen key (F11) are handled here.
static int system_get_event() {
    SDL_Event   event;

    gameInput = KEY_NONE;

    if (SDL_PollEvent(&event) == 0) {
        return 0;
    }

    if (event.type == SDL_QUIT) {
        do_quit();
        return 1;
    }

    if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
        set_viewport();
        return 1;
    }

    if (!noSticks && event.type == SDL_CONTROLLERDEVICEADDED) {
        ctrl_open(event.cdevice.which);
        return 1;
    }

    if (!noSticks && event.type == SDL_CONTROLLERDEVICEREMOVED) {
        ctrl_close(event.cdevice.which);
        return 1;
    }

    if (!noSticks && event.type == SDL_CONTROLLERBUTTONDOWN) {
        switch (event.cbutton.button) {
          case SDL_CONTROLLER_BUTTON_DPAD_LEFT:     gameInput = KEY_LEFT;   break;
          case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:    gameInput = KEY_RIGHT;  break;
          case SDL_CONTROLLER_BUTTON_DPAD_UP:       gameInput = KEY_UP;     break;
          case SDL_CONTROLLER_BUTTON_DPAD_DOWN:     gameInput = KEY_DOWN;   break;
          case SDL_CONTROLLER_BUTTON_A:
          case SDL_CONTROLLER_BUTTON_START:         gameInput = KEY_ENTER;  break;
          case SDL_CONTROLLER_BUTTON_BACK:          gameInput = KEY_ESCAPE; break;
          case SDL_CONTROLLER_BUTTON_X:
          case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  gameInput = KEY_PAUSE;  break;
          case SDL_CONTROLLER_BUTTON_Y:
          case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: gameInput = KEY_MUTE;   break;
          default:                                  gameInput = KEY_ELSE;   break;
        }
        return 1;
    }

    if (event.type != SDL_KEYDOWN) {
        return 1;
    }

    if (event.key.repeat) {
        return 1;
    }

    switch (event.key.keysym.sym) {
      case SDLK_F11:
        apply_display_mode(!isFullscreen);
        break;

      case SDLK_RETURN:
        gameInput = KEY_ENTER;
        break;

      case SDLK_ESCAPE:
        gameInput = KEY_ESCAPE;
        break;

      case SDLK_PAUSE:
      case SDLK_TAB:
        gameInput = KEY_PAUSE;
        break;

      case SDLK_LALT:
      case SDLK_RALT:
        gameInput = KEY_MUTE;
        break;

      case SDLK_LEFT:
        gameInput = KEY_LEFT;
        break;

      case SDLK_RIGHT:
        gameInput = KEY_RIGHT;
        break;

      case SDLK_UP:
        gameInput = KEY_UP;
        break;

      case SDLK_DOWN:
        gameInput = KEY_DOWN;
        break;

      case SDLK_DELETE:
        gameInput = KEY_DELETE;
        break;

      default:
        if (event.key.keysym.sym >= SDLK_a && event.key.keysym.sym <= SDLK_z) {
            gameInput = KEY_A + (event.key.keysym.sym - SDLK_a);
        } else {
            gameInput = KEY_ELSE;
        }
    }

    return 1;
}

// Saves what the window shows as a PNG.
static void save_screenshot() {
    int         w, h;
    SDL_Surface *s;

    SDL_GetRendererOutputSize(sdlRenderer, &w, &h);
    s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 24, SDL_PIXELFORMAT_RGB24);
    if (s && SDL_RenderReadPixels(sdlRenderer, NULL, SDL_PIXELFORMAT_RGB24, s->pixels, s->pitch) == 0) {
        if (IMG_SavePNG(s, screenshotPath) != 0) {
            SDL_Log("Cannot save %s: %s", screenshotPath, IMG_GetError());
        }
    }
    SDL_FreeSurface(s);
}

// Runs the frames due (action, input, ticker, drawer), then draws the low-res screen with
// the hi-res playfield over it.
static void main_loop_iteration() {
#ifdef __EMSCRIPTEN__
    int frame = 1;

    if (!gameRunning) {
        emscripten_cancel_main_loop();
        return;
    }
#else
    // Paced by the clock, not vsync: a window's vsync may be ignored, or run at another rate.
    // A present that comes within 10% of a tick counts as exactly one, to absorb vsync jitter
    // (not after a sleep: that time is measured, and must count in full).
    Uint64 freq = SDL_GetPerformanceFrequency(), period = freq / TICKRATE;
    Uint64 now = SDL_GetPerformanceCounter(), delta = now - tickLast;
    Uint32 ms;
    int    frame;

    tickLast = now;
    if (!tickSlept && delta > period - period / 10 && delta < period + period / 10) {
        delta = period;
    }
    tickSlept = 0;
    tickAcc += delta;
    frame = (int)(tickAcc / period);
    tickAcc -= frame * period;
    // after a stall, don't race to catch up
    if (frame > 4) {
        frame = 4;
        tickAcc = 0;
    }
    // nothing has changed: sleep until the next tick rather than draw the same screen again
    if (frame == 0) {
        ms = (Uint32)((period - tickAcc) * 1000 / freq);
        SDL_Delay(ms > 0 ? ms : 1);
        tickSlept = 1;
        return;
    }
#endif

    if (screenshotPath) {
        screenshotFrames -= frame;
    }

    SDL_LockTextureToSurface(sdlTexture, NULL, &sdlSurface);

    while (frame--) {
        audio_update();
        action();

        while (system_get_event()) {
            if (gameInput != KEY_NONE && (gameInput = replay_input(gameInput)) != KEY_NONE) {
                responder();
            }
        }

        replay_tick();
        ticker();
        drawer();
        replay_draw_osd();

        videoFlash ^= timer_update(&timerFlash);
    }

    SDL_UnlockTexture(sdlTexture);

    SDL_SetRenderDrawColor(sdlRenderer, sysBorder->r, sysBorder->g, sysBorder->b, 0xff);
    SDL_RenderClear(sdlRenderer);
    SDL_SetRenderTarget(sdlRenderer, sdlTarget);
    SDL_RenderCopy(sdlRenderer, sdlTexture, NULL, NULL);
    hires_render(sdlRenderer, &(SDL_Rect){0, 0, WIDTH * multiply, HEIGHT * multiply});
    SDL_SetRenderTarget(sdlRenderer, NULL);
    SDL_RenderCopy(sdlRenderer, sdlTarget, NULL, &sdlViewport);

    if (screenshotPath && screenshotFrames <= 0) {
        save_screenshot();
        do_quit();
    }

    SDL_RenderPresent(sdlRenderer);
}

#ifdef __EMSCRIPTEN__
static EM_BOOL on_resize(int type, const EmscriptenUiEvent *e, void *data) {
    (void)type;
    (void)data;
    SDL_SetWindowSize(sdlWindow, e->windowInnerWidth, e->windowInnerHeight);
    return EM_FALSE;
}

// The game only starts once levels.json has been fetched (so the editor can swap it).
static void levels_loaded(void *arg, void *buf, int size) {
    FILE *f = fopen("/levels_live.json", "wb");

    (void)arg;
    if (f) {
        fwrite(buf, 1, (size_t)size, f);
        fclose(f);
    }
    if (game_ready("/levels_live.json")) {
        // 60 frames a second whatever the display's refresh rate
        emscripten_set_main_loop(main_loop_iteration, TICKRATE, 1);
    }
}

static void levels_failed(void *arg) {
    (void)arg;
    SDL_Log("Cannot download levels.json");
}
#endif

static int usage(const char *name) {
    printf("Usage: %s [OPTIONS]\n\n"
           "Options:\n"
           "  -h,  --help              Show this help and exit\n"
           "  -w,  --window            Start in a window (default: fullscreen)\n"
           "  -s,  --scale N           Window scale 1-8 (default: 3, implies --window)\n"
           "       --screenshot PATH   Save a PNG of the window after 400 frames and exit\n"
           "                           (implies --window)\n"
           "  -ns, --nosticks          Disable game controller support\n", name);
    return 0;
}

int main(int argc, char *argv[]) {
    SDL_DisplayMode mode;
    int             i, w, h;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
            return usage(argv[0]);
        } else if (!strcmp(argv[i], "-w") || !strcmp(argv[i], "--window")) {
            isFullscreen = 0;
        } else if ((!strcmp(argv[i], "-s") || !strcmp(argv[i], "--scale")) && i + 1 < argc) {
            int s = atoi(argv[++i]);
            if (s >= 1 && s <= 8) {
                windowScale = s;
                isFullscreen = 0;
            }
        } else if (!strcmp(argv[i], "--screenshot") && i + 1 < argc) {
            screenshotPath = argv[++i];
            screenshotFrames = 400;
            isFullscreen = 0;
        } else if (!strcmp(argv[i], "-ns") || !strcmp(argv[i], "--nosticks")) {
            noSticks = 1;
        } else {
            fprintf(stderr, "%s: unknown option %s (try --help)\n", argv[0], argv[i]);
            return 1;
        }
    }

    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | (noSticks ? 0 : SDL_INIT_GAMECONTROLLER));

    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");

    SDL_GetDesktopDisplayMode(0, &mode);
#ifdef __EMSCRIPTEN__
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");
    w = EM_ASM_INT({ return window.innerWidth; });
    h = EM_ASM_INT({ return window.innerHeight; });
    sdlWindow = SDL_CreateWindow("Jet-Set Willy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, 0);
    emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_FALSE, on_resize);
#else
    if (isFullscreen) {
        w = mode.w;
        h = mode.h;
        sdlWindow = SDL_CreateWindow("Jet-Set Willy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 0, 0, SDL_WINDOW_FULLSCREEN_DESKTOP);
    } else {
        w = WIDTH * windowScale;
        h = HEIGHT * windowScale;
        sdlWindow = SDL_CreateWindow("Jet-Set Willy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, 0);
    }
#endif
    sdlRenderer = SDL_CreateRenderer(sdlWindow, -1, SDL_RENDERER_TARGETTEXTURE | SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    set_viewport();

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    sdlTexture = SDL_CreateTexture(sdlRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, WIDTH, HEIGHT);

    SDL_ShowCursor(SDL_DISABLE);

    TTF_Init();
    video_init();
    audio_init();
    IMG_Init(IMG_INIT_PNG);
    hires_init(sdlRenderer);

    keyState = SDL_GetKeyboardState(NULL);
    if (!noSticks) {
        for (i = 0; i < SDL_NumJoysticks(); i++) {
            ctrl_open(i);
        }
    }

    srand(time(NULL));

    game_config_load();

    timer_set(&timerFlash, 25, TICKRATE * 8);

#ifdef __EMSCRIPTEN__
    emscripten_async_wget_data("levels.json", NULL, levels_loaded, levels_failed);
    return 0;
#else
    if (!game_ready("levels.json")) {
        gameRunning = 0;
    }
    tickLast = SDL_GetPerformanceCounter();
    while (gameRunning) {
        main_loop_iteration();
    }
#endif

    audio_quit();
    hires_quit();
    IMG_Quit();
    TTF_Quit();
    if (controller) {
        SDL_GameControllerClose(controller);
    }

    SDL_DestroyTexture(sdlTexture);
    SDL_DestroyTexture(sdlTarget);
    SDL_DestroyRenderer(sdlRenderer);
    SDL_DestroyWindow(sdlWindow);

    SDL_Quit();

    return asset_problems()[0] == '\0' && !game_data_error()[0] ? 0 : 1;
}
