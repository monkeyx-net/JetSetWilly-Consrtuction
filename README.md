# JET SET WILLY

## About

Originally written in 1984 by Matthew Smith (Software Projects). This port has been created to help people enjoy playing the game on modern platforms, and to have fun editing and creating their own rooms.

Based on Steve Clark's SDL2 port, [fawtytoo/JetSetWilly](https://github.com/fawtytoo/JetSetWilly), and distributed under the same zlib licence (see [LICENCE](LICENCE)). It is built the same way as its sister project, Manic Miner Construction Kit.

## Fork History

Hard fork of [fawtytoo/JetSetWilly](https://github.com/fawtytoo/JetSetWilly) by Steve Clark, taken on 22 October 2026. The upstream commit it was taken from was not recorded. The original code is kept, unchanged apart from its licence headers, in `src-reference/`; the game is built from `src/`.

### Changes since the fork

**Room data**
- Rooms, NPCs, NPC sprites, Willy's sprite and start, the rope and the rope rooms moved from C tables (`levels.c`, `robots.c`, `miner.c`, `rope.c`, `game.c`) to `levels.json`.
- JSON parser added (`json.c`). `levels.json` is checked field by field on load (`gamedata.c`).
- Fixed a typo in the original data that made an NPC in Priests' Hole walk off its row and up the screen.

**Graphics**
- Hi-res 512×384 screen drawn from PNG sheets: Willy, NPCs, arrows, a per-room tile sheet, the title picture and the game-over plinth and boot (`hires.c`). No graphics are left in the C code. Collisions still use the original bitmaps.
- SDL_ttf fonts made from the original bitmap fonts (`JetSetWilly-Small.ttf`, `JetSetWilly-Large.ttf`) replace the built-in character sets; the game looks as it did, and the fonts can be restyled in a font editor.
- Fixed the last frame of the death flash, which read a colour from past the end of the palette.
- Fullscreen by default; windowed at 3× scale; F11 toggles.

**Audio**
- SDL_mixer with OGG music and sound effects replaces the square-wave synth. The files are rendered from the original synth, so they sound as it did, including the tune slowing with each life lost.

**New features**
- 5 save-state slots (`savestate.c`).
- Replay recording and playback (`replay.c`).
- Best item count and best finishing time saved to `gameconfig.dat`.
- Options menu (lives, music, replay).
- Demo mode (a tour of the rooms).
- Game controller support.
- Command-line options.
- Start-up check for every asset, listing each missing or invalid file (`assets.c`).

**Removed**
- The copy-protection codes screen.
- Cheat mode.

**Tooling**
- Browser room editor (`web/editor/`) and Emscripten web build (`make web`, `shell.html`).
- Headless regression simulator (`tests/sim.c`, `make sim`, `make sim-check`).
- Python tools in `tools/`: `c_to_json.py`, `gen_sprites.py`, `gen_screens.py`, `gen_fonts.py`, `gen_audio.py`, `fmt_levels.py`, `convert_style.py`.
- Code restyled from `CamelCase` (`Video_Write`) to `snake_case` (`video_write`).

---

## Tech Specs

| Property | Value |
|----------|-------|
| Language | C (C99), JavaScript (ES modules), Python 3 (tools, standard library only) |
| Version | v0.0.2 |
| Renderer | SDL2 — hi-res 512×384 layer for the title, play, the death flash, the pause, the demo, game over and the status bar's life figures; integer-scaled 256×192 low-res screen beneath it for the status bar text, the loader and the menus |
| Display | Fullscreen-desktop default; windowed at 3× scale; F11 toggles. Whole-number scaling where it fits well, otherwise drawn one scale up and shrunk smoothly to fill the screen (e.g. 720×720 handhelds) |
| Frame rate | 60 fps; the game itself moves 12 times a second, as the original |
| Colour palette | 16 colours (ZX Spectrum-inspired, with extra shades); per-pixel colouring, no colour clash |
| Audio | SDL_mixer at 22 050 Hz stereo; OGG tunes (title, loader, in-game and 7 slowed copies of it); OGG effects; one OGG per Willy jump/fall note |
| Fonts | SDL_ttf — JetSetWilly-Small (8 px, proportional) and JetSetWilly-Large (8×16), made from the original bitmaps |
| Sprite format | 32×32 px hi-res sprites from PNG (`willy.png`, `npcs.png`, `gameover.png`), `arrow.png`, `title.png` with `title_logo.png`, and `tiles.png` (a row per room, a 16×16 cell per tile slot; set pixels take the tile's ink, the rest its paper). Collisions use the 16×16 bitmaps in `levels.json` (16 rows of 16 bits) |
| Room format | JSON (`levels.json`) — 60 rooms (tiles, exits, items, rope), NPCs, sprites, Willy's start |
| Save format | Plain text key=value / CSV (`savestate_N.dat`, `gameconfig.dat`, `replay.dat`) |
| Platforms | Linux (x64, arm64), macOS (arm64), Windows x64 (MSYS2 MINGW64), WebAssembly (Emscripten) |
| Build | `make` (Linux/macOS), `make web` (Emscripten); CI via GitHub Actions |

See [CHANGELOG.md](CHANGELOG.md) for the history of changes.

---

## Controls

### Keyboard — In Game

| Key | Action |
|-----|--------|
| `←` / `→` | Move left / right |
| `Space` | Jump |
| `Pause` / `Tab` | Pause / unpause |
| `Alt` | Toggle the in-game tune on/off |
| `U` | Save to the next slot (cycles slots 1–5) |
| `R` | Start / stop recording a replay |
| `Escape` | Abandon the game and return to the title screen |
| `F11` | Toggle fullscreen / windowed |

### Keyboard — Title Screen

| Key | Action |
|-----|--------|
| `Enter` | Start a new game |
| `L` | Open the load-game menu |
| `O` | Open the options menu |
| `Escape` | Quit |

### Keyboard — Options Menu

| Key | Action |
|-----|--------|
| `↑` / `↓` | Choose a line (lives, music, replay) |
| `←` / `→` | Change the number of lives, or the music setting |
| `Enter` | Keep the settings and return to the title, or play the replay |
| `Delete` | Erase the replay |
| `Escape` | Cancel and return to the title |

### Keyboard — Load Game Menu

| Key | Action |
|-----|--------|
| `↑` / `↓` | Choose a slot |
| `Enter` | Load the slot |
| `Delete` | Erase the slot |
| `Escape` | Return to the title |

### Game Controller

Controllers are opened when they are plugged in, and the next one is used if one is unplugged.

| Button | Action |
|--------|--------|
| D-pad `←` / `→`, left stick | Move |
| D-pad `↑` / `↓` | Menu navigation |
| `A` / `B` | Jump |
| `A` / `Start` | Enter: start the game, confirm |
| `Back` | Escape |
| `X` / `LB` | Pause |
| `Y` / `RB` | Toggle the tune |

---

## Features

### Bests

- The most items collected in one game, and the earliest time on the game clock at which a game was finished, are saved to `gameconfig.dat` as soon as they are beaten.
- They are shown in the options menu.

### Save States

- Up to **5 save slots** (`savestate_1.dat` – `savestate_5.dat`).
- Press `U` during play to save. The slot cycles automatically (1 → 2 → … → 5 → 1), and "Saved in slot N" shows in the status bar.
- A save holds the room, lives, items, the clock, the game mode, every room's collected items, Willy, the NPCs, the rope and the tune; a loaded game carries on exactly where it was saved.
- Load from the title screen with `L`. Damaged save files are refused.

### Replay Recording

- Press `R` during play to start recording; a flashing **REC** shows in the status bar. Press `R` again to stop and save `replay.dat`.
- The replay holds the game as it was when recording started, then the keys of every frame (including pause and the tune key), so it plays back exactly.
- Leaving the game while recording (`Escape`, game over) stops and saves the replay.
- Play it from the options menu; **REPLAY** shows in the status bar. `R` or `Escape` stops it.

### Options Menu

Opened from the title screen with `O`.

| Setting | Range | Notes |
|---------|-------|-------|
| Lives | 1–7 | Saved to `gameconfig.dat` |
| Music | slows / steady | `slows` (the original): the in-game tune drops a semitone and slows with each life lost. `steady` keeps it at full speed. Saved to `gameconfig.dat` |
| Replay | — | Shown when `replay.dat` exists: `Enter` plays it, `Delete` erases it |

### Demo Mode

When the title screen's scrolling message has run through without a key being pressed, the game tours the 60 rooms, about 5 seconds each, with the NPCs and ropes moving. Any key returns to the title.

### The End

Collect every item before midnight and Maria lets Willy into the Master Bedroom; he then runs to the toilet in The Bathroom. At midnight the game is over.

---

## Command Line

```
jetsetwilly [options]

  -h,  --help              Show help and exit
  -w,  --window            Start in a window (default: fullscreen)
  -s,  --scale N           Window scale 1–8 (default: 3, implies --window)
       --screenshot PATH   Save a PNG of the window after 400 frames and exit (implies --window)
  -ns, --nosticks          Disable game controller support
```

---

## Room Editor

A browser-based room editor lives in `web/editor/`. Build the web version once (`make web`, which puts `levels.json` next to it), then `make serve` and open http://localhost:8080/editor/.

Features:
- The 60 rooms, with their names, border colours and exits (up, right, down, left). The game finds some rooms by number, so there are always 60.
- Paint, erase and flood-fill the 32×16 grid of tile slots.
- Tile designer: the 8×8 pixels, type (space, solid, floor, conveyor, ramp, harm, item…), paper, ink and flashing of each of a room's 10 slots.
- Items (up to 12 a room), the room's rope, and Willy's start.
- NPCs (up to 8 a room): every move (left/right, up/down, arrows, static, Maria) and the toilet, with their paths drawn.
- Sprite designer for the NPC sprites (8 frames each) and Willy's 16 frames.
- Import / export `levels.json`, written exactly as `make fmt-levels` writes it.

The hi-res sheets follow `levels.json`: run `make sprites` after changing tiles or sprites, or redraw `gfx/sprites/*.png` by hand.

---

## Build

```
# Native (needs SDL2, SDL2_image, SDL2_mixer and SDL2_ttf)
make

# Web (Emscripten)
make web
make serve

# Rebuild the generated assets
make sprites        # gfx/sprites from levels.json (and the title and game-over pictures)
make fonts          # gfx/fonts from the original bitmap fonts
make audio          # sfx from the original synth (needs gcc and ffmpeg)
make fmt-levels     # reformat levels.json after a scripted edit

# The game checks levels.json and all of its image, font and sound files at start-up,
# and will not run if any are missing or invalid; the error names each problem.

# Headless regression check: plays every room with seeded input and prints the game
# state each frame. make sim-check fails if the output differs from tests/sim.sha256.
make sim
./sim > before.txt
make sim-check
```

CI builds run on Ubuntu x64, Ubuntu arm64, macOS arm64, Windows x64 (MSYS2 MINGW64) and Emscripten via GitHub Actions on push to `main` or `master`.
