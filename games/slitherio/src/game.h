#ifndef SLITHER_GAME_H
#define SLITHER_GAME_H

#include <stdbool.h>
#include <stdint.h>
#include "data.h"
#include "save.h"

#define SLTH_MAX_SNAKES  16
#define SLTH_TRAIL_LEN   512
#define SLTH_TRAIL_MASK  (SLTH_TRAIL_LEN - 1)
#define SLTH_MAX_FOOD    280
#define SLTH_ARENA_R     640
#define SLTH_SKIN_COUNT  16

enum {
  SCR_TITLE = 0,
  SCR_SKINS,
  SCR_PLAY,
  SCR_PAUSE,
  SCR_CONFIRM_QUIT,
  SCR_GAMEOVER,
  SCR_HOWTO,
  SCR_CREDITS,
};

typedef struct {
  const char *name;
  uint8_t len;
  uint8_t cols[24]; /* indices into OFFICIAL_COLORS (0..14) */
} SkinPattern;

typedef struct {
  int16_t x, y;
} Pt16;

typedef struct {
  bool     alive;
  bool     is_player;
  bool     boosting;
  uint8_t  skin;       /* 0..15 */
  uint8_t  cosmetic;   /* 0=none, 1..7 official hats */
  uint8_t  angle;      /* 0..255 */
  uint8_t  target_ang;
  int32_t  x, y;       /* Q8 world coords */
  uint32_t length;     /* slither length (starts at 10) */
  uint16_t kills;
  uint16_t seg_count;
  uint16_t trail_head;
  uint8_t  boost_drop;
  uint8_t  ai_timer;
  uint8_t  invuln_t;
  char     name[10];
  Pt16     trail[SLTH_TRAIL_LEN];
} Slither;

typedef struct {
  bool    active;
  bool    big;    /* true = death orb (pulsating large glowing orb) */
  uint8_t col;    /* 0..8 orb color */
  uint8_t val;    /* length gain */
  uint8_t phase;  /* wobble/pulse phase */
  int16_t x, y;
} FoodOrb;

typedef struct {
  uint8_t  screen;
  uint8_t  ret_screen;
  uint8_t  menu_cur;
  uint8_t  pause_cur;
  uint8_t  confirm_cur;
  uint8_t  skin_cur;
  uint8_t  cos_cur;
  uint8_t  skin_tab; /* 0 = skin, 1 = cosmetic */

  Slither  snakes[SLTH_MAX_SNAKES];
  FoodOrb  food[SLTH_MAX_FOOD];
  uint8_t  leader_order[5];
  uint8_t  leader_count;
  uint8_t  player_rank;
  uint8_t  alive_count;
  int8_t   top_idx;

  int32_t  cam_x, cam_y;
  uint32_t final_len;
  uint8_t  final_rank;
  uint16_t final_kills;
  char     killed_by[12];
  uint32_t play_ticks;
  uint32_t tick;
  uint32_t rng;

  SaveData save;
  uint32_t prev_keys;
  bool     want_exit;
} Game;

extern const SkinPattern SLTH_SKINS[SLTH_SKIN_COUNT];
extern const char *SLTH_COS_NAMES[SLTH_COS_COUNT];

void game_init(Game *g);
void game_start(Game *g);
void game_step(Game *g, uint32_t keys);
int  sin256(uint8_t a);
int  cos256(uint8_t a);
uint8_t skin_seg_color(uint8_t skin, int seg_idx);

#endif
