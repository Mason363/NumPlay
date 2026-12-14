# Ragdoll Archers on the NumWorks calculator (C + Box2D 2.3.1 in C++).
#   make            output/RagdollArchers.nwa
#   make check      link it like the calculator does (output/RagdollArchers.bin, 133652 B RAM)
#   make host       build/test-game on the computer
#   make test       spec, physics, all 33 arrows, bosses, saves, and 300 random-key fuzz sessions
#   make data       repack src/data.bin, src/data.h, src/icon.png from original Unity assets
Q ?= @
TOOLCHAIN ?=
BIN = $(if $(TOOLCHAIN),$(TOOLCHAIN)/)
CC = $(BIN)arm-none-eabi-gcc
CXX = $(BIN)arm-none-eabi-g++
HOST_CC ?= cc
HOST_CXX ?= c++
NWLINK ?= npx --yes -- nwlink@1.0.0
STRIP ?= $(BIN)arm-none-eabi-strip --strip-unneeded
BUILD_DIR = output
L = ../../launcher/src

HOT = src/draw.c
COLD = src/main.c src/ui.c src/game.c src/arrows.c src/res.c src/save.c $(L)/gfx.c $(L)/font_data.c $(L)/xfont.c
COLD_OBJ = $(patsubst %.c,$(BUILD_DIR)/cold/%.o,$(notdir $(COLD)))
HEADERS = $(wildcard src/*.h) $(L)/gfx.h $(L)/font.h $(L)/np.h ../common/epsilon_app.h ../common/epsilon_files.h ../common/np_saves.h
BOX2D = $(wildcard src/box2d/Box2D/*/*.cpp src/box2d/Box2D/*/*/*.cpp)
BOX2D_H = $(wildcard src/box2d/Box2D/*/*.h src/box2d/Box2D/*/*/*.h)
PHYS = src/world.cpp $(BOX2D)
PHYS_OBJ = $(patsubst src/%.cpp,$(BUILD_DIR)/phys/%.o,$(PHYS))

CFLAGS = -std=gnu11 $(shell $(NWLINK) eadk-cflags-device) -DEPSILON_XL=1 -Isrc -I$(L)
CFLAGS += -Wall -Wextra -Wno-unused-parameter -fno-math-errno -fsingle-precision-constant
CFLAGS += -fno-tree-loop-distribute-patterns -flto -fno-fat-lto-objects -fwhole-program -fvisibility=internal
CFLAGS += -ffunction-sections -fdata-sections $(EXTRA)
CXXFLAGS = $(filter-out -std=gnu11,$(CFLAGS)) -std=gnu++11 -O2 -fno-exceptions -fno-rtti -fno-threadsafe-statics
CXXFLAGS += -fno-use-cxa-atexit -DNDEBUG -Isrc/box2d -Wno-unused-but-set-variable -Wno-class-memaccess -fno-strict-aliasing
CXXFLAGS += -Wno-unused-variable
LDFLAGS = -Wl,--relocatable -nostartfiles --specs=nano.specs
LDFLAGS += -Wl,-e,main -Wl,-u,eadk_app_name -Wl,-u,eadk_app_icon -Wl,-u,eadk_api_level
LDFLAGS += -Wl,--gc-sections -flinker-output=nolto-rel

.PHONY: build check clean host test data
build: $(BUILD_DIR)/RagdollArchers.nwa

RAM_LENGTH = 133652
APP_SPACE = 2031616
check: $(BUILD_DIR)/RagdollArchers.nwa
	$(Q) $(NWLINK) nwa-bin --ram-length $(RAM_LENGTH) $< $(BUILD_DIR)/RagdollArchers.bin
	@n=$$(wc -c < $(BUILD_DIR)/RagdollArchers.bin); \
	  echo "BIN     $(BUILD_DIR)/RagdollArchers.bin: $$n bytes, $$(( $(APP_SPACE) - n )) to spare of the app space"; \
	  [ $$n -le $(APP_SPACE) ] || { echo "RagdollArchers.nwa exceeds app space ($(APP_SPACE) bytes)"; exit 1; }

$(BUILD_DIR)/data.o: src/data.S src/data.bin | $(BUILD_DIR)
	$(Q) $(CC) -c -DDATA_BIN='"src/data.bin"' $< -o $@

$(BUILD_DIR)/cold/%.o: src/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) $(CC) $(CFLAGS) -Os -c $< -o $@

$(BUILD_DIR)/cold/%.o: $(L)/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) $(CC) $(CFLAGS) -Os -c $< -o $@

$(BUILD_DIR)/hot.o: $(HOT) $(HEADERS) | $(BUILD_DIR)
	$(Q) $(CC) $(CFLAGS) -O2 -c $< -o $@

$(BUILD_DIR)/phys/%.o: src/%.cpp $(BOX2D_H) src/world.h
	@mkdir -p $(@D)
	$(Q) $(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/plat_eadk.o: src/plat_eadk.c $(HEADERS) | $(BUILD_DIR)
	$(Q) $(CC) $(CFLAGS) -Os -c $< -o $@

$(BUILD_DIR)/RagdollArchers.nwa: $(COLD_OBJ) $(BUILD_DIR)/hot.o $(BUILD_DIR)/plat_eadk.o $(PHYS_OBJ) $(BUILD_DIR)/data.o $(BUILD_DIR)/icon.o
	@echo "LD      $@"
	$(Q) $(CC) $(CFLAGS) $(LDFLAGS) $^ -lm -o $@
	$(Q) $(STRIP) $@

$(BUILD_DIR)/icon.o: src/icon.png | $(BUILD_DIR)
	@echo "ICON    $<"
	$(Q) $(NWLINK) png-icon-o $< $@

$(BUILD_DIR):
	$(Q) mkdir -p $@

data:
	$(Q) python3 tools/pack.py

# Host tests (computer build with sanitizers)
HOST_SAN ?= -fsanitize=address,undefined -fno-omit-frame-pointer
HOST_CFLAGS = -std=gnu11 -O2 -g $(HOST_SAN) -DHOST=1 -DEPSILON_XL=1 -Isrc -I$(L) -Wall -Wextra -Wno-unused-parameter
HOST_CXXFLAGS = -std=gnu++11 -O2 -g $(HOST_SAN) -DHOST=1 -Isrc/box2d -Isrc -fno-exceptions -fno-rtti -Wno-unused-but-set-variable -Wno-unused-variable
HOST_C = src/ui.c src/game.c src/arrows.c src/draw.c src/res.c src/save.c $(L)/gfx.c $(L)/font_data.c $(L)/xfont.c tests/test_game.c
HOST_OBJ = $(patsubst %.c,build/host/c/%.o,$(notdir $(HOST_C)))
HOST_PHYS = $(patsubst src/%.cpp,build/host/cpp/%.o,$(PHYS))

build/host/c/%.o: src/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) $(HOST_CC) $(HOST_CFLAGS) -c $< -o $@
build/host/c/%.o: $(L)/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) $(HOST_CC) $(HOST_CFLAGS) -c $< -o $@
build/host/c/%.o: tests/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) $(HOST_CC) $(HOST_CFLAGS) -c $< -o $@
build/host/cpp/%.o: src/%.cpp $(BOX2D_H) src/world.h
	@mkdir -p $(@D)
	$(Q) $(HOST_CXX) $(HOST_CXXFLAGS) -c $< -o $@
build/host/data.o: src/data.S src/data.bin
	@mkdir -p $(@D)
	$(Q) $(HOST_CC) -c -DDATA_BIN='"src/data.bin"' $< -o $@

build/test-game: $(HOST_OBJ) $(HOST_PHYS) build/host/data.o
	@echo "HOST    $@"
	$(Q) $(HOST_CXX) $(HOST_SAN) $^ -lm -o $@

host: build/test-game
test: host
	$(Q) ./build/test-game

clean:
	$(Q) rm -rf $(BUILD_DIR) build

# Other calculator / computer targets (platform/port.mk)
PORT_ID = ragdollarchers
PORT_NAME = Ragdoll Archers
PORT_SRC = src/main.c src/ui.c src/game.c src/arrows.c src/draw.c src/res.c src/save.c src/plat_eadk.c $(L)/gfx.c $(L)/xfont.c
PORT_CXX = $(PHYS)
PORT_CXXFLAGS = -Isrc -Isrc/box2d
PORT_ASM = src/data.S
PORT_FLAGS = -DEPSILON_XL=1 -Isrc -I$(L) -Isrc/box2d -DDATA_BIN='"src/data.bin"'
include ../../platform/port.mk
