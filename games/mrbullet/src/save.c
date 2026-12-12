/* The save (save.h). */
#include <stddef.h>
#include <string.h>
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

static uint8_t *scratch;   /* a SaveFile */
void save_scratch(void *mem) { scratch = mem; }

void save_fresh(Progress *p) {
  memset(p, 0, sizeof *p);
}

uint32_t save_sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

bool save_ok(const SaveFile *f) {
  if (f->magic != MB_MAGIC || f->version != MB_VERSION || f->size != sizeof *f) return false;
  if (f->sum != save_sum(f, offsetof(SaveFile, sum))) return false;
  const Progress *p = &f->p;
  for (int i = 0; i < LEVEL_COUNT; i++)
    if (p->stars[i] > 3 || p->flags[i] > 1) return false;
  for (int m = 0; m < MODE_COUNT; m++)
    if (p->last[m] >= LEVEL_COUNT) return false;
  return p->guide <= 1 && p->mode < MODE_COUNT;
}

_Static_assert(sizeof(SaveFile) <= SAVE_SCRATCH, "the scratch memory holds the file");
static bool file_ok(const void *d, uint32_t n) { return n == sizeof(SaveFile) && save_ok(d); }

bool save_load(Progress *p) {
  SaveFile *file = (SaveFile *)scratch;
  if (np_save_load(MB_COPY_NAME, MB_SAVE_NAME, file, sizeof *file, file_ok) < 0) {
    save_fresh(p);
    return false;
  }
  *p = file->p;
  return true;
}

bool save_write(const Progress *p) {
  SaveFile *file = (SaveFile *)scratch;
  memset(file, 0, sizeof *file);
  file->magic = MB_MAGIC, file->version = MB_VERSION, file->size = sizeof *file;
  file->p = *p;
  file->sum = save_sum(file, offsetof(SaveFile, sum));
  return np_save_write(MB_COPY_NAME, MB_SAVE_NAME, file, sizeof *file);
}
