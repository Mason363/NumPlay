# G-Switch 2 on the NumWorks calculator, an app of its own.
#   make          output/gswitch2.nwa
#   make check    link it like the calculator does (output/gswitch2.bin), within the RAM and the app space
#   make host     build/test_suite: automated verification suite on a computer
#   make test     run the verification suite with ASan + UBSan
#   make fontx ASSETS=DIR   src/assets/gs_fontx.h, the fonts' French letters (tools/fontx.py; DIR: the web build's
#                 assets, as tools/convert_assets.py takes them)
Q ?= @
TOOLCHAIN ?=
BIN = $(if $(TOOLCHAIN),$(TOOLCHAIN)/)
CC = $(BIN)arm-none-eabi-gcc
STRIP ?= $(BIN)arm-none-eabi-strip --strip-unneeded
SIZE = $(BIN)arm-none-eabi-size
NWLINK ?= npx --yes -- nwlink@1.0.0
BUILD_DIR = output

CORE_SRC = \
	src/gs_physics.c \
	src/gs_level.c \
	src/gs_story.c \
	src/gs_gfx.c \
	src/gs_game.c \
	src/assets/gs_levels_data.c \
	src/assets/gs_sprites_data.c \
	src/assets/gs_font_data.c

L = ../../launcher/src
SRC = $(CORE_SRC) src/main.c
HEADERS = $(wildcard src/*.h src/assets/*.h) ../common/epsilon_app.h ../common/epsilon_files.h $(wildcard src/*.h src/assets/*.h) ../common/epsilon_app.h ../common/epsilon_files.h ../common/np_saves.h ../common/np_lz.h
# (in another language, the 12-pixel font's letters of the game's own texts: lang/xfont.h, tools/lang.py)
XFONT = $(wildcard lang/xfont.h)
XFONT_FLAG = $(if $(XFONT),-DNP_XFONT='"$(CURDIR)/$(XFONT)"')
HEADERS += $(XFONT) ../common/np_text.h $(wildcard src/*.h src/assets/*.h) ../common/epsilon_app.h ../common/epsilon_files.h ../common/np_saves.h ../common/np_lz.h

CFLAGS = -std=c11 $(shell $(NWLINK) eadk-cflags-device) -DEPSILON_XL=1 -Isrc
CFLAGS += -O2 -Wall -Wextra -Werror -ffp-contract=off -fno-math-errno -fsingle-precision-constant
CFLAGS += -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections $(EXTRA) $(XFONT_FLAG)
LDFLAGS = -Wl,--relocatable -nostartfiles --specs=nano.specs
LDFLAGS += -Wl,-e,main -Wl,-u,eadk_app_name -Wl,-u,eadk_app_icon -Wl,-u,eadk_api_level
LDFLAGS += -Wl,--gc-sections

# apps get 133652 bytes of RAM on custom builds of Epsilon 25.2 (148928 or more on official ones), and the
# calculator's app space is 2031616 bytes
RAM_LENGTH = 133652
APP_SPACE = 2031616

.PHONY: build check clean host test fontx
build: $(BUILD_DIR)/gswitch2.nwa

check: $(BUILD_DIR)/gswitch2.nwa
	$(Q) $(NWLINK) nwa-bin --ram-length $(RAM_LENGTH) $< $(BUILD_DIR)/gswitch2.bin
	@n=$$(wc -c < $(BUILD_DIR)/gswitch2.bin); \
	  echo "BIN     $(BUILD_DIR)/gswitch2.bin: $$n bytes, $$(( $(APP_SPACE) - n )) to spare of the app space"; \
	  [ $$n -le $(APP_SPACE) ] || { echo "gswitch2.nwa is bigger than the calculator's app space ($(APP_SPACE) bytes)"; exit 1; }

OBJ = $(patsubst src/%.c,$(BUILD_DIR)/obj/%.o,$(SRC)) $(BUILD_DIR)/obj/xfont.o
$(BUILD_DIR)/obj/%.o: src/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) $(CC) $(CFLAGS) -c $< -o $@
$(BUILD_DIR)/obj/xfont.o: $(L)/xfont.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) $(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/gswitch2.nwa: $(OBJ) $(BUILD_DIR)/icon.o
	@echo "LD      $@"
	$(Q) $(CC) $(CFLAGS) $(LDFLAGS) $(OBJ) $(BUILD_DIR)/icon.o -lm -o $@
	$(Q) $(STRIP) $@
	$(Q) $(SIZE) $@

$(BUILD_DIR)/icon.o: src/icon.png | $(BUILD_DIR)
	@echo "ICON    $<"
	$(Q) $(NWLINK) png-icon-o $< $@

$(BUILD_DIR):
	$(Q) mkdir -p $@

# Automated verification suite on a computer (ASan + UBSan)
HOST_CFLAGS = -std=c11 -O1 -g -Wall -Wextra -Werror -ffp-contract=off -Isrc $(XFONT_FLAG)
HOST_SAN = -fsanitize=address,undefined -fno-sanitize-recover=undefined
host: build/test_suite
build/test_suite: $(CORE_SRC) tests/test_suite.c $(HEADERS)
	$(Q) mkdir -p $(dir $@)
	$(Q) cc $(HOST_CFLAGS) $(HOST_SAN) $(CORE_SRC) $(L)/xfont.c tests/test_suite.c -lm -o $@
	@echo "HOST    $@"

test: build/test_suite
	./build/test_suite

fontx:
	python3 -I tools/fontx.py $(ASSETS)

clean:
	$(Q) rm -rf $(BUILD_DIR) build
