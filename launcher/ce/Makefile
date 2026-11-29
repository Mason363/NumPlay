# NumPlay on the TI-84 Plus CE: the menu of NumPlay.8xg's games (tools/bundle.py ti84ce makes its list, then this)
#   make port TARGET=ti84ce        build/ti84ce/numplay/bin/NUMPLAY.8xp
PORT_ID = numplay
PORT_NAME = NumPlay
PORT_SRC = main.c ../../launcher/src/gfx.c ../../launcher/src/icons.c ../../launcher/src/xfont.c
PORT_FLAGS = -I. -I../src -Ibuild/gen -DGFX_NO_IMAGE=1 -DGFX_NO_SHADOW=1
PORT_DEPS = build/gen/games_ce.h
include ../../platform/port.mk
