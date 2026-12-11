/* Checks the world Subway Surfers makes and how it is seen, on a computer (make test):
 *
 * - every stretch has a way through, at the slowest, a middle and the fastest speed: every way the runner can go
 *   (each move a 15th of a second apart: nothing, left, right, jump, roll, with the game's own moves and
 *   collisions), some never crash or stumble;
 * - no key is on a power-up, or near one;
 * - the jetpack's coins stop where it comes down, whatever its upgrades;
 * - the camera keeps its height under the elevated line, in stations and tunnels, running and flying.
 *
 * Usage: rules [--seeds N] [--metres M]   (prints what fails; exits 1 if anything does) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/app.h"
#include "../src/game.h"
#include "../src/plat.h"
#include "../src/r3d.h"

extern uint32_t host_keys, host_time, host_seed;
void host_save_dir(const char *d);
extern float cam_y;
static int failures;

static void fail(const char *what, int seed, float z) {
  printf("FAIL  %s (seed %d, at %.0f m)\n", what, seed, z);
  for (int i = 0; i < nobs; i++)
    if (obs[i].z1 > z - 15 && obs[i].z0 < z + 25)
      printf("        obstacle type %d lane %d z %.1f..%.1f\n", obs[i].type, obs[i].lane, obs[i].z0, obs[i].z1);
  failures++;
}

/* ---------------------------------------------------------------- a way through */
#define MAXSTATES 3000
static Runner now[MAXSTATES], next[MAXSTATES];
static uint32_t keys_of[8192];
static int stamp[8192];
static int nnow, nnext;
static double total_states, total_frames;

/* the states alike enough to be one */
static uint32_t state_key(const Runner *r) {
  int x = (int)((r->x + 4) * 8), y = (int)(r->y * 8), vy = (int)((r->vy + 30) * 0.5f), roll = (int)(r->roll * 15 + 1);
  return (uint32_t)r->lane | (uint32_t)x << 2 | (uint32_t)y << 9 | (uint32_t)vy << 16 | (uint32_t)roll << 22 |
         (uint32_t)(r->state == ST_AIR) << 28;
}

static bool way_through(int seed, float speed, float metres) {
  world_reset((uint32_t)seed * 7919u + 1);
  memset(&pl, 0, sizeof pl);
  pl.lane = pl.from_lane = 1;
  pl.speed = speed;
  pl.fall = 1;
  nnow = 1;
  now[0] = pl;
  memset(stamp, 0, sizeof stamp);
  bool clipped = false;
  for (int f = 0; now[0].z < metres; f++) {
    float z = now[0].z;
    world_update(z, speed);
    /* (no train coming runs into anything in sight) */
    for (int i = 0; i < nobs && !clipped; i++)
      for (int j = 0; j < nobs && obs[i].type == O_MOVING && obs[i].z0 > z && obs[i].z0 < z + 150 && !clipped; j++)
        if (j != i && obs[j].lane == obs[i].lane && obs[j].z0 < obs[i].z1 && obs[j].z1 > obs[i].z0)
          fail("a train coming runs into something", seed, obs[i].z0), clipped = true;
    nnext = 0;
    bool decide = f % 4 == 0;
    static const uint32_t moves[5] = {0, K_LEFT, K_RIGHT, K_UP, K_DOWN};
    for (int i = 0; i < nnow; i++)
      for (int m = 0; m < (decide ? 5 : 1); m++) {
        pl = now[i];
        float prev_x = pl.x;
        runner_move(moves[m], speed);
        runner_collide(prev_x);
        if (pl.dead || pl.stumble > 0) continue;
        /* (one of each: a table of the keys seen this step) */
        uint32_t k = state_key(&pl), h = (k * 2654435761u) >> 19;
        while (stamp[h] == f + 1 && keys_of[h] != k) h = (h + 1) & 8191;
        if (stamp[h] == f + 1 || nnext >= MAXSTATES) continue;
        stamp[h] = f + 1, keys_of[h] = k;
        next[nnext++] = pl;
      }
    if (!nnext) {
      char what[64];
      snprintf(what, sizeof what, "no way through at %.1f m/s", speed);
      fail(what, seed, z);
      return false;
    }
    memcpy(now, next, sizeof(Runner) * (size_t)nnext);
    nnow = nnext;
    total_states += nnow, total_frames++;
  }
  return true;
}

/* ---------------------------------------------------------------- keys and power-ups apart */
static void pickups_apart(int seed, float metres) {
  world_reset((uint32_t)seed * 7919u + 1);
  static Item seen[4096];
  int nseen = 0;
  for (float z = 0; z < metres; z += 0.5f) {
    world_update(z, SPEED_MIN + (SPEED_MAX - SPEED_MIN) * z / metres);
    for (int i = 0; i < nitems; i++) {
      const Item *it = &items[i];
      if (it->kind == I_COIN) continue;
      bool known = false;
      for (int j = 0; j < nseen && !known; j++) known = seen[j].z == it->z && seen[j].x == it->x && seen[j].kind == it->kind;
      if (known || nseen >= 4096) continue;
      for (int j = 0; j < nseen; j++) {
        float dz = seen[j].z - it->z;
        if ((seen[j].kind == I_KEY) != (it->kind == I_KEY) && dz < 8 && dz > -8) fail("a key next to a power-up", seed, it->z);
      }
      seen[nseen++] = *it;
    }
  }
  int keys = 0, powers = 0;
  for (int j = 0; j < nseen; j++) seen[j].kind == I_KEY ? keys++ : powers++;
  if (!keys || powers < 3) fail("too few keys or power-ups", seed, metres);
}

/* ---------------------------------------------------------------- in a run, as played */
static uint32_t prev;
static void step(uint32_t k) {
  host_keys = k;
  if (pl.safe < 0.1f) pl.safe = 0.1f;   /* (nothing hurts: these runs are about other things) */
  app_step(k, k & ~prev);
  prev = k;
  host_time += 16;
}

static void start(int seed) {
  host_seed = (uint32_t)seed;
  app_init();
  pg.help_seen = 1;
  for (int f = 0; f < 200 && !(pl.speed > 0 && pl.z > 1); f++) step(f % 40 == 20 ? K_OK : 0);
}

static void give_jetpack(void) {
  pl.power[PW_JETPACK] = power_time(PW_JETPACK);
  if (pl.fly <= 0) pl.sky = pl.z + 12;
  pl.fly = FLY_Y;
}

/* a coin of a flight (at its height) */
static bool sky_coin(const Item *it) {
  float d = it->y - (FLY_Y + 6 * U);
  return it->kind == I_COIN && d < 0.001f && d > -0.001f;
}

/* no coin of the flight is left ahead once it is over */
static void jetpack_coins(int seed) {
  for (int level = 0; level <= MAXUPG; level += 3) {
    start(seed);
    pg.upg[PW_JETPACK] = (uint8_t)level;
    for (int f = 0; f < 300; f++) step(0);
    give_jetpack();
    float t = power_time(PW_JETPACK), flown = 0;
    int during = 0;
    while (pl.fly > 0 && flown < t + 2) {
      step(0);
      flown += DT;
      for (int i = 0; i < nitems; i++) during += sky_coin(&items[i]) && items[i].z > pl.z;
    }
    if (flown < t - 0.1f || flown > t + 0.1f) fail("the jetpack's time", seed, pl.z);
    if (!during) fail("no coins in the air", seed, pl.z);
    for (int i = 0; i < nitems; i++)
      if (sky_coin(&items[i]) && items[i].z > pl.z - 1) {
        fail("a jetpack coin after the jetpack", seed, items[i].z);
        break;
      }
  }
}

/* the camera as high under a roof as in the open, running on the ground and flying */
static void camera_height(int seed) {
  start(seed);
  int covered = 0, flying = 0;
  float open = -1;
  for (int f = 0; f < 14000 && !pl.dead; f++) {
    /* (now and then a jetpack) */
    if (f % 3000 == 1500) give_jetpack();
    step(0);
    bool under = world_covered(pl.z) || world_tunnel(pl.z) || world_covered(pl.z - 4) || world_tunnel(pl.z - 4);
    static int settled;
    settled = pl.y == 0 && pl.ground == 0 && pl.fly <= 0 ? settled + 1 : 0;
    if (settled > 90) {
      if (open < 0) open = cam_y;
      if (cam_y < open - 0.03f) {
        fail("the camera lower running under a roof", seed, pl.z);
        return;
      }
      covered += under;
    }
    static int high;
    high = pl.fly > 0 && pl.y > FLY_Y - 0.01f ? high + 1 : 0;
    if (high > 120 && under) {
      static float fly_cam = -1;
      if (fly_cam < 0) fly_cam = cam_y;
      if (cam_y < fly_cam - 0.03f || cam_y < pl.y + 2.5f) {
        fail("the camera lower flying under a roof", seed, pl.z);
        return;
      }
      flying++;
    }
  }
  if (!covered) fail("no roof run under", seed, pl.z);
  (void)flying;
}

int main(int argc, char **argv) {
  int seeds = 6;
  float metres = 2500;
  for (int i = 1; i + 1 < argc; i += 2) {
    if (!strcmp(argv[i], "--seeds")) seeds = atoi(argv[i + 1]);
    else if (!strcmp(argv[i], "--metres")) metres = (float)atof(argv[i + 1]);
  }
  static uint16_t band[SCREEN_W * BAND_H];
  r_set_band_memory(band);
  static uint64_t work[200000 / 8];
  if (r_work_size() > sizeof work) abort();
  r_init(work);
  host_save_dir("build/rules-saves");
  static const float speeds[3] = {SPEED_MIN, (SPEED_MIN + SPEED_MAX) / 2, SPEED_MAX};
  for (int seed = 1; seed <= seeds; seed++) {
    for (int s = 0; s < 3; s++) way_through(seed, speeds[s], metres);
    pickups_apart(seed, metres * 2);
  }
  printf("%s  a way through everywhere (%.0f ways at a time); keys away from power-ups\n", failures ? "FAIL" : "ok  ",
         total_states / total_frames);
  int before = failures;
  for (int seed = 1; seed <= 2; seed++) jetpack_coins(seed);
  printf("%s  the jetpack's coins stop with it\n", failures > before ? "FAIL" : "ok  ");
  before = failures;
  for (int seed = 1; seed <= 3; seed++) camera_height(seed);
  printf("%s  the camera keeps its height under roofs\n", failures > before ? "FAIL" : "ok  ");
  return failures ? 1 : 0;
}
