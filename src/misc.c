#include "misc.h"

const COLOUR    videoColour[16] =
{
    {.r = 0x00, .g = 0x00, .b = 0x00},
    {.r = 0x00, .g = 0x00, .b = 0xff},
    {.r = 0xff, .g = 0x00, .b = 0x00},
    {.r = 0xff, .g = 0x00, .b = 0xff},
    {.r = 0x00, .g = 0xff, .b = 0x00},
    {.r = 0x00, .g = 0xaa, .b = 0xff},
    {.r = 0xff, .g = 0xff, .b = 0x00},
    {.r = 0xff, .g = 0xff, .b = 0xff},
    {.r = 0xcc, .g = 0xcc, .b = 0xcc},
    {.r = 0x00, .g = 0x55, .b = 0xff},
    {.r = 0xaa, .g = 0x00, .b = 0x00},
    {.r = 0x55, .g = 0x00, .b = 0x00},
    {.r = 0x00, .g = 0xaa, .b = 0x00},
    {.r = 0x00, .g = 0x55, .b = 0x00},
    {.r = 0xff, .g = 0x80, .b = 0x00},
    {.r = 0x80, .g = 0x40, .b = 0x00}
};

void timer_set(TIMER *timer, int numerator, int divisor) {
    timer->acc = 0;
    timer->rate = numerator / divisor;
    timer->remainder = numerator - timer->rate * divisor;
    timer->divisor = divisor;
}

int timer_update(TIMER *timer) {
    timer->acc += timer->remainder;
    if (timer->acc < timer->divisor) {
        return timer->rate;
    }

    timer->acc -= timer->divisor;

    return timer->rate + 1;
}
// Places the picture, with a border round it, in a width×height screen and returns the scale to
// draw it at. A whole-number scale is used when it fills the space well; otherwise (e.g. 720×720
// gives only 2×) the picture fills the space and is drawn one scale up, to be shrunk smoothly.
int video_viewport(int width, int height, int *x, int *y, int *w, int *h) {
    int multiply = 1;
    int fit_w, fit_h;

    if (height * 4 / 3 <= width) {
        fit_h = HEIGHT * height / (float)(HEIGHT + 16);
        fit_w = fit_h * 4 / 3;
    } else {
        fit_w = WIDTH * width / (float)(WIDTH + 16);
        fit_h = fit_w * 3 / 4;
    }

    while ((multiply + 1) * WIDTH <= fit_w && (multiply + 1) * HEIGHT <= fit_h) {
        multiply++;
    }

    if (WIDTH * multiply <= fit_w && WIDTH * multiply >= fit_w * 85 / 100) {
        *w = WIDTH * multiply;
        *h = HEIGHT * multiply;
    } else {
        *w = fit_w;
        *h = fit_h;
        multiply++;
    }

    *x = (width - *w) / 2;
    *y = (height - *h) / 2;

    return multiply;
}
