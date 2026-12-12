# Brawl Stars for NumWorks calculators.
Q ?= @
TOOLCHAIN ?=
BIN = $(if $(TOOLCHAIN),$(TOOLCHAIN)/)
CC = $(BIN)arm-none-eabi-gcc
HOST_CC ?= cc
NWLINK ?= npx --yes -- nwlink@1.0.0
STRIP ?= $(BIN)arm-none-eabi-strip --strip-unneeded
BUILD_DIR = output
L = ../../launcher/src

SRC = src/main.c src/ui.c src/game.c src/draw.c src/res.c src/save.c src/brawlers_data.c src/plat_eadk.c $(L)/gfx.c $(L)/font_data.c $(L)/xfont.c
HEADERS = $(wildcard src/*.h) $(L)/gfx.h $(L)/font.h $(L)/np.h ../common/epsilon_app.h ../common/epsilon_files.h ../common/np_saves.h

CFLAGS = -std=gnu11 $(shell $(NWLINK) eadk-cflags-device) -DEPSILON_XL=1 -Isrc -I$(L)
CFLAGS += -Os -Wall -Wextra -Wno-unused-parameter -fno-math-errno -fsingle-precision-constant
CFLAGS += -fno-tree-loop-distribute-patterns -flto -fno-fat-lto-objects -fwhole-program -fvisibility=internal
CFLAGS += -ffunction-sections -fdata-sections
LDFLAGS = -Wl,--relocatable -nostartfiles --specs=nano.specs
LDFLAGS += -Wl,-e,main -Wl,-u,eadk_app_name -Wl,-u,eadk_app_icon -Wl,-u,eadk_api_level
LDFLAGS += -Wl,--gc-sections -flinker-output=nolto-rel

.PHONY: all build check clean host test data
all: build
build: $(BUILD_DIR)/brawlstars.nwa

RAM_LENGTH = 133652
APP_SPACE = 2031616
check: $(BUILD_DIR)/brawlstars.nwa
	$(Q) $(NWLINK) nwa-bin --ram-length $(RAM_LENGTH) $< $(BUILD_DIR)/brawlstars.bin
	@n=$$(wc -c < $(BUILD_DIR)/brawlstars.bin); \
	  echo "BIN     $(BUILD_DIR)/brawlstars.bin: $$n bytes, $$(( $(APP_SPACE) - n )) to spare of the app space"; \
	  [ $$n -le $(APP_SPACE) ] || { echo "brawlstars.nwa exceeds app space"; exit 1; }

$(BUILD_DIR)/data.o: src/data.S src/data.bin | $(BUILD_DIR)
	$(Q) $(CC) -c $< -o $@

$(BUILD_DIR)/icon.o: src/icon.png | $(BUILD_DIR)
	@echo "ICON    $<"
	$(Q) $(NWLINK) png-icon-o $< $@

$(BUILD_DIR)/brawlstars.nwa: $(SRC) $(HEADERS) $(BUILD_DIR)/data.o $(BUILD_DIR)/icon.o | $(BUILD_DIR)
	@echo "LD      $@"
	$(Q) $(CC) $(CFLAGS) $(LDFLAGS) $(SRC) $(BUILD_DIR)/data.o $(BUILD_DIR)/icon.o -lm -o $@
	$(Q) $(STRIP) $@

# src/data.bin, data.h, brawlers_data.c and icon.png from the game's files (gamesrc, not in the repository)
data:
	python3 -I tools/pack.py

$(BUILD_DIR):
	@mkdir -p $@

host: build/test-game

test: build/test-game
	@./build/test-game

build/test-game: tests/test_game.c src/res.c src/save.c src/brawlers_data.c \
                 src/game.c src/draw.c src/ui.c $(L)/gfx.c $(L)/font_data.c $(L)/xfont.c src/data.bin $(wildcard src/*.h) \
                 ../common/np_saves.h
	@mkdir -p build
	$(Q) $(HOST_CC) -O2 -Wall -Wextra -Wno-unused-parameter -std=gnu11 -Isrc -I$(L) \
	  -DBS_HOST_TEST tests/test_game.c src/res.c src/save.c src/brawlers_data.c \
	  src/game.c src/draw.c src/ui.c $(L)/gfx.c $(L)/font_data.c $(L)/xfont.c -lm -o $@

clean:
	@rm -rf build $(BUILD_DIR)

# the other targets (platform/port.mk): make port TARGET=sdl, web, nspire, casio-cg
PORT_ID = brawlstars
PORT_NAME = Brawl Stars
PORT_SRC = src/main.c src/ui.c src/game.c src/draw.c src/res.c src/save.c src/brawlers_data.c src/plat_eadk.c \
  ../../launcher/src/gfx.c ../../launcher/src/xfont.c
PORT_ASM = src/data.S
PORT_FLAGS = -Isrc -I../../launcher/src -DEPSILON_XL=1 -DDATA_BIN='"src/data.bin"' -fno-math-errno
include ../../platform/port.mk
