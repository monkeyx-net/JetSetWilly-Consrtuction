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
int video_viewport(int width, int height, int *x, int *y, int *w, int *h) {
    int multiply;

    if (height * 4 / 3 <= width) {
        *h = HEIGHT * height / (float)(HEIGHT + 16);
        *w = *h * 4 / 3;
    } else {
        *w = WIDTH * width / (float)(WIDTH + 16);
        *h = *w * 3 / 4;
    }

    *x = (width - *w) / 2;
    *y = (height - *h) / 2;

    multiply = *h / HEIGHT;
    if (multiply < 1) {
        multiply = 1;
    }

    return multiply;
}
