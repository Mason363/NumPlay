# Retro Bowl on the NumWorks calculator.
Q ?= @
TOOLCHAIN ?=
BIN = $(if $(TOOLCHAIN),$(TOOLCHAIN)/)
CC = $(BIN)arm-none-eabi-gcc
HOST_CC ?= cc
NWLINK ?= npx --yes -- nwlink@1.0.0
STRIP ?= $(BIN)arm-none-eabi-strip --strip-unneeded
BUILD_DIR = output
L = ../../launcher/src

SRC = src/main.c src/ui.c src/game.c src/league.c src/draw.c src/res.c src/save.c src/teams_data.c src/plat_eadk.c $(L)/gfx.c $(L)/font_data.c $(L)/xfont.c
HEADERS = $(wildcard src/*.h) $(L)/gfx.h $(L)/font.h $(L)/np.h ../common/epsilon_app.h ../common/epsilon_files.h

CFLAGS = -std=gnu11 $(shell $(NWLINK) eadk-cflags-device) -DEPSILON_XL=1 -Isrc -I$(L)
CFLAGS += -Os -Wall -Wextra -Wno-unused-parameter -fno-math-errno -fsingle-precision-constant
CFLAGS += -fno-tree-loop-distribute-patterns -flto -fno-fat-lto-objects -fwhole-program -fvisibility=internal
CFLAGS += -ffunction-sections -fdata-sections
LDFLAGS = -Wl,--relocatable -nostartfiles --specs=nano.specs
LDFLAGS += -Wl,-e,main -Wl,-u,eadk_app_name -Wl,-u,eadk_app_icon -Wl,-u,eadk_api_level
LDFLAGS += -Wl,--gc-sections -flinker-output=nolto-rel

.PHONY: build check clean host test data
build: $(BUILD_DIR)/retrobowl.nwa

RAM_LENGTH = 133652
APP_SPACE = 2031616
check: $(BUILD_DIR)/retrobowl.nwa
	$(Q) $(NWLINK) nwa-bin --ram-length $(RAM_LENGTH) $< $(BUILD_DIR)/retrobowl.bin
	@n=$$(wc -c < $(BUILD_DIR)/retrobowl.bin); \
	  echo "BIN     $(BUILD_DIR)/retrobowl.bin: $$n bytes, $$(( $(APP_SPACE) - n )) to spare of the app space"; \
	  [ $$n -le $(APP_SPACE) ] || { echo "retrobowl.nwa exceeds app space"; exit 1; }

$(BUILD_DIR)/data.o: src/data.S src/data.bin | $(BUILD_DIR)
	$(Q) $(CC) -c -DDATA_BIN='"src/data.bin"' $< -o $@

$(BUILD_DIR)/icon.o: src/icon.png | $(BUILD_DIR)
	@echo "ICON    $<"
	$(Q) $(NWLINK) png-icon-o $< $@

$(BUILD_DIR)/retrobowl.nwa: $(SRC) $(HEADERS) $(BUILD_DIR)/data.o $(BUILD_DIR)/icon.o | $(BUILD_DIR)
	@echo "LD      $@"
	$(Q) $(CC) $(CFLAGS) $(LDFLAGS) $(SRC) $(BUILD_DIR)/data.o $(BUILD_DIR)/icon.o -lm -o $@
	$(Q) $(STRIP) $@

$(BUILD_DIR):
	@mkdir -p $@

data:
	$(Q) /usr/bin/python3 tools/pack.py

HOST_CFLAGS = -std=gnu11 -O2 -g -DHOST=1 -DEPSILON_XL=1 -Isrc -I$(L) -Wall -Wextra -Wno-unused-parameter
HOST_SRC = src/ui.c src/game.c src/league.c src/draw.c src/res.c src/save.c src/teams_data.c $(L)/gfx.c $(L)/font_data.c $(L)/xfont.c tests/test_game.c
build/test-game: $(HOST_SRC) $(HEADERS) src/data.S src/data.bin
	@mkdir -p build
	$(Q) $(HOST_CC) $(HOST_CFLAGS) -DDATA_BIN='"src/data.bin"' $(HOST_SRC) src/data.S -lm -o $@

SHOT_SRC = src/ui.c src/game.c src/league.c src/draw.c src/res.c src/save.c src/teams_data.c $(L)/gfx.c $(L)/font_data.c $(L)/xfont.c tests/shots.c
build/shots/run: $(SHOT_SRC) $(HEADERS) src/data.S src/data.bin
	@mkdir -p build/shots
	$(Q) $(HOST_CC) $(HOST_CFLAGS) -DDATA_BIN='"src/data.bin"' $(SHOT_SRC) src/data.S -lm -o $@

host: build/test-game
test: host
	$(Q) ./build/test-game

clean:
	$(Q) rm -rf $(BUILD_DIR) build

PORT_ID = retrobowl
PORT_NAME = Retro Bowl
PORT_SRC = src/main.c src/ui.c src/game.c src/league.c src/draw.c src/res.c src/save.c src/teams_data.c src/plat_eadk.c $(L)/gfx.c $(L)/xfont.c
PORT_ASM = src/data.S
PORT_FLAGS = -DEPSILON_XL=1 -Isrc -I$(L) -DDATA_BIN='"src/data.bin"'
include ../../platform/port.mk
