#!/usr/bin/env python3
"""Render Jet Set Willy's music and sound effects to OGG files in sfx/.

The sound comes from the original square-wave synth: a probe program #includes
src-reference/audio.c and calls it as the game did, writing the samples it mixes. So the
files are what the reference played, 22050 Hz stereo, before OGG encoding, with two changes:
the left channel goes to both sides (the reference's right channel is the left inverted, which
cancels to near silence on a single speaker), and the level is raised by GAIN_DB.

  sfx/music/title.ogg, loader.ogg   played once
  sfx/music/game.ogg                one loop of the in-game tune
  sfx/music/game_1.ogg .. game_7    the same after 1..7 deaths: each death lowers the tune
                                    a semitone and slows it by 6 ticks a second
  sfx/sounds/item, die, gameover, arrow.ogg
  sfx/sounds/willy/NN.ogg           Willy's jump and fall notes, MIDI note NN, 5 ticks long;
                                    the game plays each for the ticks the jump table gives

Effects other than the game-over sound are rendered centred at full width; the game pans
them as the reference did. Needs gcc and ffmpeg. Standard library only.
"""

import array
import os
import struct
import subprocess
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src-reference")
SAMPLERATE = 22050
DEATHS = 7                      # a game has 7 lives, so the tune slows at most 7 times
WILLY_NOTES = range(63, 89)     # must match WILLY_NOTE_LO/HI in src/audio.c
GAIN_DB = 10                    # the reference is quiet; the loudest file (title) peaks near -6 dB

PROBE = r'''
#include "audio.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void DoNothing(void) {}

static void out(void) {
    short s[2];
    Audio_Output(s);
    fwrite(s, sizeof s, 1, stdout);
}

static int sfx_idle(void) {
    int i;
    for (i = 0; i < NSFX; i++)
        if (sfxInfo[i].DoSfx != DoNothing || sfxInfo[i].channel->DoPhase != DoNothing) return 0;
    return 1;
}

int main(int argc, char *argv[]) {
    const char *what = argv[1];
    int         arg = atoi(argv[2]), i, clock;

    Audio_Init();
    if (!strcmp(what, "music")) {           // until the tune stops itself
        Audio_Music(arg, MUS_PLAY);
        do out(); while (audioMusicPlaying);
    } else if (!strcmp(what, "game")) {     // one loop, after `arg` deaths
        Audio_Music(MUS_GAME, MUS_PLAY);
        for (i = 0; i < arg; i++) Audio_ReduceMusicSpeed();
        // Each sample is written once the next shows it was still in this loop: the
        // sample in which EV_END rewinds the score starts the next one.
        short prev[2], s[2];
        Audio_Output(prev);
        for (clock = musicClock; ; clock = musicClock) {
            Audio_Output(s);
            if (musicClock < clock) break;
            fwrite(prev, sizeof prev, 1, stdout);
            memcpy(prev, s, sizeof s);
        }
        fwrite(prev, sizeof prev, 1, stdout);
    } else if (!strcmp(what, "sfx")) {
        Audio_Play(MUS_STOP);
        Audio_Sfx(arg);
        if (arg != SFX_GAMEOVER) ChannelStereo(curSfx->channel, 256, 256);
        do out(); while (!sfx_idle());
    } else if (!strcmp(what, "willy")) {
        Audio_Play(MUS_STOP);
        Audio_WillySfx(arg, 5);
        ChannelStereo(sfxInfo[0].channel, 256, 256);
        do out(); while (!sfx_idle());
    }
    return 0;
}
'''

SFX = {"item": 0, "die": 1, "gameover": 2, "arrow": 3}   # SFX_* in audio.h
MUSIC = {"title": 0, "loader": 2}                        # MUS_* in audio.h


def write_wav(path, pcm):
    samples, gain = array.array("h"), 10 ** (GAIN_DB / 20)
    samples.frombytes(pcm)
    out = array.array("h")
    for left in samples[0::2]:
        v = max(-32768, min(32767, round(left * gain)))
        out.extend((v, v))
    pcm = out.tobytes()
    with open(path, "wb") as f:
        f.write(b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVE")
        f.write(b"fmt " + struct.pack("<IHHIIHH", 16, 1, 2, SAMPLERATE, SAMPLERATE * 4, 4, 16))
        f.write(b"data" + struct.pack("<I", len(pcm)) + pcm)


def render(probe, tmp, out_path, what, arg):
    pcm = subprocess.run([probe, what, str(arg)], check=True, capture_output=True).stdout
    wav = os.path.join(tmp, "out.wav")
    write_wav(wav, pcm)
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    # bitexact: a fixed stream serial number and no encoder tag, so the same sound gives
    # the same file and regenerating does not change what is committed
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", wav, "-c:a", "libvorbis", "-q:a", "8",
                    "-fflags", "+bitexact", "-flags:a", "+bitexact", out_path], check=True)
    print(f"wrote {os.path.relpath(out_path, ROOT)}  ({len(pcm) // 4 / SAMPLERATE:.2f}s)")


def main():
    music, sounds = os.path.join(ROOT, "sfx", "music"), os.path.join(ROOT, "sfx", "sounds")
    with tempfile.TemporaryDirectory() as tmp:
        c, probe = os.path.join(tmp, "probe_audio.c"), os.path.join(tmp, "probe_audio")
        with open(c, "w") as f:
            f.write(PROBE)
        subprocess.run(["gcc", "-w", "-O2", "-I", SRC, c, os.path.join(SRC, "misc.c"), "-o", probe,
                        "-no-pie", "-Wl,--unresolved-symbols=ignore-all"], check=True)

        for name, index in MUSIC.items():
            render(probe, tmp, os.path.join(music, name + ".ogg"), "music", index)
        for deaths in range(DEATHS + 1):
            name = "game.ogg" if deaths == 0 else f"game_{deaths}.ogg"
            render(probe, tmp, os.path.join(music, name), "game", deaths)
        for name, index in SFX.items():
            render(probe, tmp, os.path.join(sounds, name + ".ogg"), "sfx", index)
        for note in WILLY_NOTES:
            render(probe, tmp, os.path.join(sounds, "willy", f"{note}.ogg"), "willy", note)


if __name__ == "__main__":
    main()
