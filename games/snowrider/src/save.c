/* Snow Rider 3D: the save, snowrider.sav. One checked format ("SNR1", a version, its size and an FNV-1a sum of the
 * rest); anything damaged, cut short or from elsewhere is not read: a fresh start. It is a line of a Python script,
 * snowrider_saves.py (games/common/np_saves.h), the only kind of file the NumWorks installer keeps, so installing the
 * app again doesn't erase the progress. */
#include <stddef.h>
#include <string.h>
#include "save.h"
#include "../../common/np_saves.h"

#define SAVE_NAME "snowrider.sav"
#define COPY_NAME "snowrider_saves.py"

static uint32_t fnv(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

void sr_fresh(SaveFile *f) {
  memset(f, 0, sizeof *f);
  memcpy(f->magic, "SNR1", 4);
  f->version = SAVE_VERSION, f->size = sizeof *f;
  f->owned = 1;
}

bool sr_file_ok(const SaveFile *f) {
  if (memcmp(f->magic, "SNR1", 4) || f->version != SAVE_VERSION || f->size != sizeof *f) return false;
  if (f->sum != fnv(f, offsetof(SaveFile, sum))) return false;
  if (!(f->owned & 1) || f->owned >> NSKINS || f->skin >= NSKINS || !(f->owned >> f->skin & 1)) return false;
  if (f->guide > 1 || f->best > 99999 || f->gifts > 99999 || f->spare) return false;
  return true;
}

static bool file_ok(const void *d, uint32_t n) { return n == sizeof(SaveFile) && sr_file_ok(d); }

int sr_load(SaveFile *f) {
  if (np_save_load(COPY_NAME, SAVE_NAME, f, sizeof *f, file_ok) >= 0) return 1;
  sr_fresh(f);
  return 0;
}

bool sr_save(SaveFile *f) {
  memcpy(f->magic, "SNR1", 4);
  f->version = SAVE_VERSION, f->size = sizeof *f;
  f->sum = fnv(f, offsetof(SaveFile, sum));
  return np_save_write(COPY_NAME, SAVE_NAME, f, sizeof *f);
}
