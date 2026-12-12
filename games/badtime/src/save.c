/* The save (save.h): a magic, a version, its size and a checksum, its numbers checked; anything else (damaged, cut
 * short, from elsewhere) is not read: a fresh start. */
#include <stddef.h>
#include <string.h>
#include "../../common/np_saves.h"
#include "save.h"

void bt_fresh(bt_progress *p) { memset(p, 0, sizeof *p); }

uint32_t bt_sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

bool bt_file_ok(const bt_file *f) {
  if (f->magic != BT_MAGIC || f->version != BT_VERSION || f->size != sizeof *f) return false;
  if (f->sum != bt_sum(f, offsetof(bt_file, sum))) return false;
  const bt_progress *p = &f->p;
  return p->best <= 24 && p->guide <= 1;
}

static bt_file file;     /* (static: the stack stays small) */

static bool file_ok(const void *data, uint32_t len) { return len == sizeof file && bt_file_ok(data); }

bool save_load(bt_progress *p) {
  if (np_save_load(BT_COPY_NAME, BT_SAVE_NAME, &file, sizeof file, file_ok) < 0) {
    bt_fresh(p);
    return false;
  }
  *p = file.p;
  return true;
}

bool save_write(const bt_progress *p) {
  memset(&file, 0, sizeof file);
  file.magic = BT_MAGIC, file.version = BT_VERSION, file.size = sizeof file;
  file.p = *p;
  file.sum = bt_sum(&file, offsetof(bt_file, sum));
  return np_save_write(BT_COPY_NAME, BT_SAVE_NAME, &file, sizeof file);
}
