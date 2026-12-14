/* UI state machine for Zombie Tsunami (Title, Play, Pause, Market, Missions, Help, Results, Ticket). */
#ifndef ZT_UI_H
#define ZT_UI_H
#include <stdbool.h>
#include <stdint.h>
#include "gfx.h"
#include "save.h"

enum {
  SCR_TITLE = 0,
  SCR_PLAY,
  SCR_PAUSE,
  SCR_QUIT_ASK,
  SCR_MARKET,
  SCR_MISSIONS,
  SCR_HELP,
  SCR_CREDITS,
  SCR_RESULTS,
  SCR_TICKET,
};

typedef struct {
  int screen;
  int prev_screen;
  int cursor;
  int scroll;
  uint32_t last_keys;
  uint32_t last_ms;
  uint32_t acc_ms;
  uint32_t anim_t;
  bool dirty;
  bool quit;
  /* Scratch card */
  int tk_back;
  int tk_prize[2];
  uint8_t tk_wipe[2]; /* 0 covered, 1..16 scratching, 16 open */
  bool tk_paid;
  bool tk_ask;
  Profile prof;
} UIState;

extern UIState ui;

void ui_init(uint16_t *strip_buf, void *save_scratch_mem);
bool ui_frame(uint32_t keys, uint32_t now_ms);
bool ui_dirty(void);
void ui_draw(void);
#endif
