# Apotris on the NumWorks calculator (C++: its own block engine and bot, src/engine).
#   make            output/apotris.nwa
#   make check      link it like the calculator does (output/apotris.bin)
#   make host       build/play: the game on a computer, for tests and screenshots
#   make test       the engine and the game played on a computer (with the sanitizers)
#   make data       src/data.bin and src/data.h from Apotris's own tiles (SRC=its source folder)
Q ?= @
# the ARM toolchain on the PATH, or in TOOLCHAIN=<its bin folder>
TOOLCHAIN ?=
BIN = $(if $(TOOLCHAIN),$(TOOLCHAIN)/)
CC = $(BIN)arm-none-eabi-gcc
CXX = $(BIN)arm-none-eabi-g++
NWLINK ?= npx --yes -- nwlink@1.0.0
STRIP ?= $(BIN)arm-none-eabi-strip --strip-unneeded
SIZE = $(BIN)arm-none-eabi-size
BUILD_DIR = output
SRC ?=

CXX_SRC = $(wildcard src/*.cpp) $(wildcard src/engine/*.cpp)
CXX_OBJ = $(patsubst src/%.cpp,$(BUILD_DIR)/cxx/%.o,$(CXX_SRC))
HEADERS = $(wildcard src/*.h) $(wildcard src/engine/*.h) $(wildcard src/engine/*.hpp) ../common/epsilon_app.h \
  ../common/epsilon_files.h ../common/np_saves.h

CFLAGS = -std=gnu11 $(shell $(NWLINK) eadk-cflags-device) -DEPSILON_XL=1
# (small, but for the drawing, where the time goes)
SMALL ?= -Os
HOT ?= gfx main engine/bot
OPT = $(SMALL)
$(foreach f,$(HOT),$(BUILD_DIR)/cxx/$(f).o): OPT = -O2
CFLAGS += $(OPT) -Wall -Wextra -Wno-unused-parameter -fno-math-errno
CFLAGS += -fno-tree-loop-distribute-patterns -flto -fno-fat-lto-objects -fwhole-program -fvisibility=internal
CFLAGS += -ffunction-sections -fdata-sections $(EXTRA)
CXXFLAGS = $(filter-out -std=gnu11 -fwhole-program,$(CFLAGS)) -std=gnu++11 -fno-exceptions -fno-rtti
CXXFLAGS += -fno-threadsafe-statics -fno-use-cxa-atexit -DNDEBUG -Wno-class-memaccess -Wno-unused-function -Wno-deprecated-copy
LDFLAGS = -Wl,--relocatable -nostartfiles --specs=nano.specs
LDFLAGS += -Wl,-e,main -Wl,-u,eadk_app_name -Wl,-u,eadk_app_icon -Wl,-u,eadk_api_level
LDFLAGS += -Wl,--gc-sections -flinker-output=nolto-rel

.PHONY: build check clean host test data
build: $(BUILD_DIR)/apotris.nwa

# apps get 133652 bytes of RAM on custom builds of Epsilon 25.2 (148928 or more on official ones); installed on its
# own, the app must fit the calculator's space for apps (0x90200000 to 0x903F0000 in its flash)
RAM_LENGTH = 133652
APP_SPACE = 2031616
check: $(BUILD_DIR)/apotris.nwa
	$(Q) $(NWLINK) nwa-bin --ram-length $(RAM_LENGTH) $< $(BUILD_DIR)/apotris.bin
	@n=$$(wc -c < $(BUILD_DIR)/apotris.bin); \
	  echo "BIN     $(BUILD_DIR)/apotris.bin: $$n bytes, $$(( $(APP_SPACE) - n )) to spare of the app space"; \
	  [ $$n -le $(APP_SPACE) ] || { echo "apotris.nwa is bigger than the calculator's app space ($(APP_SPACE) bytes)"; exit 1; }

$(BUILD_DIR)/data.o: src/data.S src/data.bin | $(BUILD_DIR)
	$(Q) $(CC) -c -DDATA_BIN='"src/data.bin"' $< -o $@

$(BUILD_DIR)/cxx/%.o: src/%.cpp $(HEADERS) Makefile
	@mkdir -p $(@D)
	$(Q) $(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/apotris.nwa: src/plat_eadk.c $(CXX_OBJ) $(HEADERS) $(BUILD_DIR)/icon.o $(BUILD_DIR)/data.o
	@echo "LD      $@"
	$(Q) $(CC) $(CFLAGS) $(LDFLAGS) src/plat_eadk.c $(CXX_OBJ) $(BUILD_DIR)/data.o $(BUILD_DIR)/icon.o -o $@
	$(Q) $(STRIP) $@
	$(Q) $(SIZE) $@

# NumPlay: the app is the module (tools/module.ld drops its name and icon); the simulator's, compiled for it
.PHONY: module sim-module
module: $(BUILD_DIR)/module.o
$(BUILD_DIR)/module.o: $(BUILD_DIR)/apotris.nwa
	$(Q) cp $< $@
SIM_FLAGS = -O2 -fPIC $(shell $(NWLINK) eadk-cflags-simulator) -Dmain=np_apotris_main -Wno-unused-parameter
sim-module: $(BUILD_DIR)/sim-module.o
$(BUILD_DIR)/sim-module.o: src/plat_eadk.c $(CXX_SRC) $(HEADERS) src/data.bin | $(BUILD_DIR)
	$(Q) mkdir -p $(BUILD_DIR)/sim
	$(Q) cc -std=gnu11 $(SIM_FLAGS) -c src/plat_eadk.c -o $(BUILD_DIR)/sim/plat_eadk.o
	$(Q) for f in $(CXX_SRC); do c++ -std=gnu++11 -fno-exceptions -fno-rtti -DNDEBUG $(SIM_FLAGS) -c $$f \
	  -o $(BUILD_DIR)/sim/$$(basename $$f .cpp).o || exit 1; done
	$(Q) cc -c -DDATA_BIN='"src/data.bin"' src/data.S -o $(BUILD_DIR)/sim/data.o
	$(Q) ld -r $(BUILD_DIR)/sim/*.o -exported_symbol _np_apotris_main -o $@

$(BUILD_DIR)/icon.o: src/icon.png | $(BUILD_DIR)
	@echo "ICON    $<"
	$(Q) $(NWLINK) png-icon-o $< $@

$(BUILD_DIR):
	$(Q) mkdir -p $@

# on a computer: tests/play.cpp plays it with scripted keys and saves screenshots
HOST_CXXFLAGS = -std=gnu++11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Isrc -DHOST -fno-exceptions -fno-rtti \
  -Wno-unused-function
HOST_SAN = -fsanitize=address,undefined -fno-sanitize-recover=undefined
HOST_OBJ = $(patsubst src/%.cpp,build/host/%.o,$(CXX_SRC)) build/host/play.o build/host/plat_host.o build/host/data.o
host: build/play
build/host/%.o: src/%.cpp $(HEADERS)
	@mkdir -p $(@D)
	$(Q) c++ $(HOST_CXXFLAGS) $(HOST_SAN) -c $< -o $@
build/host/play.o: tests/play.cpp $(HEADERS)
	@mkdir -p $(@D)
	$(Q) c++ $(HOST_CXXFLAGS) $(HOST_SAN) -c $< -o $@
build/host/plat_host.o: src/plat_host.c $(HEADERS)
	@mkdir -p $(@D)
	$(Q) cc -std=gnu11 -O1 -g -Wall -Isrc -DHOST $(HOST_SAN) -c $< -o $@
build/host/data.o: src/data.S src/data.bin
	@mkdir -p $(@D)
	$(Q) cc -c -DDATA_BIN='"src/data.bin"' $< -o $@
build/play: $(HOST_OBJ)
	$(Q) c++ $(HOST_SAN) $(HOST_OBJ) -o $@
	@echo "HOST    $@"

# the engine alone: every mode with random keys, and CPU battles (tests/engine_fuzz.cpp)
build/engine_fuzz: tests/engine_fuzz.cpp $(wildcard src/engine/*.cpp) src/res.cpp build/host/data.o $(HEADERS)
	$(Q) c++ $(HOST_CXXFLAGS) $(HOST_SAN) -Isrc/engine tests/engine_fuzz.cpp $(wildcard src/engine/*.cpp) src/res.cpp \
	  build/host/data.o -o $@

test: build/play build/engine_fuzz
	ASAN_OPTIONS=detect_leaks=0 ./build/engine_fuzz
	python3 tests/check.py build/play

data:
	python3 -I tools/pack.py $(SRC)

clean:
	$(Q) rm -rf $(BUILD_DIR) build

# the other targets (platform/port.mk): make port TARGET=sdl, web, nspire, casio-cg
PORT_ID = apotris
PORT_NAME = Apotris
PORT_SRC = src/plat_eadk.c
PORT_ASM = src/data.S
PORT_CXX = $(CXX_SRC)
PORT_CXXFLAGS = -DNDEBUG -Wno-unused-variable -Wno-deprecated-copy
PORT_FLAGS = -DEPSILON_XL=1 -DDATA_BIN='"src/data.bin"'
include ../../platform/port.mk
