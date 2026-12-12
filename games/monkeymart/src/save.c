/* The save (save.h): a bytes file with a magic, a version, its size and a checksum; anything else (damaged, cut
 * short, from elsewhere) is not read: a fresh start. */
#include <stddef.h>
#include <string.h>
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

uint32_t mm_sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

bool mm_file_ok(const mm_file *f) {
  if (f->magic != MM_MAGIC || f->version != MM_VERSION || f->size != sizeof *f) return false;
  if (f->sum != mm_sum(f, offsetof(mm_file, sum))) return false;
  return mm_progress_ok(&f->p);
}

static mm_file file;     /* (static: the stack stays small) */

static bool file_ok(const void *data, uint32_t len) {
  (void)data; /* (&file) */
  return len == sizeof file && mm_file_ok(&file);
}

bool save_load(mm_progress *p) {
  bool ok = np_save_load(MM_COPY_NAME, MM_SAVE_NAME, &file, sizeof file, file_ok) >= 0;
  if (!ok) {
    mm_new_progress(p);
    return false;
  }
  *p = file.p;
  return true;
}

bool save_write(const mm_progress *p) {
  memset(&file, 0, sizeof file);
  file.magic = MM_MAGIC, file.version = MM_VERSION, file.size = sizeof file;
  file.p = *p;
  file.sum = mm_sum(&file, offsetof(mm_file, sum));
  return np_save_write(MM_COPY_NAME, MM_SAVE_NAME, &file, sizeof file);
}
