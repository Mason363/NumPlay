/* Persistence, Market upgrades, and Mission definitions for Zombie Tsunami. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "data.h"
#include "plat.h"
#include "save.h"
#include "../../common/np_saves.h"

static uint8_t *scratch;
void save_scratch(void *mem) { scratch = (uint8_t *)mem; }

static const char *const UPG_NAMES[UPG_COUNT] = {
  "Extra Zombie", "Bonus Time", "Coin Magnet",
  "Tsunami", "Ninja", "GiantZ", "Quarterback",
  "Gold", "Dragon", "U.F.O.", "Balloon",
};

static const char *const UPG_DESCS[UPG_COUNT] = {
  "Start with +1 zombie",
  "+1.5s to all bonuses",
  "Pull nearby coins in",
  "Longer giant wave",
  "Longer ninja cleave",
  "Longer laser rampage",
  "Longer armor smash",
  "More gold on touch",
  "Longer dragon flight",
  "Faster alien cloning",
  "Longer balloon float",
};

static const int UPG_BASE_COST[UPG_COUNT] = {
  300, 250, 250, 200, 200, 250, 200, 300, 250, 250, 200,
};

static const int UPG_ICONS[UPG_COUNT] = {
  SPR_ICON_ZOMBIE, SPR_ICON_BONUS, SPR_ICON_MAGNET,
  SPR_ICON_TSUNAMI, SPR_ICON_NINJA, SPR_ICON_GIANTZ, SPR_ICON_QB,
  SPR_ICON_GOLD, SPR_ICON_DRAGON, SPR_ICON_UFO, SPR_ICON_BALLOON,
};

int upg_price(int id, int cur_lvl) {
  if (id < 0 || id >= UPG_COUNT || cur_lvl >= UPG_MAX_LVL) return 0;
  static const int MULT[UPG_MAX_LVL] = { 1, 2, 4, 7 };
  return UPG_BASE_COST[id] * MULT[cur_lvl];
}

const char *upg_name(int id) { return (id >= 0 && id < UPG_COUNT) ? UPG_NAMES[id] : ""; }
const char *upg_desc(int id) { return (id >= 0 && id < UPG_COUNT) ? UPG_DESCS[id] : ""; }
int upg_icon_spr(int id) { return (id >= 0 && id < UPG_COUNT) ? UPG_ICONS[id] : SPR_ICON_ZOMBIE; }

/* The original's missions (CGameMissionManager::InitMissionData) that this port can count.
   fam: family drawn at random (1..39), a: lowest level for a random draw (-1 never),
   b: level it comes in order (0 never), d..e: target from level 6 to 100, f: target in order. */
enum { MF_ONE = 1, MF_MAX = 2 };
typedef struct {
  uint8_t kind, fam;
  int8_t a;
  uint8_t b, flags;
  uint16_t d, e, f;
  const char *text;
} MissionDef;

static const MissionDef MISSIONS[] = {
  { EV_GAMES, 39, -1, 1, 0, 3, 3, 3, "Complete %d games" },
  { EV_EAT, 1, 1, 1, 0, 10, 200, 10, "Eat %d civilians" },
  { EV_ROOF, 39, -1, 1, MF_ONE, 1, 1, 1, "Jump on a car roof" },
  { EV_FLIP, 5, 1, 1, 0, 2, 30, 2, "Flip %d vehicles" },
  { EV_BONUS, 9, 1, 2, 0, 4, 8, 4, "Collect %d bonus" },
  { EV_HORDE, 11, 1, 2, MF_ONE | MF_MAX, 8, 30, 8, "Gather a horde of %d zombies" },
  { EV_LIGHTS, 3, 5, 2, 0, 10, 50, 10, "Turn %d traffic lights green" },
  { EV_COINS, 4, 1, 2, 0, 200, 600, 200, "Collect %d coins" },
  { EV_BUY, 39, -1, 3, 0, 1, 1, 1, "Buy something in the market" },
  { EV_TICKET, 15, 1, 3, 0, 1, 2, 1, "Win %d lottery scratch card(s)" },
  { EV_SHORT_JUMP, 2, 5, 3, 0, 20, 150, 10, "Make %d short jumps" },
  { EV_QB_BOMB, 22, 5, 3, 0, 5, 8, 5, "Explode %d bombs with the Quarterbacks" },
  { EV_BONUS, 9, 6, 4, MF_ONE, 2, 4, 2, "Collect %d bonuses in one game" },
  { EV_BOMB, 6, 5, 4, 0, 15, 80, 15, "Explode %d bombs without the Quarterbacks" },
  { EV_UPGRADES, 39, -1, 4, MF_MAX, 1, 1, 1, "Own at least %d upgrade(s) in the market" },
  { EV_DRAGON_SEC, 21, 7, 5, 0, 15, 20, 15, "Fly for %d seconds as the Dragon" },
  { EV_PERFECT, 4, -1, 5, 0, 2, 15, 2, "Get %d Perfects by collecting a whole group of coins" },
  { EV_SELL, 15, 1, 7, 0, 1, 2, 1, "Sell %d lottery scratch card(s)" },
  { EV_BALLOON_BRUSH, 25, 1, 7, 0, 10, 16, 10, "Brush the ground %d times with the balloon" },
  { EV_NINJA, 26, 1, 8, 0, 15, 20, 15, "Perform %d double jumps with the Ninja" },
  { EV_GIANTZ, 27, 1, 9, 0, 10, 16, 10, "Destroy %d things with the Giant Zombie's laser" },
  { EV_UFO, 28, 1, 11, 0, 8, 12, 8, "Clone %d zombies with the UFO" },
  { EV_PRIZE, 15, 1, 11, 0, 1, 3, 1, "Win %d prize(s) on a scratch card" },
  { EV_PLAY_GIANTZ, 39, -1, 22, 0, 1, 1, 1, "Upgrade the GiantZ+ skill in the market and play a game" },
  { EV_UPGRADES, 39, -1, 38, MF_MAX, 6, 6, 6, "Own at least %d upgrade(s) in the market" },
  { EV_PLAY_GOLD, 39, -1, 42, 0, 1, 1, 1, "Upgrade the Gold+ skill in the market and play a game" },
  { EV_UPGRADES, 39, -1, 58, MF_MAX, 15, 15, 15, "Own at least %d upgrade(s) in the market" },
  { EV_FLIP_BUS, 5, 1, 0, 0, 1, 6, 1, "Flip over %d bus(es)" },
  { EV_LIGHTS, 3, 1, 0, MF_ONE, 5, 20, 5, "Turn %d traffic lights green in one game" },
  { EV_HELI, 14, 1, 0, 0, 1, 3, 1, "Touch the underside of %d helicopter(s)" },
  { EV_BRAINS, 12, 1, 0, MF_ONE | MF_MAX, 20, 70, 20, "Achieve a score of %d brains" },
  { EV_FLIP_TANK, 5, 1, 0, 0, 1, 3, 1, "Flip over %d tank" },
  { EV_COINS, 4, 1, 0, MF_ONE, 40, 300, 100, "Collect %d coins in one game" },
  { EV_TWO_PRIZES, 15, 1, 0, 0, 1, 1, 1, "Win two prizes with a single lottery ticket" },
  { EV_JUMP, 2, 1, 0, MF_ONE, 20, 100, 50, "Jump %d times in one game" },
  { EV_DRAGON_SIZE, 21, 4, 0, MF_ONE | MF_MAX, 8, 12, 8, "Create a Dragon of %d zombies" },
  { EV_BUS_ROOF, 14, 1, 0, 0, 1, 4, 2, "Jump on %d bus(es) roof(s)" },
  { EV_GIANTZ_JUMP, 27, 1, 0, 0, 15, 20, 15, "Jump %d times with the bonus GiantZ" },
  { EV_TSUNAMI, 30, 5, 0, 0, 15, 20, 15, "Destroy %d things with the Tsunami!" },
  { EV_JUMP, 2, 1, 0, 0, 60, 300, 30, "Jump %d times" },
  { EV_TUNNELS, 16, 1, 0, 0, 3, 12, 4, "Go through %d tunnels" },
  { EV_GOLD_COINS, 29, 18, 0, 0, 10, 60, 1, "Collect %d coins with the Gold bonus" },
  { EV_TSUNAMI_VEH, 30, 1, 0, 0, 5, 10, 15, "Destroy %d vehicles with the Tsunami" },
  { EV_GIANTZ_VEH, 27, 1, 0, 0, 3, 6, 10, "Destroy %d vehicles with the giant zombie laser" },
  { EV_DIE_CAR, 19, 1, 0, 0, 1, 1, 1, "Die from being hit by a moving vehicle" },
  { EV_DIE_HELI, 19, 1, 0, 0, 1, 1, 1, "Die from being hit by a helicopter" },
  { EV_DIE_PUSHED, 19, 1, 0, 0, 1, 1, 1, "Die from being blocked by a wall or a static vehicle and pushed off the screen." },
  { EV_DIE_TUNNEL, 19, 1, 0, 0, 1, 1, 1, "Die in a tunnel" },
  { EV_REACH_TUNNEL, 16, 1, 0, MF_ONE | MF_MAX, 3, 7, 4, "Reach the tunnel with the number %d" },
  { EV_DIE_IN_TUNNEL_N, 19, 1, 0, MF_ONE, 2, 5, 2, "Die in tunnel %d" },
};
#define MISSION_N ((int)(sizeof MISSIONS / sizeof MISSIONS[0]))
_Static_assert(MISSION_N <= 64, "story_done holds 64 missions");

/* Coins for each mission: trophy t takes POTIONS[t] missions, the k-th pays REWARD[k][t]. */
static const uint8_t POTIONS[8] = { 16, 18, 20, 22, 24, 28, 32, 36 };
static const uint16_t REWARD[36][8] = {
  {200,200,200,200,200,200,200,200}, {300,300,250,250,230,220,220,220}, {500,350,300,300,270,240,240,240},
  {600,450,350,330,300,260,260,260}, {700,500,450,370,330,280,280,280}, {800,600,500,430,370,300,300,300},
  {900,700,550,470,400,320,320,320}, {1000,800,600,500,430,340,340,340}, {1100,900,700,550,470,360,360,360},
  {1200,1000,800,600,500,380,380,380}, {1400,1200,900,700,600,400,400,400}, {1500,1400,1000,800,650,450,420,420},
  {1800,1500,1200,900,750,500,440,440}, {2000,1800,1400,1000,800,550,460,460}, {2200,2000,1500,1200,900,600,480,480},
  {4000,2200,1800,1400,1000,650,500,500}, {0,2500,2000,1500,1200,700,550,520}, {0,4000,2200,1800,1400,750,600,540},
  {0,0,2500,2000,1500,800,650,560}, {0,0,4000,2200,1800,900,700,580}, {0,0,0,2500,2000,1000,750,600},
  {0,0,0,4000,2200,1300,800,620}, {0,0,0,0,2500,1600,850,640}, {0,0,0,0,4000,1800,900,660},
  {0,0,0,0,0,2000,1000,680}, {0,0,0,0,0,2200,1200,700}, {0,0,0,0,0,2500,1300,740},
  {0,0,0,0,0,4000,1400,770}, {0,0,0,0,0,0,1500,840}, {0,0,0,0,0,0,1800,900},
  {0,0,0,0,0,0,2000,950}, {0,0,0,0,0,0,4000,1000}, {0,0,0,0,0,0,0,1200},
  {0,0,0,0,0,0,0,1500}, {0,0,0,0,0,0,0,2000}, {0,0,0,0,0,0,0,4000},
};

int mission_count(void) { return MISSION_N; }
int mission_kind(int idx) { return (idx >= 0 && idx < MISSION_N) ? MISSIONS[idx].kind : EV_COUNT; }
bool mission_one_game(int idx) { return idx >= 0 && idx < MISSION_N && (MISSIONS[idx].flags & MF_ONE); }
bool mission_is_max(int idx) { return idx >= 0 && idx < MISSION_N && (MISSIONS[idx].flags & MF_MAX); }

int mission_reward(const Profile *p) {
  int k = p->level > 0 ? p->level - 1 : 0, t = 0;
  while (t < 7 && k >= POTIONS[t]) k -= POTIONS[t++];
  if (t == 7) k %= POTIONS[7];
  return REWARD[k][t];
}

/* minstd, the engine the original draws missions with */
static uint32_t mrng = 1;
static int mrand(int lo, int hi) {
  mrng = (uint32_t)(((uint64_t)mrng * 48271u) % 2147483647u);
  return lo + (int)(mrng % (uint32_t)(hi - lo + 1));
}

static bool story_done(const Profile *p, int i) { return (p->story_done[i >> 5] >> (i & 31)) & 1u; }

static bool mission_active(const Profile *p, int idx, int skip_slot) {
  for (int s = 0; s < MISSION_SLOTS; s++)
    if (s != skip_slot && p->missions[s].idx == idx) return true;
  return false;
}

static bool one_game_active(const Profile *p, int skip_slot) {
  for (int s = 0; s < MISSION_SLOTS; s++)
    if (s != skip_slot && p->missions[s].idx < MISSION_N && (MISSIONS[p->missions[s].idx].flags & MF_ONE)) return true;
  return false;
}

static int pick_mission(const Profile *p, int slot, bool *story) {
  int level = p->level ? p->level : 1;
  /* In order first: the lowest level not done yet */
  int best = -1;
  for (int i = 0; i < MISSION_N; i++) {
    const MissionDef *m = &MISSIONS[i];
    if (!m->b || m->b > level || story_done(p, i) || mission_active(p, i, slot)) continue;
    if (best < 0 || m->b < MISSIONS[best].b) best = i;
  }
  if (best >= 0) { *story = true; return best; }
  *story = false;
  bool one = one_game_active(p, slot);
  for (int tries = 0; tries < 100; tries++) {
    int fam = mrand(1, 39), n = 0, pickv[16];
    for (int i = 0; i < MISSION_N && n < 16; i++) {
      const MissionDef *m = &MISSIONS[i];
      if (m->fam != fam || m->a < 1 || m->a > level || mission_active(p, i, slot)) continue;
      if (one && (m->flags & MF_ONE)) continue;
      pickv[n++] = i;
    }
    if (n) return pickv[mrand(0, n - 1)];
  }
  return 1; /* Eat civilians, as the original falls back to */
}

void mission_new(Profile *p, int slot) {
  mrng ^= (uint32_t)p->total_runs * 2654435761u + p->level * 40503u + (uint32_t)slot;
  if (mrng % 2147483647u == 0) mrng = 1;
  bool story;
  int idx = pick_mission(p, slot, &story);
  const MissionDef *m = &MISSIONS[idx];
  int t;
  if (story) {
    t = m->f;
  } else {
    int l = p->level < 6 ? 6 : p->level > 100 ? 100 : p->level;
    t = m->d + (m->e - m->d) * (l - 6) / 94;
  }
  MissionSlot *ms = &p->missions[slot];
  ms->idx = (uint8_t)idx;
  ms->done = 0;
  ms->prog = 0;
  ms->target = (uint16_t)(t < 1 ? 1 : t);
}

void mission_format(const MissionSlot *ms, char *buf, int cap) {
  int i = ms->idx < MISSION_N ? ms->idx : 0;
  snprintf(buf, cap, MISSIONS[i].text, ms->target);
}

bool mission_add(Profile *p, int kind, int v) {
  bool fin = false;
  for (int s = 0; s < MISSION_SLOTS; s++) {
    MissionSlot *ms = &p->missions[s];
    if (ms->done || ms->idx >= MISSION_N || MISSIONS[ms->idx].kind != kind) continue;
    int val = (MISSIONS[ms->idx].flags & MF_MAX) ? (v > ms->prog ? v : ms->prog) : ms->prog + v;
    if (kind == EV_DIE_IN_TUNNEL_N) val = (v == ms->target) ? v : 0;
    if (val >= ms->target) {
      ms->prog = ms->target;
      ms->done = 1;
      fin = true;
    } else {
      ms->prog = (uint16_t)val;
    }
  }
  return fin;
}

int mission_settle(Profile *p) {
  int paid = 0;
  for (int s = 0; s < MISSION_SLOTS; s++) {
    MissionSlot *ms = &p->missions[s];
    if (!ms->done) continue;
    int r = mission_reward(p);
    p->coins += (uint32_t)r;
    paid += r;
    if (p->level < 65535) p->level++;
    if (ms->idx < MISSION_N && MISSIONS[ms->idx].b) p->story_done[ms->idx >> 5] |= 1u << (ms->idx & 31);
    mission_new(p, s);
  }
  return paid;
}

/* Scratch cards (CGameLottery): weights out of 100, two zones a card. */
static const char *const PRIZE_TEXT[PRIZE_COUNT] = {
  "New ticket!", "Bonus +10 seconds!", "Coin bombs!", "Coin cars!", "Pack of civilians!", "Last chance!",
  "x2 zombies!", "Double coins!", "100 coins!", "200 coins!", "1500 coins!", "New background!", "Try again!",
};
static const uint8_t PRIZE_WEIGHT[PRIZE_COUNT] = { 4, 5, 6, 6, 7, 3, 6, 14, 21, 21, 7, 0, 0 };

const char *prize_text(int k) { return (k >= 0 && k < PRIZE_COUNT) ? PRIZE_TEXT[k] : ""; }

static int prize_one(const Profile *p) {
  for (;;) {
    int r = mrand(0, 9999), k = 0, acc = 0;
    for (; k < PRIZE_COUNT; k++) {
      acc += PRIZE_WEIGHT[k] * 100;
      if (r < acc) break;
    }
    if (k >= PRIZE_NEW_BG) k = PRIZE_TRY_AGAIN;
    if (k == PRIZE_DOUBLE_COINS && p->coin_doubler) continue;
    return k;
  }
}

void lottery_draw(const Profile *p, int out[2]) {
  mrng ^= p->coins * 2246822519u + p->total_runs;
  if (mrng % 2147483647u == 0) mrng = 1;
  int r = mrand(1, 8);
  if (r >= 2 && r <= 5) {
    int k = prize_one(p);
    int side = mrand(0, 1);
    out[side] = k;
    out[side ^ 1] = PRIZE_TRY_AGAIN;
  } else if (r >= 6) {
    out[0] = prize_one(p);
    do out[1] = prize_one(p);
    while (out[1] == out[0] && !(out[1] >= PRIZE_100 && out[1] <= PRIZE_1500));
  } else {
    out[0] = out[1] = PRIZE_TRY_AGAIN;
  }
}

void lottery_give(Profile *p, int k) {
  static const uint8_t ITEM_OF[PRIZE_COUNT] = { 255, ITEM_BONUS10, ITEM_COINBOMB, ITEM_COINCAR, ITEM_CIVS, ITEM_LAST, ITEM_X2 };
  if (k == PRIZE_NEW_TICKET) { if (p->tickets < 255) p->tickets++; }
  else if (k >= PRIZE_BONUS10 && k <= PRIZE_X2) { if (p->items[ITEM_OF[k]] < 255) p->items[ITEM_OF[k]]++; }
  else if (k == PRIZE_DOUBLE_COINS) p->coin_doubler = 1;
  else if (k == PRIZE_100) p->coins += 100;
  else if (k == PRIZE_200) p->coins += 200;
  else if (k == PRIZE_1500) p->coins += 1500;
}

void save_fresh(Profile *p) {
  memset(p, 0, sizeof *p);
  p->coins = 100;
  p->level = 1;
  for (int s = 0; s < MISSION_SLOTS; s++) p->missions[s].idx = 255;
  for (int s = 0; s < MISSION_SLOTS; s++) mission_new(p, s);
}

uint32_t save_sum(const void *data, uint32_t n) {
  const uint8_t *b = (const uint8_t *)data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
  return h;
}

bool save_ok(const SaveFile *sf) {
  if (sf->magic != ZT_MAGIC || sf->version != ZT_VERSION || sf->size != sizeof *sf) return false;
  if (sf->sum != save_sum(sf, offsetof(SaveFile, sum))) return false;
  if (sf->p.brains_tank >= 100 || sf->p.level == 0) return false;
  for (int i = 0; i < UPG_COUNT; i++) {
    if (sf->p.upg[i] > UPG_MAX_LVL) return false;
  }
  for (int i = 0; i < MISSION_SLOTS; i++) {
    if (sf->p.missions[i].idx >= MISSION_N || sf->p.missions[i].target == 0) return false;
  }
  return true;
}

static bool file_ok(const void *data, uint32_t n) {
  return n == sizeof(SaveFile) && save_ok((const SaveFile *)data);
}

_Static_assert(sizeof(SaveFile) <= SAVE_SCRATCH, "scratch fits SaveFile");

bool save_load(Profile *p) {
  SaveFile *sf = (SaveFile *)scratch;
  if (np_save_load(ZT_COPY_NAME, ZT_SAVE_NAME, sf, sizeof *sf, file_ok) < 0) {
    save_fresh(p);
    return false;
  }
  *p = sf->p;
  return true;
}

bool save_write(const Profile *p) {
  SaveFile *sf = (SaveFile *)scratch;
  memset(sf, 0, sizeof *sf);
  sf->magic = ZT_MAGIC;
  sf->version = ZT_VERSION;
  sf->size = sizeof *sf;
  sf->p = *p;
  sf->sum = save_sum(sf, offsetof(SaveFile, sum));
  return np_save_write(ZT_COPY_NAME, ZT_SAVE_NAME, sf, sizeof *sf);
}
