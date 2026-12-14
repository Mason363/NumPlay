/* Core Zombie Tsunami simulation engine (60 Hz fixed tick). */
#ifndef ZT_GAME_H
#define ZT_GAME_H
#include <stdbool.h>
#include <stdint.h>
#include "save.h"

#define GROUND_Y      196
#define MAX_ZOMBIES   32
#define MAX_SEGS      12
#define MAX_PLATS     10
#define MAX_VEHICLES  10
#define MAX_CIVS      16
#define MAX_BOMBS     12
#define MAX_COINS     48
#define MAX_ZBOXES    4
#define MAX_LIGHTS    6
#define MAX_FX        20
#define MAX_JUMPS     16

/* 24.8 fixed point: no float in the simulation (the Nspire and Casio have no FPU) */
typedef int32_t fx_t;
#define FX(v) ((fx_t)((v) * 256 + ((v) < 0 ? -0.5 : 0.5))) /* constants only */
#define I2FX(i) ((fx_t)(i) * 256)
#define FX2I(f) ((int)((f) >> 8))
#define FXMUL(a, b) ((fx_t)(((int64_t)(a) * (b)) >> 8))

enum { DIE_PIT = 0, DIE_PUSHED, DIE_BOMB, DIE_HELI, DIE_CAR };

enum {
  PWR_NONE = 0,
  PWR_TSUNAMI,
  PWR_NINJA,
  PWR_GIANTZ,
  PWR_QUARTERBACK,
  PWR_GOLD,
  PWR_DRAGON,
  PWR_UFO,
  PWR_BALLOON,
  PWR_COUNT = 9,
};

enum {
  VEH_CAR = 0,   /* 4 zombies, 1 survivor */
  VEH_BUS,       /* 8 zombies, 2 survivors */
  VEH_TANK,      /* 12 zombies, 3 survivors */
  VEH_PLANE,     /* 16 zombies, 4 survivors */
  VEH_HELI,      /* flying helicopter hazard */
  VEH_ONCOMING,  /* speeding oncoming car with '!' warning */
};

typedef struct {
  fx_t x, y;
  fx_t vx, vy;
  fx_t target_x;
  uint8_t alive;
  uint8_t on_ground;
  uint8_t variant;      /* 0 or 1 pants style */
  uint8_t anim;         /* phase offset */
  uint8_t hold_left;    /* variable jump hold ticks remaining */
  uint8_t double_used;  /* Ninja double jump used */
  uint8_t bite_t;       /* bite animation timer */
  uint8_t coyote;       /* coyote grace ticks */
  int8_t  last_jump_id; /* last jump event executed */
} Zombie;

typedef struct {
  fx_t x0, x1; /* road solid segment in screen space */
} RoadSeg;

typedef struct {
  fx_t x, y, w; /* elevated rooftop / street platform */
} Platform;

typedef struct {
  fx_t x, y;
  fx_t vx, vy;
  uint8_t active;
  uint8_t kind;     /* VEH_* */
  uint8_t sub_spr;  /* sprite variant (taxi/white/police) */
  uint8_t req;      /* required zombies: 4, 8, 12, 16 */
  uint8_t surv;     /* survivors inside: 1, 2, 3, 4 */
  uint8_t flipped;  /* 0=solid, 1=flipping/smashed */
  uint8_t warn_t;   /* >0 for oncoming car warning countdown before entering */
  uint8_t coin;     /* Coin cars item: turns into coins when touched */
  uint8_t w, h;
} Vehicle;

typedef struct {
  fx_t x, y, vy;
  uint8_t active;
  uint8_t variant; /* 0..3 */
  uint8_t panic_t;
} Civilian;

typedef struct {
  fx_t x, y, base_y;
  uint8_t active;
  uint8_t parachute; /* 0=ground bomb, 1=hanging parachute bomb */
  uint8_t phase;
} Bomb;

typedef struct {
  fx_t x, y;
  uint8_t active;
  uint8_t group_id; /* coin arc group for Perfect! bonus */
} Coin;

typedef struct {
  fx_t x, y;
  uint8_t active;
  uint8_t green; /* 0 = red, 1 = turned green by zombie */
} TrafficLight;

typedef struct {
  fx_t x, y;
  uint8_t active;
  uint8_t forced_pwr; /* 0 = random, else PWR_* */
} ZBox;

typedef struct {
  fx_t x, y, vx, vy;
  uint8_t active;
  uint8_t kind; /* 0=explode, 1=slash, 2=text_pop, 3=dust, 4=gold_spark */
  uint8_t t, max_t;
  char text[16];
} Fx;

typedef struct {
  fx_t world_x;
  uint8_t hold_ticks;
  uint8_t is_double;
  int8_t id;
} JumpCmd;

typedef struct {
  Profile *prof;
  uint32_t rng;
  uint32_t tick;
  fx_t world_x;
  fx_t speed;
  fx_t dist_m;
  int horde_count;     /* total horde size (visual + reserve) */
  int peak_horde;
  int run_coins;
  int run_brains;
  int run_flips;
  int run_bonuses;
  int run_perfects;
  bool game_over;
  bool new_record;
  bool demo_mode;      /* true on title screen background */
  bool run_banked;     /* true once run coins/brains have been committed */

  /* World, Tunnel & Earthquake */
  uint8_t world_id;    /* 0..11 across 12 iconic worlds */
  uint8_t in_tunnel;   /* 1 while passing through transition tunnel */
  uint16_t tunnel_num; /* 1, 2, 3... */
  fx_t next_tunnel_m;
  fx_t tunnel_end_m;
  uint16_t quake_cd;
  uint8_t quake_t;
  uint8_t shake_t;

  /* Active Z-Box Powerup */
  uint8_t pwr;
  uint16_t pwr_t;
  uint16_t pwr_max;
  uint16_t ufo_cd;
  uint8_t ufo_beam_t;
  fx_t wave_y;        /* Tsunami crest height */
  fx_t dragon_y;      /* Dragon head height */
  fx_t dragon_vy;
  uint8_t dragon_sec_acc;
  uint8_t balloon_low;   /* lead balloon zombie touching the ground */

  /* Input state */
  bool jump_held;
  uint8_t jump_hold_cur;
  int8_t jump_seq;
  int active_jump_idx;

  /* Coin group tracking for Perfect! */
  uint8_t next_group_id;
  uint8_t group_total[16];
  uint8_t group_got[16];

  /* Toast banner (Mission Complete / Powerup / World / Tunnel) */
  char banner[32];
  uint8_t banner_t;
  uint16_t banner_col;

  /* Run-start items in use, and what the run earned */
  uint8_t item_on[ITEM_COUNT];
  uint8_t civ_pack_left;
  uint8_t last_used;
  uint8_t death_cause;
  uint8_t tickets_won;
  uint8_t missions_done;
  int missions_paid;

  /* Spawner cursor */
  fx_t next_seg_x;
  fx_t next_chunk_x;
  int chunk_idx;

  Zombie z[MAX_ZOMBIES];
  RoadSeg segs[MAX_SEGS];
  Platform plats[MAX_PLATS];
  Vehicle vehs[MAX_VEHICLES];
  Civilian civs[MAX_CIVS];
  Bomb bombs[MAX_BOMBS];
  Coin coins[MAX_COINS];
  ZBox zboxes[MAX_ZBOXES];
  TrafficLight lights[MAX_LIGHTS];
  Fx fx[MAX_FX];
  JumpCmd jcmds[MAX_JUMPS];
} Game;

extern Game g;

void game_init(Profile *prof, bool demo, uint32_t seed);
void game_step(bool jump_down, bool jump_pressed);
void game_bank_run(void);
void game_trigger_powerup(uint8_t pwr);
void game_add_zombie(fx_t x, fx_t y);
void game_spawn_vehicle(uint8_t kind, fx_t x);
const char *pwr_name(uint8_t pwr);
const char *world_name(uint8_t wid);
#endif
