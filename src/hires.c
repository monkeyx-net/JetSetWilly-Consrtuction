#include <SDL.h>
#include <SDL_image.h>
#include <string.h>
#include "misc.h"
#include "video.h"
#include "game.h"
#include "hires.h"
#include "assets.h"

// The screen at 512×384, drawn from the pictures in gfx/sprites/ and the large font, using
// the game state as last drawn on the low-res screen. The low-res screen is still drawn
// underneath, and its pixels are what collisions and the rope test. This layer covers the
// playfield (the top 256 rows) on the title, during play, the death flash, the pause and
// game over, and the life figures in the status bar; the rest of the status bar is clear,
// so the low-res text shows through. The loader and the menus are text only and show the
// low-res screen.

#define HR_W        512
#define HR_H        384
#define PLAY_H      256

typedef struct { Uint32 *px; int w, h; } SHEET;
enum { HR_WILLY, HR_NPCS, HR_TILES, HR_ARROW, HR_TITLE, HR_LOGO, HR_GAMEOVER, HR_SHEETS };
static SHEET        sheet[HR_SHEETS];
static SDL_Texture  *hrTexture;
static Uint32       *buf;
static int          pitch32;                // buf's row length in pixels

static u8           titleIndex[512 * 256];  // title.png as palette indexes, for its colour cycling
static u8           bigFont[96][32][16];    // the large font at twice the size

// The colour cycles of the title and the pause move every colour on screen on by this.
static int          shift;

// video_draw_miner's colours for Willy by row: see MINER_RENDER.split
static const u8     willyAttr[4] = {0x8, 0x8, 0x8, 0x1};

static Uint32 colour_argb(int idx) {
    const COLOUR *c = &videoColour[(idx + shift) & 0xf];
    return 0xff000000u | ((Uint32)c->r << 16) | ((Uint32)c->g << 8) | c->b;
}

// A sheet pixel is "set" when its alpha is at least 128.
static int is_set(const SHEET *s, int x, int y) {
    return (s->px[y * s->w + x] >> 24) >= 128;
}

static Uint32 *load_sheet(const char *path, int *w, int *h) {
    SDL_Surface *surf = IMG_Load(path);
    SDL_Surface *conv;
    Uint32      *px;
    int          y;

    if (!surf) {
        asset_problem("Cannot load %s: %s", path, IMG_GetError());
        return NULL;
    }
    conv = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(surf);
    if (!conv) {
        asset_problem("Cannot convert %s", path);
        return NULL;
    }
    px = (Uint32 *)SDL_malloc((size_t)(conv->w * conv->h) * 4);
    if (px) {
        SDL_LockSurface(conv);
        for (y = 0; y < conv->h; y++) {
            memcpy(px + y * conv->w, (Uint8 *)conv->pixels + y * conv->pitch, (size_t)conv->w * 4);
        }
        SDL_UnlockSurface(conv);
        *w = conv->w;
        *h = conv->h;
    }
    SDL_FreeSurface(conv);
    return px;
}

// The palette colour nearest to each pixel of title.png (exact for the generated picture);
// clear pixels are black.
static void index_title() {
    const SHEET *s = &sheet[HR_TITLE];
    int         i, c, best, dist, d, r, g, b;

    for (i = 0; i < 512 * 256; i++) {
        Uint32 p = s->px[(i / 512) * s->w + i % 512];

        best = 0;
        if ((p >> 24) >= 128) {
            for (c = 0, dist = 1 << 30; c < 16; c++) {
                r = (int)(p >> 16 & 255) - videoColour[c].r;
                g = (int)(p >> 8 & 255) - videoColour[c].g;
                b = (int)(p & 255) - videoColour[c].b;
                d = r * r + g * g + b * b;
                if (d < dist) {
                    dist = d;
                    best = c;
                }
            }
        }
        titleIndex[i] = (u8)best;
    }
}

// The large font opened at twice its size (32 pixels), for text drawn on this layer.
static void load_big_font() {
    static const char *path = "gfx/fonts/JetSetWilly-Large.ttf";
    TTF_Font    *font = video_open_font(path, 32);
    int         ch;

    if (!font) return;
    for (ch = ' '; ch <= 0x7f; ch++) {
        if (video_load_glyph(font, path, ch, 32, 16, bigFont[ch - ' '][0]) != 16) {
            asset_problem("%s: U+%04X must be 16 pixels wide at size 32", path, ch == 0x7f ? 0xa9 : ch);
            break;
        }
    }
    TTF_CloseFont(font);
}

void hires_init(SDL_Renderer *renderer) {
    static const char *paths[HR_SHEETS] = {
        "gfx/sprites/willy.png", "gfx/sprites/npcs.png", "gfx/sprites/tiles.png", "gfx/sprites/arrow.png",
        "gfx/sprites/title.png", "gfx/sprites/title_logo.png", "gfx/sprites/gameover.png"
    };
    int i;

    for (i = 0; i < HR_SHEETS; i++) {
        sheet[i].px = load_sheet(paths[i], &sheet[i].w, &sheet[i].h);
    }
    load_big_font();

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    hrTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, HR_W, HR_H);
    if (hrTexture) {
        SDL_SetTextureBlendMode(hrTexture, SDL_BLENDMODE_BLEND);
    }
}

// Reports a sprite sheet smaller than w×h pixels; returns whether it can be used.
static int check_sheet(int which, const char *name, int w, int h, const char *why) {
    if (sheet[which].px && (sheet[which].w < w || sheet[which].h < h)) {
        asset_problem("gfx/sprites/%s is %dx%d, must be at least %dx%d (%s)",
                      name, sheet[which].w, sheet[which].h, w, h, why);
        return 0;
    }
    return sheet[which].px != NULL;
}

// Checks the sheets have a cell for everything levels.json uses. Called once the levels
// are loaded, so rendering never has to skip a sprite.
void hires_check_sheets(void) {
    int sprites = npcs_sprite_count();

    check_sheet(HR_WILLY, "willy.png", 16 * 32, 32, "16 frames");
    check_sheet(HR_NPCS, "npcs.png", 8 * 32, sprites * 32, "8 frames per levels.json sprite");
    check_sheet(HR_TILES, "tiles.png", 10 * 16, ROOMS * 16, "10 tiles per room");
    check_sheet(HR_ARROW, "arrow.png", 2 * 16, 6, "2 directions");
    if (check_sheet(HR_TITLE, "title.png", 512, 256, "the playfield")) {
        index_title();
    }
    check_sheet(HR_LOGO, "title_logo.png", 512, 256, "the playfield");
    check_sheet(HR_GAMEOVER, "gameover.png", 3 * 32, 32, "plinth, boot, Willy");
}

void hires_quit(void) {
    int i;

    for (i = 0; i < HR_SHEETS; i++) {
        SDL_free(sheet[i].px);
        sheet[i].px = NULL;
    }
    if (hrTexture) {
        SDL_DestroyTexture(hrTexture);
        hrTexture = NULL;
    }
}

static void plot(int x, int y, Uint32 col) {
    if (x >= 0 && x < HR_W && y >= 0 && y < HR_H) {
        buf[y * pitch32 + x] = col;
    }
}

// Draws the w×h cell at sheet pixel (sx, sy) to (hx, hy): set pixels in ink, and clear
// pixels in paper unless paper is 0 (see-through).
static void blit(const SHEET *s, int sx, int sy, int w, int h, int hx, int hy, Uint32 ink, Uint32 paper) {
    int r, c;

    for (r = 0; r < h; r++) {
        for (c = 0; c < w; c++) {
            if (is_set(s, sx + c, sy + r)) {
                plot(hx + c, hy + r, ink);
            } else if (paper) {
                plot(hx + c, hy + r, paper);
            }
        }
    }
}

// Text in the large font at twice the size, at low-res pixel (x, y), with the colour
// codes video_write_large reads (1: paper, 2: ink).
static void write_big(int x, int y, const char *text) {
    int paper = 0, ink = 7, r, c;

    for ( ; *text; text++) {
        if (*text == 1 || *text == 2) {
            if (*text == 1) paper = text[1];
            else ink = text[1];
            text++;
            continue;
        }
        for (r = 0; r < 32; r++) {
            for (c = 0; c < 16; c++) {
                plot(x * 2 + c, y * 2 + r, colour_argb(bigFont[*text - ' '][r][c] ? ink : paper));
            }
        }
        x += 8;
    }
}

// title -------------------------------------------------------------------------------
// The picture, with the logo cells in the logo's colour once drawn; the colour cycling
// moves every colour on.
static void draw_title(int logoInk, int cycles) {
    int i;

    shift = 3 * cycles;
    for (i = 0; i < 512 * 256; i++) {
        int idx = logoInk >= 0 && is_set(&sheet[HR_LOGO], i % 512, i / 512) ? logoInk : titleIndex[i];
        plot(i % 512, i / 512, colour_argb(idx));
    }
}

// game over ---------------------------------------------------------------------------
// gameover_drawer: until tick 96 the boot comes down 2 pixels every 2 ticks, drawn whole
// each time, so the top 2 rows of each earlier boot (its leg) stay above it; and every
// clear pixel takes the colour (tick & 12) >> 2. From tick 96, "Game Over" is written.
static void draw_gameover(const GAMEOVER_RENDER *g) {
    const SHEET *s = &sheet[HR_GAMEOVER];
    int         t = g->ticks < 96 ? g->ticks : 96, bootY = (t & 126) * 2, i;
    Uint32      bg = colour_argb((t & 12) >> 2), white = colour_argb(0x7);

    for (i = 0; i < HR_W * PLAY_H; i++) {
        plot(i % HR_W, i / HR_W, bg);
    }
    blit(s, 64, 0, 32, 32, 15 * 16, 96 * 2, white, 0);              // Willy
    blit(s, 0, 0, 32, 32, 15 * 16, 112 * 2, colour_argb(0x2), 0);   // the plinth
    for (i = 0; i < bootY; i++) {
        blit(s, 32, i & 3, 32, 1, 15 * 16, i, white, bg);           // the leg
    }
    blit(s, 32, 0, 32, 32, 15 * 16, bootY, white, bg);              // the boot
    if (g->ticks >= 96) {
        write_big(g->x[0], g->y, g->text[0]);
        write_big(g->x[1], g->y, g->text[1]);
    }
}

// the game ----------------------------------------------------------------------------
// The room's 512 cells. Slot 2 is rotated like the low-res conveyor (level_ticker): its
// low-res row `dir` turns left and row `2 - dir` right, 4 hi-res pixels per step.
static void draw_tiles(int fx, Uint32 fxInk) {
    const SHEET *s = &sheet[HR_TILES];
    int     cell, r, c, slot, dir, sh, phase = level_get_conveyor(&dir);
    u8      paper, ink;
    Uint32  inkCol, paperCol;

    for (cell = 0; cell < 512; cell++) {
        int tx = (cell & 31) * 16, ty = (cell >> 5) * 16;

        level_get_render_tile(cell, &slot, &paper, &ink);
        inkCol = fx ? fxInk : colour_argb(ink);
        paperCol = colour_argb(fx ? 0 : paper);
        for (r = 0; r < 16; r++) {
            sh = 0;
            if (slot == 2) {
                sh = r / 2 == dir ? 4 * phase : r / 2 == 2 - dir ? -4 * phase : 0;
            }
            for (c = 0; c < 16; c++) {
                int set = slot >= 0 && is_set(s, slot * 16 + ((c + sh) & 15), gameLevel * 16 + r);
                buf[(ty + r) * pitch32 + tx + c] = set ? inkCol : paperCol;
            }
        }
    }
}

static void draw_npcs(int fx, Uint32 fxInk) {
    NPC_RENDER npc[8];
    int          i;

    npcs_get_render_data(npc);
    for (i = 0; i < 8; i++) {
        NPC_RENDER *r = &npc[i];

        if (r->draw == DRAW_NPC) {
            blit(&sheet[HR_NPCS], r->frame * 32, r->sprite * 32, 32, 32, r->x * 2, r->y * 2,
                 fx ? fxInk : colour_argb(r->ink), 0);
        } else if (r->draw == DRAW_TOILET) {
            blit(&sheet[HR_NPCS], r->frame * 32, r->sprite * 32, 32, 32, r->x * 2, r->y * 2,
                 fx ? fxInk : colour_argb(0x7), colour_argb(0x0));
        } else if (r->draw == DRAW_ARROW) {
            blit(&sheet[HR_ARROW], r->frame * 16, 0, 16, 6, r->x * 2, r->y * 2, fx ? fxInk : colour_argb(0x7), 0);
        }
    }
}

// Willy is coloured by row, so he goes blue under the water in the Swimming Pool.
static void draw_willy(int fx, Uint32 fxInk) {
    MINER_RENDER m;
    int          r;

    miner_get_render_data(&m);
    for (r = 0; r < 32; r++) {
        Uint32 ink = fx ? fxInk : colour_argb(willyAttr[(m.y + r / 2) >> m.split]);
        blit(&sheet[HR_WILLY], m.frame * 32, r, 32, 1, m.x * 2, m.y * 2 + r, ink, 0);
    }
}

static void draw_rope(int fx, Uint32 fxInk) {
    int     seg[33], n, i, r, c;
    u8      ink;
    Uint32  col;

    n = rope_get_render_data(seg, &ink);
    col = fx ? fxInk : colour_argb(ink);
    for (i = 0; i < n; i++) {
        for (r = 0; r < 2; r++) {
            for (c = 0; c < 2; c++) {
                plot(seg[i] % WIDTH * 2 + c, seg[i] / WIDTH * 2 + r, col);
            }
        }
    }
}

// The life figures in the status bar, at LIVES (game.h).
static void draw_lives() {
    const u8 *ink;
    int      frame, n = game_get_lives_render(&frame, &ink), l;

    for (l = 0; l < n; l++) {
        blit(&sheet[HR_WILLY], frame * 32, 0, 32, 32, (4 + l * 16) * 2, (18 * 8 + 4) * 2,
             colour_argb(ink[l]), colour_argb(0x0));
    }
}

// Draws the hi-res screen over `screen` on the current render target. Returns 0, drawing
// nothing, on the screens that are low-res only (the loader and the menus).
int hires_render(SDL_Renderer *renderer, const SDL_Rect *screen) {
    GAMEOVER_RENDER g;
    void    *pixels;
    int     pitch, title, logoInk, cycles, over, fx, pause;
    Uint32  fxInk = 0;
    u8      ink;

    if (!hrTexture) return 0;
    title = title_get_render(&logoInk, &cycles);
    over = gameover_get_render(&g);
    fx = die_get_ink(&ink);
    pause = game_pause_cycles();
    if (!title && !over && !fx && pause < 0 && !game_is_playing()) {
        return 0;
    }

    SDL_LockTexture(hrTexture, NULL, &pixels, &pitch);
    buf = (Uint32 *)pixels;
    pitch32 = pitch / 4;
    memset(buf, 0, (size_t)pitch * HR_H);
    shift = 0;

    if (title) {
        draw_title(logoInk, cycles);
    } else if (over) {
        draw_gameover(&g);
    } else {
        if (pause > 0) {
            shift = 3 * pause;
        }
        if (fx) {
            fxInk = colour_argb(ink);
        }
        draw_tiles(fx, fxInk);
        draw_npcs(fx, fxInk);
        if (gameMode != GM_TOILET) {
            if (!game_is_demo()) {
                draw_willy(fx, fxInk);
            }
            draw_rope(fx, fxInk);
        }
        draw_lives();
    }

    SDL_UnlockTexture(hrTexture);
    SDL_RenderCopy(renderer, hrTexture, NULL, screen);
    return 1;
}
