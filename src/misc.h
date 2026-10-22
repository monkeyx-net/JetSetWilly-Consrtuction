#ifndef MISC_H
#define MISC_H

#include "common.h"

#define TICKRATE    60

#define SAMPLERATE  22050

typedef struct {
    u8      r;
    u8      g;
    u8      b;
    u8      padding;
} COLOUR;

extern const COLOUR     videoColour[16];

typedef struct {
    int rate;
    int acc;
    int remainder;
    int divisor;
} TIMER;

void timer_set(TIMER *, int, int);
int timer_update(TIMER *);

int video_viewport(int, int, int *, int *, int *, int *);


#endif
