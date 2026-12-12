/* The save (save.h): a bytes file with a magic, a version, its size and a checksum, every value checked; anything
 * else (damaged, cut short, from elsewhere) is not read: a fresh start. */
#include <stddef.h>
#include <string.h>
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

void fnf_fresh(fnf_progress_t *p) {
  memset(p, 0, sizeof *p);
  p->week = 1, p->week_diff = FNF_DIFF_NORMAL, p->song_diff = FNF_DIFF_NORMAL;
}

uint32_t fnf_sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

bool fnf_file_ok(const fnf_file_t *f) {
  if (f->magic != FNF_MAGIC || f->version != FNF_VERSION || f->size != sizeof *f) return false;
  if (f->sum != fnf_sum(f, offsetof(fnf_file_t, sum))) return false;
  const fnf_progress_t *p = &f->p;
  if (p->downscroll > 1 || p->guide > 1 || p->offset < -FNF_OFFSET_MAX || p->offset > FNF_OFFSET_MAX) return false;
  if (p->week >= FNF_LEVELS || p->week_diff >= FNF_DIFFS || p->song >= FNF_SONGS || p->song_diff >= FNF_DIFFS ||
      p->list > 1)
    return false;
  for (int i = 0; i < FNF_CHARTS; i++)
    if (p->chart[i].rank > 6 || p->chart[i].completion > 10000) return false;
  return true;
}

static fnf_file_t file;   /* (static: the stack stays small) */

static bool file_ok(const void *data, uint32_t len) {
  (void)data; /* (&file) */
  return len == sizeof file && fnf_file_ok(&file);
}

bool save_load(fnf_progress_t *p) {
  bool ok = np_save_load(FNF_COPY_NAME, FNF_SAVE_NAME, &file, sizeof file, file_ok) >= 0;
  if (!ok) {
    fnf_fresh(p);
    return false;
  }
  *p = file.p;
  return true;
}

bool save_write(const fnf_progress_t *p) {
  memset(&file, 0, sizeof file);
  file.magic = FNF_MAGIC, file.version = FNF_VERSION, file.size = sizeof file;
  file.p = *p;
  file.sum = fnf_sum(&file, offsetof(fnf_file_t, sum));
  return np_save_write(FNF_COPY_NAME, FNF_SAVE_NAME, &file, sizeof file);
}

void fnf_record(fnf_progress_t *p, unsigned chart, int32_t score, int rank, int32_t completion) {
  if (chart >= FNF_CHARTS) return;
  fnf_record_t *r = &p->chart[chart];
  if (!r->rank) {
    r->score = score, r->rank = (uint8_t)(rank + 1), r->completion = (uint16_t)completion;
    return;
  }
  if (score > r->score) r->score = score;
  if (!(r->rank > rank + 1 || r->completion > completion)) r->rank = (uint8_t)(rank + 1), r->completion = (uint16_t)completion;
}
