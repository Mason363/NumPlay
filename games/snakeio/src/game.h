#ifndef SNAKEIO_GAME_H
#define SNAKEIO_GAME_H

#include <stdbool.h>
#include <stdint.h>
#include "data.h"
#include "save.h"

#define SIO_MAX_SNAKES   13
#define SIO_TRAIL_LEN    512
#define SIO_TRAIL_MASK   (SIO_TRAIL_LEN - 1)
#define SIO_MAX_PELLETS  240
#define SIO_ARENA_R      600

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

enum {
  MODE_CLASSIC = 0,
};

enum {
  PEL_NORMAL = 0,
  PEL_FEAST  = 1,
  PEL_ROAM   = 2,
};

typedef struct {
  int16_t x, y;
} Pt16;

typedef struct {
  bool     alive;
  bool     is_player;
  bool     is_boss;
  bool     boosting;
  uint8_t  skin;
  uint8_t  angle;     /* 0..255 (0=right, 64=down, 128=left, 192=up) */
  uint8_t  target_ang;
  int32_t  x, y;      /* Q8 world coords */
  uint32_t score;
  uint16_t kills;
  uint16_t seg_count; /* visible body segments */
  uint16_t trail_head;
  uint16_t trail_used;
  uint8_t  boost_drop;
  uint8_t  ai_timer;
  uint8_t  invuln_t;  /* brief spawn protection */
  char     name[10];
  Pt16     trail[SIO_TRAIL_LEN];
} Snake;

typedef struct {
  bool    active;
  uint8_t kind;   /* PEL_* */
  uint8_t col;    /* 0..6 pellet color */
  uint8_t val;    /* mass value */
  int16_t x, y;   /* world coords */
  int8_t  vx, vy; /* velocity for roaming pellets */
} Pellet;

typedef struct {
  uint8_t  screen;
  uint8_t  ret_screen;
  uint8_t  mode;
  uint8_t  menu_cur;
  uint8_t  pause_cur;
  uint8_t  confirm_cur;
  uint8_t  skin_cur;

  Snake    snakes[SIO_MAX_SNAKES];
  Pellet   pellets[SIO_MAX_PELLETS];
  uint8_t  leader_order[5];
  uint8_t  leader_count;
  int8_t   crown_idx;

  int32_t  cam_x, cam_y; /* integer world camera top-left */
  uint16_t boss_cd;
  uint8_t  boss_hp;      /* Reaper hits remaining (3 -> 0 via charging zones) */
  int16_t  charge_x, charge_y;
  uint8_t  charge_pct;   /* 0..100 */
  uint8_t  bolt_t;       /* lightning visual flash timer */
  uint8_t  banner_t;
  char     banner_txt[24];
  uint16_t banner_col;
  uint8_t  final_rank;
  char     killed_by[12];
  uint32_t final_score;
  uint16_t final_kills;
  uint32_t play_ticks;
  uint32_t tick;
  uint32_t rng;

  SaveData save;
  uint32_t prev_keys;
  bool     want_exit;
} Game;

extern const char *SIO_SKIN_NAMES[SIO_SKIN_COUNT];

void game_init(Game *g);
void game_start(Game *g, uint8_t mode);
void game_step(Game *g, uint32_t keys);
int  sin256(uint8_t a);
int  cos256(uint8_t a);

#endif
