#ifndef COMMON_H
#define COMMON_H

#define WIDTH   256
#define HEIGHT  192

typedef unsigned char   u8;
typedef unsigned short  u16;
typedef unsigned int    u32;

typedef void (*EVENT)(void);

enum {
    KEY_LEFT,
    KEY_RIGHT,
    KEY_JUMP,
    KEY_ENTER,
    KEY_LSHIFT,
    KEY_RSHIFT,
    KEY_1,
    KEY_2,
    KEY_3,
    KEY_4,
    KEY_5,
    KEY_6,
    KEY_7,
    KEY_8,
    KEY_9,
    KEY_0,
    KEY_A,
    KEY_B,
    KEY_C,
    KEY_D,
    KEY_E,
    KEY_F,
    KEY_G,
    KEY_H,
    KEY_I,
    KEY_J,
    KEY_K,
    KEY_L,
    KEY_M,
    KEY_N,
    KEY_O,
    KEY_P,
    KEY_Q,
    KEY_R,
    KEY_S,
    KEY_T,
    KEY_U,
    KEY_V,
    KEY_W,
    KEY_X,
    KEY_Y,
    KEY_Z,
    KEY_ESCAPE,
    KEY_PAUSE,
    KEY_MUTE,
    KEY_QUIT,
    KEY_UP,
    KEY_DOWN,
    KEY_DELETE,
    KEY_ELSE,
    KEY_NONE
};

extern EVENT    action, responder, ticker, drawer;

extern int      gameInput;

extern int      videoFlash;

void do_nothing(void);
void do_quit(void);

void system_border(int);
int system_rnd(void);
int system_is_key(int);
int system_is_joy_left(void);
int system_is_joy_right(void);
int system_is_joy_fire(void);
void system_set_pixel(int, int);

void loader_action(void);
void title_action(void);
void game_action(void);
void game_demo_action(void);
void die_action(void);
void gameover_action(void);

#endif
