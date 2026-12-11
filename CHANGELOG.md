# Jet Set Willy Construction Kit — Changelog

---
## Changelog

### v0.0.2 (2026-12-11)

#### Sound

- **Audible on single speakers** — every music file and sound effect had its right channel as the left inverted, so the two cancelled to near silence when mixed down to one speaker (handhelds). Both channels now carry the same signal, and all sound is 10 dB louder.

#### Display

- **Sharper scaling** — the picture is drawn one whole-number scale up and shrunk to fit, instead of drawn smaller and enlarged, or at an exact whole-number scale when that fills the screen well (e.g. 5× at 1920×1080). It is laid out for the screen's real size, so it is centred on 720×720 handhelds such as the RGB30.

#### Build

- **macOS no longer blocks a release** — if the macOS build fails or GitHub cancels it for lack of a runner, the release is published with the other builds.

### v0.0.1 (2026-10-22)

First version: Steve Clark's SDL2 Jet Set Willy ([fawtytoo/JetSetWilly](https://github.com/fawtytoo/JetSetWilly)) rebuilt the way Manic Miner Construction is, with its data, graphics, fonts and sound outside the code.

#### Data

- **levels.json** — all 60 rooms, their NPCs (44 shared sprites), Willy's sprite and start, the rope swing and the rope rooms load from `levels.json`, checked field by field at start-up. `tools/c_to_json.py` builds it from the original source.
- **Priests' Hole NPC** — a typo in the original data made one NPC walk off its row and up the screen; it now walks between columns 8 and 24.

#### Graphics and text

- **Hi-res screen** — play, the title, the pause, game over and the status bar's life figures are drawn at 512×384 from `gfx/sprites/*.png` (`tools/gen_sprites.py` and `tools/gen_screens.py` make them from `levels.json` and the original code, so the game looks as before until they are redrawn). No graphics are left in the C code. Collisions still use the original bitmaps.
- **Fonts** — the text is drawn with SDL_ttf from `gfx/fonts/JetSetWilly-Small.ttf` and `JetSetWilly-Large.ttf`, made from the original bitmap fonts by `tools/gen_fonts.py`.
- **Death flash** — the effect's last frame no longer reads a colour from past the end of the palette.

#### Sound

- **OGG music and effects** — `tools/gen_audio.py` renders the original synth to `sfx/`, played with SDL_mixer. The in-game tune still slows and drops a semitone with each death (pre-rendered). With no audio device the game runs silently.

#### Game

- **Save states** — `U` saves to the next of 5 slots; `L` on the title loads one.
- **Replays** — `R` records; Options → Replay plays it back.
- **Title keys** — the title screen shows `O = Options   L = Load` under the scrolling message.
- **Options** (`O` on the title) — lives (1–7), whether the in-game tune slows with each death (on by default, as in the original), and the best item count and finishing time, kept in `gameconfig.dat`.
- **Demo** — left on the title, the game tours the rooms.
- **Controls** — game controllers (hot-plugged), `F11` for fullscreen, and `-h`, `-w`, `-s N`, `--screenshot PATH`, `-ns` on the command line.
- **Removed** — the copy-protection codes screen and the cheat mode.
- **Speed** — the game is paced by the clock at 60 ticks a second, not by vsync, so it no longer runs too fast in a window (where vsync may be ignored) or on a high-refresh display. `--screenshot` counts 400 ticks. Between ticks it sleeps rather than redraw, so it uses about half the CPU.

#### Editor

- **Room editor** (`web/editor/`) — paint rooms, link their exits, place NPCs, items, the rope and Willy's start, design tiles and sprites, and import/export `levels.json` (exported exactly as `make fmt-levels` writes it).

#### Build & Release

- **Web build** — `make web` builds an Emscripten version into `web/`; `make serve` serves it.
- **CI** — the GitHub Actions workflow checks `levels.json` formatting and that the headless sim's gameplay is unchanged (`make sim-check`), then builds Linux, macOS, Windows and Web packages.
