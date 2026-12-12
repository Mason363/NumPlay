/* Saves: the run in progress (isaacrun.sav, kept on Home and at each new
 * floor, gone when the run ends) and the progress over all runs (isaac.sav),
 * each a line of the Python script isaac_saves.py (games/common/np_saves.h:
 * installing apps from the NumWorks website keeps only scripts). */
#include <string.h>
#include "game.h"
#include "../../common/np_saves.h"

#define RUN_NAME "isaacrun.sav"
#define PROGRESS_NAME "isaac.sav"
#define COPY_NAME "isaac_saves.py"
#define RUN_MAGIC 0x31525349u        /* "ISR1" */
#define PROGRESS_MAGIC 0x31505349u   /* "ISP1" */

extern uint8_t item_taken[ITEM_MAX];

/* ---------------------------------------------------------------- the run */
static uint8_t buf[6144];
static uint32_t at;
static bool over;
static void put(const void *p, uint32_t n) {
  if (at + n > sizeof buf) {
    over = true;
    return;
  }
  memcpy(buf + at, p, n), at += n;
}
static void put8(int v) {
  uint8_t b = (uint8_t)v;
  put(&b, 1);
}
static const uint8_t *src;
static uint32_t src_len, rp;
static bool bad;
static void get(void *p, uint32_t n) {
  if (rp + n > src_len) {
    bad = true;
    memset(p, 0, n);
    return;
  }
  memcpy(p, src + rp, n), rp += n;
}
static int get8(void) {
  uint8_t b;
  get(&b, 1);
  return b;
}

bool save_run(void) {
  if (g_mode != MODE_PLAY && g_mode != MODE_PAUSE && g_mode != MODE_MAP && g_mode != MODE_STAGE && g_mode != MODE_CONFIRM) return false;
  if (pl.dead) return false;
  room_save_things();
  at = 0, over = false;
  uint32_t magic = RUN_MAGIC, size = sizeof(Player);
  put(&magic, 4), put(&size, 4);
  put(&g_run_seed, 4), put(&g_rng, 4), put(&g_frame, 4);
  put(&pl, sizeof pl);
  /* the items already seen this run, as bits */
  for (int i = 0; i < ITEM_MAX; i += 8) {
    int b = 0;
    for (int k = 0; k < 8 && i + k < ITEM_MAX; k++) b |= (item_taken[i + k] ? 1 : 0) << k;
    put8(b);
  }
  /* the floor, then each room: its grid in runs of (cell, state) */
  put8(fl.stage), put8(fl.alt), put8(fl.curse), put8(fl.nrooms), put(fl.map, sizeof fl.map);
  put8(fl.cur), put8(fl.start), put8(fl.boss_room), put8(fl.devil_room), put8(fl.boss);
  put8(fl.devil_open | fl.devil_angel << 1 | fl.boss_beaten << 2 | fl.trapdoor << 3 | (fl.devil_side & 3) << 4
       | fl.golden_key << 6 | fl.golden_bomb << 7);
  put(&fl.seed, 4);
  for (int i = 0; i < fl.nrooms; i++) {
    Room *r = &fl.rooms[i];
    put(r, 6);    /* kind, template, group, state, map cell (the fields before the grid; those after it below) */
    put8(r->nsaved), put8(r->boss), put8(r->variant), put8(r->doors_open);
    int n = 0;
    while (n < ROWS * COLS) {
      int c = r->grid[n / COLS][n % COLS], h = r->gridhp[n / COLS][n % COLS], len = 1;
      while (n + len < ROWS * COLS && len < 255 && r->grid[(n + len) / COLS][(n + len) % COLS] == c
             && r->gridhp[(n + len) / COLS][(n + len) % COLS] == h)
        len++;
      put8(len), put8(c), put8(h);
      n += len;
    }
    put(r->saved, sizeof(Saved) * r->nsaved);
  }
  if (over) return false;
  return np_save_write(COPY_NAME, RUN_NAME, buf, at);
}

static bool run_ok(const void *d, uint32_t n) {   /* (its head: the rest is checked as it is read) */
  uint32_t magic, size;
  memcpy(&magic, d, 4), memcpy(&size, (const uint8_t *)d + 4, 4);
  return n >= 16 && magic == RUN_MAGIC && size == sizeof(Player);
}

bool load_run(void) {
  int32_t len = np_save_load(COPY_NAME, RUN_NAME, buf, sizeof buf, run_ok);
  if (len < 0) return false;
  src = buf, src_len = (uint32_t)len, rp = 0, bad = false;
  uint32_t magic, size;
  get(&magic, 4), get(&size, 4);
  if (magic != RUN_MAGIC || size != sizeof(Player)) return false;
  get(&g_run_seed, 4), get(&g_rng, 4), get(&g_frame, 4);
  get(&pl, sizeof pl);
  for (int i = 0; i < ITEM_MAX; i += 8) {
    int b = get8();
    for (int k = 0; k < 8 && i + k < ITEM_MAX; k++) item_taken[i + k] = (uint8_t)((b >> k) & 1);
  }
  memset(&fl, 0, sizeof fl);
  fl.stage = (uint8_t)get8(), fl.alt = (uint8_t)get8(), fl.curse = (uint8_t)get8(), fl.nrooms = (uint8_t)get8();
  get(fl.map, sizeof fl.map);
  fl.cur = (int8_t)get8(), fl.start = (int8_t)get8(), fl.boss_room = (int8_t)get8(), fl.devil_room = (int8_t)get8();
  fl.boss = (uint8_t)get8();
  int b = get8();
  fl.devil_open = b & 1, fl.devil_angel = (b >> 1) & 1, fl.boss_beaten = (b >> 2) & 1, fl.trapdoor = (b >> 3) & 1;
  fl.devil_side = (int8_t)((b >> 4) & 3);
  fl.golden_key = (b >> 6) & 1, fl.golden_bomb = (b >> 7) & 1;
  get(&fl.seed, 4);
  if (fl.nrooms > MAX_ROOMS) return false;
  for (int i = 0; i < fl.nrooms && !bad; i++) {
    Room *r = &fl.rooms[i];
    get(r, 6);
    r->nsaved = (uint8_t)get8(), r->boss = (uint8_t)get8(), r->variant = (uint8_t)get8(), r->doors_open = (uint8_t)get8();
    int n = 0;
    while (n < ROWS * COLS && !bad) {
      int l = get8(), c = get8(), h = get8();
      if (!l) bad = true;
      for (int k = 0; k < l && n < ROWS * COLS; k++, n++) r->grid[n / COLS][n % COLS] = (uint8_t)c, r->gridhp[n / COLS][n % COLS] = (uint8_t)h;
    }
    if (r->nsaved > ROOM_SAVED) bad = true;
    else get(r->saved, sizeof(Saved) * r->nsaved);
  }
  if (bad || fl.cur < 0 || fl.cur >= fl.nrooms) return false;
  return true;
}

bool run_saved(void) {
  uint32_t head[2];
  int32_t n = np_save_read(COPY_NAME, RUN_NAME, head, sizeof head);
  return n >= 16 && head[0] == RUN_MAGIC && head[1] == sizeof(Player);
}

void save_remove_run(void) { np_save_remove(COPY_NAME, RUN_NAME); }

/* ---------------------------------------------------------------- progress over every run */
typedef struct {
  uint32_t magic;
  uint16_t runs, deaths;
  uint8_t wins, best_stage, pad[2];
} Progress;

void save_progress(void) {
  Progress p = {PROGRESS_MAGIC, g_runs, g_deaths, g_wins, g_best_stage, {g_swap, g_last_char}};
  np_save_write(COPY_NAME, PROGRESS_NAME, &p, sizeof p);
}

static bool progress_ok(const void *d, uint32_t n) {
  const Progress *p = d;
  return n == sizeof *p && p->magic == PROGRESS_MAGIC;
}

void load_progress(void) {
  Progress p;
  if (np_save_load(COPY_NAME, PROGRESS_NAME, &p, sizeof p, progress_ok) < 0) return;
  g_runs = p.runs, g_deaths = p.deaths, g_wins = p.wins, g_best_stage = p.best_stage, g_swap = p.pad[0] & 1;
  g_last_char = p.pad[1] < CH_COUNT ? p.pad[1] : 0;
}
