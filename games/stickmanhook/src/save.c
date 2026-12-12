/* The save (save.h): a packed file with a magic, a version, its size and a checksum; anything else (a file from
 * another version, damaged, cut short) is not read: a fresh start. */
#include <string.h>
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

static uint32_t sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

bool sh_profile_ok(const sh_profile *p) {
  if (p->current > p->done || p->done > 100000000u || p->guide_seen > 1 || p->has_course > 1 || p->unused) return false;
  if (!sh_skin_open(p->done, p->skin)) return false;
  return !p->has_course || sh_course_ok(p->current, &p->course);
}

bool sh_file_ok(const sh_file *f) {
  if (f->magic != SH_MAGIC || f->version != SH_VERSION || f->size != sizeof *f) return false;
  return f->sum == sum(f, offsetof(sh_file, sum)) && sh_profile_ok(&f->p);
}

static sh_file file;

static bool file_ok(const void *data, uint32_t len) {
  (void)data; /* (&file) */
  return len == sizeof file && sh_file_ok(&file);
}

void save_load(sh_profile *p) {
  bool ok = np_save_load(SH_COPY_NAME, SH_SAVE_NAME, &file, sizeof file, file_ok) >= 0;
  if (ok) *p = file.p;
  else memset(p, 0, sizeof *p);
}

bool save_write(const sh_profile *p) {
  memset(&file, 0, sizeof file);
  file.magic = SH_MAGIC, file.version = SH_VERSION, file.size = sizeof file;
  file.p = *p;
  file.sum = sum(&file, offsetof(sh_file, sum));
  return np_save_write(SH_COPY_NAME, SH_SAVE_NAME, &file, sizeof file);
}
