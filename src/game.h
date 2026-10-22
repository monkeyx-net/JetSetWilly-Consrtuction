#ifndef GAME_H
#define GAME_H

#define LIVES           (18 * 8 + 4) * WIDTH + 4
#define STATUS          (21 * 8 + 4)

#define ROOMS           60
#define ROOM_NAME_MAX   63
#define NPC_SPRITES     64

// rooms the game code treats specially; levels.json must keep them at these numbers
#define THEDRIVE        4
#define BALLROOMEAST    20
#define THECHAPEL       27
#define FIRSTLANDING    28
#define NIGHTMAREROOM   29
#define SWIMMINGPOOL    31
#define EASTWALL        32
#define THEBATHROOM     33
#define MASTERBEDROOM   35

enum {
    GM_NORMAL,
    GM_MARIA,
    GM_RUNNING,
    GM_TOILET
};

enum {
    R_ABOVE,
    R_RIGHT,
    R_BELOW,
    R_LEFT
};

typedef struct {
    int     x, y;
    int     tile, align;
    int     frame;
    int     dir, move;
    int     air, jump;
} MINER;

// Game state as saved by savestate.c; each module gets and sets its own part.
typedef struct {
    int     room, lives, itemsLeft, mode;
    int     clock[3], clockTicks, scoreItems;
    int     timerAcc, music, deaths;
    int     inactive;               // frames with no input, towards the automatic pause
} GAME_SAVE;

typedef struct {
    u8      collected[ROOMS][12];   // item i of the room has been collected
    int     phase[ROOMS];           // conveyor rotations so far
    u8      gfx2[ROOMS][8];         // gfx slot 2, as rotated
    u8      paper[512], ink[512];   // the current room's tile colours
} LEVEL_SAVE;

typedef struct {
    MINER   willy, store;           // store: where he goes back to on dying
    int     rope, seq;
    int     drawn[4];               // MINER_RENDER: where he was last drawn
} MINER_SAVE;

typedef struct {
    int     pos, min, max;
    int     move, draw;             // MOVE_*, DRAW_*, or -1 for none
    int     speed, sprite, ink;
    int     update, frame, mask;
} NPC_SAVE;

typedef struct {
    int     dir, pos, hold, side;
    int     drawn[33];              // where each segment was last drawn
} ROPE_SAVE;

extern int      itemCount;
extern int      gameMode;
extern int      gamePaused;
extern int      gameLives;

extern MINER    minerWilly;
extern int      minerWillyRope;

extern int  gameLevel;
extern int  gameClockTicks;

void game_init_room(void);
void game_got_item(void);
void game_change_level(int);
void game_reset(void);
void game_draw_status(void);
void game_pause(int);
void game_set_border(int, int);
int game_is_playing(void);
int game_is_demo(void);
void game_erase_life(void);
int game_get_lives_render(int *, const u8 **);
int game_pause_cycles(void);

// title and game over, for the hi-res renderer
int title_get_render(int *, int *);

typedef struct {
    int     ticks;          // frames since the game ended
    int     x[2], y;        // where "Game" and "Over" are written
    char    *text[2];       // with their colour codes
} GAMEOVER_RENDER;

int gameover_get_render(GAMEOVER_RENDER *);
void game_get_save(GAME_SAVE *);
void game_set_save(const GAME_SAVE *);
void game_set_timer(int, int);
void game_input_seen(void);
void game_show_saved(int);

// die
int die_get_ink(u8 *);

enum {
    T_ITEM,
    T_SPACE,
    T_SOLID,
    T_FLOOR,
    T_SOLIDFLOOR,
    T_CONVEYL,
    T_CONVEYR,
    T_RAMPL,
    T_RAMPR,
    T_RAMPLC,
    T_RAMPRC,
    T_HARM
};

enum {
    C_NONE,
    C_LEFT,
    C_RIGHT
};

void level_restore_items(void);
void level_init(void);
void level_drawer(void);
void level_ticker(void);
int level_get_tile_type(int);
int level_get_tile_ramp(int);
void level_erase_item(int);
int level_item_count(void);
int level_dir(int);
void level_set_border(void);
void level_get_render_tile(int, int *, u8 *, u8 *);
int level_get_conveyor(int *);
void level_get_save(LEVEL_SAVE *);
void level_set_save_rooms(const LEVEL_SAVE *);
void level_set_save_tiles(const LEVEL_SAVE *);
const char *level_get_name(int);
void level_set_entry(int, const char *, const int [4], const int [512], const u8 [10][8],
                     const u16 [10], const int [10], const int *, int);

extern int  minerAttrSplit;

void miner_init(void);
void miner_ticker(void);
void miner_drawer(void);
void miner_save(void);
void miner_restore(void);
void miner_set_seq(int, int);
void miner_inc_seq(void);
void miner_draw_seq_sprite(int, u8, u8);
int miner_seq_frame(void);
void miner_set_sprite(const u16 [16][16]);
void miner_set_start(int, int, int);
int miner_start_room(void);

typedef struct {
    int     x, y;           // top-left pixel where Willy was last drawn
    int     frame;          // 0-15 in willy_sprite
    int     split;          // row y has colour attr[y >> split]: see video_draw_miner
} MINER_RENDER;

void miner_get_render_data(MINER_RENDER *);
void miner_get_save(MINER_SAVE *);
void miner_set_save(const MINER_SAVE *);

enum {
    MOVE_LEFT,
    MOVE_RIGHT,
    MOVE_UP,
    MOVE_DOWN,
    MOVE_ARROW_LEFT,
    MOVE_ARROW_RIGHT,
    MOVE_STATIC,
    MOVE_MARIA
};

enum {
    DRAW_NPC,
    DRAW_ARROW,
    DRAW_TOILET
};

void npcs_init(void);
void npcs_drawer(void);
void npcs_ticker(void);
void npcs_flush(void);
void npcs_clear_room(int);

typedef struct {
    int     draw;           // DRAW_NPC, DRAW_ARROW, DRAW_TOILET, or -1 if not drawn
    int     x, y;           // top-left pixel
    int     sprite, frame;  // for an arrow, frame is its direction
    u8      ink;
} NPC_RENDER;

void npcs_get_render_data(NPC_RENDER [8]);
void npcs_get_save(NPC_SAVE [8]);
void npcs_set_save(const NPC_SAVE [8]);
void npcs_set_sprite(int, const u16 [8][16]);
int npcs_sprite_count(void);
void npcs_set_start(int, int, int, int, int, int, const int [2], const int [2], int, int, u8, int, int, int);

void rope_init(void);
extern EVENT    rope_ticker, rope_drawer;

void rope_set_swing(const int [86], const int [86]);
void rope_set_room(int, int, int, u8);
int rope_get_render_data(int [33], u8 *);
void rope_get_save(ROPE_SAVE *);
void rope_set_save(const ROPE_SAVE *);

#endif
