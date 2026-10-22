# CLAUDE.md

Behavioral guidelines to reduce common LLM coding mistakes. Merge with project-specific instructions as needed.

**Tradeoff:** These guidelines bias toward caution over speed. For trivial tasks, use judgment.

## 1. Think Before Coding

**Don't assume. Don't hide confusion. Surface tradeoffs.**

Before implementing:
- State your assumptions explicitly. If uncertain, ask.
- If multiple interpretations exist, present them - don't pick silently.
- If a simpler approach exists, say so. Push back when warranted.
- If something is unclear, stop. Name what's confusing. Ask.

## 2. Simplicity First

**Minimum code that solves the problem. Nothing speculative.**

- No features beyond what was asked.
- No abstractions for single-use code.
- No "flexibility" or "configurability" that wasn't requested.
- No error handling for impossible scenarios.
- If you write 200 lines and it could be 50, rewrite it.

Ask yourself: "Would a senior engineer say this is overcomplicated?" If yes, simplify.

## 3. Surgical Changes

**Touch only what you must. Clean up only your own mess.**

When editing existing code:
- Don't "improve" adjacent code, comments, or formatting.
- Don't refactor things that aren't broken.
- Match existing style, even if you'd do it differently.
- If you notice unrelated dead code, mention it - don't delete it.

When your changes create orphans:
- Remove imports/variables/functions that YOUR changes made unused.
- Don't remove pre-existing dead code unless asked.

The test: Every changed line should trace directly to the user's request.

## 4. Goal-Driven Execution

**Define success criteria. Loop until verified.**

Transform tasks into verifiable goals:
- "Add validation" → "Write tests for invalid inputs, then make them pass"
- "Fix the bug" → "Write a test that reproduces it, then make it pass"
- "Refactor X" → "Ensure tests pass before and after"

For multi-step tasks, state a brief plan:
```
1. [Step] → verify: [check]
2. [Step] → verify: [check]
3. [Step] → verify: [check]
```

Strong success criteria let you loop independently. Weak criteria ("make it work") require constant clarification.

---

**These guidelines are working if:** fewer unnecessary changes in diffs, fewer rewrites due to overcomplication, and clarifying questions come before implementation rather than after mistakes.

---

## Project overview

Jet Set Willy Construction is a hard fork of Steve Clark's SDL2 Jet Set Willy port (fawtytoo/JetSetWilly). It is being rebuilt as a "construction kit" in the same way as the sister project `../Manic-Miner-Construction` (MM). All game data, graphics and sound are made by tools and loaded by the game at run time.

- `src-reference/` is the original code. It is **read-only**: never edit it. All new code goes in `src/`.
- `../Manic-Miner-Construction` is the pattern to follow. Before you write a new file, check whether MM already has one you can copy or adapt (`json.c`, `gamedata.c`, `hires.c`, `collision.c`, `assets.c`, `audio.c`, `savestate.c`, `replay.c`, `tests/sim.c`, `tools/*.py`, `web/editor/`). Don't invent a new design where MM already has one.
- `PROGRESS.md` is the task tracker. Tick items off and add a line to its status log whenever a step is finished.

## Target layout

Matches MM:

```
src/                  C sources (snake_case, ported from src-reference/)
tools/                Python asset/data tools (stdlib only)
gfx/sprites/          PNGs loaded by the game
gfx/fonts/            TTF/OTF fonts loaded by the game
sfx/music/            OGG music loaded by the game
sfx/sounds/           OGG sound effects loaded by the game
gfx_none/, sfx_none/  source/working files the game does NOT load (.xcf, drafts)
levels.json           all room/NPC/rope/Willy data
web/editor/           browser room editor
tests/sim.c           headless regression harness
Makefile, shell.html, .github/workflows/build.yml
CHANGELOG.md, README.md, LICENCE (zlib, credit Steve Clark)
```

## Conventions (from MM)

- C99, K&R braces, snake_case names (`video_write`, not `Video_Write`). Use an adapted `tools/convert_style.py` for the bulk rename.
- Libraries: SDL2, SDL_image, SDL_mixer and SDL_ttf.
- Every asset loader reports failures through `asset_problem()`. The game refuses to start if any asset is missing or invalid, and names the asset that failed.
- Python tools use the standard library only. Audio is rendered to WAV and then converted to OGG with `ffmpeg`.
- Generated assets are committed. Anything the game doesn't load lives in `gfx_none/` or `sfx_none/`.

## Data file: levels.json format

`levels.json` uses `indent=2` with flat number arrays collapsed onto one line. Only write it via the editor's export, or run `make fmt-levels` after any scripted edit. Never re-dump it with a bare `json.dump`; `tools/fmt_levels.py --check` fails the build and CI if the format drifts.

## Build and verify

| Command | What it does |
|---|---|
| `make` | build the game |
| `make sprites` | regenerate the PNG sprite sheets and title image |
| `make audio` | regenerate the OGG music and sound effects |
| `make fonts` | regenerate `gfx/fonts` from JSW's bitmap fonts |
| `make fmt-levels` | reformat `levels.json` |
| `make sim` | build the headless harness. Save its output before a change and diff it after: gameplay changes must be intended |
| `make web` | Emscripten build into `web/` |
| `make serve` | serve `web/` on http://localhost:8080 |

## JSW-specific notes

The JSW engine differs from MM in these ways. Keep them in mind when you adapt MM code:

- **Data:** all room, NPC, rope and Willy data is in `levels.json`, loaded and checked by `src/gamedata.c`. `tools/c_to_json.py` regenerated it from `src-reference/` (it compiles probes that `#include` the original files) and is only needed again to start over from the reference.
- **Rooms:** exactly 60 rooms (`ROOMS`), joined by `map[4]` exits (above, right, below, left; see `level_dir`). There is no portal. Willy keeps his position when he moves between rooms. His start room and cell are `willy` in `levels.json`, and each room has its own `border` colour.
- **Tiles:** each room has 10 tile slots: `gfx[10][8]` plus `info[10]` {attr, type}. The types include ramps (stairs, `T_RAMPL`/`T_RAMPR`, read by `Level_GetTileRamp`). Each room has its own list of items (`itemCount`, `item[12]`), and the game counts collected items across all rooms.
- **NPCs:** 8 slots per room, each `null` or an NPC. `move` is `MOVE_LEFT`..`MOVE_MARIA` and `draw` is `DRAW_NPC`/`DRAW_ARROW`/`DRAW_TOILET` (enums in `game.h`). `x` is a column and `y` a pixel row; `min`/`max` are `[column, pixel row]` end points. An arrow's `x` is its position counter (0 to 255, drawn while under 32), it has `sprite` -1, and its `speed` holds the direction. `sprite` indexes the shared `sprites` list (8 frames each).
- **Ropes:** one swing table for all ropes (`rope_swing`, 86 x/y steps) and a per-room `rope`: `null`, or the column it hangs from and its ink.
- **Clock:** a game clock (7:00am to midnight, `gameScoreClock` in `game.c`) takes the place of MM's air supply.
- **Game modes:** `GM_NORMAL`, `GM_MARIA`, `GM_RUNNING` and `GM_TOILET` drive the end-game sequence (Master Bedroom → The Bathroom).
- **Special rooms:** these are `#define`s in `game.h` (`THEDRIVE`, `FIRSTLANDING`, `NIGHTMAREROOM`, `SWIMMINGPOOL`, `THEBATHROOM`, `MASTERBEDROOM`; `BALLROOMEAST`, `THECHAPEL` and `EASTWALL` are defined but unused, as in the reference). The code tests them by number, so renumbering rooms breaks gameplay.
- **Hi-res:** the low-res screen is still drawn and stays the authority: collisions and the rope grab read its pixels. `hires.c` covers the screen at 512×384 from `gfx/sprites/*.png` (play, death flash, pause, demo, title, game over, and the status bar's life figures; see-through elsewhere, so low-res text shows), using game state as last drawn. No graphics are in the C code: they come from `levels.json`, `gfx/sprites` and `gfx/fonts`. With the generated 2× art each 2×2 hi-res block equals its low-res pixel; keep it that way when changing the renderer.
- **Audio:** the reference's square-wave synth (`musicScore[3]`, `sfxPitch`; event codes `EV_NOTEOFF 0x00`, `EV_NOTEON 0x10`, `EV_END 0x40`, which differ from MM's) is no longer in `src/`. `tools/gen_audio.py` runs it from `src-reference/` to render `sfx/`, and `src/audio.c` plays the files with SDL_mixer. The title and loader wait for their tune to end (`audioMusicPlaying`), so with no audio device the tunes count as finished at once.
