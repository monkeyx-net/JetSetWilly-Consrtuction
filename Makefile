# jet set willy

TARGET = jetsetwilly

CC ?= gcc
SDL2_CFLAGS  := $(shell sdl2-config --cflags 2>/dev/null)
SDL2_LIBS    := $(shell sdl2-config --libs 2>/dev/null)
TTF_CFLAGS   := $(shell pkg-config --cflags SDL2_ttf 2>/dev/null)
TTF_LIBS     := $(shell pkg-config --libs SDL2_ttf 2>/dev/null || echo "-lSDL2_ttf")

CFLAGS ?= -O -MMD $(SDL2_CFLAGS) $(TTF_CFLAGS)
LDFLAGS ?= $(SDL2_LIBS) $(TTF_LIBS) -lSDL2_image -lSDL2_mixer -lm

SRC = src
O ?= linux

OBJS = $(O)/main.o $(O)/video.o $(O)/loader.o $(O)/title.o $(O)/audio.o $(O)/miner.o $(O)/levels.o $(O)/npcs.o $(O)/rope.o $(O)/game.o $(O)/die.o $(O)/gameover.o $(O)/misc.o $(O)/json.o $(O)/gamedata.o $(O)/hires.o $(O)/assets.o $(O)/savestate.o $(O)/replay.o

# Emscripten web build
EMCC    ?= emcc
W       = web
WO      = webobj
WEBCFLAGS  = -O2 -sUSE_SDL=2 -sUSE_SDL_IMAGE=2 -sUSE_SDL_MIXER=2 -sUSE_SDL_TTF=2
WEBLDFLAGS = -sUSE_SDL=2 -sUSE_SDL_IMAGE=2 -sUSE_SDL_MIXER=2 -sUSE_SDL_TTF=2 \
             -sSDL2_IMAGE_FORMATS='["png"]' -sSDL2_MIXER_FORMATS='["ogg"]' \
             -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sNO_EXIT_RUNTIME=1 \
             --shell-file shell.html \
             --preload-file gfx/fonts --preload-file gfx/sprites \
             --preload-file sfx/music --preload-file sfx/sounds
WEBOBJS = $(patsubst $(O)/%,$(WO)/%,$(OBJS))

all:	dir $(OBJS)
	python3 tools/fmt_levels.py --check
	$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS)

# Headless regression harness: every module except main.c, plus tests/sim.c
SIM_OBJS = $(filter-out $(O)/main.o,$(OBJS))

sim:	dir $(SIM_OBJS)
	$(CC) $(CFLAGS) tests/sim.c $(SIM_OBJS) -o sim $(LDFLAGS)

# Fails if gameplay has changed: the sim's output against tests/sim.sha256. After an
# intended change, update it with: ./sim | sha256sum | cut -d' ' -f1 > tests/sim.sha256
sim-check:	sim
	test "$$(./sim | sha256sum | cut -d' ' -f1)" = "$$(cat tests/sim.sha256)"

$(O)/%.o:	$(SRC)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

sprites:
	python3 tools/gen_sprites.py
	python3 tools/gen_screens.py

fonts:
	python3 tools/gen_fonts.py

audio:
	python3 tools/gen_audio.py

fmt-levels:
	python3 tools/fmt_levels.py

web:	webdir $(WEBOBJS)
	python3 tools/fmt_levels.py --check
	$(EMCC) $(WEBOBJS) -o $(W)/index.html $(WEBLDFLAGS)
	cp levels.json $(W)/levels.json

$(WO)/%.o:	$(SRC)/%.c
	$(EMCC) $(WEBCFLAGS) -c $< -o $@

serve:
	python3 -m http.server 8080 --directory $(W)

clean:
	rm -rf $(O) $(WO) $(TARGET) sim
	rm -f $(W)/index.html $(W)/index.js $(W)/index.wasm $(W)/index.data $(W)/levels.json

dir:
	@mkdir -p $(O)

webdir:
	@mkdir -p $(W) $(WO)

-include $(O)/*.d

# jet set willy
