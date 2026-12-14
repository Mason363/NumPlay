#ifndef PAPERIO2_GAME_H
#define PAPERIO2_GAME_H

#include <stdbool.h>
#include <stdint.h>
#include "save.h"

#define PIO_GRID_N      128
#define PIO_GRID_CELLS  (PIO_GRID_N * PIO_GRID_N)
#define PIO_CELL_PX     6
#define PIO_WORLD_PX    (PIO_GRID_N * PIO_CELL_PX)
#define PIO_MAX_PLAYERS 8
#define PIO_SKIN_COUNT  8
#define PIO_RECENT_N    6
#define PIO_MAX_CONF    28

enum {
  SCR_TITLE = 0,
  SCR_SKINS,
  SCR_PLAY,
  SCR_PAUSE,
  SCR_CONFIRM_QUIT,
  SCR_GAMEOVER,
  SCR_VICTORY,
  SCR_HOWTO,
  SCR_CREDITS,
};

enum {
  MODE_CLASSIC = 0,
};

typedef struct {
  const char *name;
  uint16_t top;    /* territory & cube top face */
  uint16_t side;   /* 3D bottom lip & cube side extrusion */
  uint16_t trail;  /* translucent ribbon trail on white paper */
  uint16_t face;   /* cube accent/detail */
} SkinPalette;

typedef struct {
  bool     alive;
  bool     is_player;
  bool     outside;     /* currently drawing trail outside home territory */
  uint8_t  skin;        /* 0..7 */
  uint8_t  angle;       /* 0..255 */
  uint8_t  target_ang;
  int32_t  x, y;        /* Q8 world pixels (0..768*256) */
  uint16_t home_gx, home_gy; /* centroid/spawn anchor for AI return */
  uint16_t cells;       /* owned cells */
  uint16_t pct10;       /* tenths of percent (0..1000) */
  uint16_t kills;
  uint16_t trail_len;
  uint8_t  ai_state;    /* 0=expand, 1=return, 2=hunt */
  uint8_t  ai_timer;
  uint8_t  invuln_t;
  uint8_t  recent_head;
  uint16_t recent[PIO_RECENT_N]; /* recent cells to prevent turn self-KO */
  char     name[10];
} Runner;

typedef struct {
  int32_t x, y, vx, vy;
  uint16_t col;
  uint8_t life;
} Confetti;

typedef struct {
  uint8_t  screen;
  uint8_t  ret_screen;
  uint8_t  mode;
  uint8_t  menu_cur;
  uint8_t  pause_cur;
  uint8_t  confirm_cur;
  uint8_t  skin_cur;
  uint8_t  arena_r;     /* playable radius in cells (58) */
  uint32_t total_cells; /* playable cells inside circle */

  uint8_t  owner[PIO_GRID_CELLS]; /* 0=empty, 1..8=player, 255=outside */
  uint8_t  trail[PIO_GRID_CELLS]; /* 0=none, 1..8=player trail */

  Runner   pl[PIO_MAX_PLAYERS];
  uint8_t  leader_order[5];
  uint8_t  leader_count;
  int8_t   crown_idx;

  int32_t  cam_x, cam_y;
  uint8_t  banner_t;
  char     banner_txt[24];
  uint16_t banner_col;
  uint8_t  kill_streak;
  uint16_t streak_t;
  uint16_t final_pct10;
  uint16_t final_kills;
  uint32_t final_secs;
  char     killed_by[14];
  uint32_t play_ticks;
  uint32_t tick;
  uint32_t rng;

  Confetti conf[PIO_MAX_CONF];
  SaveData save;
  uint32_t prev_keys;
  bool     want_exit;
} Game;

extern const SkinPalette PIO_SKINS[PIO_SKIN_COUNT];

void game_init(Game *g);
void game_start(Game *g, uint8_t mode);
void game_step(Game *g, uint32_t keys);
void capture_territory(Game *g, int pidx);

#endif
