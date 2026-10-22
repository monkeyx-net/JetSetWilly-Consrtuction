#include <SDL_ttf.h>
#include <string.h>

#include "misc.h"
#include "assets.h"

#include "video.h"

typedef struct {
    u8      ink;
    u8      point;
} PIXEL;

static PIXEL    videoPixel[WIDTH * HEIGHT];

// ' ' to 0x7f: a width, then a byte per column, bit 0 the top row; filled in by video_init
// from gfx/fonts
static u8       charSet[128][10];

// ' ' to 0x7f, 8 columns of 16 bits, bit 0 the top row; filled in by video_init
static u16      charSetLarge[96][8];

static u8       textInk[2] = {0x0, 0x0};

// Renders a font's glyph for byte ch (0x7f is the copyright sign) into mask, `height`
// rows of max_width bytes, checking it fits that cell. Returns its width, or 0.
int video_load_glyph(TTF_Font *font, const char *path, int ch, int height, int max_width, u8 *mask) {
    SDL_Color   white = {255, 255, 255, 255};
    SDL_Surface *s;
    int         cp = ch == 0x7f ? 0xa9 : ch, minx, maxx, miny, maxy, width, r, c;

    if (!TTF_GlyphIsProvided32(font, (Uint32)cp) ||
        TTF_GlyphMetrics32(font, (Uint32)cp, &minx, &maxx, &miny, &maxy, &width) != 0) {
        asset_problem("%s has no glyph for U+%04X", path, cp);
        return 0;
    }
    if (width < 1 || width > max_width) {
        asset_problem("%s: U+%04X is %d pixels wide, must be 1 to %d", path, cp, width, max_width);
        return 0;
    }
    s = TTF_RenderGlyph32_Solid(font, (Uint32)cp, white);
    if (!s) {
        asset_problem("%s: cannot render U+%04X: %s", path, cp, TTF_GetError());
        return 0;
    }
    for (r = 0; r < s->h; r++) {
        for (c = 0; c < s->w; c++) {
            int set = ((Uint8 *)s->pixels)[r * s->pitch + c] != 0;
            if (set && (r >= height || c >= width)) {
                asset_problem("%s: U+%04X does not fit its %dx%d cell", path, cp, width, height);
                SDL_FreeSurface(s);
                return 0;
            }
            if (r < height && c < width) {
                mask[r * max_width + c] = (u8)set;
            }
        }
    }
    SDL_FreeSurface(s);
    return width;
}

// Opens a font that draws `height` pixels tall at size `height` (see tools/gen_fonts.py).
TTF_Font *video_open_font(const char *path, int height) {
    TTF_Font *font = TTF_OpenFont(path, height);

    if (!font) {
        asset_problem("Cannot load %s: %s", path, TTF_GetError());
        return NULL;
    }
    if (TTF_FontHeight(font) != height || TTF_FontAscent(font) != height) {
        asset_problem("%s must be %d pixels tall with no descent at size %d", path, height, height);
        TTF_CloseFont(font);
        return NULL;
    }
    TTF_SetFontHinting(font, TTF_HINTING_NONE);
    return font;
}

// Fills the text glyphs from the fonts in gfx/fonts. Needs TTF_Init.
void video_init() {
    static const char *small = "gfx/fonts/JetSetWilly-Small.ttf", *large = "gfx/fonts/JetSetWilly-Large.ttf";
    TTF_Font    *font;
    u8          small_mask[8][9], large_mask[16][8];
    int         ch, r, c, width;

    if ((font = video_open_font(small, 8))) {
        for (ch = ' '; ch <= 0x7f; ch++) {
            memset(small_mask, 0, sizeof small_mask);
            if (!(width = video_load_glyph(font, small, ch, 8, 9, small_mask[0]))) break;
            charSet[ch][0] = (u8)width;
            for (c = 0; c < width; c++) {
                charSet[ch][1 + c] = 0;
                for (r = 0; r < 8; r++) charSet[ch][1 + c] |= (u8)(small_mask[r][c] << r);
            }
        }
        TTF_CloseFont(font);
    }

    if ((font = video_open_font(large, 16))) {
        for (ch = ' '; ch <= 0x7f; ch++) {
            memset(large_mask, 0, sizeof large_mask);
            if (!video_load_glyph(font, large, ch, 16, 8, large_mask[0])) break;
            for (c = 0; c < 8; c++) {
                charSetLarge[ch - ' '][c] = 0;
                for (r = 0; r < 16; r++) charSetLarge[ch - ' '][c] |= (u16)(large_mask[r][c] << r);
            }
        }
        TTF_CloseFont(font);
    }
}

int video_get_pixel(int pos) {
    return videoPixel[pos].point;
}

void video_set_pixel(int pos, u8 ink) {
    videoPixel[pos].ink = ink;
    system_set_pixel(pos, ink);
}

int video_text_width(char *text) {
    int l = 0;

    for ( ; *text; text++) {
        l += *charSet[(int)*text];
    }

    return l;
}

int video_cycle_colours() {
    int     pos;

    for (pos = 0; pos < WIDTH * HEIGHT; pos++) {
        video_set_pixel(pos, (videoPixel[pos].ink + 3) & 0xf);
    }

    return videoPixel[0].ink;
}

void video_pixel_paper_fill(int pos, int size, u8 ink) {
    for ( ; size > 0; size--, pos++) {
        if ((video_get_pixel(pos) & 1) == 0) {
            video_set_pixel(pos, ink);
        }
    }
}

void video_pixel_ink_fill(int pos, int size, u8 ink) {
    for ( ; size > 0; size--, pos++) {
        if (video_get_pixel(pos) & 1) {
            video_set_pixel(pos, ink);
        }
    }
}

void video_pixel_fill(int pos, int size) {
    for ( ; size > 0; size--, pos++) {
        videoPixel[pos].point = 0;
        video_set_pixel(pos, 0x0);
    }
}

void video_draw_rope_seg(int pos, u8 ink) {
    videoPixel[pos].point = 1;
    video_set_pixel(pos, ink);
}

void video_draw_arrow(int pos, int dir) {
    int     bit;

    pos += dir;
    videoPixel[pos].point |= B_NPC | 1;
    video_set_pixel(pos, 7);
    videoPixel[pos + 6].point |= B_NPC | 1;
    video_set_pixel(pos + 6, 7);
    pos += WIDTH;
    videoPixel[pos + WIDTH].point |= B_NPC | 1;
    video_set_pixel(pos + WIDTH, 7);
    videoPixel[pos + WIDTH + 6].point |= B_NPC | 1;
    video_set_pixel(pos + WIDTH + 6, 7);
    pos -= dir;

    for (bit = 0; bit < 8; bit++, pos++) {
        videoPixel[pos].point |= B_NPC | 1;
        video_set_pixel(pos, 7);
    }
}

void video_draw_tile(int tile, u8 *what, u8 paper, u8 ink) {
    int     row, bit;
    int     pos = TILE2PIXEL(tile) + 7;
    int     pixel;
    u8      byte;
    u8      colour[2] = {paper, ink};

    for (row = 0; row < 8; row++, pos += WIDTH, what++) {
        pixel = pos;
        byte = *what;
        for (bit = 0; bit < 8; bit++, pixel--, byte >>= 1) {
            videoPixel[pixel].point = byte & B_LEVEL;
            video_set_pixel(pixel, colour[byte & 1]);
        }
    }
}

int video_draw_miner(int pos, u16 *line, int level) {
    int     row, bit, y;
    int     pixel;
    int     attr[4] = {0x8, 0x8, 0x8, 0x1}, ink;
    u16     word;
    int     die = 0;

    pos &= ~7;
    y = pos / WIDTH;
    pos += 15;

    for (row = 0; row < 16; row++, pos += WIDTH, line++, y++) {
        pixel = pos;
        word = *line;
        ink = attr[y >> level];
        for (bit = 0; bit < 16; bit++, pixel--, word >>= 1) {
            if (word & 1) {
                if (video_get_pixel(pixel) & B_NPC) {
                    die = 1;
                }

                videoPixel[pixel].point |= B_WILLY | 1;
                video_set_pixel(pixel, ink);
            }
        }
    }

    return die;
}

void video_draw_npc(int pos, u16 *line, u8 ink) {
    int     row, bit;
    int     pixel;
    u16     word;

    pos += 15;

    for (row = 0; row < 16; row++, pos += WIDTH, line++) {
        pixel = pos;
        word = *line;
        for (bit = 0; bit < 16; bit++, pixel--, word >>= 1) {
            if (word & 1) {
                videoPixel[pixel].point |= B_NPC | 1;
                video_set_pixel(pixel, ink);
            }
        }
    }
}

void video_draw_sprite(int pos, u16 *line, u8 paper, u8 ink) {
    int     row, bit;
    int     pixel;
    u16     word;
    u8      colour[2] = {paper, ink};

    pos += 15;

    for (row = 0; row < 16; row++, pos += WIDTH, line++) {
        pixel = pos;
        word = *line;
        for (bit = 0; bit < 16; bit++, pixel--, word >>= 1) {
            videoPixel[pixel].point = word & 1;
            video_set_pixel(pixel, colour[word & 1]);
        }
    }
}

static int text_code(char *text) {
    if (*text == 0x1) {
        textInk[0] = *(text + 1);
        return 1;
    }
    if (*text == 0x2) {
        textInk[1] = *(text + 1);
        return 1;
    }

    return 0;
}

void video_write_large(int x, int y, char *text) {
    int     col, bit, pos;
    u16     *byte, line;
    int     pixel;

    pos = y * WIDTH;
    for ( ; *text; text++) {
        if (text_code(text)) {
            text++;
            continue;
        }

        byte = charSetLarge[*text - ' '];

        for (col = 0; col < 8; col++, byte++, x++) {
            if (x >= 0 && x < WIDTH) {
                pixel = pos + x;
                line = *byte;
                for (bit = 0; bit < 16; bit++, pixel += WIDTH, line >>= 1) {
                    video_set_pixel(pixel, textInk[line & 1]);
                }
            }
        }
    }
}

void video_write(int pos, char *text) {
    int     col, bit;
    u8      *byte, line;
    int     pixel;
    int     width;

    for ( ; *text; text++) {
        if (text_code(text)) {
            text++;
            continue;
        }

        byte = charSet[(int)*text];
        width = *byte++;

        for (col = 0; col < width; col++, byte++, pos++) {
            pixel = pos;
            line = *byte;
            for (bit = 0; bit < 8; bit++, pixel += WIDTH, line >>= 1) {
                videoPixel[pixel].point = line & 1;
                video_set_pixel(pixel, textInk[line & 1]);
            }
        }
    }
}
