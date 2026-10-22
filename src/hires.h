#ifndef HIRES_H
#define HIRES_H
#include <SDL.h>

void hires_init(SDL_Renderer *renderer);
void hires_check_sheets(void);
int hires_render(SDL_Renderer *renderer, const SDL_Rect *playfield);
void hires_quit(void);

#endif
