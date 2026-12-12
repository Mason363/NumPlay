/* Saves: the progress (fnaf.sav: the night reached, the stars), the night as it was when Home quit
 * (fnafres.sav, read once on the next start), each a line of the Python script fnaf_saves.py (games/common/np_saves.h:
 * installing apps from the NumWorks website keeps only scripts). */
#include <string.h>
#include "game.h"
#include "plat.h"
#include "../../common/np_saves.h"

#define SAVE_NAME "fnaf.sav"
#define RESUME_NAME "fnafres.sav"
#define COPY_NAME "fnaf_saves.py"
#define MAGIC 0x46414E46u   /* "FNAF" */
#define VERSION 1

typedef struct {
  uint32_t magic;
  uint8_t version, reached, stars, keys_seen;
  int8_t custom[4];   /* the custom night's last levels */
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
  g.stars = p.stars & 7;
  g.keys_seen = p.keys_seen;
  for (int k = 0; k < 4; k++) g.custom[k] = p.custom[k] >= 0 && p.custom[k] <= 20 ? p.custom[k] : 0;
}

void save_resume(void) {
  Resume r;
  memset(&r, 0, sizeof r);
  r.magic = MAGIC, r.size = sizeof(Night), r.n = g.n;
  np_save_write(COPY_NAME, RESUME_NAME, &r, sizeof r);
}

static bool resume_ok(const void *d, uint32_t n) {
  const Resume *r = d;
  return n == sizeof *r && r->magic == MAGIC && r->size == sizeof(Night) && r->n.night >= 1 && r->n.night <= 7;
}

bool save_resume_load(void) {
  Resume r;
  bool ok = np_save_load(COPY_NAME, RESUME_NAME, &r, sizeof r, resume_ok) >= 0;
  if (ok) g.n = r.n;
  np_save_remove(COPY_NAME, RESUME_NAME);
  return ok;
}
