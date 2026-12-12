# Sonic the Hedgehog (1991) on the NumWorks calculator.
#   make            output/sonic.nwa
#   make check      link it like the calculator does (output/sonic.bin)
#   make host       build/play: the game on a computer, for tests and screenshots
#   make test       the game played on a computer (tests/check.py, with the sanitizers)
#   make data       src/data.bin, src/data.h and src/s1const.h from the Sonic Retro disassembly
#                   (REF=its folder, see tools/fetch.py; Python 3)
Q ?= @
# the ARM toolchain on the PATH, or in TOOLCHAIN=<its bin folder>
TOOLCHAIN ?=
BIN = $(if $(TOOLCHAIN),$(TOOLCHAIN)/)
CC = $(BIN)arm-none-eabi-gcc
NWLINK ?= npx --yes -- nwlink@1.0.0
STRIP ?= $(BIN)arm-none-eabi-strip --strip-unneeded
SIZE = $(BIN)arm-none-eabi-size
BUILD_DIR = output
REF ?=

# the picture is drawn every frame at -O2; the game's logic is small at -Os
HOT = src/vdp.c
COLD = $(filter-out $(HOT) src/plat_host.c src/plat_eadk.c,$(wildcard src/*.c))
COLD_OBJ = $(patsubst src/%.c,$(BUILD_DIR)/cold/%.o,$(COLD))
HEADERS = $(wildcard src/*.h) ../common/epsilon_app.h ../common/epsilon_files.h $(wildcard src/*.h) ../common/epsilon_app.h ../common/epsilon_files.h ../common/np_saves.h
# (in French or Chinese: np_text.h's functions, in the launcher's xfont.c, with tools/lang.py's letters)
L = ../../launcher/src
XFONT = $(wildcard lang/xfont.h)
XFONT_FLAG = $(if $(XFONT),-DNP_XFONT='"$(CURDIR)/$(XFONT)"')
HEADERS += $(XFONT) ../common/np_text.h $(wildcard src/*.h) ../common/epsilon_app.h ../common/epsilon_files.h ../common/np_saves.h
COLD_OBJ += $(BUILD_DIR)/cold/xfont.o

CFLAGS = -std=gnu11 $(shell $(NWLINK) eadk-cflags-device) -DEPSILON_XL=1 -DDATA_BIN='"src/data.bin"'
CFLAGS += -O2 -Wall -Wextra -Wno-unused-parameter -fno-math-errno -fsingle-precision-constant -fwrapv
CFLAGS += -fno-tree-loop-distribute-patterns -flto -fno-fat-lto-objects -fwhole-program -fvisibility=internal
CFLAGS += -ffunction-sections -fdata-sections $(EXTRA)
CFLAGS += $(XFONT_FLAG)
LDFLAGS = -Wl,--relocatable -nostartfiles --specs=nano.specs
LDFLAGS += -Wl,-e,main -Wl,-u,eadk_app_name -Wl,-u,eadk_app_icon -Wl,-u,eadk_api_level
LDFLAGS += -Wl,--gc-sections -flinker-output=nolto-rel

.PHONY: build check clean host test data
build: $(BUILD_DIR)/sonic.nwa

# apps get 133652 bytes of RAM on custom builds of Epsilon 25.2 (148928 or more on official ones)
check: $(BUILD_DIR)/sonic.nwa
	$(Q) $(NWLINK) nwa-bin --ram-length 133652 $< $(BUILD_DIR)/sonic.bin
	@echo "BIN     $(BUILD_DIR)/sonic.bin: $$(wc -c < $(BUILD_DIR)/sonic.bin) bytes"

$(BUILD_DIR)/data.o: src/data.S src/data.bin | $(BUILD_DIR)
	$(Q) $(CC) -c -DDATA_BIN='"src/data.bin"' $< -o $@

$(BUILD_DIR)/cold/%.o: src/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) $(CC) $(CFLAGS) -Os -c $< -o $@
$(BUILD_DIR)/cold/xfont.o: $(L)/xfont.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) $(CC) $(CFLAGS) -Os -c $< -o $@

$(BUILD_DIR)/sonic.nwa: $(HOT) src/plat_eadk.c $(COLD_OBJ) $(HEADERS) $(BUILD_DIR)/icon.o $(BUILD_DIR)/data.o
	@echo "LD      $@"
	$(Q) $(CC) $(CFLAGS) $(LDFLAGS) $(HOT) src/plat_eadk.c $(COLD_OBJ) $(BUILD_DIR)/data.o $(BUILD_DIR)/icon.o -lm -o $@
	$(Q) $(STRIP) $@
	$(Q) $(SIZE) $@

$(BUILD_DIR)/icon.o: src/icon.png | $(BUILD_DIR)
	@echo "ICON    $<"
	$(Q) $(NWLINK) png-icon-o $< $@

$(BUILD_DIR):
	$(Q) mkdir -p $@

# on a computer: tests/play.c plays it with scripted keys and saves screenshots
HOST_FLAGS = -std=gnu11 -O1 -g -fwrapv -Wall -Wextra -Wno-unused-parameter -Isrc -DHOST -DDATA_BIN='"src/data.bin"'
HOST_FLAGS += $(XFONT_FLAG)
HOST_SAN = -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-sanitize=shift-base
HOST_SRC = $(filter-out src/plat_eadk.c src/main.c,$(wildcard src/*.c)) $(L)/xfont.c
host: build/play
build/play: $(HOST_SRC) src/main.c tests/play.c src/data.S src/data.bin $(HEADERS)
	$(Q) mkdir -p $(dir $@)
	$(Q) cc $(HOST_FLAGS) $(HOST_SAN) $(HOST_SRC) src/main.c tests/play.c src/data.S -lm -o $@
	@echo "HOST    $@"

test: build/play
	python3 tests/check.py build/play

data:
	@test -n "$(REF)" || { echo "make data REF=<the folder tools/fetch.py filled>"; exit 1; }
	python3 -I tools/pack.py $(REF)

clean:
	$(Q) rm -rf $(BUILD_DIR) build/play build/shots

# the other targets (platform/port.mk): make port TARGET=sdl, web, nspire, ti84ce
PORT_ID = sonic
PORT_NAME = Sonic the Hedgehog
PORT_SRC = src/anim.c src/collide.c src/dle.c src/ending.c src/game.c src/hud.c src/level.c src/main.c src/menus.c src/obj.c src/obj_cards.c src/obj_common.c src/obj_ghz.c src/obj_items.c src/obj_lz.c src/obj_mz.c src/obj_sbz.c src/obj_slz.c src/obj_syz.c src/objects.c src/palette.c src/react.c src/save.c src/screens.c src/solid.c src/sonic.c src/special.c src/ui.c src/water.c src/vdp.c src/plat_eadk.c
PORT_ASM = src/data.S
# (on the Casio, the data with the numbers the game reads in place turned big-endian, as the calculator reads them:
# tools/bigendian.py)
PORT_DATA = $(if $(filter casio-cg,$(TARGET)),build/casio-cg/data_be.bin,src/data.bin)
PORT_DEPS = $(filter build/%,$(PORT_DATA))
PORT_FLAGS = -DEPSILON_XL=1 -DDATA_BIN='"$(PORT_DATA)"'
include ../../platform/port.mk
build/casio-cg/data_be.bin: src/data.bin src/data.h tools/bigendian.py
	@mkdir -p $(@D)
	$(Q) python3 tools/bigendian.py src/data.bin src/data.h $@
