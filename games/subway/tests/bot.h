/* Subway Surfers: the bot of tests/play.c (and of a timing build, make bench): it tries its moves ahead with the
 * game's own (a second and a half ahead, a move every tenth of a second) and takes one that does not crash or
 * stumble, going for the coins when it can. */
#include <string.h>
#include "../src/game.h"
#include "../src/plat.h"

#define BOT_STEP 6     /* frames between its moves */
#define BOT_DEPTH 15   /* moves ahead */
static const uint32_t bot_keys[5] = {0, K_LEFT, K_RIGHT, K_UP, K_DOWN};
static Obstacle bot_obs[MAXOBS];   /* the world as it is (the trains coming move in the tries) */
static uint32_t bot_dead[1024];    /* where it tried and found no way on (this move) */
static int bot_tries;

/* the trains coming, when the runner is at z (as world_update moves them) */
static void bot_trains(float z) {
  for (int i = 0; i < nobs; i++)
    if (bot_obs[i].type == O_MOVING) {
      float f = bot_obs[i].meet + bot_obs[i].v * (bot_obs[i].meet - z);
      if (f > bot_obs[i].z0) f = bot_obs[i].z0;
      obs[i].z0 = f, obs[i].z1 = f + bot_obs[i].z1 - bot_obs[i].z0;
    }
}

static uint32_t bot_key(int depth) {
  uint32_t k = (uint32_t)depth | (uint32_t)pl.lane << 4 | (uint32_t)((pl.x + 4) * 10) << 6 | (uint32_t)(pl.y * 10) << 13 |
               (uint32_t)((pl.vy + 40) * 2) << 19 | (uint32_t)(pl.roll * 20 + 1) << 26 | (uint32_t)(pl.state == ST_AIR) << 31;
  return k ? k : 1;
}

/* from pl: a way on for depth moves? */
static bool bot_on(int depth, uint32_t first) {
  if (depth == 0) return true;
  if (++bot_tries > 3000) return false;
  /* (a place it tried already: none at the first move, which each try starts from) */
  uint32_t k = bot_key(depth), h = (k * 2654435761u) >> 22;
  for (int p = 0; p < 8 && bot_dead[h] && bot_dead[h] != k; p++) h = (h + 1) & 1023;
  if (depth < BOT_DEPTH && bot_dead[h] == k) return false;
  Runner here = pl;
  for (int a = 0; a < 5; a++) {
    uint32_t key = depth == BOT_DEPTH ? first : bot_keys[a];
    if (depth == BOT_DEPTH && a) break;
    pl = here;
    bool ok = true;
    for (int f = 0; f < BOT_STEP && ok; f++) {
      float px = pl.x;
      pl.ev = 0;
      runner_move(f == 0 ? key : 0, pl.speed);
      bot_trains(pl.z);
      runner_collide(px);
      ok = !pl.dead && !(pl.ev & EV_STUMBLE);
    }
    if (ok && bot_on(depth - 1, 0)) return true;
  }
  if (!bot_dead[h]) bot_dead[h] = k;
  return false;
}

/* the coins ahead in each lane, near the ground */
static void bot_coins(int n[3]) {
  n[0] = n[1] = n[2] = 0;
  for (int i = 0; i < nitems; i++) {
    const Item *it = &items[i];
    if (it->kind != I_COIN || it->z < pl.z + 2 || it->z > pl.z + pl.speed * 1.2f) continue;
    if (pl.fly <= 0 && (it->y > pl.y + 2.2f || it->y < pl.y - 1)) continue;
    for (int l = 0; l < 3; l++)
      if (it->x > LANE_X(l) - 0.8f && it->x < LANE_X(l) + 0.8f) n[l]++;
  }
}

static uint32_t bot(void) {
  static int wait;
  if (pl.dead || wait-- > 0) return 0;
  wait = BOT_STEP - 1;
  int coins[3];
  bot_coins(coins);
  int want = pl.lane;
  for (int l = 0; l < 3; l++)
    if (coins[l] > coins[want] + 1 || (coins[l] > coins[want] && (l - pl.lane) * (l - pl.lane) == 1)) want = l;
  uint32_t toward = want < pl.lane ? K_LEFT : want > pl.lane ? K_RIGHT : 0;
  if (pl.fly > 0) return toward;   /* (up there nothing is in the way) */
  /* try: towards the coins, nothing, then the others */
  uint32_t order[6] = {toward, 0, K_LEFT, K_RIGHT, K_UP, K_DOWN};
  Runner was = pl;
  Run run_was = run;
  memcpy(bot_obs, obs, sizeof(Obstacle) * (size_t)nobs);
  pl.safe = 0, pl.hover = 0, pl.stumble = 0;
  Runner start = pl;
  uint32_t pick = 0;
  memset(bot_dead, 0, sizeof bot_dead);
  bot_tries = 0;
  for (int i = 0; i < 6; i++) {
    if (i > 0 && order[i] == order[0]) continue;
    pl = start;
    if (bot_on(BOT_DEPTH, order[i])) {
      pick = order[i];
      break;
    }
  }
  memcpy(obs, bot_obs, sizeof(Obstacle) * (size_t)nobs);
  pl = was;
  run = run_was;
  return pick;
}
