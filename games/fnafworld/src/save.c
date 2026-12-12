/* FNAF World: the files (the game's Ini "fnafw1" to "fnafw3"), fnafw1.sav to fnafw3.sav, each a line of the Python
 * script fnafw_saves.py (games/common/np_saves.h: installing apps from the NumWorks website keeps only scripts). */
#include <string.h>
#include "game.h"
#include "plat.h"
#include "../../common/np_saves.h"

#define COPY_NAME "fnafw_saves.py"
#define MAGIC 0x57464E46u   /* "FNFW" */
#define VERSION 1

typedef struct {
  uint32_t magic;
  uint16_t version, size;
  File f;
  uint32_t check;
} Saved;

static const char *const kept[3] = {"fnafw1.sav", "fnafw2.sav", "fnafw3.sav"};
static uint32_t checksum(const File *f) {
  const uint8_t *p = (const uint8_t *)f;
  uint32_t h = 2166136261u;
  for (unsigned i = 0; i < sizeof *f; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

/* a file that holds together: every number in its range (a bad one is not loaded) */
static bool saved_ok(const void *d, uint32_t n) {
  const Saved *s = d;
  if (n != sizeof *s || s->magic != MAGIC || s->version != VERSION || s->size != sizeof(File)) return false;
  const File *f = &s->f;
  if (s->check != checksum(f)) return false;
  if (f->mode > 2 || f->diff > 2 || (f->started && (!f->mode || !f->diff))) return false;
  for (int k = 0; k < 8; k++)
    if (f->slot[k] > NCHAR) return false;
  for (int k = 0; k < 4; k++)
    if (f->chip[k] > NCHIP || f->bytes[k] > NBYTE) return false;
  return true;
}

bool load_file(int slot, File *f) {
  if (slot < 1 || slot > 3) return false;
  Saved s;
  if (np_save_load(COPY_NAME, kept[slot - 1], &s, sizeof s, saved_ok) < 0) return false;
  *f = s.f;
  if (f->x < 0 || f->x > 6000 || f->y < 0 || f->y > 4000) f->x = f->y = 0;   /* (put right, not refused) */
  if (f->armor != 0 && f->armor != 1 && f->armor != 2 && f->armor != 10) f->armor = 0;
  for (int c = 1; c <= NCHAR; c++) f->have[c] &= 1;
  return true;
}

void save_file(void) {
  if (g.slot < 1 || g.slot > 3 || !g.f.started) return;
  Saved s;
  memset(&s, 0, sizeof s);
  s.magic = MAGIC, s.version = VERSION, s.size = sizeof(File), s.f = g.f;
  s.check = checksum(&s.f);
  np_save_write(COPY_NAME, kept[g.slot - 1], &s, sizeof s);
  g.dirty = 0;
}

void save_new(int slot) {
  g.slot = (uint8_t)slot;
  save_file();
}

void save_summary(int slot, uint8_t *mode, uint8_t *diff, uint8_t *hours, uint8_t *minutes, bool *started) {
  File f;
  if (!load_file(slot, &f)) memset(&f, 0, sizeof f);
  *mode = f.mode, *diff = f.diff, *hours = f.hours, *minutes = f.minutes, *started = f.started;
}
