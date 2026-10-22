#ifndef SAVESTATE_H
#define SAVESTATE_H

#include <stdio.h>
#include "common.h"
#include "game.h"

#define CONFIG_FILE     "gameconfig.dat"
#define MAX_LIVES       7       // the status bar has a colour for 7
#define NUM_SLOTS       5

extern int gameConfigLives;
extern int gameConfigSlowMusic; // 1: the in-game tune slows with each death, as in the original
extern int gameConfigBestItems;
extern int gameConfigBestTime;  // minutes after 7:00am of the earliest finish, or -1

void game_config_load(void);
void game_config_save(void);

// Everything that changes during a game, as save states and replays store it.
typedef struct {
    GAME_SAVE   game;
    LEVEL_SAVE  level;
    MINER_SAVE  miner;
    NPC_SAVE    npc[8];
    ROPE_SAVE   rope;
} SNAPSHOT;

typedef struct {
    int     room, items, clock[3];
} SAVE_INFO;

void savestate_capture(SNAPSHOT *);
void savestate_write(FILE *, const SNAPSHOT *);
int  savestate_read(FILE *, SNAPSHOT *);
void savestate_start(const SNAPSHOT *);
void savestate_play(const SNAPSHOT *);
void savestate_apply_pending(void);
int  savestate_pending(void);

int  savestate_save_next(void);
int  savestate_load(int slot, SNAPSHOT *);
int  savestate_exists(int slot);
int  savestate_get_info(int slot, SAVE_INFO *);
void savestate_delete(int slot);

#endif
