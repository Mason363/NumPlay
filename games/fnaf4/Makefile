# Five Nights at Freddy's 4 on the NumWorks calculator.
#   make            output/fnaf4.nwa
#   make check      link it like the calculator does (output/fnaf4.bin)
#   make host       build/rules and build/pictures: the game on a computer, for tests and screenshots
#   make test       the game played on a computer (tests/rules.c, with the sanitizers)
#   make data       src/data.bin, src/data.h and src/anims.h from the game's Application.cci (CCI=its path; Python + Pillow + NumPy),
#                   and src/fontx.h, the fonts' French letters (tools/fontx.py)

Q ?= @
# the ARM toolchain on the PATH, or in TOOLCHAIN=<its bin folder>
TOOLCHAIN ?=
BIN = $(if $(TOOLCHAIN),$(TOOLCHAIN)/)
CC = $(BIN)arm-none-eabi-gcc
NWLINK ?= npx --yes -- nwlink@1.0.0
STRIP ?= $(BIN)arm-none-eabi-strip --strip-unneeded
SIZE = $(BIN)arm-none-eabi-size
BUILD_DIR = output
CCI ?=

# the pictures are decoded and drawn every frame at -O2; the rest is small at -Os
HOT = src/pic.c src/gfx.c
COLD = $(filter-out $(HOT) src/plat_host.c src/plat_eadk.c,$(wildcard src/*.c))
COLD_OBJ = $(patsubst src/%.c,$(BUILD_DIR)/cold/%.o,$(COLD)) $(BUILD_DIR)/cold/xfont.o
L = ../../launcher/src
HEADERS = $(wildcard src/*.h) ../common/epsilon_app.h ../common/epsilon_files.h $(wildcard src/*.h) ../common/epsilon_app.h ../common/epsilon_files.h ../common/np_saves.h
# (in another language, the 12-pixel font's letters of the game's own texts: lang/xfont.h, tools/lang.py)
XFONT = $(wildcard lang/xfont.h)
XFONT_FLAG = $(if $(XFONT),-DNP_XFONT='"$(CURDIR)/$(XFONT)"')
HEADERS += $(XFONT) ../common/np_text.h $(wildcard src/*.h) ../common/epsilon_app.h ../common/epsilon_files.h ../common/np_saves.h

CFLAGS = -std=gnu11 $(shell $(NWLINK) eadk-cflags-device) -DEPSILON_XL=1 -DDATA_BIN='"src/data.bin"'
CFLAGS += -O2 -Wall -Wextra -Wno-unused-parameter -fno-math-errno -fsingle-precision-constant
CFLAGS += -fno-tree-loop-distribute-patterns -flto -fno-fat-lto-objects -fwhole-program -fvisibility=internal
CFLAGS += -ffunction-sections -fdata-sections $(EXTRA)
CFLAGS += $(XFONT_FLAG)
LDFLAGS = -Wl,--relocatable -nostartfiles --specs=nano.specs
LDFLAGS += -Wl,-e,main -Wl,-u,eadk_app_name -Wl,-u,eadk_app_icon -Wl,-u,eadk_api_level
LDFLAGS += -Wl,--gc-sections -flinker-output=nolto-rel

.PHONY: build check clean host test data
build: $(BUILD_DIR)/fnaf4.nwa

# apps get 133652 bytes of RAM on custom builds of Epsilon 25.2 (148928 or more on official ones)
check: $(BUILD_DIR)/fnaf4.nwa
	$(Q) $(NWLINK) nwa-bin --ram-length 133652 $< $(BUILD_DIR)/fnaf4.bin
	@echo "BIN     $(BUILD_DIR)/fnaf4.bin: $$(wc -c < $(BUILD_DIR)/fnaf4.bin) bytes"

$(BUILD_DIR)/data.o: src/data.S src/data.bin | $(BUILD_DIR)
	$(Q) $(CC) -c -DDATA_BIN='"src/data.bin"' $< -o $@

$(BUILD_DIR)/cold/%.o: src/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) $(CC) $(CFLAGS) -Os -c $< -o $@
$(BUILD_DIR)/cold/xfont.o: $(L)/xfont.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) $(CC) $(CFLAGS) -Os -c $< -o $@

$(BUILD_DIR)/fnaf4.nwa: $(HOT) src/plat_eadk.c $(COLD_OBJ) $(HEADERS) $(BUILD_DIR)/icon.o $(BUILD_DIR)/data.o
	@echo "LD      $@"
	$(Q) $(CC) $(CFLAGS) $(LDFLAGS) $(HOT) src/plat_eadk.c $(COLD_OBJ) $(BUILD_DIR)/data.o $(BUILD_DIR)/icon.o -lm -o $@
	$(Q) $(STRIP) $@
	$(Q) $(SIZE) $@

$(BUILD_DIR)/icon.o: src/icon.png | $(BUILD_DIR)
	@echo "ICON    $<"
	$(Q) $(NWLINK) png-icon-o $< $@

$(BUILD_DIR):
	$(Q) mkdir -p $@

# on a computer: tests/rules.c checks the rules, plays nights and random keys; tests/pics.c draws every picture
HOST_FLAGS = -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Isrc -DHOST -DDATA_BIN='"src/data.bin"'
HOST_FLAGS += $(XFONT_FLAG)
HOST_SAN = -fsanitize=address,undefined -fno-sanitize-recover=undefined
HOST_SRC = $(filter-out src/plat_eadk.c src/main.c,$(wildcard src/*.c)) $(L)/xfont.c
host: build/pictures build/rules
build/pictures: src/pic.c src/gfx.c src/plat_host.c tests/pics.c src/data.S src/data.bin $(HEADERS)
	$(Q) mkdir -p $(dir $@)
	$(Q) cc $(HOST_FLAGS) $(HOST_SAN) src/pic.c src/gfx.c src/plat_host.c tests/pics.c src/data.S $(L)/xfont.c -lm -o $@

build/rules: $(HOST_SRC) tests/rules.c src/data.S src/data.bin $(HEADERS)
	$(Q) mkdir -p $(dir $@)
	$(Q) cc $(HOST_FLAGS) $(HOST_SAN) $(HOST_SRC) tests/rules.c src/data.S -lm -o $@

test: host
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 build/rules

data:
	python3 -I tools/pack.py $(CCI)
	python3 -I tools/fontx.py

clean:
	$(Q) rm -rf $(BUILD_DIR) build

# the other targets (platform/port.mk): make port TARGET=sdl, web, nspire, ti84ce
PORT_ID = fnaf4
PORT_NAME = Five Nights at Freddys 4
PORT_SRC = src/game.c src/main.c src/night.c src/save.c src/view.c src/pic.c src/gfx.c src/plat_eadk.c
PORT_ASM = src/data.S
# (on the Casio, the data with the numbers the game reads in place turned big-endian: tools/bigendian.py)
PORT_DATA = $(if $(filter casio-cg,$(TARGET)),build/casio-cg/data_be.bin,src/data.bin)
PORT_DEPS = $(filter build/%,$(PORT_DATA))
PORT_FLAGS = -DEPSILON_XL=1 -DDATA_BIN='"$(PORT_DATA)"'
include ../../platform/port.mk
build/casio-cg/data_be.bin: src/data.bin tools/bigendian.py
	@mkdir -p $(@D)
	$(Q) python3 tools/bigendian.py $< $@
