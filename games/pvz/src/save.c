/* Saves (save.h): each a line of pvz_saves.py (games/common/np_saves.h). */
#include <stddef.h>
#include <string.h>
#include "game.h"
#include "gfx.h"
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

#define SAVE_NAME "pvz.sav"
#define LEVEL_NAME "pvzlevel.sav"
#define COPY_NAME "pvz_saves.py"
#define MAGIC 0x315A5650u   /* "PVZ1" */
#define LEVEL_MAGIC 0x4C5A5650u   /* "PVZL" */

Progress progress;

/* ---------------------------------------------------------------- the progress */

static bool progress_ok(const void *d, uint32_t n) {
  uint32_t m;
  memcpy(&m, d, 4);
  return n == 4 + sizeof progress && m == MAGIC;
}

void progress_load(void) {
  uint8_t buf[4 + sizeof progress];
  memset(&progress, 0, sizeof progress);
  progress.level = 1, progress.slots = 6;
  if (np_save_load(COPY_NAME, SAVE_NAME, buf, sizeof buf, progress_ok) >= 0) memcpy(&progress, buf + 4, sizeof progress);
  if (progress.level < 1 || progress.level > N_LEVELS) progress.level = 1;
  if (progress.slots < 6 || progress.slots > 10) progress.slots = 6;
  if (progress.nlast > 10) progress.nlast = 0;
}

bool progress_save(void) {
  uint8_t buf[4 + sizeof progress];
  uint32_t m = MAGIC;
  memcpy(buf, &m, 4);
  memcpy(buf + 4, &progress, sizeof progress);
  return np_save_write(COPY_NAME, SAVE_NAME, buf, sizeof buf);
}

bool plant_unlocked(int kind) {
  if (progress.finished || kind == P_PEASHOOTER) return true;
  for (int l = 1; l < progress.level && l <= N_LEVELS; l++)
    if (level_defs[l - 1].reward == kind) return true;
  return false;
}
int level_world(int level) { return (level - 1) / 10 + 1; }
int level_stage(int level) { return (level - 1) % 10 + 1; }

/* ---------------------------------------------------------------- the level in progress */

/* the board before its arrays, then each array as long as it is: what is in flight (shots, effects) is left. It is
 * put together in gfx_bg, the background, unpacked again when next shown (screens.c) */
#define HEAD offsetof(Board, nplants)
_Static_assert(8 + HEAD + 7 * 4 + MAX_PLANTS * sizeof(Plant) + MAX_ZOMBIES * sizeof(Zombie) + MAX_SUNS * sizeof(Sun) +
                   MAX_COINS * sizeof(Coin) + MAX_ROLLERS * sizeof(Roller) + sizeof boss <= sizeof gfx_bg,
               "a level fits in gfx_bg");
bool board_save(void) {
  uint32_t n = 8 + HEAD + 7 * 4 + B.nplants * sizeof(Plant) + B.nzombies * sizeof(Zombie) + B.nsuns * sizeof(Sun) +
               B.ncoins * sizeof(Coin) + B.nrollers * sizeof(Roller) + (B.has_boss ? sizeof boss : 0);
  uint8_t *o = gfx_bg, *p = o;
  uint32_t m = LEVEL_MAGIC;
  memcpy(p, &m, 4), p += 4;
  memcpy(p, &n, 4), p += 4;
  memcpy(p, &B, HEAD), p += HEAD;
  int32_t counts[7] = {B.nplants, B.nzombies, 0, B.nsuns, B.ncoins, 0, B.nrollers};
  memcpy(p, counts, sizeof counts), p += sizeof counts;
  memcpy(p, B.plants, B.nplants * sizeof(Plant)), p += B.nplants * sizeof(Plant);
  memcpy(p, B.zombies, B.nzombies * sizeof(Zombie)), p += B.nzombies * sizeof(Zombie);
  memcpy(p, B.suns, B.nsuns * sizeof(Sun)), p += B.nsuns * sizeof(Sun);
  memcpy(p, B.coins, B.ncoins * sizeof(Coin)), p += B.ncoins * sizeof(Coin);
  memcpy(p, B.rollers, B.nrollers * sizeof(Roller)), p += B.nrollers * sizeof(Roller);
  if (B.has_boss) memcpy(p, &boss, sizeof boss), p += sizeof boss;
  if (np_save_write(COPY_NAME, LEVEL_NAME, o, n)) return true;
  board_forget();   /* (no room: not an older level instead) */
  return false;
}

bool board_saved(void) {
  uint32_t m[2];
  return np_save_read(COPY_NAME, LEVEL_NAME, m, sizeof m) >= (int32_t)(8 + HEAD) && m[0] == LEVEL_MAGIC;
}

void board_forget(void) { np_save_remove(COPY_NAME, LEVEL_NAME); }

static bool level_ok(const void *data, uint32_t len) {
  const uint8_t *d = data;
  uint32_t m, n;
  if (len < 8 + HEAD + 28) return false;
  memcpy(&m, d, 4), memcpy(&n, d + 4, 4);
  if (m != LEVEL_MAGIC || n != len) return false;
  const uint8_t *head = d + 8;
  uint8_t level = head[offsetof(Board, level)], has_boss = head[offsetof(Board, has_boss)];
  int32_t c[7];
  memcpy(c, head + HEAD, sizeof c);
  if (c[0] < 0 || c[0] > MAX_PLANTS || c[1] < 0 || c[1] > MAX_ZOMBIES || c[3] < 0 || c[3] > MAX_SUNS || c[4] < 0 ||
      c[4] > MAX_COINS || c[6] < 0 || c[6] > MAX_ROLLERS)
    return false;
  uint32_t need = 8 + HEAD + 28 + c[0] * sizeof(Plant) + c[1] * sizeof(Zombie) + c[3] * sizeof(Sun) + c[4] * sizeof(Coin) +
                  c[6] * sizeof(Roller) + (has_boss ? sizeof boss : 0);
  return need == len && level >= 1 && level <= N_LEVELS;
}

/* (read into gfx_bg, as board_save puts it together) */
bool board_load(void) {
  if (np_save_load(COPY_NAME, LEVEL_NAME, gfx_bg, sizeof gfx_bg, level_ok) < 0) return false;
  const uint8_t *head = gfx_bg + 8, *p = head + HEAD;
  int32_t c[7];
  memcpy(c, p, sizeof c), p += sizeof c;
  memcpy(&B, head, HEAD);
  B.nplants = c[0], B.nzombies = c[1], B.nshots = 0, B.nsuns = c[3], B.ncoins = c[4], B.nfx = 0, B.nrollers = c[6];
  memcpy(B.plants, p, c[0] * sizeof(Plant)), p += c[0] * sizeof(Plant);
  memcpy(B.zombies, p, c[1] * sizeof(Zombie)), p += c[1] * sizeof(Zombie);
  memcpy(B.suns, p, c[3] * sizeof(Sun)), p += c[3] * sizeof(Sun);
  memcpy(B.coins, p, c[4] * sizeof(Coin)), p += c[4] * sizeof(Coin);
  memcpy(B.rollers, p, c[6] * sizeof(Roller)), p += c[6] * sizeof(Roller);
  if (B.has_boss) memcpy(&boss, p, sizeof boss);
  /* (1-5 kept by an earlier version, standing still after the shovel lesson: the bowling goes on) */
  if (B.mode == MODE_BOWLING && B.tutorial != 4) B.started = 1;
  board_forget();
  return true;
}
