#include <SDL.h>
#include <SDL_mixer.h>
#include <stdio.h>

#include "misc.h"
#include "assets.h"

#include "audio.h"
#include "savestate.h"

// Mix_GetMusicPosition is new in SDL_mixer 2.6 (Ubuntu 22.04 has 2.0.4)
#define HAVE_MUSIC_POSITION SDL_VERSIONNUM(SDL_MIXER_MAJOR_VERSION, SDL_MIXER_MINOR_VERSION, SDL_MIXER_PATCHLEVEL) >= \
                            SDL_VERSIONNUM(2, 6, 0)

// Music and effects are OGG files rendered from the original synth (tools/gen_audio.py),
// played with SDL_mixer. Effects use three channels, as the synth did: Willy's jump and fall
// notes, items, and the rest. Without an audio device the game runs silently; the files
// must still be there.

#define CH_WILLY        0
#define CH_ITEM         1
#define CH_EFFECT       2

#define DEATHS          7   // the in-game tune slows once per death, a game has 7 lives
#define WILLY_NOTE_LO   63  // the notes in sfx/sounds/willy (see tools/gen_audio.py)
#define WILLY_NOTE_HI   88

// left volume for a pan position 0 (left) to 240 (right); right is 256 minus it
static int      panTable[241] =
{
    256, 255, 254, 253, 252, 251, 250, 249, 248, 247, 246, 245, 244, 243, 242, 240,
    239, 238, 237, 236, 235, 234, 233, 232, 231, 230, 229, 228, 227, 225, 224,
    223, 222, 221, 220, 219, 218, 217, 216, 215, 214, 213, 212, 210, 209, 208,
    207, 206, 205, 204, 203, 202, 201, 200, 199, 198, 197, 195, 194, 193, 192,
    191, 190, 189, 188, 187, 186, 185, 184, 183, 182, 180, 179, 178, 177, 176,
    175, 174, 173, 172, 171, 170, 169, 168, 167, 165, 164, 163, 162, 161, 160,
    159, 158, 157, 156, 155, 154, 153, 152, 150, 149, 148, 147, 146, 145, 144,
    143, 142, 141, 140, 139, 138, 137, 135, 134, 133, 132, 131, 130, 129, 128,
    127, 126, 125, 124, 123, 122, 121, 119, 118, 117, 116, 115, 114, 113, 112,
    111, 110, 109, 108, 107, 106, 104, 103, 102, 101, 100,  99,  98,  97,  96,
     95,  94,  93,  92,  91,  89,  88,  87,  86,  85,  84,  83,  82,  81,  80,
     79,  78,  77,  76,  74,  73,  72,  71,  70,  69,  68,  67,  66,  65,  64,
     63,  62,  61,  59,  58,  57,  56,  55,  54,  53,  52,  51,  50,  49,  48,
     47,  46,  44,  43,  42,  41,  40,  39,  38,  37,  36,  35,  34,  33,  32,
     31,  29,  28,  27,  26,  25,  24,  23,  22,  21,  20,  19,  18,  17,  16,
     14,  13,  12,  11,  10,   9,   8,   7,   6,   5,   4,   3,   2,   1,   0
};

static int          audioOpen;
static Mix_Music    *musicTitle, *musicLoader, *musicGame[DEATHS + 1];
static Mix_Chunk    *sfxChunk[SFX_WILLY], *willyChunk[WILLY_NOTE_HI - WILLY_NOTE_LO + 1];

static int          musicIndex;
static int          musicDeaths;    // which slowed copy of the in-game tune
static int          musicPaused;

int                 audioMusicPlaying = MUS_STOP;
int                 audioPanX;

static int check_file(const char *path) {
    if (asset_file_exists(path)) return 1;
    asset_problem("Cannot find %s", path);
    return 0;
}

static Mix_Chunk *load_chunk(const char *path) {
    Mix_Chunk *c;

    if (!check_file(path) || !audioOpen) return NULL;
    c = Mix_LoadWAV(path);
    if (!c) asset_problem("Cannot load %s: %s", path, Mix_GetError());
    return c;
}

static Mix_Music *load_music(const char *path) {
    Mix_Music *m;

    if (!check_file(path) || !audioOpen) return NULL;
    m = Mix_LoadMUS(path);
    if (!m) asset_problem("Cannot load %s: %s", path, Mix_GetError());
    return m;
}

void audio_init() {
    static const char *sfxName[SFX_WILLY] = {"item", "die", "gameover", "arrow"};
    char path[64];
    int  i;

#ifdef __EMSCRIPTEN__
    audioOpen = Mix_OpenAudio(SAMPLERATE, AUDIO_S16SYS, 2, 4096) == 0;    // browsers need a longer buffer
#else
    audioOpen = Mix_OpenAudio(SAMPLERATE, AUDIO_S16SYS, 2, 512) == 0;
#endif
    if (!audioOpen) {
        SDL_Log("No audio device (%s); sound is off", Mix_GetError());
    } else {
        Mix_AllocateChannels(3);
    }

    musicTitle = load_music("sfx/music/title.ogg");
    musicLoader = load_music("sfx/music/loader.ogg");
    for (i = 0; i <= DEATHS; i++) {
        if (i == 0) snprintf(path, sizeof path, "sfx/music/game.ogg");
        else snprintf(path, sizeof path, "sfx/music/game_%d.ogg", i);
        musicGame[i] = load_music(path);
    }
    for (i = 0; i < SFX_WILLY; i++) {
        snprintf(path, sizeof path, "sfx/sounds/%s.ogg", sfxName[i]);
        sfxChunk[i] = load_chunk(path);
    }
    for (i = WILLY_NOTE_LO; i <= WILLY_NOTE_HI; i++) {
        snprintf(path, sizeof path, "sfx/sounds/willy/%d.ogg", i);
        willyChunk[i - WILLY_NOTE_LO] = load_chunk(path);
    }
}

void audio_quit() {
    int i;

    if (!audioOpen) return;
    Mix_HaltMusic();
    Mix_HaltChannel(-1);
    Mix_FreeMusic(musicTitle);
    Mix_FreeMusic(musicLoader);
    for (i = 0; i <= DEATHS; i++) Mix_FreeMusic(musicGame[i]);
    for (i = 0; i < SFX_WILLY; i++) Mix_FreeChunk(sfxChunk[i]);
    for (i = 0; i <= WILLY_NOTE_HI - WILLY_NOTE_LO; i++) Mix_FreeChunk(willyChunk[i]);
    Mix_CloseAudio();
}

static Mix_Music *current_music() {
    return musicIndex == MUS_TITLE ? musicTitle : musicIndex == MUS_LOADER ? musicLoader : musicGame[gameConfigSlowMusic ? musicDeaths : 0];
}

static void start_music() {
    if (audioOpen) Mix_PlayMusic(current_music(), musicIndex == MUS_GAME ? -1 : 0);
}

// Pans an effect channel as the synth did: left and right volumes of 0 to 256.
static void channel_stereo(int channel, int left, int right) {
    if (audioOpen) Mix_SetPanning(channel, (Uint8)SDL_clamp(left, 0, 255), (Uint8)SDL_clamp(right, 0, 255));
}

static void channel_pan(int channel, int pan) {
    channel_stereo(channel, panTable[pan], 256 - panTable[pan]);
}

static void play(int channel, Mix_Chunk *chunk, int ms) {
    if (audioOpen && chunk) Mix_PlayChannelTimed(channel, chunk, 0, ms);
}

// The title and loader tunes play once: when one has finished, the music has stopped, as
// the synth's EV_END did. Called every frame.
void audio_update() {
    if (audioMusicPlaying && musicIndex != MUS_GAME && !(audioOpen && Mix_PlayingMusic())) {
        audioMusicPlaying = MUS_STOP;
    }
}

// Each death lowers the in-game tune a semitone and slows it from 60 ticks a second by 6:
// the next slowed copy carries on from the same point in the tune. With the option off the
// deaths are still counted (save states keep them) but the tune is left alone. SDL_mixer
// before 2.6 cannot tell the position, so there the slowed copy starts from the beginning.
void audio_reduce_music_speed() {
#if HAVE_MUSIC_POSITION
    double  pos;
#endif
    int     paused;

    if (musicDeaths == DEATHS) return;
    musicDeaths++;
    if (!gameConfigSlowMusic || !audioOpen || musicIndex != MUS_GAME || !Mix_PlayingMusic()) return;

    paused = musicPaused;
#if HAVE_MUSIC_POSITION
    pos = Mix_GetMusicPosition(musicGame[musicDeaths - 1]) * (60 - 6 * (musicDeaths - 1)) / (60 - 6 * musicDeaths);
    Mix_PlayMusic(musicGame[musicDeaths], -1);
    Mix_SetMusicPosition(pos);
#else
    Mix_PlayMusic(musicGame[musicDeaths], -1);
#endif
    if (paused) Mix_PauseMusic();
}

int audio_music_deaths() {
    return musicDeaths;
}

void audio_willy_sfx(int note, int length) {
    if (note < WILLY_NOTE_LO || note > WILLY_NOTE_HI) return;
    channel_pan(CH_WILLY, audioPanX);
    play(CH_WILLY, willyChunk[note - WILLY_NOTE_LO], length * 1000 / TICKRATE);
}

void audio_sfx(int sfx) {
    if (sfx == SFX_GAMEOVER || sfx == SFX_DIE) {
        if (audioOpen) {
            Mix_HaltChannel(CH_WILLY);
            Mix_HaltChannel(CH_ITEM);
        }
    }

    switch (sfx) {
      case SFX_ITEM:
        channel_pan(CH_ITEM, audioPanX);
        play(CH_ITEM, sfxChunk[sfx], -1);
        break;

      case SFX_ARROW:
        channel_stereo(CH_EFFECT, 256 - audioPanX, audioPanX);
        play(CH_EFFECT, sfxChunk[sfx], -1);
        break;

      case SFX_DIE:
        channel_pan(CH_EFFECT, audioPanX);
        play(CH_EFFECT, sfxChunk[sfx], -1);
        break;

      case SFX_GAMEOVER:
        channel_stereo(CH_EFFECT, 256, 256);
        play(CH_EFFECT, sfxChunk[sfx], -1);
        break;
    }
}

// Starts a tune from the beginning, playing or paused, and stops the effects.
void audio_music(int music, int playing) {
    musicIndex = music;
    musicDeaths = 0;
    musicPaused = 0;
    if (audioOpen) {
        Mix_HaltMusic();
        Mix_HaltChannel(-1);
    }
    audio_play(playing);
}

// Pauses or resumes the music; effects carry on.
void audio_play(int playing) {
    audioMusicPlaying = playing;
    if (!audioOpen) return;
    if (!playing) {
        if (Mix_PlayingMusic()) {
            Mix_PauseMusic();
            musicPaused = 1;
        }
    } else if (musicPaused) {
        Mix_ResumeMusic();
        musicPaused = 0;
    } else if (!Mix_PlayingMusic()) {
        start_music();
    }
}
