/* Ragdoll Archers core game state and simulation interface. */
#ifndef RA_GAME_H
#define RA_GAME_H
#include <stdbool.h>
#include <stdint.h>
#include "arrows.h"
#include "save.h"

#define MAX_ARCHERS   6
#define MAX_ARROWS    28
#define MAX_APPLES    6
#define MAX_PLATFORMS 14
#define MAX_PROPS     14
#define MAX_HELMETS   6
#define MAX_PARTICLES 84
#define MAX_POPUPS    12
#define MAX_BEAMS     6

enum {
  MODE_MENU = 0,
  MODE_SOLO,
  MODE_PVP,
  MODE_COOP,
};

enum {
  P_HEAD = 0,
  P_TORSO_T,
  P_TORSO_B,
  P_ARM_B1,
  P_ARM_B2,
  P_ARM_D1,
  P_ARM_D2,
  P_LEG_L1,
  P_LEG_L2,
  P_LEG_R1,
  P_LEG_R2,
  P_COUNT
};

enum {
  TEAM_PLAYER = 0,
  TEAM_ENEMY  = 1,
  TEAM_BOSS_NEUTRAL = 2,
};

enum {
  BOSS_NONE = 0,
  BOSS_GIANT,
  BOSS_BALLISTA,
  BOSS_KNIGHT,
  BOSS_TOWER,
  BOSS_SHIELD,
  BOSS_SNOWMAN,
};

enum {
  APPLE_RED = 0,
  APPLE_GREEN,
  APPLE_YELLOW,
  APPLE_ANGEL,
};

typedef struct {
  bool active;
  bool alive;
  bool is_player;
  bool is_ai;
  uint8_t player_idx; /* 0 = P1, 1 = P2 */
  uint8_t team;
  uint8_t boss_kind;
  int8_t facing;      /* +1 right, -1 left */
  int8_t group;       /* negative Box2D groupIndex */

  float scale;
  float hp, max_hp;
  float stamina, max_stamina, stamina_cap, stam_regen;
  float damage;
  float pull_speed;
  float shot_force;
  float aim_factor;   /* bot AI inaccuracy */
  uint8_t lives;
  uint8_t armor_lvl;
  uint8_t armor_hits; /* remaining body armor blocks */

  bool has_helmet;
  uint8_t helmet_pic;
  bool has_crown;

  int bodies[P_COUNT];
  int joints[10];
  int foot_joint;     /* BotStickman FootJoint anchored to platform until death/heavy knockback */
  int foot_joint2;    /* the other foot, for bots that straddle two blocks */
  float pose[4];      /* resting angles of LEG_L1, LEG_L2, LEG_R1, LEG_R2 (0 = straight down) */
  float bar_x, bar_y; /* bots: where their health bar hangs (world) */
  float root_x, root_y; /* bots: the prefab's origin, their blocks hang from it */
  int8_t blocks[5];   /* bots: the platforms they stand on, destroyed with them */
  int shield_body;    /* Boss 5 physical shield */
  int plat_idx;       /* platform this bot spawned on, or -1 */

  float aim_angle;    /* radians, relative to facing (0 = horizontal forward, + = up) */
  float pull;         /* 0..1 */
  bool drawing;
  bool tired;         /* stamina depleted */
  uint8_t arrow_slot; /* 0..2 */
  uint8_t arrow_id;   /* 0..32 */
  float fire_cd;
  float burst_cd;
  float jump_cd;

  /* Status effects */
  float hit_flash;
  int8_t hit_part;    /* the part last hit, red while hit_flash lasts (BodyPart's damage colour) */
  float poison_t;
  float fire_t;
  float shock_t;
  float frost_t;
  float balloon_t;
  float dead_t;
  float ai_timer;
  float ai_target_angle;
  float ai_hold_t;
  float home_x;
} Archer;

typedef struct {
  bool active;
  bool stuck;
  bool is_bullet;
  bool is_bomb;
  bool is_saw;
  bool exploded;
  bool on_fire;       /* ignited by Fire arrow or high-speed mid-air arrow clash! */
  uint8_t arrow_id;
  uint8_t owner_idx;
  uint8_t owner_team;
  int body;
  int weld_joint;
  int hook_joint;
  int stuck_archer;
  int stuck_part;
  float damage;
  float life;
  float age;
  float special_t;
  uint8_t sub_count;
  uint8_t pic;
} ArrowEnt;

typedef struct {
  bool active;
  bool used;
  uint8_t kind; /* APPLE_RED..ANGEL */
  int body;
  float life;
  float phase;
} AppleEnt;

typedef struct {
  bool active;
  bool moving;
  bool is_tower;
  bool has_parapet;
  int body;
  float x, y, w, h;
  float base_y, move_amp, move_spd, phase;
  float rot;     /* blocks turned 45 degrees */
  float tile_w;  /* towers: tile pitch across (Scene.unity scales the tower 1.1 wide) */
  uint8_t style; /* PL_* */
  uint8_t shade; /* 0 = 0.45 gray, 1 = 0.47 gray */
} PlatformEnt;

enum {
  PL_TOWER = 0,  /* tiles with battlements */
  PL_BLOCK,      /* a bot's stand (Square.Rounded.1) */
  PL_BALLISTA,   /* Boss.2's base */
  PL_FLOOR,      /* the co-op tower's upper floor on its piles */
  PL_DECK,       /* Boss.4's turret */
};

typedef struct {
  bool active;
  uint8_t kind; /* 0=block, 1=windmill blade, 2=bamboo */
  int body;
  int joint;
  float w, h;
} PropEnt;

typedef struct {
  bool active;
  int body;
  uint8_t pic;
  float life;
} HelmetEnt;

typedef struct {
  float x, y, vx, vy;
  float life, max_life;
  uint16_t color;
  uint8_t size;
  uint8_t kind; /* 0=dot, 1=ring, 2=skull */
} Particle;

typedef struct {
  float x, y, vy;
  float life;
  uint16_t color;
  char text[18];
} Popup;

typedef struct {
  float x0, y0, x1, y1;
  float life;
  uint16_t color;
} Beam;

typedef struct {
  int mode;
  bool over;
  bool won;
  bool round_over;
  uint8_t round_winner; /* 0=P1, 1=P2 */
  uint8_t pvp_score[2];
  uint8_t pvp_round;
  uint8_t pvp_arena;

  int kills;
  int skulls_run;
  int newly_unlocked_arrow; /* -1 or arrow id */
  int bosses_killed;
  int max_bots;
  float spawn_timer;
  float apple_timer;
  float angel_prob;
  float round_timer;

  /* Camera (Unity meters) */
  float cam_x, cam_y;
  float cam_ortho;      /* vertical half-height in meters */
  float cam_target_ortho;
  float cam_base_ortho; /* at no kills; CameraFit zooms out 0.025 of 6.4 per kill */
  float over_t;         /* seconds since the run or match ended */
  float shake_t, shake_mag;

  uint32_t rng;
  uint32_t tick;

  Archer archers[MAX_ARCHERS];
  ArrowEnt arrows[MAX_ARROWS];
  AppleEnt apples[MAX_APPLES];
  PlatformEnt plats[MAX_PLATFORMS];
  PropEnt props[MAX_PROPS];
  HelmetEnt helmets[MAX_HELMETS];
  Particle parts[MAX_PARTICLES];
  Popup popups[MAX_POPUPS];
  Beam beams[MAX_BEAMS];

  Progress *prog;
} Game;

extern Game g;

void game_init(Progress *prog);
void game_start(int mode);
void game_stop(void);
void game_step(uint32_t keys, uint32_t prev_keys);

/* Helpers for draw & UI & tests */
int game_unlocked_arrow_count(const Progress *p);
bool game_arrow_unlocked(const Progress *p, int id);
bool game_buy_upgrade(Progress *p, int stat);
int game_get_upgrade_level(const Progress *p, int stat);
void game_archer_bow_pos(const Archer *a, float *bx, float *by, float *ang);
void game_sync_upgrades(void);
void game_spawn_test_arrow(int archer_idx, int arrow_id, float angle, float power);
#endif
