/* Saves: the progress (fnaf3.sav: the night reached, the stars, the custom night), the night as it was when Home quit
 * (fnaf3res.sav, read once on the next start), each a line of the Python script fnaf3_saves.py (games/common/np_saves.h:
 * installing apps from the NumWorks website keeps only scripts). */
#include <string.h>
#include "game.h"
#include "plat.h"
#include "../../common/np_saves.h"

#define SAVE_NAME "fnaf3.sav"
#define RESUME_NAME "fnaf3res.sav"
#define COPY_NAME "fnaf3_saves.py"
#define MAGIC 0x33464E46u   /* "FNF3" */
#define VERSION 1

typedef struct {   /* the game's Ini keys: level, beatgame, beat6, goodend, and the extras' cheats */
  uint32_t magic;
  uint8_t version, level, beatgame, beat6;
  uint8_t goodend, cheats, keys_seen, mg;   /* mg: the minigames' keys (bb, cake, k1 to k4) */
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
  p.level = g.level, p.beatgame = g.beatgame, p.beat6 = g.beat6, p.goodend = g.goodend;
  p.cheats = g.cheats, p.keys_seen = g.keys_seen, p.mg = g.mg_flags;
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
  g.level = p.level >= 1 && p.level <= 7 ? p.level : 1;
  g.beatgame = p.beatgame & 1, g.beat6 = p.beat6 & 1, g.goodend = p.goodend & 1;
  g.cheats = p.cheats & 15, g.keys_seen = p.keys_seen ? 1 : 0, g.mg_flags = p.mg & 63;
}

void save_resume(void) {
  Resume r;
  memset(&r, 0, sizeof r);
  r.magic = MAGIC, r.size = sizeof(Night), r.n = g.n;
  np_save_write(COPY_NAME, RESUME_NAME, &r, sizeof r);
}

/* a kept night that can be played on: every place, state and number in its range */
static bool night_valid(const Night *n) {   /* (a resume file that doesn't hold together is dropped) */
  if (n->night < 1 || n->night > 6 || n->hour > 5 || n->loc > L_OFF) return false;
  if (n->cam < 1 || n->cam > 10 || n->vent < 11 || n->vent > 15 || n->closed > 15 || n->sealing > 15) return false;
  if (n->x < XMIN || n->x > XMAX + 700 || n->viewing > 2 || n->panel > 3 || n->cursor < 1 || n->cursor > 5) return false;
  if (n->rebooting > 4 || n->play < 1 || n->play > 7 || n->trail_n > 3 || n->scare > PH_FOXY || n->got_you > 2) return false;
  if (n->audio < -10 || n->audio > 0 || n->camera < -10 || n->camera > 0 || n->vent_h < -10 || n->vent_h > 0) return false;
  return true;
}

static bool resume_ok(const void *d, uint32_t n) {
  const Resume *r = d;
  return n == sizeof *r && r->magic == MAGIC && r->size == sizeof(Night) && night_valid(&r->n);
}

bool save_resume_load(void) {
  Resume r;
  bool ok = np_save_load(COPY_NAME, RESUME_NAME, &r, sizeof r, resume_ok) >= 0;
  if (ok) g.n = r.n;
  np_save_remove(COPY_NAME, RESUME_NAME);
  return ok;
}
