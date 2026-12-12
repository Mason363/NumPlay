/* The save (save.h): a bytes file with a magic, a version, its size and a checksum; anything else (a file from
 * another version, damaged, cut short) is not read: a fresh start. */
#include <string.h>
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

uint32_t dn_sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

void dn_profile_new(dn_profile *p) {
  memset(p, 0, sizeof *p);
  p->balls = 1, p->lands = 1;
}

bool dn_file_ok(const dn_file *f, dn_run *scratch) {
  if (f->magic != DN_MAGIC || f->version != DN_VERSION || f->size != sizeof *f) return false;
  if (f->sum != dn_sum(f, offsetof(dn_file, sum))) return false;
  const dn_profile *p = &f->p;
  if (!(p->balls & 1) || p->balls >> DN_BALLS || !(p->lands & 1) || p->lands >> DN_LANDS) return false;
  if (p->ball >= DN_BALLS || !(p->balls >> p->ball & 1) || p->land >= DN_LANDS || !(p->lands >> p->land & 1)) return false;
  if (p->has_run > 1 || p->coins > 100000000u || p->best > 100000000u) return false;
  if (!p->has_run) return true;
  memcpy(scratch, f->run, DN_RUN_SAVED);
  dn_shapes(scratch);
  return dn_valid(scratch) && scratch->ball == p->ball && scratch->land == p->land;
}

static dn_file file;     /* (static: the stack stays small) */
static dn_run scratch;

static bool file_ok(const void *data, uint32_t len) {
  (void)data; /* (&file) */
  return len == sizeof file && dn_file_ok(&file, &scratch);
}

bool save_load(dn_profile *p, dn_run *r) {
  bool ok = np_save_load(DN_COPY_NAME, DN_SAVE_NAME, &file, sizeof file, file_ok) >= 0;
  if (!ok) {
    dn_profile_new(p);
    return false;
  }
  *p = file.p;
  if (!p->has_run) return false;
  memcpy(r, &scratch, sizeof *r);
  return true;
}

bool save_write(const dn_profile *p, const dn_run *r) {
  memset(&file, 0, sizeof file);
  file.magic = DN_MAGIC, file.version = DN_VERSION, file.size = sizeof file;
  file.p = *p;
  file.p.has_run = r != 0;
  if (r) memcpy(file.run, r, DN_RUN_SAVED);
  file.sum = dn_sum(&file, offsetof(dn_file, sum));
  return np_save_write(DN_COPY_NAME, DN_SAVE_NAME, &file, sizeof file);
}
