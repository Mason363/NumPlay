/* Saves: the progress (fnaf2.sav: the night reached, the stars, the custom night), the night as it was when Home quit
 * (fnaf2res.sav, read once on the next start), each a line of the Python script fnaf2_saves.py (games/common/np_saves.h:
 * installing apps from the NumWorks website keeps only scripts). */
#include <string.h>
#include "game.h"
#include "plat.h"
#include "../../common/np_saves.h"

#define SAVE_NAME "fnaf2.sav"
#define RESUME_NAME "fnaf2res.sav"
#define COPY_NAME "fnaf2_saves.py"
#define MAGIC 0x32464E46u   /* "FNF2" */
#define VERSION 1

typedef struct {
  uint32_t magic;
  uint8_t version, reached, stars, keys_seen;
  int8_t custom[10];  /* the custom night's last levels */
  uint8_t custom_mode, pad;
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
  p.reached = g.reached, p.stars = g.stars, p.keys_seen = g.keys_seen;
  memcpy(p.custom, g.custom, sizeof p.custom);
  p.custom_mode = g.custom_mode;
  np_save_write(COPY_NAME, SAVE_NAME, &p, sizeof p);
}

static bool progress_ok(const void *d, uint32_t n) {
  const Progress *p = d;
  return n == sizeof *p && p->magic == MAGIC && p->version == VERSION;
}

void save_load(void) {
  Progress p;
  g.reached = 1;
  if (np_save_load(COPY_NAME, SAVE_NAME, &p, sizeof p, progress_ok) < 0) return;
  g.reached = p.reached >= 1 && p.reached <= 5 ? p.reached : 1;
  g.stars = p.stars & 15;
  g.keys_seen = p.keys_seen ? 1 : 0;
  for (int k = 0; k < 10; k++) g.custom[k] = p.custom[k] >= 0 && p.custom[k] <= 20 ? p.custom[k] : 0;
  g.custom_mode = p.custom_mode <= 10 ? p.custom_mode : 0;
}

void save_resume(void) {
  Resume r;
  memset(&r, 0, sizeof r);
  r.magic = MAGIC, r.size = sizeof(Night), r.n = g.n;
  np_save_write(COPY_NAME, RESUME_NAME, &r, sizeof r);
}

/* a kept night that can be played on: every place, state and number in its range */
static bool night_valid(const Night *n) {
  static const uint8_t len[WALKERS] = {4, 6, 6, 9, 4, 4, 5, 4};
  if (n->night < 1 || n->night > 7 || n->hour > 5 || n->cam >= CAM_COUNT) return false;
  for (int k = 0; k < WALKERS; k++)
    if (n->step[k] >= len[k] || n->ready[k] > 1) return false;
  for (int k = 0; k < BOTS; k++)
    if (n->ai[k] < -1 || n->ai[k] > 20 || !(n->move_t[k] >= -1 && n->move_t[k] <= 6)) return false;
  if (n->occ_state > OCC_DOOMED || (n->occ_state != OCC_NONE && n->occ >= WALKERS) || n->gf > GF_FADING) return false;
  if (n->puppet > 4 || (n->puppet == 4 && n->puppet_at >= L_COUNT) || n->vent_light > 2) return false;
  if (!(n->box >= 0 && n->box <= BOX_FULL) || !(n->battery >= 0 && n->battery <= 8000)) return false;
  if (!(n->pan >= 0 && n->pan <= OFFICE_PAN) || !(n->flip >= 0 && n->flip <= 1) || !(n->mask_anim >= 0 && n->mask_anim <= 1))
    return false;
  if (!(n->t >= 0 && n->t < 7 * HOUR) || !(n->hour_t >= 0 && n->hour_t <= HOUR)) return false;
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
