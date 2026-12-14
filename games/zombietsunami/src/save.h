/* Save persistence for Zombie Tsunami (zombietsunami.sav + zombietsunami_saves.py). */
#ifndef ZT_SAVE_H
#define ZT_SAVE_H
#include <stdbool.h>
#include <stdint.h>

#define ZT_MAGIC     0x5A545331u /* "ZTS1" */
#define ZT_VERSION   3u
#define ZT_SAVE_NAME "zombietsunami.sav"
#define ZT_COPY_NAME "zombietsunami_saves.py"
#define SAVE_SCRATCH 1024

enum {
  UPG_EXTRA_ZOMBIE = 0,
  UPG_BONUS_TIME,
  UPG_COIN_MAGNET,
  UPG_TSUNAMI,
  UPG_NINJA,
  UPG_GIANTZ,
  UPG_QUARTERBACK,
  UPG_GOLD,
  UPG_DRAGON,
  UPG_UFO,
  UPG_BALLOON,
  UPG_COUNT = 11,
};

#define UPG_MAX_LVL 4
#define MISSION_SLOTS 3

/* What a mission counts */
enum {
  EV_GAMES = 0, EV_EAT, EV_ROOF, EV_FLIP, EV_BONUS, EV_HORDE, EV_LIGHTS, EV_COINS,
  EV_BUY, EV_TICKET, EV_SHORT_JUMP, EV_QB_BOMB, EV_BOMB, EV_UPGRADES, EV_DRAGON_SEC, EV_PERFECT,
  EV_SELL, EV_BALLOON_BRUSH, EV_NINJA, EV_GIANTZ, EV_UFO, EV_PRIZE, EV_PLAY_GIANTZ, EV_PLAY_GOLD,
  EV_FLIP_BUS, EV_HELI, EV_BRAINS, EV_FLIP_TANK, EV_TWO_PRIZES, EV_JUMP, EV_DRAGON_SIZE, EV_BUS_ROOF,
  EV_GIANTZ_JUMP, EV_TSUNAMI, EV_TUNNELS, EV_GOLD_COINS, EV_TSUNAMI_VEH, EV_GIANTZ_VEH, EV_DIE_CAR,
  EV_DIE_HELI, EV_DIE_PUSHED, EV_DIE_TUNNEL, EV_REACH_TUNNEL, EV_DIE_IN_TUNNEL_N, EV_COUNT
};

/* Scratch card prizes, in the original's order */
enum {
  PRIZE_NEW_TICKET = 0, PRIZE_BONUS10, PRIZE_COINBOMB, PRIZE_COINCAR, PRIZE_CIVS, PRIZE_LAST, PRIZE_X2,
  PRIZE_DOUBLE_COINS, PRIZE_100, PRIZE_200, PRIZE_1500, PRIZE_NEW_BG, PRIZE_TRY_AGAIN, PRIZE_COUNT
};
#define TICKET_SELL 400

/* Run-start items won on scratch cards (the original's market items) */
enum { ITEM_CIVS = 0, ITEM_X2, ITEM_BONUS10, ITEM_COINBOMB, ITEM_COINCAR, ITEM_LAST, ITEM_COUNT };

typedef struct {
  uint8_t idx;  /* row of the mission table */
  uint8_t done; /* finished, paid at the end of the run */
  uint16_t prog;
  uint16_t target;
} MissionSlot;

typedef struct {
  uint32_t coins;
  uint32_t total_brains;
  uint32_t best_dist;
  uint16_t best_horde;
  uint16_t total_runs;
  uint16_t total_civs;
  uint16_t total_flips;
  uint16_t level;       /* 1 + missions finished */
  uint8_t brains_tank;  /* 0..99 toward the next scratch card */
  uint8_t tickets;      /* scratch cards waiting */
  uint8_t upg[UPG_COUNT];
  uint8_t items[ITEM_COUNT];
  uint8_t coin_doubler; /* Double coins prize, for good */
  uint8_t pad[3];
  uint32_t story_done[2];
  MissionSlot missions[MISSION_SLOTS];
} Profile;

typedef struct {
  uint32_t magic;
  uint32_t version;
  uint32_t size;
  Profile p;
  uint32_t sum;
} SaveFile;

void save_scratch(void *mem);
void save_fresh(Profile *p);
uint32_t save_sum(const void *data, uint32_t n);
bool save_ok(const SaveFile *sf);
bool save_load(Profile *p);
bool save_write(const Profile *p);

/* Upgrade & Mission metadata helpers */
int upg_price(int id, int cur_lvl);
const char *upg_name(int id);
const char *upg_desc(int id);
int upg_icon_spr(int id);
int mission_count(void);
int mission_kind(int idx);
bool mission_one_game(int idx);
bool mission_is_max(int idx);
void mission_new(Profile *p, int slot);
void mission_format(const MissionSlot *ms, char *buf, int cap);
int mission_reward(const Profile *p);
bool mission_add(Profile *p, int kind, int v);
int mission_settle(Profile *p);
const char *prize_text(int k);
void lottery_draw(const Profile *p, int out[2]);
void lottery_give(Profile *p, int k);
#endif
