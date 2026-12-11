# PROGRESS

Task tracker for rebuilding Jet Set Willy as a construction kit. The pattern to follow is `../Manic-Miner-Construction` (MM). JSW ref means a file in `src-reference/`, which is read-only. See `CLAUDE.md` for the conventions.

Tick items off as they are finished, and add a line to the status log at the bottom.

---

## Phase 0: Scaffold

MM source: `Makefile`, `tools/convert_style.py` · JSW ref: all of `src-reference/`

- [x] Copy `src-reference/` → `src/`
- [x] Add an MM-style `Makefile` (TARGET `jetsetwilly`, `$(O)` object dir, `-MMD` deps). SDL2 only for now; SDL_image/mixer/ttf are added in the phases that need them
- [x] Add `.gitignore` and run `git init`
- [x] Build and run with no code changes
- [x] Adapt `tools/convert_style.py` and convert `src/` to snake_case (K&R braces too). The rename list is explicit, new names come from `to_snake()` plus `OVERRIDES`, and string/char literals are skipped. Only functions and EVENT names are renamed; variables (`gameLevel`, `robotStart`) and struct fields such as `fIndex` keep their camelCase, as in MM

**verify:** `make` builds, and the game plays the same as the reference build.

_Result:_ builds with no warnings and starts. Every PROGBITS section (`.text`, `.data*`, `.rodata*`, `.eh_frame`) of every object is byte-identical between builds from `src-reference/` and from the converted `src/`. A full manual play-through has not been done yet.

## Phase 1: Data extraction to JSON

MM source: `tools/c_to_json.py`, `tools/fmt_levels.py`, `src/json.c`, `src/gamedata.c` · JSW ref: `levels.c`, `robots.c`, `rope.c`, `miner.c`, `game.c`

- [x] Adapt `tools/c_to_json.py` to write `levels.json` from the C tables. Instead of parsing C with regexes as MM does, it compiles small probes that `#include` the files in `src-reference/`, so macros and zero-filled slots come out exactly as the compiler sees them. The rope rooms and Willy's start are read by calling `Rope_Init`/`Miner_Init`.
  - [x] Rooms: name, border, `map[4]`, `data[512]`, all 10 `gfx`/`info` slots (unset ones are zeros, and `level_init` depends on them), items, rope
  - [x] Robots per room: move, draw, x, y, min/max as `[column, pixel row]`, speed, sprite, ink, update, frame, mask; `null` for an empty slot
  - [x] Remove duplicate robot sprites into a shared `sprites` array: 44 unique sprites for 199 robots
  - [x] `willy_sprite` (16 frames: Willy 0-7, the Nightmare Room pig 8-15) and `willy` start (room 33, cell 20,13)
  - [x] `rope_swing` (the 86-step table) and a per-room `rope` {x, ink}
- [x] Copy `src/json.c` from MM
- [x] Rewrite `src/gamedata.c` for the JSW schema so it checks every field. Ranges are the ones the code can draw without writing outside the screen; e.g. a rope must hang from column 12 to 19, because it can swing 96 pixels either side
- [x] Remove the C data tables from `levels.c`, `robots.c`, `miner.c`, `rope.c` and `game.c` (`ROBOT_44`/`ROBOT_45`, the cheat-mode marker, stayed until cheat mode was removed)
- [x] Add `tools/fmt_levels.py` and the `make fmt-levels` target; `make` runs `fmt_levels.py --check`
- [x] Add a minimal `tests/sim.c` early, so there is a baseline to diff against (the full version is in Phase 5)

**verify:** `make sim` output is the same before and after the extraction.

_Result:_ all 140,000 lines of `./sim` output are identical before and after. Corrupting a field in `levels.json` stops the game with a message naming it (e.g. `rooms[5].map[2] is 60, must be 0 to 59`).

## Phase 2: Graphics assets

MM source: `tools/gen_sprites.py`, `tools/gen_title.py`, `src/hires.c`, `src/collision.c`, `src/assets.c`, `gfx/fonts/` · JSW ref: `levels.c`, `robots.c`, `miner.c`, `rope.c`, `title.c`, `video.c`

- [x] Adapt `tools/gen_sprites.py` (white-on-clear masks, each low-res pixel drawn 2×2; the game tints them):
  - [x] `gfx/sprites/willy.png`: 16 frames of 32×32 (Willy 0-7, the pig 8-15)
  - [x] `gfx/sprites/robots.png`: 8 frames per `levels.json` sprite
  - [x] `gfx/sprites/tiles.png`: one row per room × 10 slots, 16×16 cells
  - [x] `gfx/sprites/arrow.png`: 16×6, both directions. The rope has no sheet: each segment is one low-res pixel, drawn as a 2×2 dot
- [x] `tools/gen_screens.py` (in `make sprites`) builds `gfx/sprites/title.png` (the title picture, captured from the original drawing, in palette colours), `title_logo.png` (the logo cells) and `gameover.png` (plinth, boot, Willy) from `src-reference/`
- [x] ~~Codes-screen images~~ — not needed: `codes.c` is removed
- [x] Port `hires.c` (512×256) and `assets.c`. **`collision.c` is not ported:** the low-res 256×192 screen is still drawn as before, and its pixels already give pixel-perfect collisions and the rope grab; MM only needed `collision.c` because it stopped drawing sprites at low res. The hi-res layer covers the playfield and only changes the look, so collisions follow the `levels.json` bitmaps, not the PNGs. It reads the state *as last drawn* (`level_get_render_tile`, `robots_get_render_data`, `miner_get_render_data`, `rope_get_render_data`, `die_get_ink`), so it shows exactly what the low-res screen shows
- [x] The hi-res renderer draws ramps, conveyors, items, flashing tiles, ropes, arrows, Maria, the toilet, Willy (blue under the water in the Swimming Pool; the pig in the Nightmare Room) and the death flash
- [x] Hi-res for the other screens: the title (picture, flashing logo, colour cycling by palette index), game over (boot, leg, flashing background, "Game Over" in the large font opened at 32), the pause colour cycle, and the life figures in the status bar; the hi-res layer now covers the whole screen, see-through where the low-res text shows. The loader and menus are text only and stay low-res. Checked: 3,594 hi-res frames of loader, title, play, pause and game over equal the old low-res drawing pixel for pixel; then the title picture glyphs, `titleJSW`, the game-over bitmaps and `dieBlank` were deleted from the C code, and the hi-res frames stayed identical (same hash). No graphics are left in `src/`: everything drawn comes from `levels.json`, `gfx/sprites` or `gfx/fonts`. _(First deferred, then done so that every graphic is an asset.)_
- [x] Replace the bitmap fonts in `video.c` with SDL_ttf. **Decision:** not MM's fonts; `tools/gen_fonts.py` (`make fonts`) turns JSW's own two bitmap fonts into `gfx/fonts/JetSetWilly-Small.ttf` (8 px, proportional) and `JetSetWilly-Large.ttf` (8×16), one square per pixel, so the game looks exactly as before and the fonts can be restyled in a font editor. `video_init` renders each glyph through SDL_ttf into the old glyph tables and reports one that is missing or does not fit its cell. The picture glyphs 0x10-0x14 (title, loader) stay in `video.c`. Verified: all 192 glyphs round-trip exactly, and the sim (which draws the status bar every frame) is identical
- [x] Add the `make sprites` target (`gen_title.py` joins it when written)

**verify:** the game starts, every room renders correctly, and removing any PNG gives the named asset error at start-up.

_Result (2a, gameplay):_ a throwaway harness played every room headless and rendered the hi-res layer with SDL's software renderer. With the 2× default art, every 2×2 block matched its low-res pixel in all 140,000 frames, except the `dieLevel` -1 frames (see Decisions), where hi-res draws black. Screenshots through the real renderer show the layer aligned with the HUD. Removing any of the four PNGs, or a `robots.png` with too few rows, stops start-up with the file named.

## Phase 3: Sound assets

MM source: `tools/gen_audio.py`, `src/audio.c` · JSW ref: `audio.c`, `miner.c`, `die.c`, `main.c`

- [x] `tools/gen_audio.py`: unlike MM's re-implementation in Python, it compiles a probe around the original `src-reference/audio.c` and records what the synth mixes, so the files are the reference's sound (before OGG encoding)
  - [x] `sfx/music/{title,loader}.ogg` (played once) and `game.ogg` (one loop, 25.17 s)
  - [x] `sfx/sounds/{item,die,gameover,arrow}.ogg`, rendered centred; the game pans them live with `Mix_SetPanning` and the reference's pan table
  - [x] Willy's jump/fall notes: `sfx/sounds/willy/63.ogg` to `88.ogg` (the `jumpInfo` pitches and the `78 - air` fall pitches), each 5 ticks; the game plays each for the ticks the call asks for
- [x] Rewrite `src/audio.c` on SDL_mixer, keeping the API (`audio_music`, `audio_play`, `audio_sfx`, `audio_willy_sfx`, `audioMusicPlaying`) and the synth's three effect channels (Willy, items, the rest). New: `audio_update` (each frame; a once-only tune that has finished sets `audioMusicPlaying` to stop, as `EV_END` did) and `audio_quit`
- [x] Replace `Audio_ReduceMusicSpeed`. **Decision:** pre-rendered. A game has 7 lives, so the tune can slow at most 7 times; `game_1.ogg` to `game_7.ogg` are the exact slowed copies (a semitone lower and 6 ticks a second slower each), and a death switches to the next at the same tick of the tune
- [x] Remove the `SDL_OpenAudioDevice` callback from `main.c`
- [x] Add the `make audio` target

**verify:** `make audio` regenerates every file, every sound plays in game, and the game runs silently when there is no audio device.

_Result:_ `make audio` writes all 40 files in about 6 s; the slowed tunes last exactly 60/(60 − 6k) times as long. With no audio device the loader goes straight on (and so does the title) instead of waiting for music; with a (dummy) device the loader waits the 1.30 s of its tune as before. A death switches tunes at the same tick (checked at tick 188, also while paused). A missing sound file stops start-up with its name. Sim identical. **Not yet checked by ear** on a real device.

## Phase 4: Game features at MM parity

MM source: `src/savestate.c`, `src/replay.c`, `src/main.c`, `src/title.c`, `src/game.c` · JSW ref: `game.c`, `main.c`, `title.c`

- [x] `savestate.c`: 5 slots (`savestate_N.dat`, `key=a,b,c` lines as MM's). U saves during play to the next slot ("Saved in slot N" in the status bar); L on the title opens the load menu (Up/Down, Enter, Delete, Esc). A snapshot holds the game (room, lives, items, mode, clock and its ticks, game-timer phase, music and its slowdown), every room's collected items and conveyor rotation, the room's tile colours, Willy (and his death restore point, rope segment and where he was drawn), the 8 robots and the rope. Every value is range-checked on reading, so a damaged file is refused. A loaded game is not drawn until its next tick, as the saved game had already drawn its room. U is ignored on the frame a room restarts after a death
- [x] `replay.c`: R in play starts and stops recording (flashing REC in the status bar), to `replay.dat`: the snapshot at the start (as save states) and an entry per frame of the keys the game polls plus up to two keys pressed (pause, music...; save/record/escape kept only as "a key was pressed", for the inactivity count, now part of the snapshot). Leaving the game (Escape, game over) stops and saves. Options → Replay plays it (REPLAY in the status bar; R or Escape stops it) or Del erases it. R is ignored while paused: a replay starts unpaused
- [x] `gameconfig.dat`: lives (1-7: the status bar has 7 life colours), best item count (saved when beaten, at the item) and best time (earliest clock time Willy reached the toilet)
- [x] Options menu (O on the title): lives, replay (play / erase, when there is one), and shows the bests. No starting-room option as MM's starting level: Willy's start cell is only safe in The Bathroom
- [x] Demo mode: when the title ticker has scrolled through with no key pressed, a tour of the 60 rooms (about 5 s each, robots and ropes moving, no Willy, hi-res). Any key, or the last room, returns to the title. JSW has no attract mode of its own, and MM's moving-miner demo needs MM's level structure. The title ticker now also lists O, L, U, R and F11
- [x] Game controller support (SDL_GameController, hot-plugged; d-pad/left stick move, A or B jump, A/Start enter, Back escape, X/LB pause, Y/RB music). Unlike MM, B does not also mean escape, which in MM abandons the game when jumping with B
- [x] Command-line options: `-w`, `-s`, `--screenshot`, `-ns`, `-h`; an unknown option is an error. `--screenshot` saves what the window shows (hi-res included), not just the low-res screen as MM does
- [x] Fullscreen toggle: F11. Not Alt+Enter as in MM: Alt already toggles the music in JSW

**verify:** saving and loading in the middle of a room round-trips, and a recorded replay plays back identically.

_Result (save states):_ a throwaway harness played each of the 60 rooms with random input, saved to a file and read it back, then compared the next 500-590 frames (state and screen) against the game restored from the file and given the same input: identical in all ~150 runs that reached a save point (3 seeds; the others had died out before it). Through the real keys (U in play, Esc, L, Enter) the loaded game carried on frame-identical.

_Result (replay):_ 1,000 frames recorded through the real keys, with the held keys changing and a pause and unpause in the middle, played back from the options menu frame-identical (state and screen), then returned to the title.

## Phase 5: Tooling

MM source: `tests/sim.c`, `web/editor/`, `shell.html`, `Makefile` (web targets), `.github/workflows/build.yml`

- [x] `tests/sim.c`: headless, walks every room with seeded input (written in Phase 1). New: `make sim-check` compares its output with `tests/sim.sha256`, so CI catches a change in gameplay
- [x] `web/editor/` (MM's look and CSS; new `app.js` for the JSW schema): the 60 rooms (fixed: the game finds some by number), room grid (paint, erase, fill), map exits, border, name, robots (every move and draw; arrows' counter and direction; walk paths shown), items (12 a room; the Paint tool will not paint an item-type slot, which the game would not count), rope (columns 12-19), Willy's start, tile designer (pixels, type, paper, ink, flash), sprite designer (robot sprites and Willy's 16 frames), import/export. Served from `web/editor/`, it loads `../levels.json` (`make web` puts it there)
- [x] Emscripten `make web`, `make serve` and `shell.html` (MM's, with its touch controls). As in MM the game starts once `levels.json` is fetched, and `web/` is committed. Unlike MM the loop runs at 60 frames a second whatever the display's refresh rate (MM's runs once per animation frame, so too fast on a 120/144 Hz display). Checked in headless Firefox: loader, title, Enter, The Bathroom in hi-res (with SDL's software renderer: the WebGL canvas runs without errors but cannot be screenshotted headless, so look at it in a real browser)
- [x] CI workflow: MM's, with `GAME_NAME`/binary renamed, `master` as well as `main`, and `make sim-check` on Linux. `CHANGELOG.md` (v0.0.1) written now, as the workflow takes the version from it. MinGW has no `getline`, so the replay reader uses `fscanf`. **Not run yet:** this repository has no GitHub remote

**verify:** CI passes, and exporting from the editor round-trips with no diff after `tools/fmt_levels.py --check`.

_Result:_ in headless Firefox the editor lists the 60 rooms and exporting without edits gives `levels.json` byte for byte. Scripted edits (paint, item, robot turned into an arrow, rope) exported only those changes, passed `fmt_levels.py --check`, and the game loaded the file. CI not run: no GitHub remote yet.

## Phase 6: Docs and release

MM source: `README.md`, `CHANGELOG.md`, `LICENCE`

- [x] `README.md` in MM's structure: About, Fork History, Tech Specs, Controls, Features, Command Line, Editor, Build. The upstream commit the fork was taken from is not recorded (`src-reference/` has no history): add it to Fork History if known
- [x] `CHANGELOG.md` v0.0.1 (written in Phase 5 for CI)
- [x] `LICENCE` (zlib, credit Steve Clark). Added early: the per-file copyright headers were removed from `src/` (as in MM), so this file now carries the notice that zlib clause 3 requires

**verify:** the README renders cleanly, and every command it documents works.

_Result:_ `make`, `make sprites`, `make fonts`, `make audio`, `make fmt-levels`, `make sim-check`, `make web` and `--help` all run. `make audio` used to rewrite every OGG (ffmpeg picks a random Ogg serial number); with ffmpeg's bitexact flags two runs now give identical files, and all 40 decode to the same audio as before.

---

## Decisions / open questions

- [x] **Remove `codes.c` and `cheat.c`?** _Removed: the loader goes straight to the title, and there is no cheat mode (nor its marker sprite, the key mappings only they used, or picture glyph 0x15)._
- [x] **Data file name: `rooms.json` or `levels.json`?** _Built with the default, `levels.json`._ _Default: `levels.json`, so MM's tools and editor carry over with little change._
- [x] **What do the hi-res sprites start from?** _Built with the default: the 16×16 bitmaps drawn 2× (`make sprites`), ready to be redrawn by hand._ _Default: upscale the 16×16 bitmaps 2×, then hand-draw over them later._
- [x] **Fix the robot typo in Priests' Hole?** _Fixed (separate commit)._ In the reference, robot `robots[38][3]` sets `.pos` twice (`.pos = POS(22, 80), .pos = POS(8, 80)`); the second was surely meant to be `.min`. As written, its `min` is 0, so it walks left off column 0, wraps up through the rows above, and only turns at the top-left of the screen. `levels.json` keeps that faithfully (`"min": [0, 0]`). The fix is a data edit to `"x": 22, "min": [8, 80]`; it changes the sim output, so it should be its own commit. _Proposed: fix it._
- [x] **Fix the last death-flash frame?** _Fixed: `die_drawer` draws nothing once `dieLevel` < 0._ In the reference, `die_ticker` takes `dieLevel` to -1 and `die_drawer` still runs that frame, filling the playfield with colour `(u8)(-1 >> 1)` = 255: one frame read from past the end of the 16-colour palette (undefined behaviour, a garbage colour). The hi-res layer draws black for that frame. The fix (draw nothing once `dieLevel` < 0) changes the sim output on those frames, so it should be its own commit. _Proposed: fix it._
- [x] **What replaces `Audio_ReduceMusicSpeed`?** _Pre-rendered slowed copies (see Phase 3)._

---

## Status log

- 2026-10-22: docs created (`CLAUDE.md`, `PROGRESS.md`), no code yet.
- 2026-10-22: Phase 0 done. `src/` builds, is snake_case/K&R, and its machine code is byte-identical to the reference.
- 2026-10-22: Phase 1 done. All game data is in `levels.json`; sim output identical to the reference.
- 2026-10-22: fixed the Priests' Hole robot typo from the reference (`robots[38][3]`: x 22, min [8, 80]). Sim output changes only in frames spent in room 38.
- 2026-10-22: Phase 2a done: hi-res gameplay layer from generated sprite sheets, pixel-exact against the low-res screen.
- 2026-10-22: `.git` was deleted and re-initialised; history restarts at a single commit of the Phase 2a state.
- 2026-10-22: fonts moved to `gfx/fonts` (generated from JSW's bitmaps), loaded with SDL_ttf; sim identical.
- 2026-10-22: Phase 3 done: music and effects are OGG files rendered from the original synth, played with SDL_mixer.
- 2026-10-22: fixed the last death-flash frame (palette read out of range). Sim changes on exactly those 1,139 frames; hi-res now matches low-res on every frame.
- 2026-10-22: removed the codes (copy-protection) screen and cheat mode. Sim identical; loader → title → game checked headless.
- 2026-10-22: Phase 4a: command line, fullscreen toggle, game controller; frame timer no longer divides by a 0 refresh rate.
- 2026-10-22: Phase 4b: gameconfig.dat and the options menu; the sim now runs in a scratch directory, as MM's does.
- 2026-10-22: Phase 4c: save states (5 slots, U to save, L to load), verified frame-exact.
- 2026-10-22: Phase 4d: replay recording and playback, verified frame-exact.
- 2026-10-22: Phase 4 done: demo mode (a tour of the rooms) and the keys in the title ticker.
- 2026-10-22: Phase 5 (part): web build, CI workflow, sim-check, CHANGELOG.
- 2026-10-22: Phase 5 done: the room editor in web/editor.
- 2026-10-22: Phase 6 done: README; `make audio` is now reproducible. All phases complete.
- 2026-10-22: title, game over, pause and the status-bar lives drawn in hi-res from gfx/sprites; the last graphics removed from the C code.
- 2026-10-22: the native game is paced by the clock (60 ticks/s), not vsync; fixes it running too fast in a window. Sim output unchanged.
- 2026-10-22: Options → Music (`slows`/`steady`, `slowmusic` in gameconfig.dat) turns off the in-game tune slowing with each death. Sim output unchanged.
- 2026-10-22: the title screen shows `O = Options   L = Load` under the ticker.
- 2026-10-22: the native loop sleeps until the next tick instead of redrawing an unchanged screen: about half the CPU (steady ~5% of a core).
- 2026-10-22: robots renamed NPCs, as in MM: `src/npcs.c`, `npc`/`NPC` names, the `npcs` key in levels.json, `gfx/sprites/npcs.png`, `npcN` save-state keys (older saves and replays are refused) and the editor. Sim output unchanged.
- 2026-10-22: builds with SDL_mixer before 2.6 (Ubuntu 22.04, the arm64 CI runner): without `Mix_GetMusicPosition` the slowed tune starts from the beginning.
- 2026-12-11: audio audible on single speakers: every OGG had its right channel as the left inverted, which cancelled to near silence when mixed to mono. All 40 files now carry the left channel on both sides, 10 dB louder (loudest peak -5.5 dB), same sample counts; `gen_audio.py` does the same when `src-reference/` is present. Sim output unchanged.
- 2026-12-11: sharper scaling: the picture is drawn one whole-number scale up and shrunk to fit (was drawn below and enlarged, which blurred it), or at an exact whole-number scale when that fills the space well (e.g. 5× at 1920×1080); the layout comes from the renderer's real output size, so it is centred on screens that differ from the window asked for (720×720 handhelds). Sim output unchanged.
- 2026-12-11: CI: a failed or cancelled macOS build no longer blocks the release; the Linux archives are checked for instead (as in MM).
