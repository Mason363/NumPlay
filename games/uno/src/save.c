/* The save (save.h): a bytes file with a magic, a version, its size and a checksum, and the game checked card by
 * card; anything else (damaged, cut short, from elsewhere) is not read: a fresh start. */
#include <stddef.h>
#include <string.h>
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

void uno_fresh(uno_progress *p) {
  memset(p, 0, sizeof *p);
  p->setup.players = 4, p->setup.level = LEVEL_NORMAL;
}

uint32_t uno_sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

bool uno_file_ok(const uno_file *f) {
  if (f->magic != UNO_MAGIC || f->version != UNO_VERSION || f->size != sizeof *f) return false;
  if (f->sum != uno_sum(f, offsetof(uno_file, sum))) return false;
  const uno_progress *p = &f->p;
  const uno_rules *r = &p->setup;
  if (r->players < 2 || r->players > 4 || r->level > LEVEL_HARD || r->one_hand > 1 || r->house > H_ALL) return false;
  if (p->guide > 1 || p->has_game > 1) return false;
  return !p->has_game || uno_valid(&p->g);
}

static uno_file file;     /* (static: the stack stays small) */

static bool file_ok(const void *data, uint32_t len) {
  (void)data; /* (&file) */
  return len == sizeof file && uno_file_ok(&file);
}

bool save_load(uno_progress *p) {
  bool ok = np_save_load(UNO_COPY_NAME, UNO_SAVE_NAME, &file, sizeof file, file_ok) >= 0;
  if (!ok) {
    uno_fresh(p);
    return false;
  }
  *p = file.p;
  return true;
}

bool save_write(const uno_progress *p) {
  memset(&file, 0, sizeof file);
  file.magic = UNO_MAGIC, file.version = UNO_VERSION, file.size = sizeof file;
  file.p = *p;
  file.sum = uno_sum(&file, offsetof(uno_file, sum));
  return np_save_write(UNO_COPY_NAME, UNO_SAVE_NAME, &file, sizeof file);
}
