/* The save (save.h): a bytes file with a magic, a version, its size and a checksum; anything else (damaged, cut
 * short, from elsewhere) is not read: a fresh start. */
#include <stddef.h>
#include <string.h>
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

uint32_t tm_sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

bool tm_file_ok(const tm_file *f) {
  if (f->magic != TM_MAGIC || f->version != TM_VERSION || f->size != sizeof *f) return false;
  if (f->sum != tm_sum(f, offsetof(tm_file, sum))) return false;
  return tm_progress_ok(&f->p);
}

static tm_file file;     /* (static: the stack stays small) */

static bool file_ok(const void *data, uint32_t len) {
  (void)data; /* (&file) */
  return len == sizeof file && tm_file_ok(&file);
}

bool save_load(tm_progress *p) {
  bool ok = np_save_load(TM_COPY_NAME, TM_SAVE_NAME, &file, sizeof file, file_ok) >= 0;
  if (!ok) {
    tm_new_progress(p);
    return false;
  }
  *p = file.p;
  return true;
}

bool save_write(const tm_progress *p) {
  memset(&file, 0, sizeof file);
  file.magic = TM_MAGIC, file.version = TM_VERSION, file.size = sizeof file;
  file.p = *p;
  file.sum = tm_sum(&file, offsetof(tm_file, sum));
  return np_save_write(TM_COPY_NAME, TM_SAVE_NAME, &file, sizeof file);
}
