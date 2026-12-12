/* Saves: the progress (fnaf4.sav: the night reached, the stars), the night as it was when Home quit
 * (fnaf4res.sav, read once on the next start), each a line of the Python script fnaf4_saves.py (games/common/np_saves.h:
 * installing apps from the NumWorks website keeps only scripts). */
#include <string.h>
#include "game.h"
#include "plat.h"
#include "../../common/np_saves.h"

#define SAVE_NAME "fnaf4.sav"
#define RESUME_NAME "fnaf4res.sav"
#define COPY_NAME "fnaf4_saves.py"
#define MAGIC 0x34464E46u   /* "FNF4" */
#define VERSION 1

typedef struct {   /* the game's Ini "fn4": night, beat5 to beat8; the extras' 20/20/20/20, Plushtrap's reward */
  uint32_t magic;
  uint8_t version, level, beat5, beat6;
  uint8_t beat7, beat8, twenty, reward;
} Progress;

typedef struct {
  uint32_t magic;
  uint32_t size;
  Night n;
} Resume;

void save_progress(void) {
  Progress p;
  memset(&p, 0, sizeof p);
  p.magic = MAGIC, p.version = VERSION;
  p.level = g.level, p.beat5 = g.beat5, p.beat6 = g.beat6, p.beat7 = g.beat7, p.beat8 = g.beat8;
  p.twenty = g.twenty, p.reward = g.reward;
  np_save_write(COPY_NAME, SAVE_NAME, &p, sizeof p);
}

static bool progress_ok(const void *d, uint32_t n) {
  const Progress *p = d;
  return n == sizeof *p && p->magic == MAGIC && p->version == VERSION;
}

void save_load(void) {
  Progress p;
  g.level = 1;
  if (np_save_load(COPY_NAME, SAVE_NAME, &p, sizeof p, progress_ok) < 0) return;
  g.level = p.level >= 1 && p.level <= 9 ? p.level : 1;
  g.beat5 = p.beat5 & 1, g.beat6 = p.beat6 & 1, g.beat7 = p.beat7 & 1, g.beat8 = p.beat8 & 1;
  g.twenty = p.twenty & g.beat7, g.reward = p.reward & 1;
}

void save_resume(void) {
  Resume r;
  memset(&r, 0, sizeof r);
  r.magic = MAGIC, r.size = sizeof(Night), r.n = g.n;
  np_save_write(COPY_NAME, RESUME_NAME, &r, sizeof r);
}

/* a kept night that can be played on: every place, state and number in its range */
static bool night_valid(const Night *n) {   /* (a resume file that doesn't hold together is dropped) */
  if (n->night < 1 || n->night > 8 || n->shadow > 2 || n->hour < 1 || n->hour > 12 || n->hour == 6) return false;
  if (n->x < 400 || n->x > 750 || n->s0 > 99 || n->gameover) return false;
  const uint8_t locs[5] = {n->bonnie.loc, n->chica.loc, n->foxy, n->fred, P_AWAY};
  for (int i = 0; i < 5; i++)
    if (locs[i] > P_BED) return false;
  for (int o = 0; o < O_COUNT; o++)
    if (n->ob[o].alive && (n->ob[o].an >= anim_count() || n->ob[o].img >= anim_len(n->ob[o].an))) return false;
  if (!n->ob[O_ROOM].alive || night_top() < 0) return false;
  return true;
}

static bool resume_ok(const void *d, uint32_t n) {   /* (night_valid reads the night in g.n too) */
  const Resume *r = d;
  if (n != sizeof *r || r->magic != MAGIC || r->size != sizeof(Night)) return false;
  Night keep = g.n;
  g.n = r->n;
  bool ok = night_valid(&r->n);
  g.n = keep;
  return ok;
}

bool save_resume_load(void) {
  Resume r;
  bool ok = np_save_load(COPY_NAME, RESUME_NAME, &r, sizeof r, resume_ok) >= 0;
  if (ok) g.n = r.n;
  np_save_remove(COPY_NAME, RESUME_NAME);
  return ok;
}
