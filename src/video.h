#include <SDL_ttf.h>

#define B_LEVEL   1
#define B_NPC     2
#define B_WILLY   4

#define TILE2PIXEL(t)   (((t & 992) << 6) | ((t & 31) << 3))
#define YALIGN(y)       (4 | ((y & 4) >> 1) | (y & 2) | ((y & 1) << 1))

void video_init(void);
TTF_Font *video_open_font(const char *, int);
int video_load_glyph(TTF_Font *, const char *, int, int, int, u8 *);
void video_write(int, char *);
void video_write_large(int, int, char *);
void video_draw_sprite(int, u16 *, u8, u8);
void video_draw_npc(int, u16 *, u8);
int video_draw_miner(int, u16 *, int);
void video_draw_tile(int, u8 *, u8, u8);
void video_draw_arrow(int, int);
void video_draw_rope_seg(int, u8);
void video_pixel_fill(int, int);
void video_pixel_ink_fill(int, int, u8);
void video_pixel_paper_fill(int, int, u8);
int video_cycle_colours(void);
int video_text_width(char *);
int video_get_pixel(int);
