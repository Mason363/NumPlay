/* The save: kingdomrush.sav, "KRS", a version, then the progress (game.h's Progress), and a check byte, a line of
 * the Python script kingdomrush_saves.py (games/common/np_saves.h: installing apps from the NumWorks website keeps
 * only Python scripts). */
#include <string.h>
#include "game.h"
#include "plat.h"
#include "../../common/np_saves.h"

#define SAVE_NAME "kingdomrush.sav"
#define COPY_NAME "kingdomrush_saves.py"
#define SAVE_VERSION 2   /* 1: before the Hero Room (2 bytes less) */

static uint8_t sum(const uint8_t *p, uint32_t n) {
  uint8_t s = 0x5A;
  for (uint32_t i = 0; i < n; i++) s = (uint8_t)(s * 31 + p[i]);
  return s;
}

void save_progress(void) {
  uint8_t buf[4 + sizeof(Progress) + 1];
  memcpy(buf, "KRS", 3);
  buf[3] = SAVE_VERSION;
  memcpy(buf + 4, &g.p, sizeof g.p);
  buf[sizeof buf - 1] = sum(buf, sizeof buf - 1);
  np_save_write(COPY_NAME, SAVE_NAME, buf, sizeof buf);
}

static bool file_ok(const void *data, uint32_t n) {
  const uint8_t *d = data;
  if (n < 5 || memcmp(d, "KRS", 3) || sum(d, n - 1) != d[n - 1]) return false;
  uint32_t len = d[3] == SAVE_VERSION ? sizeof(Progress) : d[3] == 1 ? PROGRESS_V1 : 0;
  return len && n == 4 + len + 1;
}

void load_progress(void) {
  memset(&g.p, 0, sizeof g.p);
  g.p.difficulty = 1;
  uint8_t d[4 + sizeof(Progress) + 1];
  int32_t n = np_save_load(COPY_NAME, SAVE_NAME, d, sizeof d, file_ok);
  if (n < 0) return;
  Progress p;
  memset(&p, 0, sizeof p);
  memcpy(&p, d + 4, (uint32_t)n - 5);
  /* anything out of range: a fresh start rather than a broken one */
  for (int i = 0; i < 12; i++)
    if (p.camp[i] > 3 || p.heroic[i] > 1 || p.iron[i] > 1) return;
  for (int i = 0; i < 6; i++)
    if (p.ups[i] > 5) return;
  if (p.difficulty > 2) p.difficulty = 1;
  if (p.hero_room > 1) p.hero_room = 0;
  if (!p.hero_room || p.hero > 7) p.hero = 0;
  g.p = p;
}
