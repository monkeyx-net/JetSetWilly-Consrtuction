#define MUS_STOP    0
#define MUS_PLAY    1

enum {
    MUS_TITLE,
    MUS_GAME,
    MUS_LOADER
};

enum {
    SFX_ITEM,
    SFX_DIE,
    SFX_GAMEOVER,
    SFX_ARROW,
    SFX_WILLY,
    SFX_NONE
};

extern int  audioMusicPlaying;
extern int  audioPanX;

void audio_init(void);
void audio_quit(void);
void audio_update(void);
void audio_music(int, int);
void audio_play(int);
void audio_willy_sfx(int, int);
void audio_sfx(int);
void audio_reduce_music_speed(void);
int audio_music_deaths(void);
