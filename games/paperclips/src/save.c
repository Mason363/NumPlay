/* save.h: anything damaged, cut short or from elsewhere is not read: a fresh start. Past the checksum, every number
 * the game uses as a place in a table is checked too. */
#include <string.h>
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

uint32_t pc_sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

static bool ended(const char *s, int n) { return memchr(s, 0, (size_t)n) != 0; }
static bool soon(const pc_game *s, uint32_t at, uint32_t most) {
  uint32_t d = at - s->now;
  return d >= 1 && d <= most;
}

bool pc_game_ok(const pc_game *s) {
  if (s->nstrats < 1 || s->nstrats > PC_STRATS) return false;
  if (s->pick != 10 && (s->pick < 0 || s->pick >= s->nstrats)) return false;
  if (s->pickChoice != 10 && (s->pickChoice < 0 || s->pickChoice >= s->nstrats)) return false;
  if (s->riskChoice < 0 || s->riskChoice > 2 || s->nstocks < 0 || s->nstocks > PC_STOCKS) return false;
  if (s->nactive < 0 || s->nactive > PC_PROJECTS || s->nresults < 0 || s->nresults > s->nstrats) return false;
  uint8_t seen[PC_PROJECTS] = {0};
  for (int i = 0; i < s->nactive; i++) {
    if (s->active[i] >= PC_PROJECTS || seen[s->active[i]]) return false;
    seen[s->active[i]] = 1;
  }
  for (int i = 0; i < s->nresults; i++)
    if (s->results[i] < 0 || s->results[i] >= s->nstrats) return false;
  if (s->battles < 0 || s->battles > 1 || s->tourneyStep < 0 || s->tourneyStep > 2) return false;
  if (s->h < -1 || s->h >= s->nstrats || s->v < -1 || s->v >= s->nstrats) return false;
  if (s->tourneyStep && (s->h < 0 || s->v < 0)) return false;
  if (s->lastCell < 0 || s->lastCell > 4 || s->gridLabel < 0 || s->gridLabel > 16) return false;
  if (s->nIncome < 1 || s->nIncome > 10 || s->hypnoText < 0 || s->hypnoText > 3) return false;
  if (s->blinkProject < -1 || s->blinkProject >= PC_PROJECTS) return false;
  if (!(s->nextQchip >= 0 && s->nextQchip <= 11) || !(s->winnerPtr >= 0 && s->winnerPtr < PC_STRATS)) return false;
  for (int i = 0; i < PC_STRATS; i++)
    if (s->stratPos[i] < 1 || s->stratPos[i] > 2) return false;
  for (int i = 0; i < PC_CHIPS; i++)
    if (s->qChipActive[i] > 1) return false;
  for (int i = 0; i < PC_PROJECTS; i++)
    if (s->flag[i] > 1) return false;
  if (!soon(s, s->at_main, 10) || !soon(s, s->at_slow, 100) || !soon(s, s->at_battle, 16)) return false;
  if (!soon(s, s->at_stocks, 100) || !soon(s, s->at_shop, 1000) || !soon(s, s->at_sell, 2500)) return false;
  if (!soon(s, s->at_pick, 100)) return false;
  if (s->tourneyStep && !soon(s, s->at_tourney, 50)) return false;
  if (s->hypnoOn && !soon(s, s->at_hypno, 32)) return false;
  if (s->blinkProject >= 0 && !soon(s, s->at_blink, 30)) return false;
  for (int i = 0; i < PC_STOCKS; i++)
    if (!ended(s->stocks[i].symbol, sizeof s->stocks[i].symbol)) return false;
  if (!ended(s->battleName, PC_NAME_LEN) || !ended(s->threnodyTitle, PC_NAME_LEN)) return false;
  if (!ended(s->project133Title, PC_NAME_LEN) || !ended(s->tourneyText, sizeof s->tourneyText)) return false;
  return s->resetPending == 0;
}

bool pc_file_ok(const uint8_t *f, uint32_t n) {
  pc_head h;
  if (n != PC_FILE_SIZE) return false;
  memcpy(&h, f, sizeof h);
  if (h.magic != PC_MAGIC || h.version != PC_VERSION || h.size != PC_FILE_SIZE) return false;
  if (h.guide > 1 || h.tab > 10) return false;
  uint32_t sum;
  memcpy(&sum, f + PC_FILE_SIZE - 4, 4);
  if (sum != pc_sum(f, PC_FILE_SIZE - 4)) return false;
  static pc_game t;   /* (static: the stack stays small) */
  memset(&t, 0, sizeof t);
  memcpy(&t, f + sizeof h, PC_KEPT);
  return pc_game_ok(&t);
}

void save_pack(const pc_game *s, uint8_t guide, uint8_t tab, uint8_t *out) {
  pc_head h = {PC_MAGIC, PC_VERSION, (uint16_t)PC_FILE_SIZE, guide, tab, {0, 0}};
  memcpy(out, &h, sizeof h);
  memcpy(out + sizeof h, s, PC_KEPT);
  uint32_t sum = pc_sum(out, PC_FILE_SIZE - 4);
  memcpy(out + PC_FILE_SIZE - 4, &sum, 4);
}

static uint8_t file[PC_FILE_SIZE];
static bool file_ok(const void *d, uint32_t n) { return pc_file_ok(d, n); }

bool save_load(pc_game *s, uint8_t *guide, uint8_t *tab) {
  if (np_save_load(PC_COPY_NAME, PC_SAVE_NAME, file, PC_FILE_SIZE, file_ok) < 0) return false;
  pc_head h;
  memcpy(&h, file, sizeof h);
  memset(s->msg, 0, sizeof s->msg);
  memcpy(s, file + sizeof h, PC_KEPT);
  strcpy(s->msg[0], "Welcome to Universal Paperclips");
  *guide = h.guide, *tab = h.tab;
  return true;
}

bool save_write(const pc_game *s, uint8_t guide, uint8_t tab) {
  save_pack(s, guide, tab, file);
  return np_save_write(PC_COPY_NAME, PC_SAVE_NAME, file, PC_FILE_SIZE);
}
