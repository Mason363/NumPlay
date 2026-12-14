#ifndef BS_GAME_H
#define BS_GAME_H
#include <stdbool.h>
#include <stdint.h>
#include "data.h"
#include "save.h"

#define TILE_PX     16
#define MAX_MAP_W   60
#define MAX_MAP_H   60
#define MAX_FIGHTERS 10
#define MAX_PETS     4
#define MAX_PROJS    64
#define MAX_AREAS    12
#define MAX_PICKUPS  32
#define MAX_BOXES    32

#define MATCH_BALL_S   120.0f
#define MATCH_BOUNTY_S  90.0f
#define MATCH_HEIST_S  120.0f

enum {
  TILE_OPEN = 0,
  TILE_WALL,      /* M/X destructible wall */
  TILE_CACTUS,    /* C destructible cactus */
  TILE_BARREL,    /* Y destructible barrel */
  TILE_FENCE,     /* N destructible fence */
  TILE_STONE,     /* I indestructible */
  TILE_BUSH,      /* F/R hiding bush */
  TILE_WATER,     /* W blocks movement, lets shots pass */
  TILE_BONES,     /* B blocks, any shot breaks it */
  TILE_DECO,      /* D decoration, any shot breaks it */
  TILE_FOREST,    /* F hiding bush that never grows back */
};

enum {
  PICK_GEM = 0,
  PICK_CUBE,
  PICK_BLUESTAR,
};

enum {
  AREA_PUDDLE = 0, /* Barley acid */
  AREA_SLOW,       /* Spike slow field */
  AREA_MINE,       /* Bo hidden mine */
  AREA_VORTEX,     /* Tara black hole */
  AREA_BOOM,       /* Visual explosion flash */
};

typedef struct {
  bool active, alive;
  uint8_t id;
  uint8_t brawler;
  uint8_t team;       /* 0=blue (player's team), 1..9=enemies (Showdown: each own team) */
  uint8_t power_lvl;
  uint8_t gems;
  uint8_t cubes;
  uint8_t bounty;
  bool is_player;
  bool has_ball;
  float x, y;
  float spawn_x, spawn_y;
  float aim_a;
  int hp, max_hp;
  float ammo;         /* 0.0 .. 3.0 */
  float super_pct;    /* 0.0 .. 100.0 */
  float atk_cd;
  float combat_t;     /* seconds since last attack or damage (auto-heal at 3.0s) */
  float bush_t;       /* seconds continuously inside a bush */
  float respawn_t;
  float poison_t;
  uint8_t poison_src;
  float stun_t;
  float slow_t;
  float invis_t;
  float hurt_t;
  float walk_t;       /* walk cycle clock, runs while moving */
  uint32_t walk_tick; /* last tick it moved */
  /* Dash / Leap / Burst state */
  float dash_t, dash_vx, dash_vy;
  bool dash_leap, dash_break;
  uint16_t dash_dmg;
  uint8_t burst_left;
  float burst_t;
  bool burst_super;
  float burst_a;
  /* bot state */
  float bot_t, bot_dx, bot_dy;
  uint16_t last_wave[MAX_FIGHTERS];
} Fighter;

typedef struct {
  bool active;
  uint8_t owner;
  uint8_t team;
  uint8_t kind; /* 0=Bruce bear, 1=Scrappy turret, 2=Pam heal, 3=Penny mortar */
  float x, y;
  int hp, max_hp;
  float cd;
} Pet;

typedef struct {
  bool active;
  uint8_t owner;
  uint8_t team;
  uint8_t style; /* 0=bullet, 1=rocket, 2=lob, 3=pierce, 4=poison, 5=split, 6=bounce, 7=healwave, 8=stun, 9=orb, 10=pouch, 11=star */
  bool is_super;
  bool break_walls;
  float x, y, vx, vy;
  float start_x, start_y;
  float dist, max_dist;
  float z; /* arc height for lobbed projectiles */
  int dmg;
  uint8_t bounces;
  uint16_t hit_mask;
  uint16_t wave_id;
} Proj;

typedef struct {
  bool active;
  uint8_t owner;
  uint8_t team;
  uint8_t kind;
  float x, y, r;
  float ttl, tick;
  int dmg;
  bool armed;
} AreaFx;

typedef struct {
  bool active;
  uint8_t kind;
  float x, y;
  float bob;
} Pickup;

typedef struct {
  bool active;
  uint8_t tx, ty;
  int hp, max_hp;
} PowerBox;

typedef struct {
  bool active;
  float x, y, vx, vy;
  int carrier; /* fighter index or -1 */
} BrawlBall;

typedef struct {
  BSProfile *prof;
  uint8_t mode;
  uint8_t theme;
  int map_w, map_h;
  uint8_t tiles[MAX_MAP_W * MAX_MAP_H];

  Fighter f[MAX_FIGHTERS];
  int n_fighters;
  Pet pets[MAX_PETS];
  Proj projs[MAX_PROJS];
  AreaFx areas[MAX_AREAS];
  Pickup pickups[MAX_PICKUPS];
  PowerBox boxes[MAX_BOXES];
  int n_boxes;
  BrawlBall ball;

  /* Mode timers & scores */
  float match_t;
  float gem_spawn_t;
  float gem_x, gem_y;
  float countdown_t;
  int countdown_team; /* -1 none, 0 blue, 1 red */
  int blue_score, red_score;
  int safe_blue_hp, safe_red_hp, safe_max_hp;
  float safe_bx, safe_by, safe_rx, safe_ry;
  uint16_t wave_seq;
  uint16_t safe_wave_hit[MAX_FIGHTERS];
  float gas_margin;   /* Showdown poison margin in tiles */
  int alive_count;
  int player_rank;

  int goal_x0, goal_x1; /* Brawl Ball goal columns */

  /* Match end & rewards */
  bool finished;
  bool player_won;
  bool draw;
  float end_t;       /* seconds since the match ended */
  int delta_trophies;
  int earned_tokens;
  int road_unlock;   /* brawler unlocked on the Trophy Road, or -1 */
  int player_kos;
  char banner[32];
  float banner_t;

  /* Camera & RNG */
  float cam_x, cam_y;
  uint32_t tick;
  uint32_t rng;
} MatchState;

extern MatchState bs;

void game_start(BSProfile *prof, uint8_t mode, uint8_t brawler);
void game_step(uint32_t keys, uint32_t pressed);
bool game_is_hidden(const Fighter *target, uint8_t viewer_team, float vx, float vy);
#define BOX_TOKENS 100
typedef struct { int coins, pp, pp_brawler, brawler; } BoxLoot;
int game_upgrade_cost(const BSProfile *p, int idx, int *pp_need); /* coins, or -1 at max */
bool game_upgrade_brawler(BSProfile *p, int idx);
bool game_open_box(BSProfile *p, BoxLoot *out);
int game_road_trophies(int brawler); /* Trophy Road unlock, or 0 */
int game_trophy_delta(int trophies, int mode, int rank, bool won, bool draw);
#endif
