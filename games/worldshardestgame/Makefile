# The World's Hardest Game on the NumWorks calculator.
#   make            output/worldshardestgame.nwa
#   make check      link it like the calculator does (output/worldshardestgame.bin)
#   make host       the tests, built for the computer
#   make test       the rules against the original's own positions and walls, stage 1 solved, random keys, saves,
#                   and every screen drawn inside the screen
#
# src/levels.c, src/title.c and tests/*.inc come from the original's SWF (tools/import_original.py, docs/reference.md).
Q ?= @
CC = arm-none-eabi-gcc
HOST_CC ?= cc
NWLINK ?= npx --yes -- nwlink@1.0.0
BUILD_DIR = output
L = ../../launcher/src

SRC = src/main.c src/game.c src/save.c src/levels.c src/title.c src/render.c $(L)/gfx.c $(L)/font_data.c $(L)/xfont.c
HEADERS = $(wildcard src/*.h) $(L)/gfx.h $(L)/font.h ../common/epsilon_app.h ../common/epsilon_files.h $(wildcard src/*.h) $(L)/gfx.h $(L)/font.h ../common/epsilon_app.h ../common/epsilon_files.h ../common/np_saves.h ../common/np_lz.h
# (in another language, the 12-pixel font's letters of the game's own texts: lang/xfont.h, tools/lang.py)
XFONT = $(wildcard lang/xfont.h)
XFONT_FLAG = $(if $(XFONT),-DNP_XFONT='"$(CURDIR)/$(XFONT)"')
HEADERS += $(XFONT) ../common/np_text.h $(wildcard src/*.h) $(L)/gfx.h $(L)/font.h ../common/epsilon_app.h ../common/epsilon_files.h ../common/np_saves.h ../common/np_lz.h

CFLAGS = -std=c11 $(shell $(NWLINK) eadk-cflags-device) -DPLATFORM_DEVICE=1 -DEPSILON_XL=1
CFLAGS += -Os -Wall -Wextra -fno-math-errno -fno-tree-loop-distribute-patterns
CFLAGS += -flto -fno-fat-lto-objects -fwhole-program -fvisibility=internal -ffunction-sections -fdata-sections
CFLAGS += $(XFONT_FLAG)
LDFLAGS = -Wl,--relocatable -nostartfiles --specs=nano.specs
LDFLAGS += -Wl,-e,main -Wl,-u,eadk_app_name -Wl,-u,eadk_app_icon -Wl,-u,eadk_api_level
LDFLAGS += -Wl,--gc-sections -flinker-output=nolto-rel

.PHONY: build check clean host test
build: $(BUILD_DIR)/worldshardestgame.nwa

# apps get 133652 bytes of RAM on custom builds of Epsilon 25.2 (148928 or more on official ones)
check: $(BUILD_DIR)/worldshardestgame.nwa
	$(Q) $(NWLINK) nwa-bin --ram-length 133652 $< $(BUILD_DIR)/worldshardestgame.bin
	@echo "BIN     $(BUILD_DIR)/worldshardestgame.bin: $$(wc -c < $(BUILD_DIR)/worldshardestgame.bin) bytes"

$(BUILD_DIR)/worldshardestgame.nwa: $(SRC) $(HEADERS) $(BUILD_DIR)/icon.o
	@echo "LD      $@"
	$(Q) $(CC) $(CFLAGS) $(LDFLAGS) $(SRC) $(BUILD_DIR)/icon.o -lm -o $@
	$(Q) arm-none-eabi-strip --strip-unneeded $@

$(BUILD_DIR)/icon.o: src/icon.png | $(BUILD_DIR)
	@echo "ICON    $<"
	$(Q) $(NWLINK) png-icon-o $< $@

$(BUILD_DIR):
	$(Q) mkdir -p $@

# on the computer
HOST_FLAGS = -std=c11 -O2 -Wall -Wextra -Wno-unused-parameter
HOST_FLAGS += $(XFONT_FLAG)
$(BUILD_DIR)/test-game: src/game.c src/save.c src/levels.c tests/test_game.c tests/*.inc $(HEADERS) | $(BUILD_DIR)
	$(Q) $(HOST_CC) $(HOST_FLAGS) src/game.c src/save.c src/levels.c tests/test_game.c -lm -o $@
$(BUILD_DIR)/test-ui: src/game.c src/save.c src/levels.c src/render.c src/title.c tests/test_ui.c $(HEADERS) | $(BUILD_DIR)
	$(Q) $(HOST_CC) $(HOST_FLAGS) -Dgfx_text=whg_checked_text -Dgfx_text_center=whg_checked_center \
	  -Dgfx_text_right=whg_checked_right -c src/render.c -o $(BUILD_DIR)/render-checked.o
	$(Q) $(HOST_CC) $(HOST_FLAGS) src/game.c src/save.c src/levels.c src/title.c tests/test_ui.c \
	  $(BUILD_DIR)/render-checked.o $(L)/gfx.c $(L)/font_data.c $(L)/xfont.c -lm -o $@
host: $(BUILD_DIR)/test-game $(BUILD_DIR)/test-ui
test: host
	$(Q) cd $(BUILD_DIR) && ./test-game && ./test-ui

clean:
	$(Q) rm -rf $(BUILD_DIR)

# the other targets (platform/port.mk): make port TARGET=sdl, web, nspire, casio-cg
PORT_ID = worldshardestgame
PORT_NAME = Worlds Hardest Game
PORT_SRC = src/main.c src/game.c src/save.c src/levels.c src/title.c src/render.c $(L)/gfx.c $(L)/xfont.c
PORT_FLAGS = -DEPSILON_XL=1
include ../../platform/port.mk
