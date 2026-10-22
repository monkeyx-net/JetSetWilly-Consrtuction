#ifndef REPLAY_H
#define REPLAY_H

#define REPLAY_NONE         0
#define REPLAY_RECORDING    1
#define REPLAY_PLAYING      2

extern int replayMode;

void replay_start_recording(void);
int  replay_start_playback(void);
void replay_stop(void);
int  replay_input(int);
void replay_tick(void);
int  replay_is_key(int);
void replay_draw_osd(void);
int  replay_exists(void);
void replay_delete(void);

#endif
